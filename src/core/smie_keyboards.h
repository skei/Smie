#ifndef smie_keyboards_included
#define smie_keyboards_included
//----------------------------------------------------------------------

/*
  what the knobs and sliders on midi keyboards send, from keyboards.cfg:

    [APC Key 25]                              a part of what the keyboard is called in jack
    knobs          = 48 49 50 51 52 53 54 55  the numbers of the controllers, in order
    turn           = relative                 what they send, see SMIE_KnobTurn
    next_page      = control 52               buttons: control or note, a number, and maybe the channel
    previous_page  = control 51
    next_patch     = note 67 1
    previous_patch = note 66 1
    play           = control 115
    daw_on         = 9f 0c 7f, b6 1d 0f       only for a keyboard with a port of its own for the daw: what to send to it, in hex
    daw_off        = 9f 0c 00
    lights         = b3                       and for one with lights in the buttons: what turns them on and off, in hex

  configs/keyboards.cfg comes with smie. the one in ~/.config/smie/ is yours, and what is learned is written there
*/

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "core/smie_config.h"

//----------------------------------------------------------------------

enum SMIE_KnobTurn {
  SMIE_TURN_NORMAL = 0,       // where it is, 0 to 127
  SMIE_TURN_RELATIVE,         // 1, 2, 3 is up, and 127, 126, 125 is down
  SMIE_TURN_RELATIVE_64,      // 65, 66, 67 is up, and 63, 62, 61 is down
  SMIE_TURN_RELATIVE_SIGN     // 1, 2, 3 is up, and 65, 66, 67 is down
};

enum SMIE_KeyboardButtons { SMIE_NEXT_PAGE = 0, SMIE_PREVIOUS_PAGE, SMIE_NEXT_PATCH, SMIE_PREVIOUS_PATCH, SMIE_PLAY_BUTTON, SMIE_NUM_BUTTONS };

typedef std::vector<std::array<uint8_t,3>> SMIE_MidiMessages;

struct SMIE_KeyboardButton {
  int   number  = -1;         // -1 = there is none
  bool  is_note = false;      // else it is a controller
  int   channel = -1;         // 0 to 15. -1 = any
};

//----------------------------------------------------------------------

struct SMIE_KeyboardSet {

  std::string         name    = "";
  std::vector<int>    knobs   = {};
  int                 turn    = SMIE_TURN_NORMAL;
  SMIE_KeyboardButton buttons[SMIE_NUM_BUTTONS];
  SMIE_MidiMessages   daw_on  = {};         // to the daw port, before we use it, and when we stop
  SMIE_MidiMessages   daw_off = {};
  std::vector<uint8_t> screen = {};         // what the messages to its screen begin with. see smie_knob_screen.h
  int                 lights  = 0;          // the first byte of the messages to the lights in the buttons. 0 = they have none
  bool                is_daw  = false;      // not in the file: this is that port

  int findKnob(int AController) const {
    for (size_t i=0; i<knobs.size(); i++) if (knobs[i] == AController) return (int)i;
    return -1;
  }

  static const char* const* getTurns()       { static const char* const names[] = { "normal", "relative", "relative-64", "relative-sign", nullptr }; return names; }
  static const char* const* getButtonNames() { static const char* const names[] = { "next_page", "previous_page", "next_patch", "previous_patch", "play", nullptr }; return names; }

  static int findName(const char* const* ANames, const std::string& AName) {
    for (int i=0; ANames[i]; i++) if (AName == ANames[i]) return i;
    return -1;
  }

  // like in the file

  std::string toText() const {
    std::string text = "[" + name + "]\nknobs =";
    for (int knob : knobs) text += " " + std::to_string(knob);
    text += std::string("\nturn = ") + getTurns()[turn] + "\n";
    for (int i=0; i<SMIE_NUM_BUTTONS; i++) {
      const SMIE_KeyboardButton& button = buttons[i];
      if (button.number < 0) continue;
      text += std::string(getButtonNames()[i]) + (button.is_note ? " = note " : " = control ") + std::to_string(button.number);
      if (button.channel >= 0) text += " " + std::to_string(button.channel + 1);
      text += "\n";
    }
    if (!daw_on.empty()) text += "daw_on = " + writeMessages(daw_on) + "\n";
    if (!daw_off.empty()) text += "daw_off = " + writeMessages(daw_off) + "\n";
    if (lights) {
      char part[20];
      snprintf(part,sizeof(part),"lights = %02x\n",lights);
      text += part;
    }
    if (!screen.empty()) {
      text += "screen =";
      for (uint8_t byte : screen) {
        char part[8];
        snprintf(part,sizeof(part)," %02x",byte);
        text += part;
      }
      text += "\n";
    }
    return text;
  }

  static std::string writeMessages(const SMIE_MidiMessages& AMessages) {
    std::string text;
    for (const auto& message : AMessages) {
      char part[20];
      snprintf(part,sizeof(part),"%s%02x %02x %02x",text.empty() ? "" : ", ",message[0],message[1],message[2]);
      text += part;
    }
    return text;
  }

};

//----------------------------------------------------------------------

class SMIE_Keyboards {

private:

  std::vector<SMIE_KeyboardSet> MSets = {};

public:

  const std::vector<SMIE_KeyboardSet>& getSets() const { return MSets; }

  // for a keyboard that is there already, the new one is used. returns what is wrong

  SMIE_Strings read(const SMIE_Config& AConfig) {
    SMIE_Strings errors;
    std::vector<SMIE_KeyboardSet> sets;
    for (const SMIE_ConfigItem& item : AConfig.getItems()) {
      if (item.section.empty()) { errors.push_back(AConfig.error(item,"the name of a keyboard is missing, like [nanoKONTROL2]")); continue; }
      SMIE_KeyboardSet* set = nullptr;
      for (SMIE_KeyboardSet& other : sets) if (other.name == item.section) set = &other;
      if (!set) { sets.push_back({}); set = &sets.back(); set->name = item.section; }
      std::string error = readItem(set,item);
      if (!error.empty()) errors.push_back(AConfig.error(item,error));
    }
    for (const SMIE_KeyboardSet& set : sets) add(set);
    return errors;
  }

  void add(const SMIE_KeyboardSet& ASet) {
    for (SMIE_KeyboardSet& other : MSets) if (toLower(other.name) == toLower(ASet.name)) { other = ASet; return; }
    MSets.push_back(ASet);
  }

  // the one with the longest name that is in one of these. nullptr if there is none

  const SMIE_KeyboardSet* find(const SMIE_Strings& ANames) const {
    const SMIE_KeyboardSet* result = nullptr;
    for (const SMIE_KeyboardSet& set : MSets) {
      for (const std::string& name : ANames) {
        if (toLower(name).find(toLower(set.name)) == std::string::npos) continue;
        if (!result || (set.name.size() > result->name.size())) result = &set;
      }
    }
    return result;
  }

  //----------

  // AText is a file. the set is put in, instead of the one with the same name. everything else is left as it was

  static std::string replace(const std::string& AText, const SMIE_KeyboardSet& ASet) {
    std::stringstream stream(AText);
    std::string result, line;
    bool skip = false;
    while (std::getline(stream,line)) {
      std::string text = SMIE_Config::trim(line);
      if (!text.empty() && (text[0] == '[')) skip = (toLower(SMIE_Config::trim(text.substr(1,text.find(']') - 1))) == toLower(ASet.name));
      if (!skip) result += line + "\n";
    }
    while ((result.size() > 1) && (result.compare(result.size() - 2,2,"\n\n") == 0)) result.pop_back();
    return result + (result.empty() ? "" : "\n") + ASet.toText();
  }

  //----------

  // is it the port that is meant for daws? the names say so, or it is the second port. ANames is all the names one port has:
  //   Midi-Bridge:Launchkey Mini MK4 37 1:(playback_1) Launchkey Mini MK4 37 DAW In
  //   a2j:Launchkey Mini MK3 [20] (capture): Launchkey Mini MK3 MIDI 2

  static bool isDawPort(const SMIE_Strings& ANames) {
    for (const std::string& name : ANames) {
      std::string text = toLower(name);
      for (const char* part : { " daw ", "_daw_" }) if ((text + part[0]).find(part) != std::string::npos) return true;
      for (const char* end : { "midi 2", "midi_2", "capture_2", "playback_2" }) if ((text.size() > strlen(end)) && (text.compare(text.size() - strlen(end),strlen(end),end) == 0)) return true;
    }
    return false;
  }

  // what to call a keyboard, from what jack calls it. the names are long, and different in jack and pipewire:
  //   Midi-Bridge:MPK mini 3 4:(capture_0) MPK mini 3 MIDI 1
  //   a2j:nanoKONTROL2 [20] (capture): nanoKONTROL2 MIDI 1
  //   alsa_pcm:nanoKONTROL2/midi_capture_1

  static std::string guessName(const std::string& APort) {
    size_t colon = APort.find(':');
    std::string name = (colon == std::string::npos) ? APort : APort.substr(colon + 1);
    for (const char* end : { ":", "/", " [", " (" }) name = name.substr(0,name.find(end));
    size_t space = name.rfind(' ');                         // a number that may be another one the next time, isn't in the rest
    std::string rest = APort.substr(std::min(APort.find(name) + name.size(),APort.size()));
    if ((space != std::string::npos) && (name.find_first_not_of("0123456789",space + 1) == std::string::npos)
      && (rest.find(name) == std::string::npos) && (rest.find(name.substr(0,space)) != std::string::npos)) name = name.substr(0,space);
    for (char& c : name) if ((c == ']') || (c == '#') || (c == '\n')) c = ' ';
    name = SMIE_Config::trim(name);
    return name.empty() ? "keyboard" : name;
  }

private:

  static std::string toLower(std::string AText) {
    for (char& c : AText) c = (char)tolower((unsigned char)c);
    return AText;
  }

  static bool parseNumber(const std::string& AText, int AMin, int AMax, int* AResult) {
    if (AText.empty() || (AText.size() > 3) || (AText.find_first_not_of("0123456789") != std::string::npos)) return false;
    *AResult = std::stoi(AText);
    return (*AResult >= AMin) && (*AResult <= AMax);
  }

  // like: 9f 0c 7f, b6 1d 0f

  static bool parseMessages(const std::string& AText, SMIE_MidiMessages* AResult) {
    AResult->clear();
    for (size_t begin=0; !AText.empty() && (begin <= AText.size()); ) {
      size_t end = std::min(AText.find(',',begin),AText.size());
      SMIE_Strings words = SMIE_Config::splitWords(AText.substr(begin,end - begin));
      begin = end + 1;
      if (words.size() != 3) return false;
      std::array<uint8_t,3> message;
      for (int i=0; i<3; i++) {
        if ((words[i].size() > 2) || (words[i].find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)) return false;
        message[i] = (uint8_t)strtol(words[i].c_str(),nullptr,16);
        if ((i == 0) ? ((message[i] < 0x80) || (message[i] >= 0xf0)) : (message[i] > 127)) return false;
      }
      AResult->push_back(message);
    }
    return AResult->size() <= 16;
  }

  static std::string readItem(SMIE_KeyboardSet* ASet, const SMIE_ConfigItem& AItem) {
    SMIE_Strings words = SMIE_Config::splitWords(AItem.value);
    if (AItem.key == "knobs") {
      std::vector<int> knobs;
      for (const std::string& word : words) {
        int number = 0;
        if (!parseNumber(word,0,119,&number)) return "a controller has a number from 0 to 119, not '" + word + "'";
        knobs.push_back(number);
      }
      ASet->knobs = knobs;
      return "";
    }
    if (AItem.key == "turn") {
      int turn = SMIE_KeyboardSet::findName(SMIE_KeyboardSet::getTurns(),AItem.value);
      if (turn < 0) return "turn is normal, relative, relative-64 or relative-sign";
      ASet->turn = turn;
      return "";
    }
    if ((AItem.key == "daw_on") || (AItem.key == "daw_off")) {
      bool ok = parseMessages(AItem.value,(AItem.key == "daw_on") ? &ASet->daw_on : &ASet->daw_off);
      return ok ? "" : "midi is three numbers in hex, like 9f 0c 7f. with a comma before the next three";
    }
    if (AItem.key == "lights") {
      ASet->lights = 0;
      if (words.empty()) return "";
      bool ok = (words.size() == 1) && (words[0].size() == 2) && (words[0].find_first_not_of("0123456789abcdefABCDEF") == std::string::npos);
      int number = ok ? (int)strtol(words[0].c_str(),nullptr,16) : 0;
      ok = ok && (((number & 0xf0) == 0x90) || ((number & 0xf0) == 0xb0));
      if (ok) ASet->lights = number;
      return ok ? "" : "lights is the first number of the messages to them, in hex: b0 to bf for controllers, or 90 to 9f for notes";
    }
    if (AItem.key == "screen") {
      ASet->screen.clear();
      bool ok = (words.size() <= 12);
      for (const std::string& word : words) {
        ok = ok && (word.size() <= 2) && (word.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos);
        if (ok) ASet->screen.push_back((uint8_t)strtol(word.c_str(),nullptr,16));
        ok = ok && ((ASet->screen.size() == 1) ? (ASet->screen[0] == 0xf0) : (ASet->screen.back() < 0x80));
      }
      if (!ok) ASet->screen.clear();
      return ok ? "" : "screen is what the messages to it begin with, in hex, like f0 00 20 29 02 13";
    }
    int index = SMIE_KeyboardSet::findName(SMIE_KeyboardSet::getButtonNames(),AItem.key);
    if (index < 0) return "there is only knobs, turn, next_page, previous_page, next_patch, previous_patch, play, daw_on, daw_off, lights and screen, not '" + AItem.key + "'";
    SMIE_KeyboardButton button;
    ASet->buttons[index] = button;
    if (words.empty()) return "";
    int channel = 0;
    bool ok = ((words.size() == 2) || (words.size() == 3)) && ((words[0] == "note") || (words[0] == "control")) && parseNumber(words[1],0,127,&button.number);
    if (ok && (words.size() == 3)) { ok = parseNumber(words[2],1,16,&channel); button.channel = channel - 1; }
    if (!ok) return "a button is like: control 52, or: note 67 1. the last number is the channel, and can be left out";
    button.is_note = (words[0] == "note");
    ASet->buttons[index] = button;
    return "";
  }

};

//----------------------------------------------------------------------
#endif
