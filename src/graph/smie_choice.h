#ifndef smie_choice_included
#define smie_choice_included
//----------------------------------------------------------------------

/*
  making and changing a container that chooses between what is inside. see smie_graph.h for what it is.

  a module that is put in one is connected by itself, to the pins that have the same names. what it needs to play a note,
  like gate, gets a pin if there isn't one, and that is connected too if the notes come from a module that has it
*/

#include "graph/smie_container.h"
#include "graph/smie_drop.h"

//----------------------------------------------------------------------

class SMIE_Choice {

public:

  // puts what is selected in a new container, that has one of them on at a time. the ones that are connected to each other are one thing.
  // returns "" if ok, else why not. AGraph can be half changed then

  static std::string pack(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const SMIE_Strings& ASelected, const std::string& AContainer) {
    const SMIE_Strings ANames = removeLoosePins(AGraph,ASelected);
    if (ANames.empty()) return "a loose pin does nothing, so there is nothing to choose between";
    std::vector<SMIE_Strings> groups = findGroups(*AGraph,ANames);
    if ((groups.size() == 1) && (ANames.size() > 1)) return "they are connected to each other, so there is nothing to choose between";
    for (const SMIE_Strings& names : groups) for (const std::string& name : names) {
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,AGraph->nodes[AGraph->findNode(name)]);
      if (SMIE_Graph::isOutput(AGraph->nodes[AGraph->findNode(name)]) || (module && (module->voices != SMIE_VOICES_NONE))) return name + " is always on, so it can't be one of them. select only what you want to choose between";
    }
    SMIE_Strings names;
    for (const SMIE_Strings& group : groups) {
      names.push_back((group.size() == 1) ? group[0] : findFreeName(*AGraph,"container"));
      if (group.size() > 1) SMIE_Containers::pack(AGraph,ALibrary,group,names.back());
    }
    SMIE_Containers::pack(AGraph,ALibrary,names,AContainer);

    // they get the same pins out, and what is connected to them on the outside is what the first one had

    SMIE_Node* box = &AGraph->nodes[AGraph->findNode(AContainer)];
    std::string first;
    for (const std::string& name : names) if (first.empty() && !getPinsOut(*AGraph,AContainer,name).empty()) first = name;
    const SMIE_Strings kept = getPinsOut(*AGraph,AContainer,first);
    for (const std::string& name : names) {
      const SMIE_Strings pins = getPinsOut(*AGraph,AContainer,name);
      for (size_t i=0; (name != first) && (i<pins.size()); i++) {
        for (size_t j=AGraph->wires.size(); j-- > 0; ) {
          SMIE_Wire& wire = AGraph->wires[j];
          bool is_outside = (wire.from_node == AContainer) && (wire.from_pin == pins[i]);
          bool is_inside = (wire.to_node == AContainer) && (wire.to_pin == pins[i]);
          if (is_outside || is_inside) AGraph->wires.erase(AGraph->wires.begin() + j);
        }
        SMIE_Pins* outputs = &box->box.outputs;
        outputs->erase(outputs->begin() + SMIE_Module::findPin(*outputs,pins[i]));
      }
    }
    std::string error = start(AGraph,AContainer);
    if (!error.empty()) return error;
    for (const std::string& name : names) AGraph->addChoice(name);
    for (const std::string& name : names) connect(AGraph,ALibrary,name);
    return "";
  }

  //----------

  // a container that is there already. what goes out of it now is what it chooses between

  static std::string turnOn(SMIE_Graph* AGraph, const std::string& AContainer) {
    std::string error = start(AGraph,AContainer);
    if (!error.empty()) return error;
    SMIE_Strings names;
    for (const SMIE_Wire& wire : AGraph->wires) if ((wire.to_node == AContainer) && AGraph->isChosenPin(wire.to_node,wire.to_pin) && AGraph->findSource(wire)) names.push_back(AGraph->findSource(wire)->from_node);
    for (const std::string& name : names) if (name != AContainer) AGraph->addChoice(name);
    return "";
  }

  // an ordinary container again. only what is chosen now is still connected

  static void turnOff(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer) {
    SMIE_Node* node = &AGraph->nodes[AGraph->findNode(AContainer)];
    int chosen = getChosen(*node);
    for (size_t i=AGraph->wires.size(); i-- > 0; ) {
      int number = -1;
      const SMIE_Wire& wire = AGraph->wires[i];
      if ((wire.to_node != AContainer) || !AGraph->isChosenPin(wire.to_node,wire.to_pin)) continue;
      if (AGraph->findSource(wire)) AGraph->findChooser(AGraph->findSource(wire)->from_node,&number);
      if (number != chosen) AGraph->wires.erase(AGraph->wires.begin() + i);
    }
    node->is_choice = false;
    node->choices.clear();
    SMIE_Containers::removePin(AGraph,ALibrary,AContainer,"choice");
  }

  static int getChosen(const SMIE_Node& ANode) {
    int pin = SMIE_Module::findPin(ANode.box.inputs,"choice");
    return (pin >= 0) ? (int)(SMIE_Graph::getValue(ANode,ANode.box.inputs[pin]) + 0.5f) : 0;
  }

  //----------

  // a module that has come into a container that chooses becomes one of them. false if it isn't in one, or has nothing that fits

  static bool join(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AName) {
    int node = AGraph->findNode(AName);
    int parent = (node >= 0) ? AGraph->findNode(AGraph->nodes[node].parent) : -1;
    const SMIE_Module* module = (node >= 0) ? SMIE_Graph::findModule(ALibrary,AGraph->nodes[node]) : nullptr;
    if ((parent < 0) || !module || AGraph->nodes[node].isThru() || !AGraph->nodes[parent].is_choice || (module->voices != SMIE_VOICES_NONE) || module->outputs.empty()) return false;
    connect(AGraph,ALibrary,AName);
    return AGraph->findChooser(AName) >= 0;
  }

//------------------------------
public: // also for smie_order.h
//------------------------------

  static std::string findFreeName(const SMIE_Graph& AGraph, const std::string& ABase) {
    int number = 1;
    while (AGraph.findNode(ABase + std::to_string(number)) >= 0) number++;
    return ABase + std::to_string(number);
  }

  //----------

  // the ones that are selected, and the ones on wires between what is selected. returns the others

  static SMIE_Strings removeLoosePins(SMIE_Graph* AGraph, const SMIE_Strings& ASelected) {
    SMIE_Strings names, pins;
    auto has = [&names](const std::string& AName) { return std::find(names.begin(),names.end(),AName) != names.end(); };
    for (const std::string& name : ASelected) (AGraph->isThru(name) ? pins : names).push_back(name);
    for (const SMIE_Node& node : AGraph->nodes) {
      const SMIE_Wire* wire = node.isThru() ? AGraph->findInputWire(node.name,"in") : nullptr;
      const SMIE_Wire* source = wire ? AGraph->findSource(*wire) : nullptr;
      bool is_between = false;
      if (source && has(source->from_node)) for (const SMIE_Wire& target : AGraph->findTargets(node.name,"out")) is_between |= has(target.to_node);
      if (is_between) pins.push_back(node.name);
    }
    for (const std::string& name : pins) AGraph->removeThru(name);
    return names;
  }

  //----------

  // what it needs to play a note, like gate, when it isn't connected. from the container, which gets a pin if there isn't one

  static void connectNotes(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AName) {
    const std::string container = AGraph->nodes[AGraph->findNode(AName)].parent;
    const SMIE_Module module = *SMIE_Graph::findModule(ALibrary,AGraph->nodes[AGraph->findNode(AName)]);      // a copy, because the graph changes
    for (const SMIE_Pin& pin : module.inputs) {
      if (!SMIE_Drop::isForNotes(pin.name) || AGraph->findInputWire(AName,pin.name) || SMIE_Drop::isKnob(*AGraph,AName,pin.name)) continue;
      if (SMIE_Module::findPin(AGraph->nodes[AGraph->findNode(container)].box.inputs,pin.name) >= 0) { AGraph->connect(ALibrary,{ container, pin.name, AName, pin.name }); continue; }
      const std::string made = SMIE_Containers::exposePin(AGraph,ALibrary,container,AName,pin.name,true);
      if (made == pin.name) connectOutside(AGraph,ALibrary,container,made);
    }
  }

//------------------------------
private:
//------------------------------

  static std::string start(SMIE_Graph* AGraph, const std::string& AContainer) {
    SMIE_Node* node = &AGraph->nodes[AGraph->findNode(AContainer)];
    if ((SMIE_Module::findPin(node->box.inputs,"choice") >= 0) || (SMIE_Module::findPin(node->box.outputs,"choice") >= 0)) return "there is already a pin called choice. rename it first";
    node->is_choice = true;
    AGraph->updateChoices();
    return "";
  }

  //----------

  // the ones that have wires between them are together. from left to right, as on the screen

  static std::vector<SMIE_Strings> findGroups(const SMIE_Graph& AGraph, SMIE_Strings ANames) {
    std::stable_sort(ANames.begin(),ANames.end(),[&AGraph](const std::string& a, const std::string& b) {
      const SMIE_Node& first = AGraph.nodes[AGraph.findNode(a)];
      const SMIE_Node& second = AGraph.nodes[AGraph.findNode(b)];
      return (first.xpos != second.xpos) ? (first.xpos < second.xpos) : (first.ypos < second.ypos);
    });
    std::vector<SMIE_Strings> result;
    std::set<std::string> done;
    for (const std::string& start : ANames) {
      if (!done.insert(start).second) continue;
      SMIE_Strings group = { start };
      for (size_t i=0; i<group.size(); i++) {
        const std::string name = group[i];
        for (const SMIE_Wire& wire : AGraph.wires) {
          if ((wire.from_node != name) && (wire.to_node != name)) continue;
          const std::string& other = (wire.from_node == name) ? wire.to_node : wire.from_node;
          if ((std::find(ANames.begin(),ANames.end(),other) != ANames.end()) && done.insert(other).second) group.push_back(other);
        }
      }
      result.push_back(group);
    }
    return result;
  }

  // the pins out of the container that this one is connected to

  static SMIE_Strings getPinsOut(const SMIE_Graph& AGraph, const std::string& AContainer, const std::string& AName) {
    SMIE_Strings result;
    for (const SMIE_Pin& pin : AGraph.nodes[AGraph.findNode(AContainer)].box.outputs) {
      for (const SMIE_Wire& wire : AGraph.wires) if ((wire.from_node == AName) && (wire.to_node == AContainer) && (wire.to_pin == pin.name)) result.push_back(pin.name);
    }
    return result;
  }

  //----------

  // these pins are for the container itself

  static bool isSpecial(const std::string& APin) { return (APin == "choice") || (APin == "on") || (APin == "copies"); }

  // what isn't connected yet

  static void connect(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AName) {
    const std::string container = AGraph->nodes[AGraph->findNode(AName)].parent;
    const SMIE_Module module = *SMIE_Graph::findModule(ALibrary,AGraph->nodes[AGraph->findNode(AName)]);      // a copy, because the graph changes
    auto getBox = [&]() -> const SMIE_Module& { return AGraph->nodes[AGraph->findNode(container)].box; };
    bool is_empty = true;
    for (const SMIE_Pin& pin : getBox().inputs) if (!isSpecial(pin.name)) is_empty = false;
    for (const SMIE_Pin& pin : module.inputs) {
      if (AGraph->findInputWire(AName,pin.name) || SMIE_Drop::isKnob(*AGraph,AName,pin.name)) continue;
      int found = -1;
      const SMIE_Pins inputs = getBox().inputs;
      for (size_t i=0; i<inputs.size(); i++) {
        if (isSpecial(inputs[i].name)) continue;
        bool fits = (SMIE_Drop::findInput(module,inputs[i]) == SMIE_Module::findPin(module.inputs,pin.name)) && SMIE_CanConnect(inputs[i].type,pin.type);
        if (fits && ((found < 0) || (inputs[i].name == pin.name))) found = (int)i;
      }
      if (found >= 0) {
        AGraph->connect(ALibrary,{ container, inputs[found].name, AName, pin.name });
        continue;
      }
      if (!SMIE_Drop::isForNotes(pin.name) && !(is_empty && SMIE_Drop::isForSound(pin))) continue;
      std::string made = SMIE_Containers::exposePin(AGraph,ALibrary,container,AName,pin.name,true);
      if (made == pin.name) connectOutside(AGraph,ALibrary,container,made);
    }
    if (getBox().outputs.empty()) {
      bool any = false;
      for (const SMIE_Pin& pin : module.outputs) if (SMIE_Drop::isForSound(pin)) { SMIE_Containers::exposePin(AGraph,ALibrary,container,AName,pin.name,false); any = true; }
      if (!any && !module.outputs.empty()) SMIE_Containers::exposePin(AGraph,ALibrary,container,AName,module.outputs[0].name,false);
    }
    const SMIE_Pins outputs = getBox().outputs;
    for (const SMIE_Pin& pin : outputs) {
      bool is_done = false;
      for (const SMIE_Wire& wire : AGraph->wires) is_done |= (wire.from_node == AName) && (wire.to_node == container) && (wire.to_pin == pin.name);
      int output = is_done ? -1 : SMIE_Drop::findOutput(module,pin);
      if (output >= 0) AGraph->connect(ALibrary,{ AName, module.outputs[output].name, container, pin.name });
    }
  }

  // a new pin, like gate. if something that is connected to the container has one too, that is where it comes from

  static void connectOutside(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, const std::string& APin) {
    SMIE_Strings sources;
    for (const SMIE_Wire& wire : AGraph->wires) if ((wire.to_node == AContainer) && (AGraph->getScope(wire) != AContainer)) sources.push_back(wire.from_node);
    for (const std::string& name : sources) {
      int node = AGraph->findNode(name);
      const SMIE_Module* module = (node >= 0) ? SMIE_Graph::findModule(ALibrary,AGraph->nodes[node]) : nullptr;
      if (!module) continue;
      bool is_around = (AGraph->nodes[AGraph->findNode(AContainer)].parent == name);
      if (SMIE_Module::findPin(is_around ? module->inputs : module->outputs,APin) < 0) continue;
      if (AGraph->connect(ALibrary,{ name, APin, AContainer, APin }).empty()) return;
    }
  }

};

//----------------------------------------------------------------------
#endif
