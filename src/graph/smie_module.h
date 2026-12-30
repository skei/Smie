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
  then tables: are there once for each module, and not for each type. also with close:
  "link sndfile": needs a library that is installed on this machine. in a .h file it is a line with "// link: sndfile"
  "package cairo": the same, with a name that pkg-config knows. it says where the files are, and what else is needed
  "values steps 16 = 0 min 0 max 1": 16 numbers that are saved with the graph, but aren't knobs. all the code can read steps[i], and mouse:
  can change them
  "voices mix": the signals from all voices are added together before they come in here
  "voices last": only the signal from the voice that was started last comes in. 0 when nothing is playing
*/

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include "graph/smie_links.h"
#include "graph/smie_text.h"

//----------------------------------------------------------------------

enum SMIE_PinType {
  SMIE_PIN_SIGNAL   = 0,  // one value per sample
  SMIE_PIN_PARAM    = 1,  // one value per block
  SMIE_PIN_SPECTRUM = 2   // a pointer to a fft_spectrum (see modules/fft.h) in the sample where there is a new one, else 0
};

inline const char* SMIE_GetPinTypeName(SMIE_PinType AType) {
  return (AType == SMIE_PIN_SIGNAL) ? "signal" : (AType == SMIE_PIN_PARAM) ? "param" : "spectrum";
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
  float         min_value   = 0.0f;
  float         max_value   = 1.0f;
  std::string   unit        = "";
  float         smooth      = 0.0f;   // seconds. it moves there little by little, so it doesn't click. 0 = jumps
  bool          is_log      = false;  // knobs move faster at the top (frequencies)
  std::string   about       = "";     // the comment after it
  std::string   face        = "knob"; // params: how it looks on the module: knob, slider, number, switch, button, none, or gfx (the module draws it)
  std::string   show        = "";     // params: whole (it snaps to them), rounded (only the text), or a name for each step: "off/on"
};

typedef std::vector<SMIE_Pin> SMIE_Pins;

//----------

static const char* const SMIE_SHOW_ERROR = "show is whole, rounded, or names with / between them, like off/on";

inline bool SMIE_IsShow(const std::string& AText) {
  if ((AText == "whole") || (AText == "rounded")) return true;
  return (AText.find('/') != std::string::npos) && (AText.front() != '/') && (AText.back() != '/') && (AText.find("//") == std::string::npos);
}

// how the values are shown. also used while it plays, so nothing is allocated

inline const char* SMIE_GetShow(const SMIE_Pin& APin) {
  if (!APin.show.empty() || (APin.type != SMIE_PIN_PARAM)) return APin.show.c_str();
  return ((APin.face == "switch") || (APin.face == "button")) ? "off/on" : "";
}

inline bool SMIE_HasNames(const SMIE_Pin& APin) { return strchr(SMIE_GetShow(APin),'/') != nullptr; }

// what a param looks like when nobody has said it. three names or more are easiest to choose from a list

inline const char* SMIE_GetUsualFace(const SMIE_Pin& APin) {
  return (std::count(APin.show.begin(),APin.show.end(),'/') > 1) ? "list" : "knob";
}

inline bool SMIE_IsWhole(const SMIE_Pin& APin) { return (APin.show == "whole") || (APin.show == "rounded"); }

// from the lowest to the highest value. 0 = anything between them

inline int SMIE_GetSteps(const SMIE_Pin& APin) {
  if (APin.show == "whole") return (int)(APin.max_value - APin.min_value);
  int steps = 0;
  for (const char* c = SMIE_GetShow(APin); *c; c++) if (*c == '/') steps++;
  return steps;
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
  SMIE_Strings  files       = {};     // names of sound files
  std::vector<SMIE_ModulePicture> pictures = {};
  float         latency     = 0.0f;   // seconds
  std::vector<float> latencies = {};  // others that can be chosen, and this one. sorted. empty: there is no choice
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
  bool hasOwnTables() const { return !files.empty() || hasClose(); }      // once for each module, and not for each type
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
    return !hasSpectrum();
  }

  bool hasSpectrum() const {
    for (const SMIE_Pin& pin : inputs) if (pin.type == SMIE_PIN_SPECTRUM) return true;
    for (const SMIE_Pin& pin : outputs) if (pin.type == SMIE_PIN_SPECTRUM) return true;
    return false;
  }

  //----------

  // "in param cutoff = 440 min 20 max 20000 unit Hz scale log": the line parsePin reads

  static std::string pinToText(const SMIE_Pin& APin, bool AIsInput) {
    std::string text = AIsInput ? "in" : "out";
    text += std::string(" ") + SMIE_GetPinTypeName(APin.type) + " " + APin.name;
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
    if (hasSpectrum() && (std::find(uses.begin(),uses.end(),"fft") == uses.end())) uses.insert(uses.begin(),"fft");      // the type is there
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
      if ((words.size() != 2) || !SMIE_IsName(words[1])) return "expected: file <name>";
      if (std::find(files.begin(),files.end(),words[1]) != files.end()) return "two files are called '" + words[1] + "'";
      files.push_back(words[1]);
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
  // in  spectrum <name>
  // out spectrum <name>

  std::string parsePin(const SMIE_Strings& AWords, const std::string& AAbout="") {
    bool is_input = (AWords[0] == "in");
    if (AWords.size() < 3) return "expected: " + AWords[0] + " signal|param|spectrum <name>";
    SMIE_Pin pin;
    if (AWords[1] == "signal") pin.type = SMIE_PIN_SIGNAL;
    else if (AWords[1] == "param") pin.type = SMIE_PIN_PARAM;
    else if (AWords[1] == "spectrum") pin.type = SMIE_PIN_SPECTRUM;
    else return "unknown pin type '" + AWords[1] + "'";
    pin.name = AWords[2];
    pin.about = AAbout;
    if (!SMIE_IsName(pin.name)) return "'" + pin.name + "' can't be used as a pin name";
    if ((findPin(inputs,pin.name) >= 0) || (findPin(outputs,pin.name) >= 0)) return "two pins are called '" + pin.name + "'";
    if (!is_input && (AWords.size() > 3)) return "an output has only a type and a name";
    if ((pin.type == SMIE_PIN_SPECTRUM) && (AWords.size() > 3)) return "a spectrum has only a type and a name";
    bool has_face = false;
    for (size_t i=3; i<AWords.size(); i+=2) {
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
        static const char* faces[] = { "knob", "slider", "number", "switch", "button", "list", "none", "gfx" };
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
// a line with "// link: sndfile" says that it needs a library, and "// package: cairo" the same with a name for pkg-config

struct SMIE_Shared {
  std::string file  = "";
  std::string code  = "";
  SMIE_Links  links = {};
  std::string error = "";       // in a line with // link: or // package:

  void findLinks() {
    std::istringstream stream(code);
    int number = 0;
    for (std::string line; std::getline(stream,line); ) {
      number++;
      std::istringstream text(line);
      SMIE_Strings words;
      for (std::string word; text >> word; ) words.push_back(word);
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

public:

  SMIE_Strings sound_folders = {};        // where files without a whole path are
  SMIE_Strings picture_folders = {};      // the same, for the front
  SMIE_Strings link_folders  = {};        // where libraries can be, besides the usual places

  std::string findSound(const std::string& APath) const { return findFile(sound_folders,APath); }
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

  void addShared(const std::string& AName, const std::string& AFile, const std::string& ACode) {
    SMIE_Shared shared;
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
    if (AModule.name == "container") return SMIE_Error(AModule.file,1,"'container' means something else, choose another name");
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

  // loads all .mod files, and the .h files they can use, in a directory. a broken file is reported, and the rest are still loaded

  SMIE_Strings loadDirectory(const std::string& APath) {
    SMIE_Strings errors;
    SMIE_Strings files;
    std::error_code ec;
    std::filesystem::directory_iterator it(APath,ec);
    if (ec) {
      errors.push_back(APath + ": can't read directory");
      return errors;
    }
    for (; it != std::filesystem::directory_iterator(); it.increment(ec)) {
      if (it->path().extension() == ".mod") files.push_back(it->path().generic_string());
      if (it->path().extension() != ".h") continue;
      std::string file = it->path().generic_string(), code;
      if (SMIE_ReadFile(file,&code)) addShared(it->path().stem().string(),file,code);
      else errors.push_back(file + ": can't read file");
    }
    std::sort(files.begin(),files.end());
    for (const std::string& file : files) {
      std::string text;
      SMIE_Module module;
      std::string error;
      if (!SMIE_ReadFile(file,&text)) error = file + ": can't read file";
      if (error.empty()) error = module.parse(file,text);
      if (error.empty()) error = add(module);
      if (error.empty()) error = module.warning;
      if (!error.empty()) errors.push_back(error);
    }
    return errors;
  }

};

//----------------------------------------------------------------------

// the groups of modules, in the order you need them. other groups are after these, and those without a group are last

inline SMIE_Strings SMIE_GetGroups(const SMIE_Library& ALibrary) {
  SMIE_Strings groups = { "in and out", "midi", "sources", "physical", "phase", "building blocks", "filters", "effects", "spectrum", "mixing", "modulation", "tempo", "analysis", "math", "controls", "look" };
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
