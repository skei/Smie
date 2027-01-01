#ifndef smie_module_included
#define smie_module_included
//----------------------------------------------------------------------

/*
  a module type, loaded from a .mod file. see docs/modules.md

  sections (all optional), in the order they run:

    include:  shared c code, outside of all functions. written once per module type
    state:    variables that live between samples, reached as s.name
    tables:   variables that are the same for all modules of this type, and all voices. reached as tables.name
    prepare:  calculates them, once when the plugin starts. after that, nobody changes them. only sr can be used
    close:    gives back what prepare: has got from a library, when the plugin stops. see docs/modules.md
    init:     once, before anything is played
    block:    once per block, before the samples
    early:    every sample, before all other modules. for outputs that only
              depend on the state. this is what makes feedback possible
    sample:   every sample
    gfx:      draws a picture. the window does it, 30 times a second or so, and not the audio thread.
              it can read the params and the state, but not change them. "size 200 80" in the header is how large it is
    mouse:    when somebody clicks and drags in the picture. it can change the params, and what is in values

  "voices start" in the header: this module, and everything after it, runs once for each note
  that is playing. it can use note_key, note_pitch, note_velocity, note_gate, note_bend, note_pressure and note_timbre.
  "meter level": shows the state variable s.level, a float from 0 to 1, on the module
  "key_names low high": the host gets a name for the keys from low to high, made from what the module is called in the graph, if they are few
  "takes bend exact": when the input exact is connected, or is 1, a note effect doesn't pass on pitch bend by itself, because the module
  does it. it can be bend, pressure, timbre, or controller, and then the input is the number of it
  "latency 0.002": what comes out is this many seconds late. the host is told, and can make up for it.
  "latency 0.05 or 0.025 0.1": the user can choose one of the others in the inspector. the code reads the one that is chosen as latency
  "tail time * 2": for how many seconds it is heard after the sound that comes in has stopped. c code, with its params.
  the host is told, so it doesn't stop too early. 1e9f is forever
  "uses fft": can call the functions in fft.h, in one of the folders with modules. see SMIE_Shared
  "picture eye = cat.png": a .png or .jpg file that gfx: can draw, with gfx_picture(eye,x,y,w,h). the user can choose another one
  "file sound": the user chooses a .wav, .flac or .aiff file. the code can read files.sound.left, right, length and rate. length is 0 if there is none.
  "file image picture": the same with a .png or .jpg file, as numbers. see image.h, and core/smie_image_file.h
  then tables: are there once for each module, and not for each type. also with close:
  "link sndfile": needs a library that is installed on this machine. in a .h file it is a line with "// link: sndfile"
  "package cairo": the same, with a name that pkg-config knows. it says where the files are, and what else is needed
  "values steps 16 = 0 min 0 max 1": 16 numbers that are saved with the graph, but aren't knobs. all the code can read steps[i], and mouse:
  can change them
  "voices mix": the signals from all voices are added together before they come in here
  "voices last": only the signal from the voice that was started last comes in. 0 when nothing is playing
*/

#include <algorithm>
#include <atomic>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include "core/smie_file_tree.h"
#include "front/smie_front_item.h"
#include "graph/smie_icons.h"
#include "graph/smie_links.h"
#include "graph/smie_text.h"

//----------------------------------------------------------------------

enum SMIE_PinType : int {
  SMIE_PIN_SIGNAL   = 0,  // one value per sample
  SMIE_PIN_PARAM    = 1,  // one value per block
  SMIE_PIN_SPECTRUM = 2,  // a pointer to a fft_spectrum (see units/fft.h) in the sample where there is a new one, else 0
  SMIE_PIN_PICTURE  = 3,  // a pointer to a moving_picture (see units/moving.h) in every sample, or 0 if there is none
  SMIE_PIN_VALUES   = 4,  // a pointer to a values_table (see units/values.h) in every sample, or 0 if there is none
  SMIE_PIN_OWN      = 5   // this and up: types that come from units
};

// all there is to know about a type is here, in the same order as above. a new one also needs a color in smie_theme.h and smie_colors.h.
// a unit can also have one, with a line like "// wire: chord chord_list color 80c0ff". then nothing has to be written here

struct SMIE_PinTypeInfo {
  const char* name;       // in a .mod or .graph file
  const char* code;       // the type in c
  const char* unit;       // where that type is. modules with such a pin use it by themselves. nullptr: it is only a number, and can go to other numbers
  const char* one;        // what one of them is called in messages
  const char* other;      // when it is connected to something else
  const char* wants;      // when something else is connected to it
  const char* mix;        // when it comes from the voices
  int         color;      // of the wire, or -1 if it is in the themes, or if the unit doesn't say
};

static const SMIE_PinTypeInfo SMIE_PinTypes[] = {
  { "signal",   "float ",                 nullptr,  "a signal",   "", "", "", -1 },
  { "param",    "float ",                 nullptr,  "a param",    "", "", "only signals can be mixed, not params", -1 },
  { "spectrum", "const fft_spectrum* ",   "fft",    "a spectrum", "a spectrum has to go through from_spectrum first", "this wants a spectrum. put a to_spectrum in between",
    "each note has its own spectrum, and they can't be mixed. put a from_spectrum in between", -1 },
  { "picture",  "const moving_picture* ", "moving", "a picture",  "a picture only goes to a picture. picture_at and picture_follow make signals of it", "this wants a picture, and that is something else",
    "each note makes its own picture, and they can't be mixed. put the module that makes it outside of the notes", -1 },
  { "values",   "const values_table* ",   "values", "values",     "values only go to values. values_at makes a signal of them", "this wants values, and that is something else",
    "each note makes its own values, and they can't be mixed. put the module that makes them outside of the notes", -1 }
};

#define SMIE_MAX_PIN_TYPES 64

// the ones from units come after those. one is never taken away again, so a pin always has a type that exists, and other windows and threads can
// use the list while a unit is read. a unit that is changed only changes what is said about it

struct SMIE_PinTypeList {
  SMIE_PinTypeInfo        types[SMIE_MAX_PIN_TYPES] = {};
  std::atomic<int>        count;
  std::deque<std::string> texts = {};     // what the pointers point to. never shorter
  std::mutex              mutex;
  SMIE_PinTypeList() : count(0) {
    for (const SMIE_PinTypeInfo& type : SMIE_PinTypes) types[count++] = type;
  }
  const char* keep(const std::string& AText) {
    for (const std::string& text : texts) if (text == AText) return text.c_str();
    texts.push_back(AText);
    return texts.back().c_str();
  }
};

inline SMIE_PinTypeList& SMIE_GetPinTypeList() { static SMIE_PinTypeList list; return list; }

inline int SMIE_CountPinTypes() { return SMIE_GetPinTypeList().count; }
inline const SMIE_PinTypeInfo& SMIE_GetPinType(SMIE_PinType AType) { return SMIE_GetPinTypeList().types[AType]; }
inline const char* SMIE_GetPinTypeName(SMIE_PinType AType) { return SMIE_GetPinType(AType).name; }

inline bool SMIE_FindPinType(const std::string& AName, SMIE_PinType* AType) {
  for (int i=0; i<SMIE_CountPinTypes(); i++) if (AName == SMIE_GetPinTypeName((SMIE_PinType)i)) { *AType = (SMIE_PinType)i; return true; }
  return false;
}

// "signal|param|spectrum", for messages

inline std::string SMIE_ListPinTypes() {
  std::string text;
  for (int i=0; i<SMIE_CountPinTypes(); i++) text += (i ? "|" : "") + std::string(SMIE_GetPinTypeName((SMIE_PinType)i));
  return text;
}

// these are pointers, and only go to a pin of the same type

inline bool SMIE_IsPointer(SMIE_PinType AType) { return SMIE_GetPinType(AType).unit != nullptr; }
inline bool SMIE_CanConnect(SMIE_PinType AFrom, SMIE_PinType ATo) { return (AFrom == ATo) || (!SMIE_IsPointer(AFrom) && !SMIE_IsPointer(ATo)); }

// a type from a unit: a wire with pointers to ACode, which is a struct in the unit. returns what is wrong

inline std::string SMIE_AddPinType(const std::string& AName, const std::string& ACode, const std::string& AUnit, int AColor) {
  SMIE_PinTypeList& list = SMIE_GetPinTypeList();
  std::lock_guard<std::mutex> lock(list.mutex);
  SMIE_PinType type;
  bool found = SMIE_FindPinType(AName,&type);
  if (found && (type < SMIE_PIN_OWN)) return "smie has wires called '" + AName + "' already";
  if (found && (AUnit != list.types[type].unit)) return "there are wires called '" + AName + "' in the unit " + list.types[type].unit + " already";
  if (!found && (list.count >= SMIE_MAX_PIN_TYPES)) return "there are too many types of wires";
  SMIE_PinTypeInfo info;
  info.name  = list.keep(AName);
  info.code  = list.keep("const " + ACode + "* ");
  info.unit  = list.keep(AUnit);
  info.one   = info.name;
  info.other = list.keep(AName + " only goes to " + AName);
  info.wants = list.keep("this wants " + AName + ", and that is something else");
  info.mix   = list.keep("each note makes its own " + AName + ", and they can't be mixed. put the module that makes it outside of the notes");
  info.color = AColor;
  list.types[found ? (int)type : (int)list.count] = info;
  if (!found) list.count++;
  return "";
}

//----------

enum SMIE_VoiceType {
  SMIE_VOICES_NONE  = 0,
  SMIE_VOICES_START = 1,
  SMIE_VOICES_MIX   = 2,
  SMIE_VOICES_LAST  = 3
};

//----------

struct SMIE_Pin {
  std::string   name        = "";
  SMIE_PinType  type        = SMIE_PIN_SIGNAL;
  float         value       = 0.0f;   // when nothing is connected
  std::string   same_as     = "";     // or: use the same as this input
  std::string   or_same_as  = "";     // but the same as this one, when same_as isn't connected either
  std::string   like        = "";     // for values: what is in them, like path or bars. only for what is suggested first
  float         min_value   = 0.0f;
  float         max_value   = 1.0f;
  std::string   unit        = "";
  float         smooth      = 0.0f;   // seconds. it moves there little by little, so it doesn't click. 0 = jumps
  bool          is_log      = false;  // knobs move faster at the top (frequencies)
  std::string   about       = "";     // the comment after it
  std::string   face        = "knob"; // params: how it looks on the module: knob, slider, number, switch, button, none, or gfx (the module draws it)
  bool          moves       = false;  // signals out: a param that it is connected to keeps its knob, and is moved from there. 1 is as far as the knob goes
  std::string   show        = "";     // params: whole (it snaps to them), rounded (only the text), or a name for each step: "off/on"
};

typedef std::vector<SMIE_Pin> SMIE_Pins;

//----------

// or the names of what can come in any order, "drive>filter>echo". see smie_front_item.h

static const char* const SMIE_SHOW_ERROR = "show is whole, rounded, or names with / between them, like off/on";

inline bool SMIE_IsShow(const std::string& AText) {
  if ((AText == "whole") || (AText == "rounded")) return true;
  if (SMIE_IsOrder(AText.c_str())) return (AText.front() != '>') && (AText.back() != '>') && (AText.find(">>") == std::string::npos) && (std::count(AText.begin(),AText.end(),'>') < SMIE_MAX_ORDER);
  return (AText.find('/') != std::string::npos) && (AText.front() != '/') && (AText.back() != '/') && (AText.find("//") == std::string::npos);
}

// how the values are shown. also used while it plays, so nothing is allocated

inline const char* SMIE_GetShow(const SMIE_Pin& APin) {
  if (!APin.show.empty() || (APin.type != SMIE_PIN_PARAM)) return APin.show.c_str();
  return ((APin.face == "switch") || (APin.face == "button")) ? "off/on" : "";
}

inline bool SMIE_HasNames(const SMIE_Pin& APin) { return strpbrk(SMIE_GetShow(APin),"/>") != nullptr; }
inline bool SMIE_IsOrder(const SMIE_Pin& APin) { return SMIE_IsOrder(SMIE_GetShow(APin)); }

// what a param looks like when nobody has said it: names are easiest to choose from a list, and off and on is a switch

inline const char* SMIE_GetUsualFace(const SMIE_Pin& APin) {
  if ((APin.show == "off/on") || (APin.show == "false/true")) return "switch";
  if (SMIE_IsOrder(APin)) return "order";
  return (APin.show.find('/') != std::string::npos) ? "list" : "knob";
}

inline bool SMIE_IsWhole(const SMIE_Pin& APin) { return (APin.show == "whole") || (APin.show == "rounded"); }

// from the lowest to the highest value. 0 = anything between them

inline int SMIE_GetSteps(const SMIE_Pin& APin) {
  if (APin.show == "whole") return (int)(APin.max_value - APin.min_value);
  int steps = 0, others = 0;
  for (const char* c = SMIE_GetShow(APin); *c; c++) {
    if (*c == '/') steps++;
    if (*c == '>') others++;
  }
  return ((steps == 0) && (others > 0)) ? SMIE_CountOrders(std::min(others + 1,SMIE_MAX_ORDER)) - 1 : steps;
}

inline float SMIE_SnapValue(const SMIE_Pin& APin, float AValue) {
  int steps = SMIE_GetSteps(APin);
  if (steps == 0) return AValue;
  float step = (APin.max_value - APin.min_value) / (float)steps;
  float value = APin.min_value + floorf((AValue - APin.min_value) / step + 0.5f) * step;
  return fminf(fmaxf(value,APin.min_value),APin.max_value);
}

//----------

// "3" or "off". empty if it is shown like other numbers

inline std::string SMIE_ShowValue(const SMIE_Pin& APin, float AValue) {
  if (SMIE_IsOrder(APin)) {
    char text[512];
    SMIE_ShowOrder(SMIE_GetShow(APin),(int)(SMIE_SnapValue(APin,AValue) - APin.min_value + 0.5f),text,sizeof(text));
    return text;
  }
  if (SMIE_HasNames(APin)) {
    float range = APin.max_value - APin.min_value;
    int number = (int)((SMIE_SnapValue(APin,AValue) - APin.min_value) / range * (float)SMIE_GetSteps(APin) + 0.5f);
    std::istringstream names(SMIE_GetShow(APin));
    std::string name;
    for (int i=0; i<=number; i++) std::getline(names,name,'/');
    return name;
  }
  if (!SMIE_IsWhole(APin)) return "";
  char text[32];
  snprintf(text,sizeof(text),"%.0f",floorf(AValue + 0.5f) + 0.0f);
  return text;
}

// a name, or the beginning of one. false if it is something else

inline bool SMIE_ReadShown(const SMIE_Pin& APin, const std::string& AText, float* AValue) {
  if (!SMIE_HasNames(APin) || AText.empty()) return false;
  if (SMIE_IsOrder(APin)) {
    int number = 0;
    if (!SMIE_ReadOrder(SMIE_GetShow(APin),AText.c_str(),&number)) return false;
    *AValue = APin.min_value + (float)number;
    return true;
  }
  float step = (APin.max_value - APin.min_value) / (float)SMIE_GetSteps(APin);
  for (bool whole_name : { true, false }) {
    std::istringstream names(SMIE_GetShow(APin));
    std::string name;
    for (int i=0; std::getline(names,name,'/'); i++) {
      if (whole_name && (name.size() != AText.size())) continue;
      if (strncasecmp(name.c_str(),AText.c_str(),AText.size()) != 0) continue;
      *AValue = APin.min_value + (float)i * step;
      return true;
    }
  }
  return false;
}

//----------

// between a value, and where the knob is (0 to 1)

inline float SMIE_KnobToValue(const SMIE_Pin& APin, float AKnob) {
  if (AKnob <= 0.0f) return APin.min_value;
  if (AKnob >= 1.0f) return APin.max_value;
  if (APin.is_log) return SMIE_SnapValue(APin,APin.min_value * powf(APin.max_value / APin.min_value,AKnob));
  return SMIE_SnapValue(APin,APin.min_value + AKnob * (APin.max_value - APin.min_value));
}

inline float SMIE_ValueToKnob(const SMIE_Pin& APin, float AValue) {
  if (AValue <= APin.min_value) return 0.0f;
  if (AValue >= APin.max_value) return 1.0f;
  if (APin.is_log) return logf(AValue / APin.min_value) / logf(APin.max_value / APin.min_value);
  return (AValue - APin.min_value) / (APin.max_value - APin.min_value);
}

//----------

inline bool SMIE_HasCode(const std::string& AText) {
  return AText.find_first_not_of(" \t\r\n") != std::string::npos;
}

//----------

struct SMIE_Section {
  std::string code = "";
  int         line = 0;     // where the code starts in the .mod file
};

//----------------------------------------------------------------------

// "values steps 16 = 0 min 0 max 1": more numbers than you want as knobs, like the steps in a sequencer

struct SMIE_List {
  std::string name      = "";
  int         count     = 0;
  float       value     = 0.0f;
  float       min_value = 0.0f;
  float       max_value = 1.0f;
};

typedef std::vector<SMIE_List> SMIE_Lists;

//----------------------------------------------------------------------

struct SMIE_Taken {
  std::string what;         // bend, pressure, timbre, controller
  std::string pin;
};

//----------

// from "picture <name> = <file>". the user can choose another file

struct SMIE_ModulePicture {
  std::string name;
  std::string path;         // empty: there is none before the user has chosen one
};

//----------

class SMIE_Module {

public:

  std::string   name        = "";
  std::string   file        = "";
  std::string   folder      = "";     // if it is in a folder inside modules/, like "old" or "old/drums"
  std::string   group       = "";     // only for finding it in the browser
  std::string   about       = "";     // the same
  int           version     = 1;
  SMIE_VoiceType voices     = SMIE_VOICES_NONE;
  SMIE_Pins     inputs      = {};
  SMIE_Pins     outputs     = {};
  SMIE_Strings  meters      = {};
  SMIE_Strings  uses        = {};     // names of shared files, without .h
  SMIE_Links    links       = {};     // libraries on this machine
  int           uses_line   = 0;
  SMIE_Strings  files       = {};     // names of sound files, and of pictures that sound is made of
  SMIE_Strings  image_files = {};     // the ones of them that are pictures
  std::vector<SMIE_ModulePicture> pictures = {};
  float         latency     = 0.0f;   // seconds
  std::vector<float> latencies = {};  // others that can be chosen, and this one. sorted. empty: there is no choice
  SMIE_Icon     icon        = {};     // when it is shown small in the graph. empty: see getIcon
  SMIE_Strings  main_params = {};     // the ones that are left when only the main knobs are shown. empty = there is no difference
  SMIE_Strings  key_names   = {};     // two params: the first and the last key that get a name in the host
  std::vector<SMIE_Taken> takes = {}; // midi that a note effect shouldn't pass on, because this module uses it
  SMIE_Section  tail        = {};     // c code for one number, in seconds
  std::string   warning     = "";     // there is a line we don't know, but the rest can be used
  SMIE_Section  include     = {};
  SMIE_Section  state       = {};
  SMIE_Section  tables      = {};
  SMIE_Section  prepare     = {};
  SMIE_Section  close       = {};
  SMIE_Section  init        = {};
  SMIE_Section  block       = {};
  SMIE_Section  early       = {};
  SMIE_Section  sample      = {};
  SMIE_Section  gfx         = {};
  SMIE_Section  mouse       = {};
  SMIE_Lists    lists       = {};     // from "values <name> <count>"
  float         width       = 160.0f; // of the picture
  bool          is_new_picture = false;  // "new" after the size: it had no picture before, so graphs with only "show <node>" show the knobs
  float         height      = 80.0f;

public:

  // returns -1 if not found

  static int findPin(const SMIE_Pins& APins, const std::string& AName) {
    for (size_t i=0; i<APins.size(); i++) if (APins[i].name == AName) return (int)i;
    return -1;
  }

  //----------

  const SMIE_List* findList(const std::string& AName) const {
    for (const SMIE_List& list : lists) if (list.name == AName) return &list;
    return nullptr;
  }

  bool usesFile(const std::string& AName) const { return std::find(uses.begin(),uses.end(),AName) != uses.end(); }
  bool hasEarly() const { return !early.code.empty(); }
  bool hasTables() const { return SMIE_HasCode(tables.code); }
  bool hasClose() const { return SMIE_HasCode(close.code); }
  bool isImageFile(const std::string& AName) const { return std::find(image_files.begin(),image_files.end(),AName) != image_files.end(); }
  bool hasOwnTables() const { return !files.empty() || hasClose(); }      // once for each module, and not for each type
  const SMIE_Icon& getIcon() const { return icon.empty() ? SMIE_GetUsualIcon(name,group) : icon; }

  bool hasView() const  { return SMIE_HasCode(gfx.code); }

  bool hasMouse() const { return hasView() && SMIE_HasCode(mouse.code); }

  // the param that is turned by dragging in the picture, or -1. with mouse: the module decides that itself

  bool isMain(const std::string& AParam) const { return std::find(main_params.begin(),main_params.end(),AParam) != main_params.end(); }

  int findDrawnPin() const {
    for (size_t i=0; hasView() && !hasMouse() && (i<inputs.size()); i++) if (inputs[i].face == "gfx") return (int)i;
    return -1;
  }

  //----------

  // is what comes out only made from what comes in at the same time? then it can also run once per block

  bool isOnlyMath() const {
    if ((voices != SMIE_VOICES_NONE) || outputs.empty() || !lists.empty() || !SMIE_HasCode(sample.code)) return false;
    for (const std::string* code : { &state.code, &init.code, &block.code, &early.code, &gfx.code }) if (SMIE_HasCode(*code)) return false;
    for (const char* name : { "main_in_left", "main_in_right", "main_side_left", "main_side_right", "main_out_", "more_out_", "note_send", "midi_send", "voice_busy", "frame", "song_" }) {
      if (sample.code.find(name) != std::string::npos) return false;
    }
    for (const SMIE_Pin& pin : outputs) if (pin.type != SMIE_PIN_SIGNAL) return false;
    for (const SMIE_Pin& pin : inputs) if (SMIE_IsPointer(pin.type)) return false;
    return true;
  }

  bool hasType(SMIE_PinType AType) const {
    for (const SMIE_Pin& pin : inputs) if (pin.type == AType) return true;
    for (const SMIE_Pin& pin : outputs) if (pin.type == AType) return true;
    return false;
  }

  bool hasSpectrum() const { return hasType(SMIE_PIN_SPECTRUM); }

  //----------

  // "in param cutoff = 440 min 20 max 20000 unit Hz scale log": the line parsePin reads

  static std::string pinToText(const SMIE_Pin& APin, bool AIsInput) {
    std::string text = AIsInput ? "in" : "out";
    text += std::string(" ") + SMIE_GetPinTypeName(APin.type) + " " + APin.name;
    if (!APin.like.empty()) text += " like " + APin.like;
    if (!AIsInput || (APin.type != SMIE_PIN_PARAM)) return text;
    text += " = " + SMIE_FloatToText(APin.value) + " min " + SMIE_FloatToText(APin.min_value) + " max " + SMIE_FloatToText(APin.max_value);
    if (!APin.unit.empty()) text += " unit " + SMIE_Quote(APin.unit);
    if (APin.is_log) text += " scale log";
    if (APin.face != SMIE_GetUsualFace(APin)) text += " face " + APin.face;
    if (!APin.show.empty()) text += " show " + SMIE_Quote(APin.show);
    return text;
  }

  //----------

  // returns "" if ok, else what is wrong

  std::string parse(const std::string& AFile, const std::string& AText) {
    file = AFile;
    about = SMIE_GetAbout(AText);
    SMIE_Section* section = nullptr;
    std::istringstream stream(AText);
    std::string line;
    for (int number=1; std::getline(stream,line); number++) {
      if (!line.empty() && (line.back() == '\r')) line.pop_back();
      SMIE_Section* next = findSection(line);
      if (next) {
        if (next->line != 0) return SMIE_Error(file,number,"section '" + line + "' is used twice");
        section = next;
        section->line = number + 1;
        continue;
      }
      if (section) {
        section->code += line + "\n";
        continue;
      }
      bool is_known = true;
      std::string error = parseHeader(line,number,&is_known);
      if (!is_known && warning.empty()) warning = SMIE_Error(file,number,error + ". it is spelled wrong, or the module is made for a newer smie. the rest of it is used");
      if (!is_known) error = "";
      if (!error.empty()) return SMIE_Error(file,number,error);
    }
    if (name.empty()) return SMIE_Error(file,1,"no 'module <name>' line");
    for (const std::string& pin : main_params) {
      int index = findPin(inputs,pin);
      if ((index < 0) || (inputs[index].type != SMIE_PIN_PARAM)) return SMIE_Error(file,1,"main needs a param called '" + pin + "'");
    }
    for (const std::string& pin : key_names) {
      int index = findPin(inputs,pin);
      if ((index < 0) || (inputs[index].type != SMIE_PIN_PARAM)) return SMIE_Error(file,1,"key_names needs a param called '" + pin + "'");
    }
    for (const std::string& meter : meters) {
      if (!hasFloat(state.code,meter)) return SMIE_Error(file,1,"there is no 'float " + meter + ";' in state: for the meter");
    }
    for (const SMIE_Pin& pin : inputs) if ((pin.face == "gfx") && !hasView()) return SMIE_Error(file,1,pin.name + " has 'face gfx', but there is no gfx: section");
    if (SMIE_HasCode(mouse.code) && !hasView()) return SMIE_Error(file,mouse.line,"mouse: is for the picture, and there is no gfx: section");
    for (const SMIE_List& list : lists) if ((findPin(inputs,list.name) >= 0) || (findPin(outputs,list.name) >= 0)) return SMIE_Error(file,1,"a pin and a list of values are both called '" + list.name + "'");
    for (const SMIE_ModulePicture& picture : pictures) {
      if ((findPin(inputs,picture.name) >= 0) || (findPin(outputs,picture.name) >= 0) || findList(picture.name) || (std::find(files.begin(),files.end(),picture.name) != files.end())) {
        return SMIE_Error(file,1,"a picture and something else are both called '" + picture.name + "'");
      }
    }
    if (!pictures.empty() && !hasView()) return SMIE_Error(file,1,"picture is for the drawing, and there is no gfx: section");
    if (hasEarly() && ((voices == SMIE_VOICES_MIX) || (voices == SMIE_VOICES_LAST))) return SMIE_Error(file,early.line,"a module with 'voices mix' or 'voices last' can't have early:");
    if (hasEarly()) {
      for (const SMIE_Pin& pin : outputs) {
        if (pin.type != SMIE_PIN_SIGNAL) return SMIE_Error(file,early.line,"a module with early: can only have signal outputs");
      }
    }
    if (hasTables() != SMIE_HasCode(prepare.code)) return SMIE_Error(file,hasTables() ? tables.line : prepare.line,"tables: and prepare: belong together");
    if (hasClose() && !hasTables()) return SMIE_Error(file,close.line,"close: gives back what prepare: has got, and there is no prepare:");
    if (hasClose() && (gfx.code.find("tables.") != std::string::npos)) return SMIE_Error(file,gfx.line,"gfx: can't use tables. when there is a close:, because it can draw while they are given back. copy what it needs to state:");
    for (const SMIE_Pin& pin : inputs) if (pin.smooth > 0.0f) addSmooth(pin);
    for (int i=0; i<SMIE_CountPinTypes(); i++) {                // the type is there
      const char* unit = SMIE_GetPinType((SMIE_PinType)i).unit;
      if (unit && hasType((SMIE_PinType)i) && (std::find(uses.begin(),uses.end(),unit) == uses.end())) uses.insert(uses.begin(),unit);
    }
    return "";
  }

private:

  // writes the code that would have been written by hand. it is put before the first line in the sections, so the numbers
  // of the lines are still right. \v is a space for the compiler, and a new line in the code that is exported

  void addSmooth(const SMIE_Pin& APin) {
    const std::string& pin = APin.name;
    std::string now = "s.smooth_" + pin, speed = "s.speed_" + pin, started = "s.started_" + pin;
    addFirst(&state,"    float smooth_" + pin + ";\v    float speed_" + pin + ";\v    int started_" + pin + ";\v");
    addFirst(&init,"    " + speed + " = 1.0f - expf(-1.0f / (" + SMIE_FloatToCode(APin.smooth) + " * sr));\v");
    addFirst(&block,"    if (!" + started + ") { " + now + " = " + pin + "; " + started + " = 1; }\v");
    if (hasEarly()) addFirst(&early,"      " + pin + " = " + now + ";\v");
    addFirst(&sample,"      " + now + " += " + speed + " * (" + pin + " - " + now + ");\v      " + pin + " = " + now + ";\v");
  }

  static void addFirst(SMIE_Section* ASection, const std::string& ACode) {
    if (ASection->line == 0) ASection->line = 1;
    ASection->code = ACode + ASection->code;
  }

  //----------

  SMIE_Section* findSection(const std::string& ALine) {
    if (ALine == "include:") return &include;
    if (ALine == "state:")   return &state;
    if (ALine == "tables:")  return &tables;
    if (ALine == "prepare:") return &prepare;
    if (ALine == "close:")   return &close;
    if (ALine == "init:")    return &init;
    if (ALine == "block:")   return &block;
    if (ALine == "early:")   return &early;
    if (ALine == "sample:")  return &sample;
    if (ALine == "gfx:")     return &gfx;
    if (ALine == "mouse:")   return &mouse;
    return nullptr;
  }

  //----------

  std::string parseHeader(const std::string& ALine, int ANumber, bool* AIsKnown) {
    SMIE_Strings words;
    std::string comment;
    if (!SMIE_SplitLine(ALine,&words,&comment)) return "missing \"";
    if (words.empty()) return "";
    const std::string& key = words[0];
    if (key == "module") {
      if ((words.size() != 2) || !SMIE_IsName(words[1])) return "expected: module <name>";
      name = words[1];
      return "";
    }
    if (key == "group") {
      if (words.size() < 2) return "expected: group <text>";
      for (size_t i=1; i<words.size(); i++) group += ((i > 1) ? " " : "") + words[i];
      return "";
    }
    if (key == "version") {
      float value = 0.0f;
      if ((words.size() != 2) || !SMIE_ParseFloat(words[1],&value) || (value < 1.0f) || (value > 1e6f)) return "expected: version <number>";
      version = (int)value;
      return "";
    }
    if (key == "voices") {
      if ((words.size() != 2) || ((words[1] != "start") && (words[1] != "mix") && (words[1] != "last"))) return "expected: voices start, voices mix, or voices last";
      voices = (words[1] == "start") ? SMIE_VOICES_START : (words[1] == "mix") ? SMIE_VOICES_MIX : SMIE_VOICES_LAST;
      return "";
    }
    if (key == "meter") {
      if ((words.size() != 2) || !SMIE_IsName(words[1])) return "expected: meter <variable in state:>";
      meters.push_back(words[1]);
      return "";
    }
    if (key == "uses") {
      if (words.size() < 2) return "expected: uses <name of a unit, which is a .h file beside the modules>";
      for (size_t i=1; i<words.size(); i++) {
        if (!SMIE_IsName(words[i]) && (words[i] != "gfx")) return "expected: uses <name of a unit, which is a .h file beside the modules>";
        uses.push_back(words[i]);
      }
      uses_line = ANumber;
      return "";
    }
    if ((key == "link") || (key == "package")) return SMIE_AddLinks(words,file,ANumber,&links);
    if (key == "file") {
      const bool is_image = (words.size() == 3) && (words[2] == "picture");
      if (((words.size() != 2) && !is_image) || !SMIE_IsName(words[1])) return "expected: file <name>, or file <name> picture";
      if (std::find(files.begin(),files.end(),words[1]) != files.end()) return "two files are called '" + words[1] + "'";
      files.push_back(words[1]);
      if (is_image) image_files.push_back(words[1]);
      return "";
    }
    if (key == "picture") {
      SMIE_ModulePicture picture;
      if ((words.size() < 2) || (words.size() == 3) || !SMIE_IsName(words[1]) || ((words.size() > 3) && (words[2] != "="))) return "expected: picture <name>, or picture <name> = <a .png or .jpg file>";
      picture.name = words[1];
      for (size_t i=3; i<words.size(); i++) picture.path += ((i > 3) ? " " : "") + words[i];
      for (const SMIE_ModulePicture& other : pictures) if (other.name == picture.name) return "two pictures are called '" + picture.name + "'";
      pictures.push_back(picture);
      return "";
    }
    if (key == "latency") {
      const std::string expected = "expected: latency <seconds, up to 10>, and maybe others to choose: latency 0.05 or 0.025 0.1";
      latencies.clear();
      if ((words.size() < 2) || (words.size() == 3) || ((words.size() > 3) && (words[2] != "or"))) return expected;
      for (size_t i=1; i<words.size(); i++) {
        float seconds = 0.0f;
        if (i == 2) continue;
        if (!SMIE_ParseFloat(words[i],&seconds) || !(seconds >= 0.0f) || (seconds > 10.0f)) return expected;
        if (i == 1) latency = seconds;
        if (words.size() > 3) latencies.push_back(seconds);
      }
      std::sort(latencies.begin(),latencies.end());
      if (std::adjacent_find(latencies.begin(),latencies.end()) != latencies.end()) return "the same latency is there twice";
      return "";
    }
    if (key == "icon") {
      std::string text;
      for (size_t i=1; i<words.size(); i++) text += ((i > 1) ? " " : "") + words[i];
      return SMIE_ParseIcon(text,&icon);
    }
    if (key == "takes") {
      const char* names[] = { "bend", "pressure", "timbre", "controller" };
      bool is_known = false;
      for (const char* name : names) if ((words.size() == 3) && (words[1] == name)) is_known = true;
      if (!is_known) return "expected: takes <bend, pressure, timbre or controller> <name of an input>";
      takes.push_back({ words[1], words[2] });
      return "";
    }
    if (key == "main") {
      if (words.size() < 2) return "expected: main <the params that matter most>";
      main_params.assign(words.begin() + 1,words.end());
      return "";
    }
    if (key == "key_names") {
      if (words.size() != 3) return "expected: key_names <param with the first key> <param with the last key>";
      key_names = { words[1], words[2] };
      return "";
    }
    if (key == "tail") {
      if (words.size() < 2) return "expected: tail <seconds, or c code with the params>";
      tail.line = ANumber;
      tail.code = "";
      for (size_t i=1; i<words.size(); i++) tail.code += ((i > 1) ? " " : "") + words[i];
      if (tail.code.find_first_of(";{}") != std::string::npos) return "tail can only be one number, or something that gives one";
      return "";
    }
    if (key == "values") {
      const std::string expected = "expected: values <name> <how many, 1 to 1024> = <value> min <value> max <value>";
      SMIE_List list;
      float count = 0.0f;
      if ((words.size() < 3) || !(words.size() & 1) || !SMIE_ParseFloat(words[2],&count) || !(count >= 1.0f) || (count > 1024.0f) || (count != floorf(count))) return expected;
      if (!SMIE_IsName(words[1])) return "'" + words[1] + "' can't be used as a name";
      if (findList(words[1])) return "two lists are called '" + words[1] + "'";
      list.name = words[1];
      list.count = (int)count;
      for (size_t i=3; i<words.size(); i+=2) {
        float* value = (words[i] == "=") ? &list.value : (words[i] == "min") ? &list.min_value : (words[i] == "max") ? &list.max_value : nullptr;
        if (!value || !SMIE_ParseFloat(words[i + 1],value)) return expected;
      }
      if (!(list.min_value < list.max_value)) return "min must be less than max";
      if ((list.value < list.min_value) || (list.value > list.max_value)) return "the value is outside of min and max";
      lists.push_back(list);
      return "";
    }
    if (key == "size") {
      if ((words.size() == 4) && (words[3] == "new")) { is_new_picture = true; words.pop_back(); }
      if ((words.size() != 3) || !SMIE_ParseFloat(words[1],&width) || !SMIE_ParseFloat(words[2],&height)) return "expected: size <width> <height>";
      if ((width < 10.0f) || (width > 2000.0f) || (height < 10.0f) || (height > 2000.0f)) return "the size must be from 10 to 2000";
      return "";
    }
    if ((key == "in") || (key == "out")) return parsePin(words,comment);
    *AIsKnown = false;
    return "unknown word '" + key + "'";
  }

  //----------

  // is there a line "float <name>;" in the state?

  static bool hasFloat(const std::string& ACode, const std::string& AName) {
    std::istringstream stream(ACode);
    std::string type, variable;
    for (std::string line; std::getline(stream,line); ) {
      std::istringstream words(line.substr(0,line.find(';')));
      if ((words >> type >> variable) && (type == "float") && (variable == AName)) return true;
    }
    return false;
  }

  //----------

public:

  // in  signal|param <name> [= <value>] [min <value>] [max <value>] [unit <text>] [scale log] [face <how>] [show whole|rounded|off/on] [smooth <seconds>]
  // out signal|param <name>
  // out signal <name> moves
  // in  spectrum <name>
  // out spectrum <name>
  // in  picture <name>
  // out picture <name>

  std::string parsePin(const SMIE_Strings& AWords, const std::string& AAbout="") {
    bool is_input = (AWords[0] == "in");
    if (AWords.size() < 3) return "expected: " + AWords[0] + " " + SMIE_ListPinTypes() + " <name>";
    SMIE_Pin pin;
    if (!SMIE_FindPinType(AWords[1],&pin.type)) return "unknown pin type '" + AWords[1] + "'. if it comes from a unit, the unit is missing";
    pin.name = AWords[2];
    pin.about = AAbout;
    if (!SMIE_IsName(pin.name)) return "'" + pin.name + "' can't be used as a pin name";
    if ((findPin(inputs,pin.name) >= 0) || (findPin(outputs,pin.name) >= 0)) return "two pins are called '" + pin.name + "'";
    const bool can_like = (pin.type >= SMIE_PIN_VALUES);        // what it is meant for. only a hint
    if (can_like && (AWords.size() == 5) && (AWords[3] == "like") && SMIE_IsName(AWords[4])) pin.like = AWords[4];
    else if (can_like && (AWords.size() > 3)) return AWords[1] + " has only a name, and maybe what it is like: " + AWords[0] + " " + AWords[1] + " " + pin.name + " like path";
    else if (!is_input && (AWords.size() == 4) && (AWords[3] == "moves")) {
      if (pin.type != SMIE_PIN_SIGNAL) return "only a signal can move a param";
      pin.moves = true;
      outputs.push_back(pin);
      return "";
    }
    else if (!is_input && (AWords.size() > 3)) return "an output has only a type and a name";
    else if (SMIE_IsPointer(pin.type) && (AWords.size() > 3)) return SMIE_GetPinType(pin.type).one + std::string(" has only a type and a name");
    bool has_face = false;
    for (size_t i=(pin.like.empty() ? 3 : 5); i<AWords.size(); i+=2) {
      const std::string& key = AWords[i];
      if (i + 1 >= AWords.size()) return "missing value after '" + key + "'";
      const std::string& text = AWords[i+1];
      if (key == "unit") { pin.unit = text; continue; }
      if (key == "smooth") {
        if ((pin.type != SMIE_PIN_PARAM) || !is_input) return "only params that come in can be smooth";
        if (!SMIE_ParseFloat(text,&pin.smooth) || (pin.smooth < 0.0f) || (pin.smooth > 60.0f)) return "smooth is how many seconds, up to 60";
        continue;
      }
      if (key == "face") {
        static const char* faces[] = { "knob", "slider", "number", "switch", "button", "list", "order", "none", "gfx" };
        if (pin.type != SMIE_PIN_PARAM) return "only params have a face";
        bool found = false;
        for (const char* face : faces) if (text == face) found = true;
        if (!found) return "face is knob, slider, number, switch, button, list, none or gfx";
        pin.face = text;
        has_face = true;
        continue;
      }
      if (key == "show") {
        if ((pin.type != SMIE_PIN_PARAM) || !is_input) return "only params that come in can use show";
        if (!SMIE_IsShow(text)) return SMIE_SHOW_ERROR;
        pin.show = text;
        continue;
      }
      if (key == "scale") {
        if ((text != "log") && (text != "linear")) return "scale is log or linear";
        pin.is_log = (text == "log");
        continue;
      }
      if (key == "=") {
        if (SMIE_ParseFloat(text,&pin.value)) continue;
        int other = findPin(inputs,text);
        if ((pin.type != SMIE_PIN_SIGNAL) || (other < 0) || (inputs[other].type != SMIE_PIN_SIGNAL)) return "'" + text + "' is not a number, or a signal input above this one";
        pin.same_as = text;
        continue;
      }
      if (key == "or") {
        int other = findPin(inputs,text);
        if (pin.same_as.empty() || (other < 0) || (inputs[other].type != SMIE_PIN_SIGNAL)) return "'or " + text + "' needs a signal input above this one, and another before 'or'";
        pin.or_same_as = text;
        continue;
      }
      if (key == "min") { if (SMIE_ParseFloat(text,&pin.min_value)) continue; return "'" + text + "' is not a number"; }
      if (key == "max") { if (SMIE_ParseFloat(text,&pin.max_value)) continue; return "'" + text + "' is not a number"; }
      return "unknown word '" + key + "'";
    }
    if (pin.type == SMIE_PIN_PARAM) {
      if (is_input && !(pin.min_value < pin.max_value)) return "min must be less than max";
      if (is_input && pin.is_log && (pin.min_value <= 0.0f)) return "min must be more than 0 when the scale is log";
      if (is_input && ((pin.value < pin.min_value) || (pin.value > pin.max_value))) return "the value is outside of min and max";
      if ((pin.show == "whole") && ((pin.min_value != floorf(pin.min_value)) || (pin.max_value != floorf(pin.max_value)))) return "min and max must be whole numbers when it shows whole numbers";
      if (pin.is_log && (pin.show.find('/') != std::string::npos)) return "the scale can't be log when each step has a name";
    }
    if (!has_face) pin.face = SMIE_GetUsualFace(pin);
    if (is_input) inputs.push_back(pin);
    else outputs.push_back(pin);
    return "";
  }

};

//----------------------------------------------------------------------
//
// library
//
//----------------------------------------------------------------------

// a unit: a .h file beside the modules, with ordinary c functions, that all modules with "uses <name>" can call. it is written in the
// code once, before the modules, so the exported code has everything it needs.
// a line with "// link: sndfile" says that it needs a library, and "// package: cairo" the same with a name for pkg-config.
// "// uses: fft gfx" says that it calls functions in other units, so the modules don't have to mention them.
// "// wire: chord chord_list color 80c0ff" makes a new type of wires, that are pointers to a chord_list, a struct in the unit

struct SMIE_Shared {
  std::string file  = "";
  std::string code  = "";
  SMIE_Links  links = {};
  SMIE_Strings uses = {};       // other units, that have to come before it
  std::string error = "";       // in a line with // link:, // package: or // wire:
  std::string name  = "";

  std::string addWire(const SMIE_Strings& AWords) const {
    const bool has_color = (AWords.size() == 6) && (AWords[4] == "color");
    if (((AWords.size() != 4) && !has_color) || !SMIE_IsName(AWords[2]) || !SMIE_IsName(AWords[3])) return "expected: // wire: <name> <the struct it points to> color 80c0ff";
    int color = -1;
    if (has_color) {
      char* end = nullptr;
      color = (int)strtol(AWords[5].c_str(),&end,16);
      if (*end || (AWords[5].size() != 6)) return "a color is six letters and numbers, like 80c0ff";
    }
    return SMIE_AddPinType(AWords[2],AWords[3],name,color);
  }

  void findLinks() {
    std::istringstream stream(code);
    int number = 0;
    for (std::string line; std::getline(stream,line); ) {
      number++;
      std::istringstream text(line);
      SMIE_Strings words;
      for (std::string word; text >> word; ) words.push_back(word);
      if ((words.size() > 2) && (words[0] == "//") && (words[1] == "uses:")) uses.insert(uses.end(),words.begin() + 2,words.end());
      if ((words.size() > 1) && (words[0] == "//") && (words[1] == "wire:")) {
        std::string wrong = addWire(words);
        if (!wrong.empty() && error.empty()) error = SMIE_Error(file,number,wrong);
        continue;
      }
      if ((words.size() < 2) || (words[0] != "//") || ((words[1] != "link:") && (words[1] != "package:"))) continue;
      words.erase(words.begin());
      std::string wrong = SMIE_AddLinks(words,file,number,&links);
      if (!wrong.empty() && error.empty()) error = SMIE_Error(file,number,wrong);
    }
  }
};

//----------------------------------------------------------------------

class SMIE_Library {

private:

  std::map<std::string,SMIE_Module> MModules = {};
  std::map<std::string,SMIE_Shared> MShared  = {};

  void addUnit(const std::string& AName, std::set<std::string>* ASeen, SMIE_Strings* AResult) const {
    if (!ASeen->insert(AName).second) return;
    const SMIE_Shared* shared = findShared(AName);
    if (shared) for (const std::string& other : shared->uses) addUnit(other,ASeen,AResult);
    AResult->push_back(AName);
  }

public:

  SMIE_Strings sound_folders = {};        // where files without a whole path are
  SMIE_Strings picture_folders = {};      // the same, for the front
  SMIE_Strings link_folders  = {};        // where libraries can be, besides the usual places

  std::string findSound(const std::string& APath) const { return findFile(sound_folders,APath); }
  std::string findModuleFile(const SMIE_Module& AModule, const std::string& AName, const std::string& APath) const {     // one of files
    return AModule.isImageFile(AName) ? findPicture(APath) : findSound(APath);
  }
  std::string findPicture(const std::string& APath) const { return findFile(picture_folders,APath); }

  // the picture a module draws, or empty if there is none: the one the user has chosen, or the module's own. that one can be beside the module

  std::string getPicture(const SMIE_Module& AModule, const SMIE_ModulePicture& APicture, const std::string& AChosen) const {
    if (!AChosen.empty()) return AChosen;
    if (APicture.path.empty() || (APicture.path[0] == '/')) return APicture.path;
    std::error_code ec;
    std::string beside = (std::filesystem::path(AModule.file).parent_path() / APicture.path).string();
    return std::filesystem::is_regular_file(beside,ec) ? beside : APicture.path;
  }

  static std::string findFile(const SMIE_Strings& AFolders, const std::string& APath) {
    std::error_code ec;
    if (!APath.empty() && (APath[0] != '/')) {
      for (const std::string& folder : AFolders) if (std::filesystem::exists(folder + "/" + APath,ec)) return folder + "/" + APath;
    }
    return APath;
  }

  const SMIE_Module* find(const std::string& AName) const {
    std::map<std::string,SMIE_Module>::const_iterator it = MModules.find(AName);
    return (it == MModules.end()) ? nullptr : &it->second;
  }

  const SMIE_Shared* findShared(const std::string& AName) const {
    std::map<std::string,SMIE_Shared>::const_iterator it = MShared.find(AName);
    return (it == MShared.end()) ? nullptr : &it->second;
  }

  // the units of a module, and the ones they use, in an order where each has what it needs before it. one that doesn't exist is in the list too

  SMIE_Strings getUnits(const SMIE_Module& AModule) const {
    SMIE_Strings result;
    std::set<std::string> seen;
    for (const std::string& name : AModule.uses) addUnit(name,&seen,&result);
    return result;
  }

  void addShared(const std::string& AName, const std::string& AFile, const std::string& ACode) {
    SMIE_Shared shared;
    shared.name = AName;
    shared.file = AFile;
    shared.code = ACode;
    shared.findLinks();
    MShared[AName] = shared;
  }

  size_t size() const { return MModules.size(); }

  const std::map<std::string,SMIE_Module>& getModules() const { return MModules; }

  //----------

  std::string add(const SMIE_Module& AModule) {
    const SMIE_Module* other = find(AModule.name);
    if ((AModule.name == "container") || (AModule.name == "thru")) return SMIE_Error(AModule.file,1,"'" + AModule.name + "' means something else, choose another name");
    if (other) return SMIE_Error(AModule.file,1,"module '" + AModule.name + "' is already defined in " + other->file);
    MModules[AModule.name] = AModule;
    return "";
  }

  //----------

  // modules with the same names are replaced

  void replaceWith(const SMIE_Library& ALibrary) {
    for (const auto& module : ALibrary.MModules) MModules[module.first] = module.second;
    for (const auto& shared : ALibrary.MShared) MShared[shared.first] = shared.second;
  }

  //----------

  // loads the units (.h) and the modules (.mod) in a directory and the folders in it. a broken file is reported, and
  // the rest are still loaded. if two have the same name, the one that is not in a folder is used, or the first

  SMIE_Strings loadDirectory(const std::string& APath) {
    SMIE_Strings errors;
    std::set<std::string> units;
    std::error_code ec;
    if (!std::filesystem::is_directory(APath,ec)) return { APath + ": can't read directory" };
    loadUnits(APath,&units,&errors);                         // first, because they can have wires that the modules need
    loadModules(APath,&errors);
    return errors;
  }

  // all of the places, as SMIE_Folders has them: yours first, if you have your own, and the one that comes with smie last.
  // yours replace those with the same names. units can also be beside the modules, but one in units/ is used first

  SMIE_Strings loadPlaces(const SMIE_Strings& AModules, const SMIE_Strings& AUnits) {
    SMIE_Strings errors;
    std::error_code ec;
    if (!std::filesystem::is_directory(AModules.back(),ec)) errors.push_back(AModules.back() + ": can't read directory");
    for (int yours=0; yours<2; yours++) {
      std::set<std::string> units;
      if (!yours || (AUnits.size() > 1)) loadUnits(yours ? AUnits.front() : AUnits.back(),&units,&errors);
      if (!yours || (AModules.size() > 1)) loadUnits(yours ? AModules.front() : AModules.back(),&units,&errors);
    }
    for (int yours=0; yours<(int)AModules.size(); yours++) {
      SMIE_Library part;
      part.loadModules(yours ? AModules.front() : AModules.back(),&errors);
      replaceWith(part);
    }
    return errors;
  }

private:

  // AUnits: the ones that are found already, and not replaced

  void loadUnits(const std::string& APath, std::set<std::string>* AUnits, SMIE_Strings* AErrors) {
    for (const SMIE_TreeFile& file : SMIE_GetTree(APath)) {
      std::filesystem::path path = file.path;
      if (path.extension() != ".h") continue;
      std::string text;
      std::string name = path.stem().string();
      if (!SMIE_ReadFile(file.path,&text)) AErrors->push_back(file.path + ": can't read file");
      else if (AUnits->insert(name).second) addShared(name,file.path,text);
      else if (findShared(name)->code != text) AErrors->push_back(SMIE_Error(file.path,1,"unit '" + name + "' is already in " + findShared(name)->file + ", and that one is used"));
    }
  }

  void loadModules(const std::string& APath, SMIE_Strings* AErrors) {
    for (const SMIE_TreeFile& file : SMIE_GetTree(APath)) {
      if (std::filesystem::path(file.path).extension() != ".mod") continue;
      std::string text;
      std::string error;
      SMIE_Module module;
      if (!SMIE_ReadFile(file.path,&text)) error = file.path + ": can't read file";
      if (error.empty()) error = module.parse(file.path,text);
      module.folder = file.folder;
      if (error.empty()) error = add(module);
      if (error.empty()) error = module.warning;
      if (!error.empty()) AErrors->push_back(error);
    }
  }

};

//----------------------------------------------------------------------

// the groups of modules, in the order you need them. other groups are after these, and those without a group are last

inline SMIE_Strings SMIE_GetGroups(const SMIE_Library& ALibrary) {
  SMIE_Strings groups = { "in and out", "midi", "sources", "physical", "phase", "building blocks", "filters", "effects", "spectrum", "partials", "pictures", "values", "mixing", "modulation", "tempo", "analysis", "math", "controls", "look" };
  std::set<std::string> more;
  for (const auto& module : ALibrary.getModules()) {
    const std::string& group = module.second.group;
    if (!group.empty() && (std::find(groups.begin(),groups.end(),group) == groups.end())) more.insert(group);
  }
  groups.insert(groups.end(),more.begin(),more.end());
  groups.push_back("");
  return groups;
}

//----------------------------------------------------------------------
#endif
