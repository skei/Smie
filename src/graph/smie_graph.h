#ifndef smie_graph_included
#define smie_graph_included
//----------------------------------------------------------------------

/*
  the graph: nodes (modules in use), wires, and which knobs the plugin shows.
  no gui code here. see docs/modules.md for the file format

  a node's name is its permanent id. everything refers to nodes by name, so
  deleting one doesn't change the others, and the files are easy to compare.

  a container is a node with other nodes inside, and with its own pins. wires go to a pin
  from the outside, and on from the same pin on the inside. names are unique in the whole
  graph, not only in the container.

  when the sound is made there are no containers: flatten() connects the wires directly.
  only a container that can be turned off leaves something behind, see SMIE_GetSwitchModule
*/

#include <set>
#include "graph/smie_module.h"

#define SMIE_MAX_VOICES 64
#define SMIE_MAX_KNOBS  32      // smie as a plugin always has this many
#define SMIE_MAX_OUTPUTS 8      // in stereo. smie as a plugin always has all of them

//----------------------------------------------------------------------

struct SMIE_Value {
  std::string pin   = "";
  float       value = 0.0f;
};

// where something is on the front of the plugin. see graph/smie_front_layout.h

struct SMIE_FrontPlace {
  bool  used  = false;
  float x     = 0.0f;
  float y     = 0.0f;
  float w     = 0.0f;
  float h     = 0.0f;
  int   area  = 0;      // the box with pages it is in, or 0
  int   page  = 0;      // which one, from 0
};

struct SMIE_FrontText {
  bool            is_box  = false;    // a frame, with the text at the top
  std::string     text    = "";
  SMIE_FrontPlace place   = {};
  float           size    = 14.0f;    // of the letters, if it isn't a box
  std::string     theme   = "";       // the colors of a box and what is in it, a file in themes/. empty = the same as around it
  int             owns    = 0;        // its number, if it is a box that has pages or scrolls
  SMIE_Strings    tabs    = {};       // the names of the pages. none = it only scrolls
};

// a picture from a file, behind everything else

struct SMIE_FrontPicture {
  std::string     file    = "";       // in one of the folders with pictures, or a whole path
  SMIE_FrontPlace place   = {};
};

//----------

// what comes out of a container that is turned off

enum SMIE_SwitchType {
  SMIE_SWITCH_NONE,       // it can't be turned off
  SMIE_SWITCH_SILENT,
  SMIE_SWITCH_PASS        // the first signal in goes to the first signal out, and so on
};

//----------

struct SMIE_File {                       // a sound file that a module uses
  std::string name  = "";               // from "file <name>" in the module
  std::string path  = "";               // in one of the folders with sounds, or a whole path
};

struct SMIE_Node {
  std::string             name    = "";
  std::string             module  = "";
  float                   xpos    = 0.0f;
  float                   ypos    = 0.0f;
  std::vector<SMIE_Value> values  = {};   // only the ones that are set
  std::vector<SMIE_File>  files   = {};
  std::map<std::string,std::vector<float>> lists = {};      // what is in the lists from "values" in the module. can be shorter than them, and then the rest is as the module says
  float                   latency = -1.0f; // seconds, if another one than the module has from before is chosen. see getLatency
  std::string             parent  = "";   // the container it is in, or empty
  bool                    show    = false; // its knobs and meters are shown in the graph
  bool                    show_main = false;     // but only the main ones, if the module says which they are
  bool                    show_picture = false;  // and what gfx: draws
  bool                    picture_asked = false; // it was written "show <node> picture". see SMIE_Module.is_new_picture
  bool                    is_small = false;      // only an icon in the graph
  SMIE_Module             box     = {};   // only for containers: the pins
  SMIE_FrontPlace         front   = {};   // the picture, if the module has one
  int                     fast    = 1;    // containers: what is inside runs this many times for each sample: 1, 2, 4 or 8
  SMIE_SwitchType         can_switch = SMIE_SWITCH_NONE;   // containers: the param called on turns off what is inside
  SMIE_Strings            switches  = {}; // only in a graph without containers: the nodes that turn this one on and off
  std::string             fast_name = ""; // only in a graph without containers: the container that fast is from
  bool                    is_param = false; // only in the code generator: box is the module, made to run once per block. see useParams

  bool isContainer() const { return module == "container"; }

  std::string getFile(const std::string& AName) const {
    for (const SMIE_File& file : files) if (file.name == AName) return file.path;
    return "";
  }

  void setFile(const std::string& AName, const std::string& APath) {
    for (size_t i=files.size(); i-- > 0; ) if (files[i].name == AName) files.erase(files.begin() + i);
    if (!APath.empty()) files.push_back({ AName, APath });
  }

  float getListValue(const SMIE_List& AList, int AIndex) const {
    std::map<std::string,std::vector<float>>::const_iterator it = lists.find(AList.name);
    if ((it == lists.end()) || (AIndex >= (int)it->second.size())) return AList.value;
    return fminf(fmaxf(it->second[AIndex],AList.min_value),AList.max_value);
  }

  // not longer than it has to be, so nothing is saved when all of it is as the module says

  void setListValue(const SMIE_List& AList, int AIndex, float AValue) {
    if ((AIndex < 0) || (AIndex >= AList.count) || std::isnan(AValue)) return;
    std::vector<float>& values = lists[AList.name];
    if (AIndex >= (int)values.size()) values.resize(AIndex + 1,AList.value);
    values[AIndex] = fminf(fmaxf(AValue,AList.min_value),AList.max_value);
    while (!values.empty() && (values.back() == AList.value)) values.pop_back();
    if (values.empty()) lists.erase(AList.name);
  }

  bool isSwitch() const { return is_param && (box.name == "on_off"); }
};

struct SMIE_Wire {
  std::string from_node = "";
  std::string from_pin  = "";
  std::string to_node   = "";
  std::string to_pin    = "";
};

// a knob on the finished plugin.
// the order is the parameter order in the host: add new ones at the end

struct SMIE_Knob {
  std::string node  = "";
  std::string pin   = "";
  std::string title = "";
  SMIE_FrontPlace front = {};
  std::string face  = "";       // on the front. empty = as in the graph
  std::string picture = "";     // on the front: a file, like SMIE_FrontPicture. empty = smie draws it
  int         frames = 0;       // how many there are in the picture. 0 = the shape says it
  bool        bare  = false;    // only the picture, without the title and the value
  std::string show  = "";       // like show in a module: whole, rounded, off/on. empty = as the module says
  bool        has_range = false;    // from low to high, instead of all that the module allows
  float       low     = 0.0f;
  float       high    = 0.0f;
  std::vector<float> presets = {};  // the value in each preset. NAN, or missing = the preset doesn't change it

  // is the pin different with this knob, than the module says?

  bool changesPin() const { return has_range || !show.empty(); }

  // the module can have been changed since, so the range must still be inside

  void changePin(SMIE_Pin* APin) const {
    if (!show.empty()) APin->show = show;
    float from = fmaxf(low,APin->min_value);
    float to = fminf(high,APin->max_value);
    if (!has_range || !(from < to)) return;
    APin->min_value = from;
    APin->max_value = to;
  }

  float getPreset(size_t AIndex) const { return (AIndex < presets.size()) ? presets[AIndex] : NAN; }
};

// what a key on the keyboard is called in the host, like the drum it plays

struct SMIE_KeyName {
  int         key;
  std::string name;
  bool operator == (const SMIE_KeyName& AOther) const { return (key == AOther.key) && (name == AOther.name); }
};

struct SMIE_PluginInfo {
  std::string name        = "untitled";
  std::string id          = "";
  std::string vendor      = "";
  std::string url         = "";
  std::string version     = "1.0.0";
  std::string description = "";
  std::string type        = "effect";   // effect, generator
  int         voices      = 8;          // how many notes at the same time, if there are notes in the graph
  std::string theme       = "";         // the colors of the front, a file in themes/. empty = the ordinary ones
  std::string mode        = "poly";     // poly, mono (one note, the last one), legato (and it doesn't start again while a key is down)
  bool        pass        = true;       // a note effect sends on the midi it doesn't use, like pitch bend and controllers
};

//----------------------------------------------------------------------

// flatten() makes one of these for each container that can be turned off. is_running is for the
// code generator: when it is 0, nothing inside is calculated. it goes on and off in 5 ms

inline const SMIE_Module& SMIE_GetSwitchModule() {
  static SMIE_Module module;
  if (module.name.empty()) module.parse("",
    "module on_off\nin param on = 1 min 0 max 1\nout signal level\n"
    "state:\n    float value;\n    int is_on;\n    int is_running;\n    int is_ended;  /* in this block */\n    int is_used;\n"
    "block:\n"
    "    int was_running = s.is_running;\n"
    "    s.is_on = (on > 0.5f);\n"
    "    if (!s.is_used) s.value = s.is_on ? 1.0f : 0.0f;\n"
    "    s.is_used = 1;\n"
    "    s.is_running = s.is_on || (s.value > 0.0f);\n"
    "    s.is_ended = was_running && !s.is_running;\n"
    "sample:\n"
    "    s.value += (s.is_on ? 200.0f : -200.0f) / sr;\n"
    "    if (s.value > 1.0f) s.value = 1.0f;\n"
    "    if (s.value < 0.0f) s.value = 0.0f;\n"
    "    level = s.value;\n");
  return module;
}

// and one of these for each signal that goes out of it

inline const SMIE_Module& SMIE_GetSwitchedModule(SMIE_PinType AType) {
  static SMIE_Module modules[SMIE_MAX_PIN_TYPES];
  SMIE_Module* module = &modules[AType];
  if (module->name.empty()) {
    const std::string type = SMIE_GetPinTypeName(AType);
    module->parse("","module switched\nin " + type + " on_sound\nin " + type + " off_sound\nin signal level\nout " + type + " out\nsample:\n" + (SMIE_IsPointer(AType)
      ? "    out = (level < 0.5f) ? off_sound : on_sound;\n"                 // spectrums overlap, so it doesn't click
      : "    out = (level < 1.0f) ? off_sound + level * (on_sound - off_sound) : on_sound;\n"));
  }
  return *module;
}

//----------------------------------------------------------------------

class SMIE_Graph {

public:

  SMIE_PluginInfo         info  = {};
  std::vector<SMIE_Node>  nodes = {};
  std::vector<SMIE_Wire>  wires = {};
  std::vector<SMIE_Knob>  knobs = {};
  SMIE_Strings            presets = {};           // their names. the values are in the knobs
  float                   front_width   = 0.0f;   // 0 = there is no front. then it is made automatically
  float                   front_height  = 0.0f;
  std::vector<SMIE_FrontText> front_texts = {};
  std::vector<SMIE_FrontPicture> front_pictures = {};
  SMIE_FrontPlace         front_presets = {};     // where they can be chosen

//------------------------------
public: // nodes
//------------------------------

  // returns -1 if not found

  int findNode(const std::string& AName) const {
    for (size_t i=0; i<nodes.size(); i++) if (nodes[i].name == AName) return (int)i;
    return -1;
  }

  //----------

  // the type of a node, or nullptr if there is no such module. containers have their own

  static const SMIE_Module* findModule(const SMIE_Library& ALibrary, const SMIE_Node& ANode) {
    return (ANode.isContainer() || ANode.is_param) ? &ANode.box : ALibrary.find(ANode.module);
  }

  //----------

  // is it somewhere inside this container?

  bool isInside(const SMIE_Node& ANode, const std::string& AContainer) const {
    std::string parent = ANode.parent;
    for (size_t i=0; !parent.empty() && (i<=nodes.size()); i++) {
      if (parent == AContainer) return true;
      int index = findNode(parent);
      if (index < 0) return false;
      parent = nodes[index].parent;
    }
    return false;
  }

  //----------

  std::string addNode(const std::string& AName, const std::string& AModule, float AXpos=0.0f, float AYpos=0.0f) {
    if (!SMIE_IsName(AName)) return "'" + AName + "' can't be used as a name";
    if (findNode(AName) >= 0) return "there is already something called '" + AName + "'";
    SMIE_Node node;
    node.name   = AName;
    node.module = AModule;
    node.xpos   = AXpos;
    node.ypos   = AYpos;
    if (node.isContainer()) node.box.name = "container";
    nodes.push_back(node);
    return "";
  }

  //----------

  // also removes its wires and knobs, and what is inside

  void removeNode(const std::string& AName) {
    SMIE_Strings inside;
    for (const SMIE_Node& node : nodes) if (node.parent == AName) inside.push_back(node.name);
    for (const std::string& name : inside) removeNode(name);
    int index = findNode(AName);
    if (index < 0) return;
    nodes.erase(nodes.begin() + index);
    for (size_t i=wires.size(); i-- > 0; ) if ((wires[i].from_node == AName) || (wires[i].to_node == AName)) wires.erase(wires.begin() + i);
    for (size_t i=knobs.size(); i-- > 0; ) if (knobs[i].node == AName) knobs.erase(knobs.begin() + i);
  }

  //----------

  // everywhere it is used. the new name must be free

  void renameNode(const std::string& AOld, const std::string& ANew) {
    int index = findNode(AOld);
    if (index < 0) return;
    nodes[index].name = ANew;
    for (SMIE_Node& node : nodes) if (node.parent == AOld) node.parent = ANew;
    for (SMIE_Wire& wire : wires) {
      if (wire.from_node == AOld) wire.from_node = ANew;
      if (wire.to_node == AOld) wire.to_node = ANew;
    }
    for (SMIE_Knob& knob : knobs) if (knob.node == AOld) knob.node = ANew;
  }

//------------------------------
public: // values
//------------------------------

  void setValue(int ANode, const std::string& APin, float AValue) {
    for (SMIE_Value& v : nodes[ANode].values) {
      if (v.pin == APin) { v.value = AValue; return; }
    }
    SMIE_Value v;
    v.pin = APin;
    v.value = AValue;
    nodes[ANode].values.push_back(v);
  }

  //----------

  // the value from the module again

  void clearValue(int ANode, const std::string& APin) {
    std::vector<SMIE_Value>* values = &nodes[ANode].values;
    for (size_t i=values->size(); i-- > 0; ) if ((*values)[i].pin == APin) values->erase(values->begin() + i);
  }

  static bool hasValue(const SMIE_Node& ANode, const std::string& APin) {
    for (const SMIE_Value& v : ANode.values) if (v.pin == APin) return true;
    return false;
  }

  // what the user has set, else the value from the module

  static float getValue(const SMIE_Node& ANode, const SMIE_Pin& APin) {
    for (const SMIE_Value& v : ANode.values) if (v.pin == APin.name) return v.value;
    return APin.value;
  }

//------------------------------
public: // wires
//------------------------------

  // the pin of a module, as it is here: a knob can show its values in another way

  SMIE_Pin getShownPin(const std::string& ANode, const SMIE_Pin& APin) const {
    SMIE_Pin pin = APin;
    for (const SMIE_Knob& knob : knobs) if ((knob.node == ANode) && (knob.pin == APin.name)) knob.changePin(&pin);
    return pin;
  }

  //----------

  // the wire going into an input, or nullptr

  const SMIE_Wire* findInputWire(const std::string& ANode, const std::string& APin) const {
    for (const SMIE_Wire& w : wires) if ((w.to_node == ANode) && (w.to_pin == APin)) return &w;
    return nullptr;
  }

  //----------

  // the container a wire is drawn in. a container's own pins are seen from both sides

  std::string getScope(const SMIE_Wire& AWire) const {
    int from = findNode(AWire.from_node);
    if (from < 0) return "";
    const SMIE_Node& node = nodes[from];
    bool from_inside = node.isContainer() && (SMIE_Module::findPin(node.box.inputs,AWire.from_pin) >= 0);
    return from_inside ? node.name : node.parent;
  }

  //----------

  // replaces the wire that was there, if any. returns "" if ok, else why not

  std::string connect(const SMIE_Library& ALibrary, const SMIE_Wire& AWire) {
    std::string error = checkWire(ALibrary,AWire);
    if (!error.empty()) return error;
    std::vector<SMIE_Wire> previous = wires;
    for (size_t i=wires.size(); i-- > 0; ) if ((wires[i].to_node == AWire.to_node) && (wires[i].to_pin == AWire.to_pin)) wires.erase(wires.begin() + i);
    wires.push_back(AWire);
    error = checkOrder(ALibrary);
    if (!error.empty()) wires = previous;
    return error;
  }

//------------------------------
public: // checking
//------------------------------

  // empty if the graph can be compiled

  SMIE_Strings check(const SMIE_Library& ALibrary) const {
    SMIE_Strings errors;
    for (const SMIE_Node& node : nodes) {
      const SMIE_Module* module = findModule(ALibrary,node);
      if (!module) {
        errors.push_back(node.name + ": there is no module called '" + node.module + "'");
        continue;
      }
      for (const SMIE_Value& v : node.values) {
        if (SMIE_Module::findPin(module->inputs,v.pin) < 0) errors.push_back(node.name + ": '" + node.module + "' has no input called '" + v.pin + "'");
      }
    }
    if (!errors.empty()) return errors;
    for (const SMIE_Wire& wire : wires) {
      std::string error = checkWire(ALibrary,wire);
      if (!error.empty()) errors.push_back(error);
    }
    for (size_t i=0; i<knobs.size(); i++) {
      const SMIE_Knob& knob = knobs[i];
      std::string where = "knob " + knob.node + "." + knob.pin + ": ";
      int node = findNode(knob.node);
      if (node < 0) { errors.push_back(where + "nothing is called '" + knob.node + "'"); continue; }
      const SMIE_Module* module = findModule(ALibrary,nodes[node]);
      int pin = SMIE_Module::findPin(module->inputs,knob.pin);
      if ((pin < 0) || (module->inputs[pin].type != SMIE_PIN_PARAM)) { errors.push_back(where + "not a param input"); continue; }
      if (findInputWire(knob.node,knob.pin)) errors.push_back(where + "something is connected to it");
      float value = getValue(nodes[node],module->inputs[pin]);
      if ((value < module->inputs[pin].min_value) || (value > module->inputs[pin].max_value)) errors.push_back(where + "the value is outside of min and max");
      for (size_t j=0; j<i; j++) if ((knobs[j].node == knob.node) && (knobs[j].pin == knob.pin)) errors.push_back(where + "used twice");
    }
    if (!errors.empty()) return errors;
    std::string error = checkOrder(ALibrary);
    if (!error.empty()) errors.push_back(error);
    return errors;
  }

//------------------------------
public: // containers
//------------------------------

  bool hasContainers() const {
    for (const SMIE_Node& node : nodes) if (node.isContainer()) return true;
    return false;
  }

  //----------

  // the same graph without containers. the other nodes, and the knobs, keep their names.
  // only what sort, checkVoices and the code generator should see. check() must be ok first.
  //
  // a container that has params nobody is connected to, stays as a node without anything inside:
  // the values live there, and it hands them out to the modules that use them

  std::string flatten(SMIE_Graph* AResult) const {
    std::map<std::string,int> fast;
    AResult->info  = info;
    AResult->knobs = knobs;
    AResult->presets = presets;
    AResult->nodes.clear();
    AResult->wires.clear();
    std::map<std::string,std::string> switches;     // the container -> its switch
    for (const SMIE_Node& node : nodes) if (hasSwitch(node)) switches[node.name] = makeName(node.name + "_switch");
    for (const SMIE_Node& node : nodes) {
      SMIE_Node copy = node;
      setPlace(&copy,node.parent,switches,&fast);
      if (hasSwitch(node)) {
        SMIE_Node made;
        made.name = switches[node.name];
        made.module = "on_off";
        made.box = SMIE_GetSwitchModule();
        made.is_param = true;
        setPlace(&made,node.parent,switches,&fast);
        AResult->nodes.push_back(made);
      }
      if (isOutput(node)) copy.switches.clear();
      if (node.isContainer()) {
        copy.fast = 1;
        copy.box = SMIE_Module();
        copy.box.name = "container";
        copy.box.block.line = 1;
        for (const SMIE_Pin& pin : node.box.inputs) {
          if ((pin.type != SMIE_PIN_PARAM) || findInputWire(node.name,pin.name)) continue;
          SMIE_Pin output;
          output.name = pin.name + "_value";
          output.type = SMIE_PIN_PARAM;
          copy.box.inputs.push_back(pin);
          copy.box.outputs.push_back(output);
          copy.box.block.code += "    " + output.name + " = " + pin.name + ";\n";
        }
        if (copy.box.inputs.empty()) continue;
      }
      AResult->nodes.push_back(copy);
    }
    std::vector<SMIE_Wire> todo;
    std::set<std::string> done;                     // the signals out that have got a "switched" node

    // a signal or spectrum out of a container that can be turned off goes through a node, that is outside of it. returns its name

    auto addSwitched = [&](const SMIE_Node& AContainer, const std::string& APin, const SMIE_Wire* AFrom, int AInput, SMIE_PinType AType) {
      const std::string& name = AContainer.name;
      std::string result = makeName(name + "_" + APin + "_switched");
      if (!done.insert(result).second) return result;
      SMIE_Node made;
      made.name = result;
      made.module = "switched";
      made.box = SMIE_GetSwitchedModule(AType);
      made.is_param = true;
      setPlace(&made,AContainer.parent,switches,&fast);
      AResult->nodes.push_back(made);
      if (AFrom) todo.push_back({ AFrom->from_node, AFrom->from_pin, result, "on_sound" });
      if (AInput >= 0) todo.push_back({ name, AContainer.box.inputs[AInput].name, result, "off_sound" });
      todo.push_back({ switches[name], "level", result, "level" });
      return result;
    };
    for (const auto& item : switches) todo.push_back({ item.first, "on", item.second, "on" });
    for (const SMIE_Wire& wire : wires) {
      int to = findNode(wire.to_node);
      if ((to < 0) || nodes[to].isContainer()) continue;
      SMIE_Wire last = wire;
      if (isOutput(nodes[to])) {        // it is outside of everything
        std::vector<int> around;
        for (int at = findNode(nodes[to].parent); at >= 0; at = findNode(nodes[at].parent)) if (hasSwitch(nodes[at])) around.insert(around.begin(),at);
        for (int at : around) {
          std::string name = addSwitched(nodes[at],wire.to_node + "_" + wire.to_pin,nullptr,-1,SMIE_PIN_SIGNAL);
          todo.push_back({ name, "out", last.to_node, last.to_pin });
          last.to_node = name;
          last.to_pin = "on_sound";
        }
      }
      todo.push_back(last);
    }
    for (size_t number=0; number<todo.size(); number++) {
      SMIE_Wire direct = todo[number];
      bool found = true;
      for (size_t i=0; found; i++) {
        int from = findNode(direct.from_node);
        if ((from < 0) || !nodes[from].isContainer()) break;
        if (i > wires.size()) return "the pins of " + direct.from_node + " are connected in a loop";
        const SMIE_Wire* next = findInputWire(direct.from_node,direct.from_pin);
        int output = SMIE_Module::findPin(nodes[from].box.outputs,direct.from_pin);
        if (next && hasSwitch(nodes[from]) && (output >= 0) && (nodes[from].box.outputs[output].type != SMIE_PIN_PARAM)) {
          direct.from_node = addSwitched(nodes[from],direct.from_pin,next,findPassed(nodes[from],output),nodes[from].box.outputs[output].type);
          direct.from_pin = "out";
          break;
        }
        if (next) {
          direct.from_node = next->from_node;
          direct.from_pin  = next->from_pin;
          continue;
        }
        int pin = SMIE_Module::findPin(nodes[from].box.inputs,direct.from_pin);
        found = (pin >= 0) && (nodes[from].box.inputs[pin].type == SMIE_PIN_PARAM);
        if (!found && (pin >= 0) && hasValue(nodes[from],direct.from_pin)) {     // a number instead of a wire goes to what is inside
          int to = AResult->findNode(direct.to_node);
          if (to >= 0) AResult->setValue(to,direct.to_pin,getValue(nodes[from],nodes[from].box.inputs[pin]));
        }
        direct.from_pin += "_value";
        break;
      }
      if (found) AResult->wires.push_back(direct);
    }
    for (SMIE_Node& node : AResult->nodes) if (node.fast > 1) node.fast = fast[node.fast_name];   // the fastest one inside decides for all
    return "";
  }

  //----------

  // can it be turned off? if somebody has taken away the param, it is always on

  static bool hasSwitch(const SMIE_Node& ANode) {
    if (!ANode.isContainer() || (ANode.can_switch == SMIE_SWITCH_NONE)) return false;
    int pin = SMIE_Module::findPin(ANode.box.inputs,"on");
    return (pin >= 0) && (ANode.box.inputs[pin].type == SMIE_PIN_PARAM);
  }

private:

  // the signal (or spectrum) in that is heard at this one out when the container is off, or -1

  static int findPassed(const SMIE_Node& AContainer, int AOutput) {
    if (AContainer.can_switch != SMIE_SWITCH_PASS) return -1;
    int number = 0;
    SMIE_PinType type = AContainer.box.outputs[AOutput].type;
    for (int i=0; i<AOutput; i++) if (AContainer.box.outputs[i].type == type) number++;
    for (size_t i=0; i<AContainer.box.inputs.size(); i++) if ((AContainer.box.inputs[i].type == type) && (number-- == 0)) return i;
    return -1;
  }

  // one that isn't used

  std::string makeName(const std::string& AName) const {
    std::string result = AName;
    for (int i=2; findNode(result) >= 0; i++) result = AName + std::to_string(i);
    return result;
  }

  // what the containers around it say. AFast: the fastest one in each

  void setPlace(SMIE_Node* ANode, const std::string& AParent, const std::map<std::string,std::string>& ASwitches, std::map<std::string,int>* AFast) const {
    ANode->parent = "";
    ANode->fast = 1;
    for (int at = findNode(AParent); at >= 0; at = findNode(nodes[at].parent)) {
      if (hasSwitch(nodes[at])) ANode->switches.push_back(ASwitches.at(nodes[at].name));
      if (nodes[at].fast < 2) continue;
      if (nodes[at].fast > ANode->fast) ANode->fast = nodes[at].fast;
      ANode->fast_name = nodes[at].name;            // the outermost one
    }
    if ((ANode->fast > 1) && !ANode->isContainer()) (*AFast)[ANode->fast_name] = std::max((*AFast)[ANode->fast_name],ANode->fast);
  }

public:

  //----------

  // for the window: which nodes to draw as several. a container is, if something inside is

  std::vector<bool> findShownVoices(const SMIE_Library& ALibrary) const {
    if (!hasContainers()) return findVoiceNodes(ALibrary);
    std::vector<bool> result(nodes.size(),false);
    SMIE_Graph flat;
    if (!flatten(&flat).empty()) return result;
    std::vector<bool> voices = flat.findVoiceNodes(ALibrary);
    for (size_t i=0; i<voices.size(); i++) {
      if (!voices[i]) continue;
      int node = findNode(flat.nodes[i].name);
      for (size_t j=0; (node >= 0) && (j<=nodes.size()); j++) {
        result[node] = true;
        node = findNode(nodes[node].parent);
      }
    }
    return result;
  }

//------------------------------
public: // voices
//------------------------------

  // which nodes run once for each note: everything after a "voices start" module,
  // until a "voices mix" or "voices last" module. the same order as nodes.
  // modules before it that only give values to the voices, and remember nothing, are there once for
  // each note too. so a knob module can be turned for one note

  std::vector<bool> findVoiceNodes(const SMIE_Library& ALibrary) const {
    std::vector<bool> result(nodes.size(),false);
    std::vector<int> waiting;
    for (size_t i=0; i<nodes.size(); i++) {
      if (getVoiceType(ALibrary,i) != SMIE_VOICES_START) continue;
      result[i] = true;
      waiting.push_back((int)i);
    }
    while (!waiting.empty()) {
      int from = waiting.back();
      waiting.pop_back();
      for (const SMIE_Wire& wire : wires) {
        if (wire.from_node != nodes[from].name) continue;
        int to = findNode(wire.to_node);
        if ((to < 0) || result[to] || (getVoiceType(ALibrary,to) == SMIE_VOICES_MIX) || (getVoiceType(ALibrary,to) == SMIE_VOICES_LAST)) continue;
        result[to] = true;
        waiting.push_back(to);
      }
    }
    bool found = true;
    while (found) {
      found = false;
      for (size_t i=0; i<nodes.size(); i++) {
        if (result[i] || (!isOnlyValues(ALibrary,i) && !nodes[i].isSwitch())) continue;
        int to_voices = 0;
        int to_others = 0;
        for (size_t j=0; nodes[i].isSwitch() && (j<nodes.size()); j++) {
          if (!isSwitchedBy(ALibrary,j,nodes[i].name)) continue;
          if (result[j]) to_voices++;
          else to_others++;
        }
        for (const SMIE_Wire& wire : wires) {
          if (wire.from_node != nodes[i].name) continue;
          int to = findNode(wire.to_node);
          if ((to >= 0) && result[to]) to_voices++;
          else to_others++;
        }
        if ((to_voices == 0) || (to_others > 0)) continue;
        result[i] = true;
        found = true;
      }
    }
    return result;
  }

  // where notes begin and end can't be turned off

  bool isSwitchedBy(const SMIE_Library& ALibrary, size_t ANode, const std::string& ASwitch) const {
    const SMIE_Strings& names = nodes[ANode].switches;
    return (getVoiceType(ALibrary,ANode) == SMIE_VOICES_NONE) && (std::find(names.begin(),names.end(),ASwitch) != names.end());
  }

  // only params out, and it remembers nothing

  bool isOnlyValues(const SMIE_Library& ALibrary, int ANode) const {
    const SMIE_Module* module = findModule(ALibrary,nodes[ANode]);
    if (!module || (module->voices != SMIE_VOICES_NONE)) return false;
    for (const std::string* code : { &module->state.code, &module->sample.code, &module->early.code }) {
      if (code->find_first_not_of(" \t\r\n") != std::string::npos) return false;
    }
    for (const SMIE_Pin& pin : module->outputs) if (pin.type != SMIE_PIN_PARAM) return false;
    return true;
  }

  //----------

  // which nodes have to wait until all the voices are finished. early: outputs don't wait for anything

  std::vector<bool> findNodesAfterVoices(const SMIE_Library& ALibrary, const std::vector<bool>& AVoiceNodes) const {
    std::vector<bool> result(nodes.size(),false);
    bool found = true;
    while (found) {
      found = false;
      for (const SMIE_Wire& wire : wires) {
        int from = findNode(wire.from_node);
        int to = findNode(wire.to_node);
        if ((from < 0) || (to < 0) || result[to] || isHeld(ALibrary,wire)) continue;
        const SMIE_Module* module = findModule(ALibrary,nodes[from]);
        bool waits = AVoiceNodes[from] ? !AVoiceNodes[to] : (result[from] && module && !module->hasEarly());
        if (!waits) continue;
        result[to] = true;
        found = true;
      }
    }
    return result;
  }

  //----------

  // how late this one is. what is chosen is only used if the module still has it

  static float getLatency(const SMIE_Node& ANode, const SMIE_Module& AModule) {
    for (float latency : AModule.latencies) if (latency == ANode.latency) return latency;
    return AModule.latency;
  }

  // seconds, from sound in to sound out, along the slowest way. where a loop begins again it isn't counted

  float getLatency(const SMIE_Library& ALibrary) const {
    bool any = false;
    for (const SMIE_Node& node : nodes) {
      const SMIE_Module* module = findModule(ALibrary,node);
      if (module && (getLatency(node,*module) > 0.0f)) any = true;
    }
    if (!any) return 0.0f;
    if (hasContainers()) {
      SMIE_Graph flat;
      return flatten(&flat).empty() ? flat.getFlatLatency(ALibrary) : 0.0f;     // a container with params is still there after flatten
    }
    return getFlatLatency(ALibrary);
  }

private:

  float getFlatLatency(const SMIE_Library& ALibrary) const {
    std::vector<float> found(nodes.size(),-1.0f);     // -1: not looked at
    float most = 0.0f;
    for (size_t i=0; i<nodes.size(); i++) if (isOutput(nodes[i])) most = fmaxf(most,getLatency(ALibrary,(int)i,&found));
    return most;
  }

  float getLatency(const SMIE_Library& ALibrary, int ANode, std::vector<float>* AFound) const {
    float& result = (*AFound)[ANode];
    if (result >= 0.0f) return result;
    result = 0.0f;                                    // for loops
    float before = 0.0f;
    for (const SMIE_Wire& wire : wires) {
      int from = (wire.to_node == nodes[ANode].name) ? findNode(wire.from_node) : -1;
      if (from >= 0) before = fmaxf(before,getLatency(ALibrary,from,AFound));
    }
    const SMIE_Module* module = findModule(ALibrary,nodes[ANode]);
    result = before + (module ? getLatency(nodes[ANode],*module) : 0.0f);
    return result;
  }

public:

  //----------

  bool hasNotes(const SMIE_Library& ALibrary) const {
    for (size_t i=0; i<nodes.size(); i++) if (getVoiceType(ALibrary,i) == SMIE_VOICES_START) return true;
    return false;
  }

  //----------

  // from modules that play a few keys (key_names), like a drum. the name is what the module is called, without _key at the end:
  // kick_key -> kick. if nobody has given it a name, it is the container it is in. ranges are left out, because names hide what
  // the keys are in the host. AFixed: also without the ones on a knob, for a plugin that can't change the names

  std::vector<SMIE_KeyName> getKeyNames(const SMIE_Library& ALibrary, bool AFixed=false) const {
    std::vector<SMIE_KeyName> result;
    for (const SMIE_Node& node : nodes) {
      const SMIE_Module* module = findModule(ALibrary,node);
      if (!module || module->key_names.empty()) continue;
      int keys[2] = { 0, 0 };
      bool is_known = true;
      for (int i=0; i<2; i++) {
        const std::string& pin = module->key_names[i];
        if (findInputWire(node.name,pin)) is_known = false;
        for (const SMIE_Knob& knob : knobs) if (AFixed && (knob.node == node.name) && (knob.pin == pin)) is_known = false;
        keys[i] = (int)floorf(getValue(node,module->inputs[SMIE_Module::findPin(module->inputs,pin)]) + 0.5f);
      }
      if (!is_known || (keys[0] > keys[1]) || (keys[1] - keys[0] > 3)) continue;
      std::string name = isOwnName(node) ? node.name : node.parent;
      const SMIE_Node* parent = isOwnName(node) ? nullptr : (findNode(node.parent) >= 0) ? &nodes[findNode(node.parent)] : nullptr;
      if (!isOwnName(node) && (!parent || !isOwnName(*parent))) continue;
      for (const char* end : { "_key", "_keys", "_range" }) {
        size_t size = strlen(end);
        if ((name.size() > size) && (name.compare(name.size() - size,size,end) == 0)) name.resize(name.size() - size);
      }
      for (char& c : name) if (c == '_') c = ' ';
      for (int key=keys[0]; key<=keys[1]; key++) {
        if ((key < 0) || (key > 127)) continue;
        bool is_new = true;
        for (SMIE_KeyName& other : result) if (other.key == key) { other.name += ", " + name; is_new = false; }
        if (is_new) result.push_back({ key, name });
      }
    }
    std::sort(result.begin(),result.end(),[](const SMIE_KeyName& a, const SMIE_KeyName& b) { return a.key < b.key; });
    return result;
  }

  // not just the module and a number, like key_range1

  static bool isOwnName(const SMIE_Node& ANode) {
    std::string name = ANode.name;
    while (!name.empty() && isdigit((unsigned char)name.back())) name.pop_back();
    return name != (ANode.isContainer() ? "container" : ANode.module);
  }

  //----------

  // a second sound comes in, for a compressor that listens to something else

  static bool isOutput(const SMIE_Node& ANode) { return (ANode.module == "audio_out") || (ANode.module == "extra_out"); }

  bool hasSide(const SMIE_Library& ALibrary) const {
    for (const SMIE_Node& node : nodes) {
      const SMIE_Module* module = ALibrary.find(node.module);
      if (module && (module->sample.code.find("main_side_") != std::string::npos)) return true;
    }
    return false;
  }

  //----------

  // notes in, and no sound in. then it is an instrument, whatever info.type says

  bool isSynth(const SMIE_Library& ALibrary) const {
    for (const SMIE_Node& node : nodes) if (node.module == "audio_in") return false;
    return hasMidiIn(ALibrary);
  }

  //----------

  // does anything listen to the keyboard? also in an effect

  bool hasMidiIn(const SMIE_Library& ALibrary) const {
    if (hasNotes(ALibrary)) return true;
    for (const SMIE_Node& node : nodes) {
      const SMIE_Module* module = findModule(ALibrary,node);
      if (module && (uses(*module,"midi_controls") || uses(*module,"last_note_"))) return true;
    }
    return false;
  }

  // does it send notes or controllers to something else?

  bool hasMidiOut(const SMIE_Library& ALibrary) const {
    for (const SMIE_Node& node : nodes) {
      const SMIE_Module* module = findModule(ALibrary,node);
      if (module && sends(*module)) return true;
    }
    return false;
  }

  // only notes, and no sound at all

  bool isNoteEffect(const SMIE_Library& ALibrary) const {
    for (const SMIE_Node& node : nodes) if ((node.module == "audio_in") || (node.module == "side_in") || isOutput(node)) return false;
    return hasMidiOut(ALibrary);
  }

  static bool uses(const SMIE_Module& AModule, const char* AText) {
    for (const SMIE_Section* section : { &AModule.block, &AModule.sample, &AModule.early }) if (section->code.find(AText) != std::string::npos) return true;
    return false;
  }

  static bool sends(const SMIE_Module& AModule) { return uses(AModule,"note_send") || uses(AModule,"midi_send"); }

  //----------

  // needs a library that has all the modules

  std::string checkVoices(const SMIE_Library& ALibrary) const {
    std::vector<bool> voice = findVoiceNodes(ALibrary);
    std::vector<bool> after = findNodesAfterVoices(ALibrary,voice);
    for (size_t i=0; i<nodes.size(); i++) {
      if (voice[i] && after[i]) return nodes[i].name + " runs once for each voice, so it can't use something that is made from all of them. put a delay1 in between";
      for (size_t j=0; nodes[i].isSwitch() && voice[i] && (j<nodes.size()); j++) {
        if (!voice[j] && isSwitchedBy(ALibrary,j,nodes[i].name)) return "each note turns " + nodes[i].name + " on and off, but " + nodes[j].name + " is there only once, for all of them";
      }
    }
    for (const SMIE_Wire& wire : wires) {
      int from = findNode(wire.from_node);
      int to = findNode(wire.to_node);
      if ((from < 0) || (to < 0) || !voice[from] || voice[to]) continue;
      const SMIE_Module* module = findModule(ALibrary,nodes[to]);
      int pin = SMIE_Module::findPin(module->inputs,wire.to_pin);
      if ((pin >= 0) && (module->inputs[pin].type != SMIE_PIN_SIGNAL) && !isHeld(ALibrary,wire)) return wire.to_node + "." + wire.to_pin + ": " + SMIE_GetPinType(module->inputs[pin].type).mix;
    }
    for (size_t i=0; i<nodes.size(); i++) {
      std::string first, second, place;
      findSpectrums(ALibrary,(int)i,0,&first,&second,&place);
      if (!second.empty()) return "the spectrums from " + first + " and " + second + " meet in " + place + ", and must have the same latency. choose it in the inspector";
    }
    return "";
  }

  // where the spectrums that come to a node are made. ASecond: one with another size than the first, or empty. APlace: where they meet

  void findSpectrums(const SMIE_Library& ALibrary, int ANode, int ADepth, std::string* AFirst, std::string* ASecond, std::string* APlace) const {
    const SMIE_Module* module = findModule(ALibrary,nodes[ANode]);
    if (!module || !module->hasSpectrum() || (ADepth > (int)nodes.size())) return;          // deeper: it is a loop
    bool is_maker = true;
    for (const SMIE_Pin& pin : module->inputs) {
      if (pin.type != SMIE_PIN_SPECTRUM) continue;
      is_maker = false;
      const SMIE_Wire* wire = findInputWire(nodes[ANode].name,pin.name);
      int from = wire ? findNode(wire->from_node) : -1;
      if ((from >= 0) && ASecond->empty()) findSpectrums(ALibrary,from,ADepth + 1,AFirst,ASecond,APlace);
      if (!ASecond->empty() && APlace->empty()) *APlace = nodes[ANode].name;
    }
    if (!is_maker || module->latencies.empty()) return;
    if (AFirst->empty()) { *AFirst = nodes[ANode].name; return; }
    const SMIE_Node& first = nodes[findNode(*AFirst)];
    if (getLatency(first,*findModule(ALibrary,first)) != getLatency(nodes[ANode],*module)) *ASecond = nodes[ANode].name;
  }

  //----------

  // finds an order where everything runs after what it depends on.
  // needs a library that has all the modules.
  //
  // outputs from modules with an early: section are ready before everything
  // else, so nothing has to wait for them. that is how a loop is allowed.
  // the same when a signal goes to a param: that is the value from the block before

  // what is in the same faster container comes together, because all of it runs several times before anything else

  std::string sort(const SMIE_Library& ALibrary, std::vector<int>* AOrder) const {
    std::map<std::string,std::vector<int>> groups;                // what is in a voice, and after all of them, runs at other places
    std::vector<std::string> names(nodes.size());
    std::vector<bool> voice, after;
    std::vector<int> all;
    for (size_t i=0; i<nodes.size(); i++) {
      all.push_back(i);
      if (!isFast(ALibrary,i)) continue;
      if (voice.empty()) {
        voice = findVoiceNodes(ALibrary);
        after = findNodesAfterVoices(ALibrary,voice);
      }
      names[i] = nodes[i].fast_name + (voice[i] ? " voice" : after[i] ? " after" : "");
      groups[names[i]].push_back(i);
    }
    std::string error = sortPart(ALibrary,all,{},AOrder);
    if (!error.empty() || groups.empty()) return error;
    std::vector<int> group_of(nodes.size());                      // the first node in the group
    for (size_t i=0; i<nodes.size(); i++) group_of[i] = names[i].empty() ? (int)i : groups[names[i]][0];
    std::vector<int> parts;
    for (size_t i=0; i<nodes.size(); i++) if (group_of[i] == (int)i) parts.push_back(i);
    std::vector<int> order;
    error = sortPart(ALibrary,parts,group_of,&order);
    if (!error.empty()) return error;
    AOrder->clear();
    for (int part : order) {
      if (names[part].empty()) { AOrder->push_back(part); continue; }
      std::vector<int> inside;
      error = sortPart(ALibrary,groups[names[part]],{},&inside);
      if (!error.empty()) return error;
      AOrder->insert(AOrder->end(),inside.begin(),inside.end());
    }
    return "";
  }

  // does it run several times for each sample? not what only runs once per block, and not what goes in and out of the plugin, or mixes voices

  bool isFast(const SMIE_Library& ALibrary, size_t ANode) const {
    if (nodes[ANode].fast < 2) return false;
    const SMIE_Module* module = findModule(ALibrary,nodes[ANode]);
    if (!module || (module->voices != SMIE_VOICES_NONE)) return false;
    if (!SMIE_HasCode(module->sample.code) && !module->hasEarly()) return false;
    return (module->sample.code.find("main_") == std::string::npos) && (module->sample.code.find("more_out_") == std::string::npos) && !sends(*module);
  }

private:

  // AGroupOf: empty, or for each node the one that stands for all of its group

  std::string sortPart(const SMIE_Library& ALibrary, const std::vector<int>& ANodes, const std::vector<int>& AGroupOf, std::vector<int>* AOrder) const {
    AOrder->clear();
    std::vector<bool> use(nodes.size(),false);
    for (int node : ANodes) use[node] = true;
    std::vector<std::vector<int>> followers(nodes.size());
    std::vector<int> waiting(nodes.size(),0);
    for (const SMIE_Wire& wire : wires) {
      int from = findNode(wire.from_node);
      int to   = findNode(wire.to_node);
      if ((from < 0) || (to < 0) || isHeld(ALibrary,wire)) continue;
      const SMIE_Module* module = findModule(ALibrary,nodes[from]);
      if (!module) continue;
      bool is_slowed = !AGroupOf.empty() && isFast(ALibrary,from);      // what comes out of a group isn't ready before all of it has run
      if (module->hasEarly() && !is_slowed) continue;
      if (!AGroupOf.empty()) {
        from = AGroupOf[from];
        to   = AGroupOf[to];
        if (from == to) continue;
      }
      if (!use[from] || !use[to]) continue;
      followers[from].push_back(to);
      waiting[to] += 1;
    }
    for (int node : ANodes) if (waiting[node] == 0) AOrder->push_back(node);
    for (size_t i=0; i<AOrder->size(); i++) {
      for (int next : followers[(*AOrder)[i]]) {
        waiting[next] -= 1;
        if (waiting[next] == 0) AOrder->push_back(next);
      }
    }
    if (AOrder->size() == ANodes.size()) return "";
    std::string names;
    for (size_t i=0; i<nodes.size(); i++) if (waiting[i] > 0) names += (names.empty() ? "" : ", ") + nodes[i].name;
    if (!AGroupOf.empty()) return "something goes out of a container that runs faster, and back into it: " + names + ". put all of it inside, or give the container normal speed";
    return "there is a loop, or something behind one: " + names + ". put a delay1 in the loop";
  }

public:

//------------------------------
public: // signals and params. only for a graph without containers
//------------------------------

  // a signal that goes to a param. the param gets the last sample of the block before

  bool isHeld(const SMIE_Library& ALibrary, const SMIE_Wire& AWire) const {
    int from = findNode(AWire.from_node);
    int to = findNode(AWire.to_node);
    const SMIE_Module* a = (from >= 0) ? findModule(ALibrary,nodes[from]) : nullptr;
    const SMIE_Module* b = (to >= 0) ? findModule(ALibrary,nodes[to]) : nullptr;
    int output = a ? SMIE_Module::findPin(a->outputs,AWire.from_pin) : -1;
    int input = b ? SMIE_Module::findPin(b->inputs,AWire.to_pin) : -1;
    return (output >= 0) && (input >= 0) && (a->outputs[output].type == SMIE_PIN_SIGNAL) && (b->inputs[input].type == SMIE_PIN_PARAM);
  }

  //----------

  // modules that only calculate (nothing but a sample: section, like multiply), and only get params:
  // the result is the same for the whole block. so they become params too, and run once per block

  void useParams(const SMIE_Library& ALibrary) {
    bool found = true;
    while (found) {
      found = false;
      std::vector<bool> voices = findVoiceNodes(ALibrary);
      for (size_t i=0; i<nodes.size(); i++) {
        if (nodes[i].is_param || !canUseParams(ALibrary,i,voices)) continue;
        SMIE_Node old = nodes[i];
        nodes[i].box = *findModule(ALibrary,old);
        nodes[i].is_param = true;
        nodes[i].box.block = nodes[i].box.sample;
        nodes[i].box.sample = SMIE_Section();
        for (SMIE_Pin& pin : nodes[i].box.outputs) pin.type = SMIE_PIN_PARAM;
        std::vector<int> order;
        if (sort(ALibrary,&order).empty()) found = true;
        else nodes[i] = old;              // it is in a loop. the signal is what makes that possible
      }
    }
  }

//------------------------------
public: // presets
//------------------------------

  // returns -1 if not found

  int findPreset(const std::string& AName) const {
    for (size_t i=0; i<presets.size(); i++) if (presets[i] == AName) return (int)i;
    return -1;
  }

  // the values are NAN until they are set. returns the number of it

  int addPreset(const std::string& AName) {
    presets.push_back(AName);
    for (SMIE_Knob& knob : knobs) {
      knob.presets.resize(presets.size(),NAN);
      knob.presets.back() = NAN;
    }
    return presets.size() - 1;
  }

  void removePreset(size_t AIndex) {
    if (AIndex >= presets.size()) return;
    presets.erase(presets.begin() + AIndex);
    for (SMIE_Knob& knob : knobs) if (AIndex < knob.presets.size()) knob.presets.erase(knob.presets.begin() + AIndex);
  }

//------------------------------
public: // file
//------------------------------

  // the graph is unchanged if this fails.
  // only checks the text itself. use check() to see if it fits the library,
  // so that a graph with a missing module can still be opened

  std::string parse(const std::string& AFile, const std::string& AText) {
    SMIE_Graph graph;
    std::istringstream stream(AText);
    std::string line;
    bool has_header = false;
    for (int number=1; std::getline(stream,line); number++) {
      SMIE_Strings words;
      if (!SMIE_SplitLine(line,&words)) return SMIE_Error(AFile,number,"missing \"");
      if (words.empty()) continue;
      std::string error;
      if (!has_header) {
        if ((words.size() != 2) || (words[0] != "smie-graph")) error = "this is not a smie graph";
        else {
          float number = 0.0f;
          if (!SMIE_ParseFloat(words[1],&number) || (number < 1.0f) || (number != floorf(number))) error = "this is not a smie graph";
          else if (number > 23.0f) error = "made by a newer version";
        }
        has_header = true;
      }
      else error = graph.parseLine(words);
      if (!error.empty()) return SMIE_Error(AFile,number,error);
    }
    if (!has_header) return SMIE_Error(AFile,1,"the file is empty");
    for (const SMIE_Node& node : graph.nodes) {
      int parent = graph.findNode(node.parent);
      if (node.parent.empty()) continue;
      if ((parent < 0) || !graph.nodes[parent].isContainer()) return AFile + ": " + node.name + " is in '" + node.parent + "', which is not a container";
      if (graph.isInside(node,node.name)) return AFile + ": " + node.name + " is inside itself";
    }
    *this = graph;
    return "";
  }

  //----------

  // the names of the themes that boxes on the front use, each one once

  SMIE_Strings getBoxThemes() const {
    SMIE_Strings result;
    for (const SMIE_FrontText& text : front_texts) {
      if (text.is_box && !text.theme.empty() && (std::find(result.begin(),result.end(),text.theme) == result.end())) result.push_back(text.theme);
    }
    return result;
  }

  //----------

  // 23 = has containers with wires in or out that come from a unit. 22 = has containers with values in or out. 21 = has boxes with pages on the front. 20 = has containers with a picture in or out. 19 = has modules that are shown small. 18 = has knobs that are lists. 17 = has knobs with a range. 16 = has pictures from files on the front. 15 = shows only the main knobs of a module. 14 = has modules with lists of values that are changed. 13 = has modules with another latency than usual. 12 = has presets. 11 = has boxes with a theme on the front. 10 = has knobs or containers with whole numbers, or names for the values. 9 = stops midi it doesn't use. 8 = has sound files. 7 = has containers with a spectrum in or out. 6 = has a theme. 5 = has containers that can be turned off. 4 = has containers that run faster. 3 = has a front. 2 = has containers, or shows knobs. without them, older versions can read it too

  std::string toText() const {
    bool is_new = hasContainers();
    for (const SMIE_Node& node : nodes) if (node.show || node.show_picture) is_new = true;
    bool is_fast = false;
    for (const SMIE_Node& node : nodes) if (node.fast > 1) is_fast = true;
    bool is_switched = false;
    for (const SMIE_Node& node : nodes) if (node.can_switch != SMIE_SWITCH_NONE) is_switched = true;
    bool has_spectrum = false, has_moving = false, has_files = false;
    for (const SMIE_Node& node : nodes) if (!node.files.empty()) has_files = true;
    for (const SMIE_Node& node : nodes) if (node.isContainer() && node.box.hasSpectrum()) has_spectrum = true;
    for (const SMIE_Node& node : nodes) if (node.isContainer() && node.box.hasType(SMIE_PIN_PICTURE)) has_moving = true;
    bool has_tables = false;
    for (const SMIE_Node& node : nodes) if (node.isContainer() && node.box.hasType(SMIE_PIN_VALUES)) has_tables = true;
    bool has_own = false;
    for (const SMIE_Node& node : nodes) for (const SMIE_Pins* pins : { &node.box.inputs, &node.box.outputs }) for (const SMIE_Pin& pin : *pins) if (pin.type >= SMIE_PIN_OWN) has_own = true;
    bool has_latency = false;
    for (const SMIE_Node& node : nodes) if (node.latency >= 0.0f) has_latency = true;
    bool has_lists = false;
    for (const SMIE_Node& node : nodes) if (!node.lists.empty()) has_lists = true;
    bool has_main = false;
    for (const SMIE_Node& node : nodes) if (node.show && node.show_main) has_main = true;
    bool has_pictures = !front_pictures.empty();
    for (const SMIE_Knob& k : knobs) if (!k.picture.empty()) has_pictures = true;
    bool has_range = false;
    for (const SMIE_Knob& k : knobs) if (k.has_range) has_range = true;
    bool has_list = false;                                            // the face. has_lists is for values
    for (const SMIE_Knob& k : knobs) if (k.face == "list") has_list = true;
    for (const SMIE_Node& node : nodes) for (const SMIE_Pin& pin : node.box.inputs) if ((pin.face == "list") && (pin.face != SMIE_GetUsualFace(pin))) has_list = true;
    bool has_small = false;
    for (const SMIE_Node& node : nodes) if (node.is_small) has_small = true;
    bool has_areas = false;
    for (const SMIE_FrontText& text : front_texts) if (text.owns > 0) has_areas = true;
    if (front_width <= 0.0f) has_areas = false;
    bool has_show = false;
    for (const SMIE_Knob& k : knobs) if (!k.show.empty()) has_show = true;
    for (const SMIE_Node& node : nodes) for (const SMIE_Pin& pin : node.box.inputs) if (node.isContainer() && !pin.show.empty()) has_show = true;
    std::string text = std::string("smie-graph ") + (has_own ? "23" : has_tables ? "22" : has_areas ? "21" : has_moving ? "20" : has_small ? "19" : has_list ? "18" : has_range ? "17" : (has_pictures && (front_width > 0.0f)) ? "16" : has_main ? "15" : has_lists ? "14" : has_latency ? "13" : (!presets.empty() || front_presets.used) ? "12" : !getBoxThemes().empty() ? "11" : has_show ? "10" : !info.pass ? "9" : has_files ? "8" : has_spectrum ? "7" : !info.theme.empty() ? "6" : is_switched ? "5" : is_fast ? "4" : (front_width > 0.0f) ? "3" : is_new ? "2" : "1") + "\n\n";
    text += "plugin name        " + SMIE_Quote(info.name) + "\n";
    text += "plugin id          " + SMIE_Quote(info.id) + "\n";
    text += "plugin vendor      " + SMIE_Quote(info.vendor) + "\n";
    text += "plugin url         " + SMIE_Quote(info.url) + "\n";
    text += "plugin version     " + SMIE_Quote(info.version) + "\n";
    text += "plugin description " + SMIE_Quote(info.description) + "\n";
    text += "plugin type        " + info.type + "\n";
    text += "plugin voices      " + std::to_string(info.voices) + "\n";
    text += "plugin mode        " + info.mode + "\n";
    if (!info.pass) text += "plugin pass        no\n";
    if (!info.theme.empty()) text += "plugin theme       " + SMIE_Quote(info.theme) + "\n";
    text += "\n";
    for (const SMIE_Node& n : nodes) {
      text += "node " + n.name + " " + n.module + " " + SMIE_FloatToText(n.xpos) + " " + SMIE_FloatToText(n.ypos) + (n.parent.empty() ? "" : " " + n.parent) + "\n";
      if (n.isContainer()) {
        for (const SMIE_Pin& pin : n.box.inputs) text += "pin " + n.name + " " + SMIE_Module::pinToText(pin,true) + "\n";
        for (const SMIE_Pin& pin : n.box.outputs) text += "pin " + n.name + " " + SMIE_Module::pinToText(pin,false) + "\n";
        if (n.fast > 1) text += "oversample " + n.name + " " + std::to_string(n.fast) + "\n";
        if (n.can_switch != SMIE_SWITCH_NONE) text += "switch " + n.name + ((n.can_switch == SMIE_SWITCH_PASS) ? " pass" : " silent") + "\n";
      }
      if (n.show && (n.show_main || (n.show_picture && n.picture_asked))) text += "show " + n.name + (n.show_main ? " main\n" : " knobs\n") + (n.show_picture ? "show " + n.name + " picture\n" : "");
      else if (n.show || n.show_picture) text += "show " + n.name + ((n.show && n.show_picture) ? "" : n.show ? " knobs" : " picture") + "\n";
      if (n.is_small) text += "show " + n.name + " small\n";
      if (n.latency >= 0.0f) text += "latency " + n.name + " " + SMIE_FloatToText(n.latency) + "\n";
      for (const SMIE_File& f : n.files) text += "file " + n.name + " " + f.name + " " + SMIE_Quote(f.path) + "\n";
      for (const auto& list : n.lists) {
        text += "values " + n.name + " " + list.first;
        for (float value : list.second) text += " " + SMIE_FloatToText(value);
        text += "\n";
      }
      for (const SMIE_Value& v : n.values) text += "set " + n.name + "." + v.pin + " " + SMIE_FloatToText(v.value) + "\n";
    }
    text += "\n";
    for (const SMIE_Wire& w : wires) text += "wire " + w.from_node + "." + w.from_pin + " " + w.to_node + "." + w.to_pin + "\n";
    text += "\n";
    for (const SMIE_Knob& k : knobs) text += "knob " + k.node + "." + k.pin + " " + SMIE_Quote(k.title) + (k.show.empty() ? "" : " show " + SMIE_Quote(k.show)) + (k.has_range ? " range " + SMIE_FloatToText(k.low) + " " + SMIE_FloatToText(k.high) : "") + "\n";
    if (!presets.empty()) text += "\n";
    for (size_t i=0; i<presets.size(); i++) {
      text += "preset " + SMIE_Quote(presets[i]);
      for (const SMIE_Knob& k : knobs) if (!std::isnan(k.getPreset(i))) text += " " + k.node + "." + k.pin + " " + SMIE_FloatToText(k.getPreset(i));
      text += "\n";
    }
    if (front_width <= 0.0f) return text;
    text += "\nfront size " + SMIE_FloatToText(front_width) + " " + SMIE_FloatToText(front_height) + "\n";
    for (const SMIE_FrontPicture& p : front_pictures) text += "front picture " + SMIE_Quote(p.file) + placeToText(p.place) + areaToText(p.place) + "\n";
    for (const SMIE_FrontText& t : front_texts) {
      text += std::string("front ") + (t.is_box ? "box " : "text ") + SMIE_Quote(t.text) + placeToText(t.place) + (!t.is_box ? " " + SMIE_FloatToText(t.size) : t.theme.empty() ? "" : " " + SMIE_Quote(t.theme)) + areaToText(t.place) + "\n";
      if (t.owns <= 0) continue;
      text += "front pages " + std::to_string(t.owns);
      for (const std::string& tab : t.tabs) text += " " + SMIE_Quote(tab);
      text += "\n";
    }
    for (const SMIE_Node& n : nodes) if (n.front.used) text += "front view " + n.name + placeToText(n.front) + areaToText(n.front) + "\n";
    for (const SMIE_Knob& k : knobs) if (k.front.used) text += "front knob " + k.node + "." + k.pin + placeToText(k.front) + (k.face.empty() ? "" : " " + k.face) + areaToText(k.front) + "\n";
    for (const SMIE_Knob& k : knobs) {
      if (k.front.used && !k.picture.empty()) text += "front knob_picture " + k.node + "." + k.pin + " " + SMIE_Quote(k.picture) + " " + std::to_string(k.frames) + (k.bare ? " bare" : "") + "\n";
    }
    if (front_presets.used) text += "front presets" + placeToText(front_presets) + areaToText(front_presets) + "\n";
    return text;
  }

//------------------------------
private:
//------------------------------

  SMIE_VoiceType getVoiceType(const SMIE_Library& ALibrary, size_t ANode) const {
    const SMIE_Module* module = findModule(ALibrary,nodes[ANode]);
    return module ? module->voices : SMIE_VOICES_NONE;
  }

  //----------

  bool canUseParams(const SMIE_Library& ALibrary, size_t ANode, const std::vector<bool>& AVoiceNodes) const {
    const SMIE_Module* module = findModule(ALibrary,nodes[ANode]);
    if (!module || !module->isOnlyMath()) return false;
    bool has_wire = false;
    for (const SMIE_Wire& wire : wires) {
      if (wire.to_node == nodes[ANode].name) {
        int from = findNode(wire.from_node);
        const SMIE_Module* source = (from >= 0) ? findModule(ALibrary,nodes[from]) : nullptr;
        int pin = source ? SMIE_Module::findPin(source->outputs,wire.from_pin) : -1;
        if ((pin < 0) || (source->outputs[pin].type != SMIE_PIN_PARAM)) return false;
        has_wire = true;
      }
      if (wire.from_node == nodes[ANode].name) {
        int to = findNode(wire.to_node);
        if ((to >= 0) && AVoiceNodes[ANode] && !AVoiceNodes[to]) return false;    // only signals can be mixed
      }
    }
    return has_wire;
  }

  //----------

  // loops, and voices that are mixed too late

  std::string checkOrder(const SMIE_Library& ALibrary) const {
    std::vector<int> order;
    if (hasContainers()) {
      SMIE_Graph flat;
      std::string error = flatten(&flat);
      if (error.empty()) error = flat.sort(ALibrary,&order);
      return error.empty() ? flat.checkVoices(ALibrary) : error;
    }
    std::string error = sort(ALibrary,&order);
    return error.empty() ? checkVoices(ALibrary) : error;
  }

  //----------

  static std::string areaToText(const SMIE_FrontPlace& APlace) { return (APlace.area > 0) ? " in " + std::to_string(APlace.area) + " " + std::to_string(APlace.page + 1) : ""; }

  static std::string placeToText(const SMIE_FrontPlace& APlace) {
    std::string text;
    for (float value : { APlace.x, APlace.y, APlace.w, APlace.h }) text += " " + SMIE_FloatToText(value);
    return text;
  }

  //----------

  // front size <w> <h>
  // front box "text" <x> <y> <w> <h> [<theme>]
  // front text "text" <x> <y> <w> <h> [<size of the letters>]
  // front view <node> <x> <y> <w> <h>
  // front picture "file" <x> <y> <w> <h>
  // front pages <number> ["name of the first" ..]      the box in the line above has pages, or only scrolls if there are no names
  // and at the end of the others: in <number> <page>
  // preset "<name>" <node>.<pin> <value> ...
  // after the knobs

  std::string parsePreset(const SMIE_Strings& AWords) {
    if ((AWords.size() < 2) || (AWords.size() % 2 != 0)) return "expected: preset \"name\" <node>.<pin> <value>, and more of them";
    if (AWords[1].empty()) return "the preset has no name";
    if (findPreset(AWords[1]) >= 0) return "there is already a preset called '" + AWords[1] + "'";
    addPreset(AWords[1]);
    for (size_t i=2; i<AWords.size(); i+=2) {
      bool found = false;
      float value = 0.0f;
      if (!SMIE_ParseFloat(AWords[i+1],&value)) return "'" + AWords[i+1] + "' is not a number";
      for (SMIE_Knob& knob : knobs) {
        if (knob.node + "." + knob.pin != AWords[i]) continue;
        knob.presets.back() = value;
        found = true;
      }
      if (!found) return "there is no knob for '" + AWords[i] + "'";
    }
    return "";
  }

  //----------

  // front knob <node>.<pin> <x> <y> <w> <h> [<face>]
  // front knob_picture <node>.<pin> "file" <frames, or 0> [bare]

  // far enough for everybody. a place from a damaged file can be anywhere, and then the wires take forever to draw

  static float limitPlace(float APlace) { return fminf(fmaxf(APlace,-100000.0f),100000.0f); }

  static bool parseCount(const std::string& AText, int AMost, int* ACount) {
    float number = 0.0f;
    if (!SMIE_ParseFloat(AText,&number) || !(number >= 1.0f) || !(number <= (float)AMost) || (number != floorf(number))) return false;
    *ACount = (int)number;
    return true;
  }

  std::string parsePages(const SMIE_Strings& AWords) {
    int owns = 0;
    if ((AWords.size() < 3) || (AWords.size() > 35) || !parseCount(AWords[2],10000,&owns)) return "expected: front pages <number> \"name\" \"name\", at most 32";
    if (front_texts.empty() || !front_texts.back().is_box) return "'front pages' must come after the box";
    for (const SMIE_FrontText& text : front_texts) if (text.owns == owns) return "there is already a box with the number " + AWords[2];
    front_texts.back().owns = owns;
    front_texts.back().tabs.assign(AWords.begin() + 3,AWords.end());
    return "";
  }

  std::string parseFront(const SMIE_Strings& AAll) {
    SMIE_Strings AWords = AAll;
    int area = 0, page = 0;
    if ((AAll.size() >= 9) && (AAll[AAll.size() - 3] == "in")) {
      if (!parseCount(AAll[AAll.size() - 2],10000,&area) || !parseCount(AAll.back(),32,&page)) return "expected: in <number of the box> <page>";
      AWords.resize(AAll.size() - 3);
    }
    const std::string what = (AWords.size() > 1) ? AWords[1] : "";
    if (what == "size") {
      float w = 0.0f, h = 0.0f;
      if ((AWords.size() != 4) || !SMIE_ParseFloat(AWords[2],&w) || !SMIE_ParseFloat(AWords[3],&h)) return "expected: front size <width> <height>";
      if ((w < 50.0f) || (w > 4000.0f) || (h < 50.0f) || (h > 4000.0f)) return "the size of the front must be from 50 to 4000";
      front_width = w;
      front_height = h;
      return "";
    }
    if ((what != "box") && (what != "text") && (what != "view") && (what != "knob") && (what != "presets") && (what != "picture") && (what != "knob_picture") && (what != "pages")) return "expected: front size, box, text, view, knob, picture, knob_picture, presets or pages";
    if (front_width <= 0.0f) return "'front size' must come first";
    if (what == "knob_picture") return parseKnobPicture(AWords);
    if (what == "pages") return parsePages(AWords);
    bool has_more = (what != "view") && (what != "picture");
    size_t first = (what == "presets") ? 2 : 3;                 // they have no name
    if ((what == "presets") && (AWords.size() != 6)) return "expected: front presets <x> <y> <width> <height>";
    if ((first == 3) && ((AWords.size() < 7) || (AWords.size() > (has_more ? 8 : 7)))) return "expected: front " + what + " <name> <x> <y> <width> <height>";
    SMIE_FrontPlace place;
    place.used = true;
    place.area = area;
    place.page = std::max(page - 1,0);
    float* values[] = { &place.x, &place.y, &place.w, &place.h };
    for (int i=0; i<4; i++) if (!SMIE_ParseFloat(AWords[first + i],values[i])) return "'" + AWords[first + i] + "' is not a number";
    if ((place.w <= 0.0f) || (place.h <= 0.0f)) return "the size must be more than 0";
    for (float* value : values) *value = limitPlace(*value);
    if (what == "presets") { front_presets = place; return ""; }
    if (what == "picture") {
      if (AWords[2].empty()) return "the picture has no file";
      front_pictures.push_back({ AWords[2], place });
      return "";
    }
    if ((what == "box") || (what == "text")) {
      SMIE_FrontText text = { what == "box", AWords[2], place, 14.0f, "" };
      if (text.is_box && (AWords.size() == 8)) text.theme = AWords[7];
      if (!text.is_box && (AWords.size() == 8) && (!SMIE_ParseFloat(AWords[7],&text.size) || (text.size < 4.0f) || (text.size > 200.0f))) return "the letters can be from 4 to 200";
      front_texts.push_back(text);
      return "";
    }
    if (what == "view") {
      int index = findNode(AWords[2]);
      if (index < 0) return "nothing is called '" + AWords[2] + "'";
      nodes[index].front = place;
      return "";
    }
    for (SMIE_Knob& knob : knobs) {
      if (knob.node + "." + knob.pin != AWords[2]) continue;
      std::string face = (AWords.size() == 8) ? AWords[7] : "";
      if (!face.empty() && (face != "knob") && (face != "slider") && (face != "number") && (face != "switch") && (face != "button") && (face != "list")) return "the face is knob, slider, number, switch, button or list";
      knob.front = place;
      knob.face = face;
      return "";
    }
    return "there is no knob for '" + AWords[2] + "'";
  }

  std::string parseKnobPicture(const SMIE_Strings& AWords) {
    float frames = 0.0f;
    bool bare = (AWords.size() == 6) && (AWords[5] == "bare");
    if (((AWords.size() != 5) && !bare) || AWords[3].empty()) return "expected: front knob_picture <node>.<pin> \"file\" <frames> [bare]";
    if (!SMIE_ParseFloat(AWords[4],&frames) || !(frames >= 0.0f) || !(frames <= 10000.0f) || (frames != floorf(frames))) return "a picture has from 1 to 10000 frames, or 0 when its shape says it";
    for (SMIE_Knob& knob : knobs) {
      if (knob.node + "." + knob.pin != AWords[2]) continue;
      knob.picture = AWords[3];
      knob.frames = (int)frames;
      knob.bare = bare;
      return "";
    }
    return "there is no knob for '" + AWords[2] + "'";
  }

  //----------

  static bool splitPin(const std::string& AText, std::string* ANode, std::string* APin) {
    size_t dot = AText.find('.');
    if (dot == std::string::npos) return false;
    *ANode = AText.substr(0,dot);
    *APin  = AText.substr(dot+1);
    return SMIE_IsName(*ANode) && SMIE_IsName(*APin);
  }

  //----------

  std::string parseLine(const SMIE_Strings& AWords) {
    const std::string& key = AWords[0];
    if (key == "plugin") {
      if (AWords.size() != 3) return "expected: plugin <what> \"text\"";
      const std::string& what = AWords[1];
      const std::string& text = AWords[2];
      if      (what == "name")        info.name = text;
      else if (what == "id")          info.id = text;
      else if (what == "vendor")      info.vendor = text;
      else if (what == "url")         info.url = text;
      else if (what == "version")     info.version = text;
      else if (what == "description") info.description = text;
      else if (what == "theme")       info.theme = text;
      else if (what == "pass") {
        if ((text != "yes") && (text != "no")) return "pass is yes or no";
        info.pass = (text == "yes");
      }
      else if (what == "type") {
        if ((text != "effect") && (text != "generator")) return "type is effect or generator";
        info.type = text;
      }
      else if (what == "mode") {
        if ((text != "poly") && (text != "mono") && (text != "legato")) return "mode is poly, mono or legato";
        info.mode = text;
      }
      else if (what == "voices") {
        float value = 0.0f;
        if (!SMIE_ParseFloat(text,&value) || (value < 1.0f) || (value > SMIE_MAX_VOICES)) return "voices is a number from 1 to " + std::to_string(SMIE_MAX_VOICES);
        info.voices = (int)value;
      }
      else return "unknown word '" + what + "'";
      return "";
    }
    if (key == "node") {
      float x = 0.0f;
      float y = 0.0f;
      if ((AWords.size() < 5) || (AWords.size() > 6) || !SMIE_ParseFloat(AWords[3],&x) || !SMIE_ParseFloat(AWords[4],&y)) return "expected: node <name> <module> <x> <y> [<container>]";
      std::string error = addNode(AWords[1],AWords[2],limitPlace(x),limitPlace(y));
      if (error.empty() && (AWords.size() == 6)) nodes.back().parent = AWords[5];
      return error;
    }
    if (key == "pin") {
      int index = (AWords.size() > 2) ? findNode(AWords[1]) : -1;
      if ((index < 0) || !nodes[index].isContainer()) return "expected: pin <container> in|out signal|param <name>";
      if ((AWords[2] != "in") && (AWords[2] != "out")) return "expected in or out, not '" + AWords[2] + "'";
      return nodes[index].box.parsePin(SMIE_Strings(AWords.begin() + 2,AWords.end()));
    }
    if (key == "switch") {
      int index = (AWords.size() == 3) ? findNode(AWords[1]) : -1;
      if ((index < 0) || !nodes[index].isContainer() || ((AWords[2] != "silent") && (AWords[2] != "pass"))) return "expected: switch <container> <silent or pass>";
      nodes[index].can_switch = (AWords[2] == "pass") ? SMIE_SWITCH_PASS : SMIE_SWITCH_SILENT;
      return "";
    }
    if (key == "oversample") {
      int index = (AWords.size() == 3) ? findNode(AWords[1]) : -1;
      if ((index < 0) || !nodes[index].isContainer()) return "expected: oversample <container> <2, 4 or 8>";
      if ((AWords[2] != "1") && (AWords[2] != "2") && (AWords[2] != "4") && (AWords[2] != "8")) return "a container can run 2, 4 or 8 times as fast, not " + AWords[2];
      nodes[index].fast = AWords[2][0] - '0';
      return "";
    }
    if (key == "latency") {
      int index = (AWords.size() == 3) ? findNode(AWords[1]) : -1;
      if ((index < 0) || !SMIE_ParseFloat(AWords[2],&nodes[index].latency) || !(nodes[index].latency >= 0.0f)) return "expected: latency <node> <seconds>";
      return "";
    }
    if (key == "values") {
      int index = (AWords.size() > 3) ? findNode(AWords[1]) : -1;
      if ((index < 0) || (AWords.size() > 3 + 1024)) return "expected: values <node> <name> <numbers>";
      std::vector<float> values(AWords.size() - 3);
      for (size_t i=0; i<values.size(); i++) if (!SMIE_ParseFloat(AWords[i + 3],&values[i]) || !std::isfinite(values[i])) return "'" + AWords[i + 3] + "' is not a number";
      nodes[index].lists[AWords[2]] = values;
      return "";
    }
    if (key == "show") {
      int index = ((AWords.size() == 2) || (AWords.size() == 3)) ? findNode(AWords[1]) : -1;
      std::string what = (AWords.size() == 3) ? AWords[2] : "";
      if ((index < 0) || ((what != "") && (what != "knobs") && (what != "main") && (what != "picture") && (what != "small"))) return "expected: show <node>, and maybe knobs, main, picture or small after it";
      if (what == "small") { nodes[index].is_small = true; return ""; }
      nodes[index].show         |= (what != "picture");
      nodes[index].show_main    |= (what == "main");
      nodes[index].show_picture |= ((what == "") || (what == "picture"));
      nodes[index].picture_asked |= (what == "picture");
      return "";
    }
    if (key == "file") {
      int index = (AWords.size() == 4) ? findNode(AWords[1]) : -1;
      if ((index < 0) || AWords[3].empty()) return "expected: file <node> <name> \"path\"";
      nodes[index].setFile(AWords[2],AWords[3]);
      return "";
    }
    if (key == "set") {
      std::string node, pin;
      float value = 0.0f;
      if ((AWords.size() != 3) || !splitPin(AWords[1],&node,&pin) || !SMIE_ParseFloat(AWords[2],&value)) return "expected: set <node>.<pin> <value>";
      int index = findNode(node);
      if (index < 0) return "nothing is called '" + node + "'";
      setValue(index,pin,value);
      return "";
    }
    if (key == "wire") {
      SMIE_Wire wire;
      if ((AWords.size() != 3) || !splitPin(AWords[1],&wire.from_node,&wire.from_pin) || !splitPin(AWords[2],&wire.to_node,&wire.to_pin)) return "expected: wire <node>.<output> <node>.<input>";
      if (findInputWire(wire.to_node,wire.to_pin)) return "there is already a wire to " + AWords[2];
      wires.push_back(wire);
      return "";
    }
    if (key == "knob") {
      SMIE_Knob knob;
      if ((AWords.size() < 3) || !splitPin(AWords[1],&knob.node,&knob.pin)) return "expected: knob <node>.<pin> \"title\", and maybe show and how, or range and two numbers, after it";
      knob.title = AWords[2];
      size_t i = 3;
      while (i < AWords.size()) {
        if ((AWords[i] == "show") && (i + 1 < AWords.size())) {
          if (!SMIE_IsShow(AWords[i+1])) return SMIE_SHOW_ERROR;
          knob.show = AWords[i+1];
          i += 2;
        }
        else if ((AWords[i] == "range") && (i + 2 < AWords.size())) {
          knob.has_range = true;
          if (!SMIE_ParseFloat(AWords[i+1],&knob.low) || !SMIE_ParseFloat(AWords[i+2],&knob.high) || !(knob.low < knob.high)) return "the range of a knob is two numbers, and the last must be the highest";
          i += 3;
        }
        else return "after the title of a knob there can be show and how, or range and two numbers, not '" + AWords[i] + "'";
      }
      knobs.push_back(knob);
      return "";
    }
    if (key == "preset") return parsePreset(AWords);
    if (key == "front") return parseFront(AWords);
    return "unknown word '" + key + "'";
  }

  //----------

  std::string checkWire(const SMIE_Library& ALibrary, const SMIE_Wire& AWire) const {
    std::string where = "wire " + AWire.from_node + "." + AWire.from_pin + " " + AWire.to_node + "." + AWire.to_pin + ": ";
    int from = findNode(AWire.from_node);
    int to   = findNode(AWire.to_node);
    if (from < 0) return where + "nothing is called '" + AWire.from_node + "'";
    if (to < 0)   return where + "nothing is called '" + AWire.to_node + "'";
    const SMIE_Module* a = findModule(ALibrary,nodes[from]);
    const SMIE_Module* b = findModule(ALibrary,nodes[to]);
    if (!a || !b) return where + "missing module";

    // an input of a container is something to connect from, when seen from the inside. and the other way around

    bool from_inside = nodes[from].isContainer() && (SMIE_Module::findPin(a->inputs,AWire.from_pin) >= 0);
    bool to_inside   = nodes[to].isContainer() && (SMIE_Module::findPin(b->outputs,AWire.to_pin) >= 0);
    const SMIE_Pins& outputs = from_inside ? a->inputs : a->outputs;
    const SMIE_Pins& inputs  = to_inside ? b->outputs : b->inputs;
    int output = SMIE_Module::findPin(outputs,AWire.from_pin);
    int input  = SMIE_Module::findPin(inputs,AWire.to_pin);
    if (output < 0) return where + "'" + a->name + "' has no output called '" + AWire.from_pin + "'";
    if (input < 0)  return where + "'" + b->name + "' has no input called '" + AWire.to_pin + "'";
    std::string from_scope = from_inside ? AWire.from_node : nodes[from].parent;
    std::string to_scope   = to_inside ? AWire.to_node : nodes[to].parent;
    if (from_scope != to_scope) return where + "they are not in the same container";
    if (!SMIE_CanConnect(outputs[output].type,inputs[input].type)) {
      const SMIE_PinTypeInfo& from_type = SMIE_GetPinType(outputs[output].type);
      const SMIE_PinTypeInfo& to_type = SMIE_GetPinType(inputs[input].type);
      if (from_type.unit && to_type.unit) return where + "this wants " + to_type.one + ", and that is " + from_type.one;
      return where + (from_type.unit ? from_type.other : to_type.wants);
    }
    return "";
  }

};

//----------------------------------------------------------------------
#endif
