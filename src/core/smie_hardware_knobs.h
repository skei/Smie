#ifndef smie_hardware_knobs_included
#define smie_hardware_knobs_included
//----------------------------------------------------------------------

/*
  the knobs on midi keyboards, when smie is a program of its own. a daw does this itself.

  they turn a page of 8 knobs, the same pages that a daw gets. a keyboard with 16 or 24 of them turns two or three pages.
  a knob never jumps when the one on the keyboard is somewhere else: it goes the same way, a little faster or slower, so
  they come to the end together. after that they are at the same place, until something else moves one of them.

  the thread with the sound calls use(). the others are for the window. it has a lock, and use() never waits for it
*/

#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include "core/smie_keyboards.h"

#define SMIE_KNOBS_ON_PAGE 8
#define SMIE_MAX_KEYBOARDS 8

//----------------------------------------------------------------------

struct SMIE_HeardMidi {
  int     port;
  uint8_t data[3];
};

struct SMIE_HardwarePage {
  std::string name = "";
  int         knobs[SMIE_KNOBS_ON_PAGE] = { -1,-1,-1,-1,-1,-1,-1,-1 };    // -1 = nothing
};

//----------------------------------------------------------------------

class SMIE_HardwareKnobs {

private:

  std::mutex                  MMutex;
  std::vector<SMIE_HardwarePage>  MPages    = {};
  int                         MPage     = 0;
  uint32_t                    MRevision = 1;            // when something the window shows is different
  SMIE_KeyboardSet            MSets[SMIE_MAX_KEYBOARDS];
  std::string                 MNames[SMIE_MAX_KEYBOARDS];   // what jack calls them. empty = there is nothing
  int                         MLast[SMIE_MAX_KEYBOARDS][128];
  std::set<int>               MTaken    = {};           // controllers that the graph uses itself
  int                         MUnknown[SMIE_MAX_KEYBOARDS] = {0};   // how much has come from knobs on a keyboard we know nothing about
  bool                        MIsLearning = false;
  int                         MPressed[SMIE_NUM_BUTTONS] = {0};
  std::vector<SMIE_HeardMidi> MHeard    = {};           // has room for all it can hold, so nothing is allocated in use()

public:

  SMIE_HardwareKnobs() {
    MHeard.reserve(256);
    for (auto& port : MLast) for (int& last : port) last = -1;
  }

//------------------------------
public: // the thread with the sound
//------------------------------

  // something from the keyboard at APort. returns true if it is used here, and then it isn't for the graph.
  // AGet: where a knob is now, 0 to 1. AKnob is the one to change, or -1

  template <class GET>
  bool use(int APort, const uint8_t* AData, GET AGet, int* AKnob, double* AValue) {
    *AKnob = -1;
    std::unique_lock<std::mutex> lock(MMutex,std::try_to_lock);
    if (!lock.owns_lock() || (APort < 0) || (APort >= SMIE_MAX_KEYBOARDS)) return false;
    int type = AData[0] & 0xf0, channel = AData[0] & 15, number = AData[1] & 127, value = AData[2] & 127;
    bool is_control = (type == 0xb0) && (number < 120);
    if (MIsLearning && (MHeard.size() < MHeard.capacity())) MHeard.push_back({ APort, { AData[0], AData[1], AData[2] } });
    bool is_off = (type == 0x80) || ((type == 0x90) && (value == 0));
    if (is_off) return false;                                 // always for the graph too, so no note can hang
    if (MIsLearning) return is_control || (type == 0x90);
    const SMIE_KeyboardSet& set = MSets[APort];
    for (int i=0; i<SMIE_NUM_BUTTONS; i++) {
      const SMIE_KeyboardButton& button = set.buttons[i];
      bool is_right = button.is_note ? (type == 0x90) : is_control;
      if (!is_right || (button.number != number) || ((button.channel >= 0) && (button.channel != channel))) continue;
      if (value > 0) press(i);
      return true;
    }
    int index = is_control ? set.findKnob(number) : -1;
    if (is_control && set.knobs.empty() && isLikeKnob(number) && !MTaken.count(number)) MUnknown[APort]++;
    if ((index < 0) || MTaken.count(number)) return isOnlyForDaws(set,type,channel);
    int last = MLast[APort][number];
    MLast[APort][number] = value;
    size_t page = MPage + index / SMIE_KNOBS_ON_PAGE;
    int knob = (page < MPages.size()) ? MPages[page].knobs[index % SMIE_KNOBS_ON_PAGE] : -1;
    if (knob < 0) return true;
    double old = AGet(knob);
    *AValue = (set.turn == SMIE_TURN_NORMAL) ? follow(old,last,value) : limit(old + getSteps(set.turn,value) / 127.0);
    if (*AValue != old) *AKnob = knob;
    return true;
  }

  // how far it was turned

  static int getSteps(int ATurn, int AValue) {
    if (ATurn == SMIE_TURN_RELATIVE_64) return AValue - 64;
    if (ATurn == SMIE_TURN_RELATIVE_SIGN) return (AValue > 64) ? 64 - AValue : AValue;
    return (AValue < 64) ? AValue : AValue - 128;
  }

  // AOld: the knob, 0 to 1. ALast: where the one on the keyboard was, 0 to 127, or -1 if nobody knows

  static double follow(double AOld, int ALast, int AValue) {
    if (ALast < 0) return (fabs(AOld - AValue / 127.0) < 2.5 / 127.0) ? AValue / 127.0 : AOld;
    if (fabs(AOld - ALast / 127.0) < 1.0 / 127.0) return AValue / 127.0;              // together
    if (AValue > ALast) return limit(AOld + (1.0 - AOld) * (AValue - ALast) / (127.0 - ALast));
    if (AValue < ALast) return limit(AOld - AOld * (ALast - AValue) / (double)ALast);
    if (AValue == 127) return limit(AOld + 1.0 / 127.0);                              // it can turn forever, but the number has an end
    if (AValue == 0) return limit(AOld - 1.0 / 127.0);
    return AOld;
  }

//------------------------------
public: // the other threads
//------------------------------

  // the names of what is connected now, from jack, and what is known about them. ANames: one for each port

  void setKeyboards(const SMIE_Strings& ANames, const std::vector<SMIE_KeyboardSet>& ASets) {
    std::lock_guard<std::mutex> lock(MMutex);
    for (size_t i=0; i<SMIE_MAX_KEYBOARDS; i++) {
      std::string name = (i < ANames.size()) ? ANames[i] : "";
      if (name != MNames[i]) for (int& last : MLast[i]) last = -1;
      MNames[i] = name;
      MSets[i] = (i < ASets.size()) ? ASets[i] : SMIE_KeyboardSet();
    }
    MRevision++;
  }

  // the page stays, if it is still there

  void setPages(const std::vector<SMIE_HardwarePage>& APages) {
    std::lock_guard<std::mutex> lock(MMutex);
    MPages = APages;
    if (MPage >= (int)MPages.size()) MPage = 0;
    MRevision++;
  }

  void setTaken(const std::set<int>& AControllers) {
    std::lock_guard<std::mutex> lock(MMutex);
    MTaken = AControllers;
  }

  //----------

  std::vector<SMIE_HardwarePage> getPages() { std::lock_guard<std::mutex> lock(MMutex); return MPages; }
  int getPage()                         { std::lock_guard<std::mutex> lock(MMutex); return MPage; }
  uint32_t getRevision()                { std::lock_guard<std::mutex> lock(MMutex); return MRevision; }
  std::string getName(int APort)        { std::lock_guard<std::mutex> lock(MMutex); return MNames[APort]; }

  void choosePage(int APage) {
    std::lock_guard<std::mutex> lock(MMutex);
    if ((APage < 0) || (APage >= (int)MPages.size())) return;
    MPage = APage;
    MRevision++;
  }

  // around at the end

  void stepPage(int AStep) {
    std::lock_guard<std::mutex> lock(MMutex);
    step(AStep);
  }

  // the known keyboards that are connected, and how many pages they turn

  SMIE_Strings getKnown(int* ANumPages=nullptr) {
    std::lock_guard<std::mutex> lock(MMutex);
    SMIE_Strings result;
    int most = 0;
    for (const SMIE_KeyboardSet& set : MSets) {
      if (set.knobs.empty()) continue;
      most = std::max(most,(int)(set.knobs.size() + SMIE_KNOBS_ON_PAGE - 1) / SMIE_KNOBS_ON_PAGE);
      if (std::find(result.begin(),result.end(),set.name) == result.end()) result.push_back(set.name);
    }
    if (ANumPages) *ANumPages = most;
    return result;
  }

  bool hasKeyboards() {
    std::lock_guard<std::mutex> lock(MMutex);
    for (const std::string& name : MNames) if (!name.empty()) return true;
    return false;
  }

  bool hasScreen() {
    std::lock_guard<std::mutex> lock(MMutex);
    for (const SMIE_KeyboardSet& set : MSets) if (!set.screen.empty() || set.lights) return true;
    return false;
  }

  // a keyboard that we know nothing about, but somebody turns its knobs. or -1. each only once

  int findUnknown() {
    std::lock_guard<std::mutex> lock(MMutex);
    for (int i=0; i<SMIE_MAX_KEYBOARDS; i++) if (MUnknown[i] >= 20) { MUnknown[i] = -1000000; return i; }
    return -1;
  }

  // how many times one of the buttons for the patches has been pressed since the last time, forwards minus backwards

  int takePatchSteps() {
    std::lock_guard<std::mutex> lock(MMutex);
    int steps = MPressed[SMIE_NEXT_PATCH] - MPressed[SMIE_PREVIOUS_PATCH];
    MPressed[SMIE_NEXT_PATCH] = MPressed[SMIE_PREVIOUS_PATCH] = 0;
    return steps;
  }

  bool takePlay() {
    std::lock_guard<std::mutex> lock(MMutex);
    bool result = (MPressed[SMIE_PLAY_BUTTON] % 2) == 1;
    MPressed[SMIE_PLAY_BUTTON] = 0;
    return result;
  }

  //----------

  // while it is on, everything that comes in is kept for takeHeard()

  void setLearning(bool AIsOn) {
    std::lock_guard<std::mutex> lock(MMutex);
    MIsLearning = AIsOn;
    MHeard.clear();
  }

  std::vector<SMIE_HeardMidi> takeHeard() {
    std::lock_guard<std::mutex> lock(MMutex);
    std::vector<SMIE_HeardMidi> result = MHeard;            // a copy, so MHeard keeps its room
    MHeard.clear();
    return result;
  }

private:

  // not the mod wheel, the volume or the pedals

  static bool isLikeKnob(int ANumber) { return (ANumber > 11) && ((ANumber < 64) || (ANumber > 69)); }

  // from the port for daws only the drum pads go to the graph. the rest is lamps and buttons. drum pads are always on channel 10

  static bool isOnlyForDaws(const SMIE_KeyboardSet& ASet, int AType, int AChannel) {
    return ASet.is_daw && ((AChannel != 9) || (AType == 0xb0));
  }

  static double limit(double AValue) { return fmin(fmax(AValue,0.0),1.0); }

  void press(int AButton) {
    if (AButton == SMIE_NEXT_PAGE) step(1);
    else if (AButton == SMIE_PREVIOUS_PAGE) step(-1);
    else MPressed[AButton]++;
  }

  void step(int AStep) {
    int count = MPages.size();
    if (count == 0) return;
    MPage = (MPage + AStep + count) % count;
    MRevision++;
  }

};

//----------------------------------------------------------------------

/*
  finds out what the knobs on a keyboard send. first the knobs are turned to the right, one after the other, and then the
  buttons are pressed. any of them can be left out
*/

class SMIE_KnobLearner {

private:

  struct Knob {
    int               number;
    std::vector<int>  values;
  };

  static constexpr size_t ENOUGH = 4;       // that many times, before it is a knob that is turned and not one that was touched

  SMIE_KeyboardSet  MSet    = {};
  int               MPort   = -1;           // the first one that something came from
  std::vector<Knob> MKnobs  = {};
  std::map<int,std::vector<int>> MNew = {}; // what has come so far, from the ones that aren't found yet
  int               MStep   = 0;            // 0 to 7 = a knob, and then the buttons
  bool              MHasPatches = true;

public:

  SMIE_KnobLearner(bool AHasPatches=true) : MHasPatches(AHasPatches) {}      // else the graph has presets

  int   getPort() const  { return MPort; }
  int   getStep() const  { return MStep; }
  int   getNumKnobs() const { return (int)MKnobs.size(); }
  bool  isDone() const   { return MStep >= SMIE_KNOBS_ON_PAGE + 4; }
  bool  isUseful() const { return !MKnobs.empty(); }

  // the knob or the button isn't there. all the knobs after it aren't there either

  void skip() { MStep = (MStep < SMIE_KNOBS_ON_PAGE) ? SMIE_KNOBS_ON_PAGE : MStep + 1; }

  //----------

  std::string getText() const {
    if (isDone()) return "that was all";
    if (MStep < SMIE_KNOBS_ON_PAGE) return "turn knob " + std::to_string(MStep + 1) + " to the right, slowly";
    static const char* const texts[] = { "the next 8 knobs", "the previous 8 knobs", "the next patch", "the previous patch" };
    int button = MStep - SMIE_KNOBS_ON_PAGE;
    if (!MHasPatches && (button >= 2)) return (button == 2) ? "press a button for the next preset" : "press a button for the previous preset";
    return std::string("press a button for ") + texts[button];
  }

  //----------

  void hear(const SMIE_HeardMidi& AMidi) {
    if (isDone() || ((MPort >= 0) && (AMidi.port != MPort))) return;
    int type = AMidi.data[0] & 0xf0, number = AMidi.data[1] & 127, value = AMidi.data[2] & 127;
    bool is_control = (type == 0xb0) && (number < 120);
    if (is_control) for (Knob& knob : MKnobs) if (knob.number == number) { if (knob.values.size() < 200) knob.values.push_back(value); return; }
    if (MStep < SMIE_KNOBS_ON_PAGE) {
      if (!is_control) return;
      std::vector<int>& values = MNew[number];
      values.push_back(value);
      if (values.size() < ENOUGH) return;
      MPort = AMidi.port;
      MKnobs.push_back({ number, values });
      MNew.clear();
      MStep++;
      return;
    }
    bool is_note = (type == 0x90);
    if ((!is_control && !is_note) || (value == 0)) return;
    SMIE_KeyboardButton button;
    button.number = number;
    button.is_note = is_note;
    button.channel = AMidi.data[0] & 15;
    for (const SMIE_KeyboardButton& other : MSet.buttons) if ((other.number == number) && (other.is_note == is_note) && (other.channel == button.channel)) return;   // it is still down, or was pressed twice
    MPort = AMidi.port;
    MSet.buttons[MStep - SMIE_KNOBS_ON_PAGE] = button;
    MStep++;
  }

  //----------

  SMIE_KeyboardSet getSet(const std::string& AName) const {
    SMIE_KeyboardSet set = MSet;
    set.name = AName;
    for (const Knob& knob : MKnobs) set.knobs.push_back(knob.number);
    set.turn = findTurn();
    return set;
  }

private:

  // a knob that sends where it is, never sends the same twice, except at the ends. the others do it all the time

  int findTurn() const {
    int same = 0, around = 0, count = 0, high = 0, above = 0, low = 0;
    for (const Knob& knob : MKnobs) {
      for (size_t i=0; i<knob.values.size(); i++) {
        int value = knob.values[i];
        count++;
        if ((i > 0) && (value == knob.values[i-1]) && (value > 0) && (value < 127)) same++;
        if ((value >= 44) && (value <= 84)) around++;
        if (value >= 100) high++;
        if ((value > 64) && (value < 100)) above++;
        if ((value > 0) && (value <= 20)) low++;
      }
    }
    if ((count == 0) || (same * 4 < count)) return SMIE_TURN_NORMAL;
    if (around == count) return SMIE_TURN_RELATIVE_64;
    return ((high == 0) && (above > 0) && (low > 0)) ? SMIE_TURN_RELATIVE_SIGN : SMIE_TURN_RELATIVE;
  }

};

//----------------------------------------------------------------------
#endif
