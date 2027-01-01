#ifndef smie_container_included
#define smie_container_included
//----------------------------------------------------------------------

/*
  changing containers: putting nodes in one, taking them out again, and the pins.
  nothing here changes the sound. see smie_graph.h for what a container is
*/

#include "graph/smie_graph.h"

//----------------------------------------------------------------------

class SMIE_Containers {

public:

  // puts nodes that are in the same place in a new container, in that place.
  // all wires that cross the border get a pin, one for each source

  static void pack(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const SMIE_Strings& ANames, const std::string& AContainer) {
    int first = AGraph->findNode(ANames[0]);
    float x = AGraph->nodes[first].xpos;
    float y = AGraph->nodes[first].ypos;
    std::string parent = AGraph->nodes[first].parent;
    const SMIE_Graph before = *AGraph;
    for (const std::string& name : ANames) {
      SMIE_Node& node = AGraph->nodes[AGraph->findNode(name)];
      if (node.xpos < x) x = node.xpos;
      if (node.ypos < y) y = node.ypos;
    }
    AGraph->addNode(AContainer,"container",x,y);
    AGraph->nodes.back().parent = parent;
    std::vector<SMIE_Wire> wires;
    SMIE_Strings done;                          // the pins that have got their min and max
    AGraph->fitThrus(ALibrary);
    SMIE_Strings choices;                       // if this is in a container that chooses, or with any order: they are one thing now
    int chooser = AGraph->findNode(parent);
    if ((chooser >= 0) && AGraph->nodes[chooser].hasChoices()) {
      for (const std::string& name : AGraph->nodes[chooser].choices) {
        if (!has(ANames,name)) choices.push_back(name);
        else if (!has(choices,AContainer)) choices.push_back(AContainer);
      }
    }
    for (const SMIE_Wire& wire : AGraph->wires) {
      bool from = has(ANames,wire.from_node) && (AGraph->getScope(wire) == parent);
      bool to   = has(ANames,wire.to_node) && (AGraph->getScope(wire) == parent);
      if (from == to) { wires.push_back(wire); continue; }
      SMIE_Pin source;
      source.type = getSourceType(*AGraph,ALibrary,wire);
      std::string pin;
      for (const SMIE_Wire& w : wires) if ((w.to_node == AContainer) && (w.from_node == wire.from_node) && (w.from_pin == wire.from_pin)) pin = w.to_pin;
      if (to) {
        if (pin.empty()) {
          pin = addPin(AGraph,AContainer,wire.to_pin,source,true);
          wires.push_back({ wire.from_node, wire.from_pin, AContainer, pin });
        }
        if (!has(done,pin) && copyRange(AGraph,ALibrary,AContainer,pin,wire.to_node,wire.to_pin)) done.push_back(pin);
        wires.push_back({ AContainer, pin, wire.to_node, wire.to_pin });
      }
      else {
        if (pin.empty()) {
          pin = addPin(AGraph,AContainer,wire.from_pin,source,false);
          wires.push_back({ wire.from_node, wire.from_pin, AContainer, pin });
        }
        bool is_used = false;                   // when several of the choices are put in one
        for (const SMIE_Wire& w : wires) is_used |= (w.from_node == AContainer) && (w.to_node == wire.to_node) && (w.to_pin == wire.to_pin);
        if (!is_used) wires.push_back({ AContainer, pin, wire.to_node, wire.to_pin });
      }
    }
    AGraph->wires = wires;
    if (has(choices,AContainer)) {              // it has the number that the first of them had
      for (std::string& name : AGraph->nodes[chooser].choices) if (has(ANames,name)) { name = AContainer; break; }
      AGraph->setChoices(parent,choices);
    }
    for (const std::string& name : ANames) AGraph->nodes[AGraph->findNode(name)].parent = AContainer;
    AGraph->followChoices(before);
  }

  //----------

  // the opposite. returns "" if ok, else why not

  static std::string unpack(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer) {
    const SMIE_Node container = AGraph->nodes[AGraph->findNode(AContainer)];
    if (container.is_choice) return AContainer + " chooses between what is inside. turn that off first";
    if (container.is_order) return AContainer + " can have what is inside in any order. turn that off first";
    if (container.copies > 1) return AContainer + " has " + std::to_string(container.copies) + " copies of what is inside. choose one of them first, under 'Copies'";
    int chooser = AGraph->findChooser(AContainer);
    if (chooser >= 0) {                         // something inside takes its place, if it is only one
      SMIE_Strings sources;
      for (const SMIE_Wire& wire : AGraph->wires) {
        if ((wire.to_node != AContainer) || (AGraph->getScope(wire) != AContainer)) continue;
        const SMIE_Wire* source = AGraph->findSource(wire);
        if (source && (source->from_node == AContainer) && AGraph->isThru(wire.from_node)) {        // only loose pins inside: then it is what comes in
          source = AGraph->findInputWire(AContainer,source->from_pin);
          if (source) source = AGraph->findSource(*source);
        }
        if (source && !has(sources,source->from_node)) sources.push_back(source->from_node);
      }
      if ((sources.size() != 1) || (sources[0] == AContainer) || (sources[0] == container.parent) || (AGraph->findChooser(sources[0]) >= 0)) return AContainer + " is one of those that " + container.parent + (AGraph->nodes[chooser].is_order ? " can move" : " chooses between") + ", and must be one thing";
      int count = 0;
      for (const SMIE_Node& node : AGraph->nodes) if ((node.parent == AContainer) && !node.isThru()) count++;
      if (AGraph->nodes[chooser].is_order && (count > 1)) return AContainer + " has several things inside, and is moved as one of those in " + container.parent + ". take it out of there first";
      for (std::string& name : AGraph->nodes[chooser].choices) if (name == AContainer) name = sources[0];
    }
    for (const SMIE_Knob& knob : AGraph->knobs) {
      if ((knob.node == AContainer) && (!hasOneParam(*AGraph,ALibrary,AContainer,knob.pin))) {
        return "the knob '" + knob.title + "' controls " + AContainer + ", and not one module inside. remove the knob first";
      }
    }
    for (const SMIE_Pin& pin : container.box.inputs) bypassPin(AGraph,ALibrary,AContainer,pin.name);
    for (const SMIE_Pin& pin : container.box.outputs) bypassPin(AGraph,ALibrary,AContainer,pin.name);
    float x = 1e9f, y = 1e9f;
    for (const SMIE_Node& node : AGraph->nodes) {
      if (node.parent != AContainer) continue;
      if (node.xpos < x) x = node.xpos;
      if (node.ypos < y) y = node.ypos;
    }
    for (SMIE_Node& node : AGraph->nodes) {
      if (node.parent != AContainer) continue;
      node.xpos += container.xpos - x;
      node.ypos += container.ypos - y;
      node.parent = container.parent;
    }
    AGraph->removeNode(AContainer);
    AGraph->updateChoices();                    // it can be one with another name now
    return "";
  }

  //----------

  // makes a pin for something inside, and connects them. returns its name.
  // if there is a knob for it, the knob belongs to the new pin

  static std::string exposePin(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, const std::string& ANode, const std::string& APin, bool AIsInput) {
    int node = AGraph->findNode(ANode);
    const SMIE_Module* module = (node >= 0) ? SMIE_Graph::findModule(ALibrary,AGraph->nodes[node]) : nullptr;
    if (!module) return "";
    const SMIE_Pins& pins = AIsInput ? module->inputs : module->outputs;
    int index = SMIE_Module::findPin(pins,APin);
    if (index < 0) return "";
    SMIE_Pin pin = pins[index];
    if (AIsInput && AGraph->nodes[node].isThru()) {       // as the first param it goes to
      for (const SMIE_Wire& wire : AGraph->findTargets(ANode,"out")) {
        const SMIE_Pin* target = findInput(*AGraph,ALibrary,wire.to_node,wire.to_pin);
        if (!target || (target->type != pin.type)) continue;
        pin = *target;
        pin.value = SMIE_Graph::getValue(AGraph->nodes[AGraph->findNode(wire.to_node)],pin);
        break;
      }
    }
    pin.same_as = pin.or_same_as = "";
    if (pin.face == "gfx") pin.face = "knob";       // the picture is still inside
    if (AIsInput) {
      if (!AGraph->nodes[node].isThru()) pin.value = SMIE_Graph::getValue(AGraph->nodes[node],pin);
      if ((pin.type == SMIE_PIN_PARAM) && (pin.value < pin.min_value)) pin.value = pin.min_value;
      if ((pin.type == SMIE_PIN_PARAM) && (pin.value > pin.max_value)) pin.value = pin.max_value;
    }
    std::string name = addPin(AGraph,AContainer,AGraph->isThru(ANode) ? pin.name : APin,pin,AIsInput);
    if (AIsInput) AGraph->wires.push_back({ AContainer, name, ANode, APin });
    else {
      AGraph->wires.push_back({ ANode, APin, AContainer, name });
      const SMIE_Wire* source = AGraph->findSource(AGraph->wires.back());
      if (source && AGraph->isChosenPin(AContainer,name)) AGraph->addChoice(source->from_node);      // if the container chooses
    }
    if (!AIsInput) return name;
    for (SMIE_Knob& knob : AGraph->knobs) {
      if ((knob.node != ANode) || (knob.pin != APin)) continue;
      knob.node = AContainer;
      knob.pin = name;
    }
    return name;
  }

  //----------

  // what used a value from it, gets the value. a knob goes to the module that used it, if there is only one

  static void removePin(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, const std::string& APin) {
    bool keep_knob = hasOneParam(*AGraph,ALibrary,AContainer,APin);
    for (size_t i=AGraph->knobs.size(); !keep_knob && (i-- > 0); ) if ((AGraph->knobs[i].node == AContainer) && (AGraph->knobs[i].pin == APin)) AGraph->knobs.erase(AGraph->knobs.begin() + i);
    for (size_t i=AGraph->wires.size(); i-- > 0; ) if ((AGraph->wires[i].to_node == AContainer) && (AGraph->wires[i].to_pin == APin)) AGraph->wires.erase(AGraph->wires.begin() + i);
    bypassPin(AGraph,ALibrary,AContainer,APin);
    SMIE_Node* node = &AGraph->nodes[AGraph->findNode(AContainer)];
    for (SMIE_Pins* pins : { &node->box.inputs, &node->box.outputs }) {
      int index = SMIE_Module::findPin(*pins,APin);
      if (index >= 0) pins->erase(pins->begin() + index);
    }
    for (size_t i=node->values.size(); i-- > 0; ) if (node->values[i].pin == APin) node->values.erase(node->values.begin() + i);
  }

  //----------

  // returns "" if ok, else why not

  static std::string renamePin(SMIE_Graph* AGraph, const std::string& AContainer, const std::string& AOld, const std::string& ANew) {
    SMIE_Node* node = &AGraph->nodes[AGraph->findNode(AContainer)];
    if (AOld == ANew) return "";
    if (node->is_choice && (AOld == "choice")) return "the pin has to be called choice, because it is how one of them is chosen";
    if (node->is_order && (AOld == "order")) return "the pin has to be called order, because it says which one comes first";
    if ((node->copies > 1) && (AOld == "copies")) return "the pin has to be called copies, because it says how many there are";
    if (!SMIE_IsName(ANew)) return "'" + ANew + "' can't be used as a name";
    if ((SMIE_Module::findPin(node->box.inputs,ANew) >= 0) || (SMIE_Module::findPin(node->box.outputs,ANew) >= 0)) return "there is already a pin called '" + ANew + "'";
    for (SMIE_Pins* pins : { &node->box.inputs, &node->box.outputs }) for (SMIE_Pin& pin : *pins) if (pin.name == AOld) pin.name = ANew;
    for (SMIE_Value& value : node->values) if (value.pin == AOld) value.pin = ANew;
    for (SMIE_Wire& wire : AGraph->wires) {
      if ((wire.from_node == AContainer) && (wire.from_pin == AOld)) wire.from_pin = ANew;
      if ((wire.to_node == AContainer) && (wire.to_pin == AOld)) wire.to_pin = ANew;
    }
    for (SMIE_Knob& knob : AGraph->knobs) if ((knob.node == AContainer) && (knob.pin == AOld)) knob.pin = ANew;
    return "";
  }

private:

  // what is on the two sides of a pin is connected directly. the pin is still there, without wires.
  // if there is nothing on the outside, or it only moves the param, what is inside gets the value

  static void bypassPin(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, const std::string& APin) {
    SMIE_Node* node = &AGraph->nodes[AGraph->findNode(AContainer)];
    int input = SMIE_Module::findPin(node->box.inputs,APin);
    const SMIE_Wire* found = AGraph->findInputWire(AContainer,APin);
    bool has_source = (found != nullptr);
    SMIE_Wire source = has_source ? *found : SMIE_Wire();
    bool has_value = (input >= 0) && (!has_source || AGraph->isMover(ALibrary,source)) && (node->box.inputs[input].type == SMIE_PIN_PARAM);
    float value = has_value ? SMIE_Graph::getValue(*node,node->box.inputs[input]) : 0.0f;
    while (has_value) {                         // a loose pin can't keep the value, what it goes to gets it
      std::string dot;
      for (const SMIE_Wire& wire : AGraph->wires) if ((wire.from_node == AContainer) && (wire.from_pin == APin) && AGraph->isThru(wire.to_node)) dot = wire.to_node;
      if (dot.empty()) break;
      AGraph->removeThru(dot);
      node = &AGraph->nodes[AGraph->findNode(AContainer)];
    }
    std::vector<SMIE_Wire> wires;
    std::string knob_node, knob_pin;
    for (const SMIE_Wire& wire : AGraph->wires) {
      if ((wire.to_node == AContainer) && (wire.to_pin == APin)) continue;
      if ((wire.from_node != AContainer) || (wire.from_pin != APin)) { wires.push_back(wire); continue; }
      if (has_source) wires.push_back({ source.from_node, source.from_pin, wire.to_node, wire.to_pin });
      if (!has_value || (wire.to_node == AContainer)) continue;
      AGraph->setValue(AGraph->findNode(wire.to_node),wire.to_pin,value);
      knob_node = wire.to_node;
      knob_pin = wire.to_pin;
    }
    AGraph->wires = wires;
    for (SMIE_Knob& knob : AGraph->knobs) {
      if ((knob.node != AContainer) || (knob.pin != APin)) continue;
      knob.node = knob_node;
      knob.pin = knob_pin;
    }
  }

  //----------

  static bool has(const SMIE_Strings& ANames, const std::string& AName) {
    return std::find(ANames.begin(),ANames.end(),AName) != ANames.end();
  }

  //----------

  static SMIE_PinType getSourceType(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const SMIE_Wire& AWire) {
    int node = AGraph.findNode(AWire.from_node);
    const SMIE_Module* module = (node >= 0) ? SMIE_Graph::findModule(ALibrary,AGraph.nodes[node]) : nullptr;
    if (!module) return SMIE_PIN_SIGNAL;
    int pin = SMIE_Module::findPin(module->outputs,AWire.from_pin);
    if (pin >= 0) return module->outputs[pin].type;
    pin = SMIE_Module::findPin(module->inputs,AWire.from_pin);      // a container, from the inside
    return (pin >= 0) ? module->inputs[pin].type : SMIE_PIN_SIGNAL;
  }

  //----------

  // the input of a node, or nullptr

  static const SMIE_Pin* findInput(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& ANode, const std::string& APin) {
    int node = AGraph.findNode(ANode);
    const SMIE_Module* module = (node >= 0) ? SMIE_Graph::findModule(ALibrary,AGraph.nodes[node]) : nullptr;
    int pin = module ? SMIE_Module::findPin(module->inputs,APin) : -1;
    return (pin >= 0) ? &module->inputs[pin] : nullptr;
  }

  //----------

  // returns the name, which is another one if it is taken

  static std::string addPin(SMIE_Graph* AGraph, const std::string& AContainer, const std::string& AName, SMIE_Pin APin, bool AIsInput) {
    SMIE_Module* box = &AGraph->nodes[AGraph->findNode(AContainer)].box;
    APin.name = AName;
    for (int i=2; (SMIE_Module::findPin(box->inputs,APin.name) >= 0) || (SMIE_Module::findPin(box->outputs,APin.name) >= 0); i++) APin.name = AName + std::to_string(i);
    if (AIsInput) box->inputs.push_back(APin);
    else box->outputs.push_back(APin);
    return APin.name;
  }

  //----------

  // min, max and so on from the param it is connected to. false if one of them isn't a param

  static bool copyRange(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, const std::string& APin, const std::string& ANode, const std::string& AFrom) {
    if (AGraph->isThru(ANode)) {                // it is one of those it goes to, that knows
      for (const SMIE_Wire& wire : AGraph->findTargets(ANode,"out")) if (copyRange(AGraph,ALibrary,AContainer,APin,wire.to_node,wire.to_pin)) return true;
      return false;
    }
    const SMIE_Pin* from = findInput(*AGraph,ALibrary,ANode,AFrom);
    SMIE_Module* box = &AGraph->nodes[AGraph->findNode(AContainer)].box;
    int index = SMIE_Module::findPin(box->inputs,APin);
    if (!from || (index < 0) || (from->type != SMIE_PIN_PARAM) || (box->inputs[index].type != SMIE_PIN_PARAM)) return false;
    box->inputs[index] = *from;
    box->inputs[index].name = APin;
    return true;
  }

  //----------

  // is it connected to exactly one thing inside, and is that a param? then a knob can control that instead

  static bool hasOneParam(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, const std::string& APin) {
    int count = 0;
    bool is_param = false;
    for (const SMIE_Wire& wire : AGraph.findTargets(AContainer,APin)) {
      const SMIE_Pin* pin = findInput(AGraph,ALibrary,wire.to_node,wire.to_pin);
      is_param = pin && (pin->type == SMIE_PIN_PARAM);
      count++;
    }
    return (count == 1) && is_param;
  }

};

//----------------------------------------------------------------------
#endif
