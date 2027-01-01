#ifndef smie_drop_included
#define smie_drop_included
//----------------------------------------------------------------------

/*
  a module that is dropped on something in the graph:

    on a module    takes its place. the wires, values, files and knobs that fit come along
    on a wire      goes in between
    on a pin       is connected to it. an input that has a wire keeps it: the module goes in between, if it can

  the module is in the graph already when this is called, without any wires. no gui code here.

  which pin? the same name first ("left" and "left_out" are the same), then the first one for ordinary sound.
  a gate is never put in where sound should be, and the other way around.
  left and right follow each other, when both sides have them
*/

#include "graph/smie_graph.h"

//----------------------------------------------------------------------

enum SMIE_DropType { SMIE_DROP_NOTHING, SMIE_DROP_MODULE, SMIE_DROP_WIRE, SMIE_DROP_PIN };

struct SMIE_DropPlace {
  SMIE_DropType type      = SMIE_DROP_NOTHING;
  std::string   node      = "";       // a module, or the one with the pin
  std::string   pin       = "";
  bool          is_input  = false;    // the pin is where a wire ends, as seen from the container that is open
  SMIE_Wire     wire      = {};

  bool operator == (const SMIE_DropPlace& AOther) const {
    return (type == AOther.type) && (node == AOther.node) && (pin == AOther.pin) && (is_input == AOther.is_input) &&
      (wire.from_node == AOther.wire.from_node) && (wire.from_pin == AOther.wire.from_pin) && (wire.to_node == AOther.wire.to_node) && (wire.to_pin == AOther.wire.to_pin);
  }
};

struct SMIE_DropResult {
  std::string       error = "";       // empty = it can be done
  std::string       name  = "";       // of the module. it can get the name of the one it replaces
  SMIE_Strings      lost  = {};       // what there was no place for: pins, and "knob ..."
  bool              between = false;  // it went in the middle of a wire
};

//----------------------------------------------------------------------

class SMIE_Drop {

private:

  SMIE_Graph*         MGraph    = nullptr;
  const SMIE_Library* MLibrary  = nullptr;
  std::string         MName     = "";
  SMIE_DropResult     MResult   = {};

public:

  static SMIE_DropResult use(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AName, const SMIE_DropPlace& APlace) {
    SMIE_Drop drop;
    drop.MGraph = AGraph;
    drop.MLibrary = &ALibrary;
    drop.MName = AName;
    const SMIE_Graph before = *AGraph;
    std::string error;
    if (!drop.getModule(AName)) error = "the module is missing";
    else if (APlace.type == SMIE_DROP_MODULE) error = drop.replace(APlace.node);
    else if (APlace.type == SMIE_DROP_WIRE) error = drop.between(APlace.wire);
    else if (APlace.type == SMIE_DROP_PIN) error = drop.onPin(APlace);
    if (error.empty()) AGraph->followChoices(before);
    drop.MResult.error = error;
    drop.MResult.name = drop.MName;
    return drop.MResult;
  }

  // a wire that is let go on a module, and not on a pin. AWire: the end that is empty is the one to find. returns the name of the pin, or nothing

  static std::string findPin(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& AName, const SMIE_Wire& AWire) {
    SMIE_Drop drop;
    SMIE_Graph graph = AGraph;
    drop.MGraph = &graph;
    drop.MLibrary = &ALibrary;
    drop.MName = AName;
    const SMIE_Module* module = drop.getModule(AName);
    bool to_input = AWire.to_node.empty();
    const std::string& other = to_input ? AWire.from_node : AWire.to_node;
    SMIE_Pin pin;
    if (module && AGraph.isThru(AName)) return (other == AName) ? "" : to_input ? "in" : "out";
    if (!module || (other == AName) || !drop.getPin(other,to_input ? AWire.from_pin : AWire.to_pin,!to_input,&pin)) return "";
    if (!to_input) {
      int output = drop.chooseOutput(*module,pin);
      return (output >= 0) ? module->outputs[output].name : "";
    }
    SMIE_Strings used;                                       // a free one is better
    for (const SMIE_Pin& input : module->inputs) if (graph.findInputWire(AName,input.name) || drop.isKnob(AName,input.name)) used.push_back(input.name);
    int input = findSame(module->inputs,pin,used);
    if ((input < 0) && !isControl(pin.name)) input = findPlain(module->inputs,pin,used);
    for (int step=0; (step<2) && (input < 0) && !isControl(pin.name); step++) {          // like mod on a filter, and then the params
      for (size_t i=module->inputs.size(); i-- > 0; ) {
        const SMIE_Pin& other = module->inputs[i];
        if (((other.type == SMIE_PIN_PARAM) == (step == 1)) && fits(other,pin) && !isControl(other.name) && !has(used,other.name)) input = (int)i;
      }
    }
    if (input < 0) input = drop.chooseInput(*module,pin,graph.nodes[graph.findNode(other)].module,true);
    return (input >= 0) ? module->inputs[input].name : "";
  }

  // for a module that is put in a container that chooses. see smie_choice.h. -1 if nothing fits

  static int findInput(const SMIE_Module& AModule, const SMIE_Pin& ASource) {
    int pin = findSame(AModule.inputs,ASource);
    return ((pin < 0) && isPlain(ASource.name)) ? findPlain(AModule.inputs,ASource) : pin;
  }

  static int findOutput(const SMIE_Module& AModule, const SMIE_Pin& ATarget) { return SMIE_Drop().chooseOutput(AModule,ATarget); }

  static bool isForNotes(const std::string& AName) { return (AName == "gate") || (AName == "freq") || (AName == "velocity"); }
  static bool isForSound(const SMIE_Pin& APin) { return (APin.type != SMIE_PIN_PARAM) && isPlain(APin.name); }

  static bool isKnob(const SMIE_Graph& AGraph, const std::string& ANode, const std::string& APin) {
    for (const SMIE_Knob& knob : AGraph.knobs) if ((knob.node == ANode) && (knob.pin == APin)) return true;
    return false;
  }

//------------------------------
public: // the names of pins
//------------------------------

  // what a pin is, without the small differences between modules

  static std::string base(const std::string& AName) {
    if (AName == "left_out") return "left";
    if (AName == "right_out") return "right";
    if (AName == "cutoff") return "freq";
    return AName;
  }

  static bool isSide(const std::string& AName) { return (base(AName) == "left") || (base(AName) == "right"); }

  // ordinary sound, or a number in a calculation

  static bool isPlain(const std::string& AName) {
    static const SMIE_Strings names = { "in", "out", "left", "right", "a", "b", "x", "tone" };
    return std::find(names.begin(),names.end(),base(AName)) != names.end();
  }

  // these only go to a pin with the same name

  static bool isControl(const std::string& AName) {
    static const SMIE_Strings names = { "gate", "sure", "freq", "velocity", "pressure", "timbre", "phase", "step", "wrap", "tempo", "speed", "clock", "breath" };
    std::string name = AName;
    while (!name.empty() && SMIE_IsDigit(name.back())) name.pop_back();
    return std::find(names.begin(),names.end(),name) != names.end();
  }

//------------------------------
private: // pins
//------------------------------

  static bool fits(const SMIE_Pin& A, const SMIE_Pin& B) { return SMIE_CanConnect(A.type,B.type); }

  static int findSame(const SMIE_Pins& APins, const SMIE_Pin& APin, const SMIE_Strings& AUsed={}) {
    for (int step=0; step<2; step++) {
      for (size_t i=0; i<APins.size(); i++) {
        bool same = (step == 0) ? (APins[i].name == APin.name) : (base(APins[i].name) == base(APin.name));
        if (same && fits(APins[i],APin) && !has(AUsed,APins[i].name)) return (int)i;
      }
    }
    return -1;
  }

  static int findPlain(const SMIE_Pins& APins, const SMIE_Pin& APin, const SMIE_Strings& AUsed={}) {
    for (size_t i=0; i<APins.size(); i++) if (isPlain(APins[i].name) && fits(APins[i],APin) && !has(AUsed,APins[i].name)) return (int)i;
    return -1;
  }

  static bool has(const SMIE_Strings& AList, const std::string& AName) { return std::find(AList.begin(),AList.end(),AName) != AList.end(); }

  //----------

  // where sound or a signal goes in. AMust: any pin is better than none

  int chooseInput(const SMIE_Module& AModule, const SMIE_Pin& ASource, const std::string& ASourceModule, bool AMust) const {
    bool is_phase = (ASource.name == "phase") || ((ASourceModule.compare(0,6,"phase_") == 0) && (ASource.name == "out"));
    if (is_phase) {
      int phase = SMIE_Module::findPin(AModule.inputs,"phase");
      if (phase >= 0) return phase;
    }
    int pin = findSame(AModule.inputs,ASource);
    if ((pin < 0) && (AMust || !isControl(ASource.name))) pin = findPlain(AModule.inputs,ASource);
    if ((pin < 0) && AMust) {
      for (size_t i=AModule.inputs.size(); i-- > 0; ) if (fits(AModule.inputs[i],ASource)) pin = (int)i;
      for (size_t i=AModule.inputs.size(); i-- > 0; ) if (fits(AModule.inputs[i],ASource) && (AModule.inputs[i].type == ASource.type)) pin = (int)i;
    }
    return pin;
  }

  int chooseOutput(const SMIE_Module& AModule, const SMIE_Pin& ATarget) const {
    int pin = findSame(AModule.outputs,ATarget);
    if (pin < 0) pin = findPlain(AModule.outputs,ATarget);
    for (size_t i=0; (pin < 0) && (i<AModule.outputs.size()); i++) if (fits(AModule.outputs[i],ATarget)) pin = (int)i;
    return pin;
  }

  //----------

  const SMIE_Module* getModule(const std::string& ANode) const {
    int node = MGraph->findNode(ANode);
    return (node >= 0) ? SMIE_Graph::findModule(*MLibrary,MGraph->nodes[node]) : nullptr;
  }

  // the pin at one end of a wire. a container's own pins are the other way around on the inside

  bool getPin(const std::string& ANode, const std::string& APin, bool AIsInput, SMIE_Pin* AResult) const {
    const SMIE_Module* module = getModule(ANode);
    if (!module) return false;
    bool inside = (MGraph->nodes[MGraph->findNode(ANode)].isContainer()) && (MGraph->nodes[MGraph->findNode(MName)].parent == ANode);
    const SMIE_Pins& pins = (AIsInput != inside) ? module->inputs : module->outputs;
    int index = SMIE_Module::findPin(pins,APin);
    if (index < 0) return false;
    *AResult = pins[index];
    return true;
  }

  // left for right, and right for left. empty if there isn't one

  static std::string getOtherSide(const SMIE_Pins& APins, const std::string& AName) {
    if (!isSide(AName)) return "";
    std::string other = (base(AName) == "left") ? "right" : "left";
    for (const SMIE_Pin& pin : APins) if ((base(pin.name) == other) && ((pin.name.size() > 5) == (AName.size() > 5))) return pin.name;
    return "";
  }

  // all the pins on that side of a module, or of the container we are inside

  const SMIE_Pins& getPins(const std::string& ANode, bool AIsInput) const {
    const SMIE_Module* module = getModule(ANode);
    bool inside = (MGraph->nodes[MGraph->findNode(MName)].parent == ANode);
    return (AIsInput != inside) ? module->inputs : module->outputs;
  }

  bool connect(const std::string& AFrom, const std::string& AFromPin, const std::string& ATo, const std::string& AToPin, std::string* AError=nullptr) {
    std::string error = MGraph->connect(*MLibrary,{ AFrom, AFromPin, ATo, AToPin });
    if (AError) *AError = error;
    return error.empty();
  }

  bool isKnob(const std::string& ANode, const std::string& APin) const { return isKnob(*MGraph,ANode,APin); }

//------------------------------
private: // between
//------------------------------

  std::string between(const SMIE_Wire& AWire) {
    const SMIE_Module* module = getModule(MName);
    SMIE_Pin source, target;
    if (!getPin(AWire.from_node,AWire.from_pin,false,&source) || !getPin(AWire.to_node,AWire.to_pin,true,&target)) return "the wire is gone";
    int input = chooseInput(*module,source,MGraph->nodes[MGraph->findNode(AWire.from_node)].module,false);
    int output = chooseOutput(*module,target);
    if (input < 0) return "no pin for " + source.name + " in " + module->name;
    if (output < 0) return module->name + " has nothing to connect to " + target.name;

    // the other side of a stereo wire, if both go to the same module

    const SMIE_Wire* second = nullptr;
    std::string other = getOtherSide(getPins(AWire.to_node,true),target.name);
    if (!other.empty()) for (const SMIE_Wire& wire : MGraph->wires) if ((wire.to_node == AWire.to_node) && (wire.to_pin == other) && (!second || isSameSource(wire,AWire,false))) second = &wire;
    if (second && !isSameSource(*second,AWire,false)) second = nullptr;
    std::string other_in = getOtherSide(module->inputs,module->inputs[input].name);
    std::string other_out = getOtherSide(module->outputs,module->outputs[output].name);
    bool is_same = second && isSameSource(*second,AWire,true);
    if (second && !is_same && (other_in.empty() || other_out.empty())) second = nullptr;       // a module for one of them only
    SMIE_Wire pair = second ? *second : SMIE_Wire();

    if (MGraph->isChosenPin(AWire.to_node,AWire.to_pin)) {       // then it takes the place of the one before it
      takeChoice(AWire.from_node);
      for (size_t i=MGraph->wires.size(); i-- > 0; ) if (((MGraph->wires[i].from_node == AWire.from_node) || (second && (MGraph->wires[i].from_node == pair.from_node))) && (MGraph->wires[i].to_node == AWire.to_node)) MGraph->wires.erase(MGraph->wires.begin() + i);
    }

    std::string error;
    std::string in = module->inputs[input].name, out = module->outputs[output].name;
    if (!connect(AWire.from_node,AWire.from_pin,MName,in,&error)) return error;
    if (second && !is_same && !connect(pair.from_node,pair.from_pin,MName,other_in,&error)) return error;
    if (!connect(MName,out,AWire.to_node,AWire.to_pin,&error)) return error;
    if (second && !connect(MName,other_out.empty() ? out : other_out,pair.to_node,pair.to_pin,&error)) return error;
    MResult.between = true;
    return "";
  }

  // do they come from the same module, or the same pin on it? there can be loose pins on the way

  bool isSameSource(const SMIE_Wire& A, const SMIE_Wire& B, bool AIsPin) const {
    const SMIE_Wire* a = MGraph->findSource(A);
    const SMIE_Wire* b = MGraph->findSource(B);
    if (!a || !b) return (A.from_node == B.from_node);
    return (a->from_node == b->from_node) && (!AIsPin || (a->from_pin == b->from_pin));
  }

//------------------------------
private: // on a pin
//------------------------------

  std::string onPin(const SMIE_DropPlace& APlace) {
    const SMIE_Module* module = getModule(MName);
    SMIE_Pin pin;
    if (!getPin(APlace.node,APlace.pin,APlace.is_input,&pin)) return "the pin is gone";
    std::string error;
    if (!APlace.is_input) {
      int input = chooseInput(*module,pin,MGraph->nodes[MGraph->findNode(APlace.node)].module,true);
      if (input < 0) return "no pin for " + pin.name + " in " + module->name;
      if (!connect(APlace.node,APlace.pin,MName,module->inputs[input].name,&error)) return error;
      std::string from = getOtherSide(getPins(APlace.node,false),pin.name);
      std::string to = getOtherSide(module->inputs,module->inputs[input].name);
      if (!from.empty() && !to.empty()) connect(APlace.node,from,MName,to);
      return "";
    }
    int output = chooseOutput(*module,pin);
    if (isKnob(APlace.node,APlace.pin) && ((output < 0) || !module->outputs[output].moves)) return "this is a knob on the plugin. remove the knob first";
    if (output < 0) return module->name + " has nothing to connect to " + pin.name;
    const SMIE_Wire* old = MGraph->isChosenPin(APlace.node,APlace.pin) ? nullptr : MGraph->findInputWire(APlace.node,APlace.pin);     // there is room for one more
    if (old) {
      SMIE_Graph before = *MGraph;
      SMIE_Wire wire = *old;
      if (between(wire).empty()) return "";
      *MGraph = before;
      module = getModule(MName);
    }
    bool has_old = old;
    std::string out = module->outputs[output].name;
    if (!connect(MName,out,APlace.node,APlace.pin,&error)) return error;
    std::string from = getOtherSide(module->outputs,out);
    std::string to = getOtherSide(getPins(APlace.node,true),pin.name);
    if (has_old || from.empty() || to.empty() || (MGraph->findInputWire(APlace.node,to) && !MGraph->isChosenPin(APlace.node,to)) || isKnob(APlace.node,to)) return "";
    connect(MName,from,APlace.node,to);
    return "";
  }

//------------------------------
private: // instead of another one
//------------------------------

  std::string replace(const std::string& AOld) {
    int index = MGraph->findNode(AOld);
    if ((index < 0) || (AOld == MName)) return "there is nothing to replace";
    const SMIE_Node old = MGraph->nodes[index];
    const SMIE_Module* old_module = getModule(AOld);
    const SMIE_Module before = old_module ? *old_module : SMIE_Module();
    std::vector<SMIE_Wire> inputs, outputs;                  // only the ones on the outside, if it is a container
    for (const SMIE_Wire& wire : MGraph->wires) {
      if (MGraph->getScope(wire) == AOld) continue;
      if ((wire.to_node == AOld) && (wire.from_node != AOld)) inputs.push_back(wire);
      if ((wire.from_node == AOld) && (wire.to_node != AOld)) outputs.push_back(wire);
    }
    takeChoice(AOld);
    const std::vector<SMIE_Knob> knobs = MGraph->knobs;
    MGraph->removeNode(AOld);
    bool is_end = (old.module == "audio_in") || SMIE_Graph::isOutput(old);       // "in" and "out", from the templates
    if (SMIE_Graph::isOwnName(old) && !is_end && !old.isThru()) {             // a name somebody has chosen stays
      MGraph->renameNode(MName,AOld);
      MName = AOld;
    }
    index = MGraph->findNode(MName);
    SMIE_Node* node = &MGraph->nodes[index];
    node->xpos = old.xpos;
    node->ypos = old.ypos;
    if (!old.isThru()) {                                    // a loose pin has no knobs to show
      node->show = old.show;
      node->show_main = old.show_main;
      node->show_picture = old.show_picture;
      node->is_small = old.is_small;
    }
    node->front = old.front;
    const SMIE_Module module = *getModule(MName);

    // the wires that come in. the ones with a pin of the same name first

    SMIE_Strings used;
    std::vector<bool> done(inputs.size(),false);
    for (int step=0; step<2; step++) {
      for (size_t i=0; i<inputs.size(); i++) {
        if (done[i]) continue;
        SMIE_Pin pin = findOld(before.inputs,inputs[i].to_pin);
        int found = (step == 0) ? findSame(module.inputs,pin,used) : -1;
        if ((step == 1) && isPlain(pin.name)) found = findPlain(module.inputs,pin,used);
        if ((found < 0) || !connect(inputs[i].from_node,inputs[i].from_pin,MName,module.inputs[found].name)) continue;
        used.push_back(module.inputs[found].name);
        done[i] = true;
      }
    }
    for (size_t i=0; i<inputs.size(); i++) if (!done[i]) lose(inputs[i].to_pin);

    // and the ones that go out. several of them can come from the same pin

    for (const SMIE_Wire& wire : outputs) {
      SMIE_Pin pin = findOld(before.outputs,wire.from_pin);
      SMIE_Pin target = pin;
      target.name = wire.to_pin;
      int found = findSame(module.outputs,pin);
      if ((found < 0) && isPlain(target.name)) found = findSame(module.outputs,target);
      if ((found < 0) && !isControl(pin.name)) found = findPlain(module.outputs,pin);
      if ((found < 0) && !isControl(pin.name)) for (size_t i=module.outputs.size(); i-- > 0; ) if (fits(module.outputs[i],pin) && !isControl(module.outputs[i].name)) found = (int)i;
      if ((found < 0) || !connect(MName,module.outputs[found].name,wire.to_node,wire.to_pin)) lose(wire.from_pin);
    }

    keepValues(old,before,module);
    keepKnobs(AOld,before,module,knobs);
    return "";
  }

  // in a container that chooses: it has the same number as the other one had

  void takeChoice(const std::string& AOld) {
    MGraph->removeChoice(MName);
    int chooser = MGraph->findChooser(AOld);
    if (chooser < 0) return;
    for (std::string& name : MGraph->nodes[chooser].choices) if (name == AOld) name = MName;
    MGraph->updateChoices();
  }

  // the module can be missing. then the wire is all we know

  static SMIE_Pin findOld(const SMIE_Pins& APins, const std::string& AName) {
    int index = SMIE_Module::findPin(APins,AName);
    if (index >= 0) return APins[index];
    SMIE_Pin pin;
    pin.name = AName;
    return pin;
  }

  void lose(const std::string& AName) { if (!has(MResult.lost,AName)) MResult.lost.push_back(AName); }

  //----------

  static float limit(const SMIE_Pin& APin, float AValue) { return SMIE_SnapValue(APin,fminf(fmaxf(AValue,APin.min_value),APin.max_value)); }

  void keepValues(const SMIE_Node& AOld, const SMIE_Module& ABefore, const SMIE_Module& AModule) {
    int index = MGraph->findNode(MName);
    for (const SMIE_Value& value : AOld.values) {
      int pin = findSame(AModule.inputs,findOld(ABefore.inputs,value.pin));
      if ((pin >= 0) && (AModule.inputs[pin].type == SMIE_PIN_PARAM)) MGraph->setValue(index,AModule.inputs[pin].name,limit(AModule.inputs[pin],value.value));
    }
    SMIE_Node* node = &MGraph->nodes[index];
    for (const SMIE_File& file : AOld.files) {
      bool is_image = has(ABefore.image_files,file.name);
      if (has(AModule.files,file.name) && (has(AModule.image_files,file.name) == is_image)) node->setFile(file.name,file.path);
    }
    for (const auto& list : AOld.lists) {
      const SMIE_List* a = ABefore.findList(list.first);
      const SMIE_List* b = AModule.findList(list.first);
      if (a && b && (a->count == b->count) && (a->min_value == b->min_value) && (a->max_value == b->max_value) && (a->value == b->value)) node->lists[list.first] = list.second;
    }
  }

  // they keep their places in the list, because that is the order of the parameters in the host

  void keepKnobs(const std::string& AOld, const SMIE_Module& ABefore, const SMIE_Module& AModule, const std::vector<SMIE_Knob>& AKnobs) {
    MGraph->knobs.clear();
    for (SMIE_Knob knob : AKnobs) {
      bool is_old = (knob.node == AOld);
      if (!is_old && (MGraph->findNode(knob.node) < 0)) { lose("knob " + knob.title); continue; }      // was inside the container
      if (is_old) {
        int pin = findSame(AModule.inputs,findOld(ABefore.inputs,knob.pin));
        if ((pin < 0) || (AModule.inputs[pin].type != SMIE_PIN_PARAM) || MGraph->findDecider(*MLibrary,MName,AModule.inputs[pin].name)) { lose("knob " + knob.title); continue; }
        SMIE_Pin now = AModule.inputs[pin];
        knob.node = MName;
        knob.pin = now.name;
        if (knob.has_range && !(fmaxf(knob.low,now.min_value) < fminf(knob.high,now.max_value))) knob.has_range = false;
        knob.changePin(&now);
        for (float& value : knob.presets) if (!std::isnan(value)) value = limit(now,value);
      }
      MGraph->knobs.push_back(knob);
    }
  }

};

//----------------------------------------------------------------------
#endif
