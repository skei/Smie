#ifndef smie_order_included
#define smie_order_included
//----------------------------------------------------------------------

/*
  making and changing a container where the effects inside can come in any order. see smie_graph.h for what it is.

  the effects can be connected to each other already, and then that is the order they begin with. or not at all: then it is
  from left to right, as on the screen. what belongs together (an effect for each side, or the dry sound that goes past something)
  gets its own container first, and is moved as one thing. if the sound is in stereo, an effect with only one side becomes two.

  what has no sound in, like an lfo, is beside them, and always runs
*/

#include "graph/smie_choice.h"

//----------------------------------------------------------------------

class SMIE_Order {

public:

  // puts what is selected in a new container. returns "" if ok, else why not. AGraph can be half changed then

  static std::string pack(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const SMIE_Strings& ASelected, const std::string& AContainer) {
    const SMIE_Strings names = SMIE_Choice::removeLoosePins(AGraph,ASelected);
    if (names.empty()) return "a loose pin does nothing, so there is nothing to move";
    std::string error = checkEffects(*AGraph,ALibrary,names);
    if (!error.empty()) return error;
    const std::string parent = AGraph->nodes[AGraph->findNode(names[0])].parent;
    if (!parent.empty() && AGraph->nodes[AGraph->findNode(parent)].is_order) error = putTogether(AGraph,ALibrary,names,AContainer);
    else SMIE_Containers::pack(AGraph,ALibrary,names,AContainer);
    return error.empty() ? arrange(AGraph,ALibrary,AContainer,true) : error;
  }

  // a container that is there already

  static std::string turnOn(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer) {
    const SMIE_Strings names = getInside(AGraph,AContainer);
    std::string error = checkEffects(*AGraph,ALibrary,names,names.empty());
    return error.empty() ? arrange(AGraph,ALibrary,AContainer,false) : error;
  }

  //----------

  // an ordinary container again, with wires from one to the next. it sounds the same

  static void turnOff(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer) {
    getInside(AGraph,AContainer);
    connectInOrder(AGraph,AContainer,SMIE_Graph::getOrder(getNode(AGraph,AContainer)));
    SMIE_Node* node = &getNode(AGraph,AContainer);
    node->is_order = false;
    node->choices.clear();
    SMIE_Containers::removePin(AGraph,ALibrary,AContainer,"order");
  }

  //----------

  // some of the things in a container with any order become one thing, in a container of their own.
  // they have the order they have now, and the place that the first of them has

  static std::string putTogether(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const SMIE_Strings& ANames, const std::string& AContainer) {
    const std::string parent = getNode(AGraph,ANames[0]).parent;
    getInside(AGraph,parent);
    const SMIE_Strings order = SMIE_Graph::getOrder(getNode(AGraph,parent));
    SMIE_Strings names, after;
    for (const std::string& name : order) {
      if (!has(ANames,name)) { after.push_back(name); continue; }
      if (names.empty()) after.push_back(AContainer);
      names.push_back(name);
    }
    connectInOrder(AGraph,parent,names);
    SMIE_Containers::pack(AGraph,ALibrary,ANames,AContainer);
    if (!names.empty()) setOrder(AGraph,parent,after);
    return "";
  }

  //----------

  // what comes into a container with any order is connected to the same pins as the others, and comes last.
  // false if it isn't in one, or isn't an effect

  static bool join(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AName) {
    const int node = AGraph->findNode(AName);
    const int parent = (node >= 0) ? AGraph->findNode(AGraph->nodes[node].parent) : -1;
    if ((parent < 0) || !AGraph->nodes[parent].is_order || AGraph->nodes[node].isThru() || (AGraph->findChooser(AName) >= 0)) return false;
    const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,AGraph->nodes[node]);
    if (!module || (module->voices != SMIE_VOICES_NONE)) return false;
    for (const SMIE_Wire& wire : AGraph->wires) if ((wire.from_node == AName) && (wire.to_node != AGraph->nodes[parent].name)) return false;    // it is for something else
    const std::string container = AGraph->nodes[parent].name;
    Effect effect = getEffect(*AGraph,ALibrary,AName);
    if (!effect.isOk()) return false;
    Ways ways = getWays(AGraph,container);
    if (ways.in.empty()) ways = addWays(AGraph,container,effect.type,effect.isStereo());
    if (effect.type != ways.type) return false;
    if ((ways.in.size() > 1) && effect.isMono()) effect = makeStereo(AGraph,ALibrary,AName);
    connect(AGraph,container,ways,effect);
    AGraph->addChoice(effect.name);
    SMIE_Choice::connectNotes(AGraph,ALibrary,effect.name);
    return true;
  }

  //----------

  // the param gets the value for this order

  static void setOrder(SMIE_Graph* AGraph, const std::string& AContainer, const SMIE_Strings& ANames) {
    AGraph->setValue(AGraph->findNode(AContainer),"order",(float)SMIE_Graph::getOrderNumber(ANames,getNode(AGraph,AContainer).choices));
  }

  // ANode is moved to this place, from 0. returns all of them in the new order

  static SMIE_Strings moveTo(SMIE_Strings ANames, const std::string& ANode, int APlace) {
    SMIE_Strings::iterator it = std::find(ANames.begin(),ANames.end(),ANode);
    if (it == ANames.end()) return ANames;
    ANames.erase(it);
    ANames.insert(ANames.begin() + std::max(0,std::min(APlace,(int)ANames.size())),ANode);
    return ANames;
  }

//------------------------------
private:
//------------------------------

  // where the sound goes in and out of something: one or two pins on each side

  struct Effect {
    std::string   name = "";
    SMIE_PinType  type = SMIE_PIN_SIGNAL;
    SMIE_Strings  in   = {};
    SMIE_Strings  out  = {};
    bool isOk() const { return !in.empty() && !out.empty(); }
    bool isMono() const { return (in.size() == 1) && (out.size() == 1); }
    bool isStereo() const { return (in.size() > 1) || (out.size() > 1); }
  };

  // the pins of the container that the effects are between

  struct Ways {
    SMIE_PinType  type = SMIE_PIN_SIGNAL;
    SMIE_Strings  in   = {};
    SMIE_Strings  out  = {};
  };

  static bool has(const SMIE_Strings& ANames, const std::string& AName) { return std::find(ANames.begin(),ANames.end(),AName) != ANames.end(); }
  static SMIE_Node& getNode(SMIE_Graph* AGraph, const std::string& AName) { return AGraph->nodes[AGraph->findNode(AName)]; }

  // the names of what is in it, without loose pins, which are taken away

  static SMIE_Strings getInside(SMIE_Graph* AGraph, const std::string& AContainer) {
    SMIE_Strings names, pins;
    for (const SMIE_Node& node : AGraph->nodes) if (node.parent == AContainer) (node.isThru() ? pins : names).push_back(node.name);
    for (const std::string& name : pins) AGraph->removeThru(name);
    return names;
  }

  //----------

  static Effect getEffect(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& AName) {
    Effect result;
    result.name = AName;
    const SMIE_Node& node = AGraph.nodes[AGraph.findNode(AName)];
    const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
    if (!module) return result;
    for (SMIE_PinType type : { SMIE_PIN_SIGNAL, SMIE_PIN_SPECTRUM, SMIE_PIN_PICTURE }) {
      result.type = type;
      result.in = getSides(AGraph,node,module->inputs,type,true);
      result.out = getSides(AGraph,node,module->outputs,type,false);
      if (result.isOk()) return result;
    }
    result.in.clear();
    return result;
  }

  static SMIE_Strings getSides(const SMIE_Graph& AGraph, const SMIE_Node& ANode, const SMIE_Pins& APins, SMIE_PinType AType, bool AIsInput) {
    SMIE_Strings usual, sides, plain, used, several;
    for (const SMIE_Pin& pin : APins) {
      if ((pin.type != AType) || SMIE_Drop::isForNotes(pin.name) || SMIE_Drop::isControl(pin.name)) continue;
      usual.push_back(pin.name);
      if (SMIE_Drop::isSide(pin.name)) sides.push_back(pin.name);
      if (SMIE_Drop::isPlain(pin.name)) plain.push_back(pin.name);
      std::string name = pin.name;                                  // in2, when something has been put in a container
      while (!name.empty() && SMIE_IsDigit(name.back())) name.pop_back();
      if (SMIE_Drop::isPlain(name)) several.push_back(pin.name);
      for (const SMIE_Wire& wire : AGraph.wires) if (!AIsInput && (wire.from_node == ANode.name) && (wire.from_pin == pin.name) && (AGraph.getScope(wire) == ANode.parent) && !has(used,pin.name)) used.push_back(pin.name);
    }
    if (sides.size() == 2) {
      if (SMIE_Drop::base(sides[0]) == "right") std::swap(sides[0],sides[1]);
      return sides;
    }
    if (ANode.isContainer()) for (const SMIE_Strings& names : { several, usual }) if (names.size() == 2) return names;
    for (const SMIE_Strings& names : { used, plain }) if (!names.empty()) return { names[0] };      // a filter has more than one way out
    if (usual.empty() || (AIsInput && !ANode.isContainer())) return {};
    return { usual[0] };
  }

  //----------

  // nothing can be one of them if it has to run all the time, or makes sound by itself

  static std::string checkEffects(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const SMIE_Strings& ANames, bool ACanBeNone=false) {
    bool any = ACanBeNone;
    for (const std::string& name : ANames) {
      const SMIE_Node& node = AGraph.nodes[AGraph.findNode(name)];
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      if (!module) return name + ": there is no module called '" + node.module + "'";
      if (SMIE_Graph::isOutput(node) || (module->voices != SMIE_VOICES_NONE)) return name + " is always on, so it can't be in another order. select only effects";
      if (getEffect(AGraph,ALibrary,name).isOk()) { any = true; continue; }
      for (const SMIE_Wire& wire : AGraph.wires) {                     // is it heard?
        if ((wire.from_node != name) || (AGraph.getScope(wire) != node.parent)) continue;
        const SMIE_Wire* target = &wire;
        bool is_heard = false;
        if (has(ANames,target->to_node)) is_heard = has(getEffect(AGraph,ALibrary,target->to_node).in,target->to_pin);
        else if (target->to_node == node.parent) {
          const SMIE_Pins& pins = AGraph.nodes[AGraph.findNode(node.parent)].box.outputs;
          const int pin = SMIE_Module::findPin(pins,target->to_pin);
          is_heard = (pin >= 0) && (pins[pin].type != SMIE_PIN_PARAM);
        }
        if (is_heard) return name + " has no sound in, so it can't change places with an effect. select only effects";
      }
    }
    return any ? "" : "nothing here has sound both in and out. select some effects";
  }

  //----------

  // everything is in the container. what has to be together is put together, and then they are connected to the same pins

  static std::string arrange(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, bool AIsNew) {
    for (const SMIE_Pins* pins : { &getNode(AGraph,AContainer).box.inputs, &getNode(AGraph,AContainer).box.outputs }) if (SMIE_Module::findPin(*pins,"order") >= 0) return "there is already a pin called order. rename it first";
    getNode(AGraph,AContainer).is_choice = false;
    getInside(AGraph,AContainer);
    std::vector<Effect> effects;
    std::string error;
    while (putSomeTogether(AGraph,ALibrary,AContainer,&effects,&error)) {}
    if (!error.empty()) return error;
    if (effects.size() > SMIE_MAX_ORDER) return "there can be " + std::to_string(SMIE_MAX_ORDER) + " things in any order, and this is " + std::to_string(effects.size()) + ". put some of them together in a container first";
    for (const Effect& effect : effects) if (effect.type != effects[0].type) return effect.name + " and " + effects[0].name + " don't have the same kind of sound in and out, so they can't change places";

    // what comes in to the first one, and what goes out of the last

    Ways ways;
    ways.type = effects.empty() ? SMIE_PIN_SIGNAL : effects[0].type;
    std::string in[2], out[2];
    bool is_right[SMIE_MAX_ORDER] = { false };                      // it has only one side, and that is the right one
    for (size_t i=0; i<effects.size(); i++) {
      const Effect& effect = effects[i];
      for (size_t side=0; side<effect.in.size(); side++) {
        const SMIE_Wire* wire = AGraph->findInputWire(effect.name,effect.in[side]);
        if (!wire) continue;
        if (wire->from_node == AContainer) {
          const bool is_other = (effect.in.size() == 1) && ((!in[0].empty() && (in[0] != wire->from_pin) && (in[1].empty() || (in[1] == wire->from_pin))) || (SMIE_Drop::base(wire->from_pin) == "right"));
          if (is_other) is_right[i] = true;
          std::string* pin = &in[(side || is_other) ? 1 : 0];
          if (pin->empty()) *pin = wire->from_pin;
        }
        else for (size_t j=0; j<i; j++) {
          if ((effects[j].name != wire->from_node) || (effect.in.size() > 1)) continue;
          if (is_right[j] || ((effects[j].out.size() > 1) && (effects[j].out[1] == wire->from_pin))) is_right[i] = true;
        }
      }
    }
    if (in[0].empty() && !in[1].empty()) std::swap(in[0],in[1]);
    for (size_t i=effects.size(); i-- > 0; ) {
      for (size_t side=0; side<effects[i].out.size(); side++) {
        for (const SMIE_Wire& wire : AGraph->wires) {
          if ((wire.from_node != effects[i].name) || (wire.from_pin != effects[i].out[side]) || (wire.to_node != AContainer)) continue;
          const SMIE_Pins& pins = getNode(AGraph,AContainer).box.outputs;
          if (pins[SMIE_Module::findPin(pins,wire.to_pin)].type == SMIE_PIN_PARAM) continue;
          std::string* pin = &out[(side || ((effects[i].out.size() == 1) && (is_right[i] || (SMIE_Drop::base(wire.to_pin) == "right")))) ? 1 : 0];
          if (pin->empty()) *pin = wire.to_pin;
        }
      }
      if (!out[0].empty() && !out[1].empty() && (effects[i].out.size() > 1)) break;
    }
    bool is_stereo = !in[1].empty() || !out[1].empty();
    for (const Effect& effect : effects) is_stereo |= effect.isStereo();
    const bool has_sides = !in[0].empty() && !in[1].empty() && (in[0] != in[1]);
    if (in[1] == in[0]) in[1] = "";

    // the wires between them go away, and come back in another way

    SMIE_Strings wired;
    for (size_t i=AGraph->wires.size(); i-- > 0; ) {
      const SMIE_Wire wire = AGraph->wires[i];
      bool is_old = (wire.to_node == AContainer) && ((wire.to_pin == out[0]) || (wire.to_pin == out[1]));
      for (const Effect& effect : effects) is_old |= (wire.to_node == effect.name) && has(effect.in,wire.to_pin);
      if (!is_old) continue;
      for (const std::string& name : { wire.to_node, wire.from_node }) wired.push_back(name);
      AGraph->wires.erase(AGraph->wires.begin() + i);
    }
    const int count = is_stereo ? 2 : 1;
    makePins(AGraph,AContainer,ways.type,in,count,true,AIsNew);
    makePins(AGraph,AContainer,ways.type,out,count,false,AIsNew);
    for (int i=0; i<count; i++) { ways.in.push_back(in[i]); ways.out.push_back(out[i]); }
    const std::string names[2] = { ways.out[0], is_stereo ? ways.out[1] : "" };
    for (SMIE_Wire& wire : AGraph->wires) {                          // on the outside. a new pin for the right side gets what the left one had
      if (is_stereo && (wire.from_node == AContainer) && (wire.from_pin == names[0]) && (SMIE_Drop::base(wire.to_pin) == "right") && !isUsed(*AGraph,AContainer,names[1],AContainer)) wire.from_pin = "";
    }
    for (SMIE_Wire& wire : AGraph->wires) if (wire.from_pin.empty()) wire.from_pin = names[1];
    if (is_stereo && !AGraph->findInputWire(AContainer,ways.in[1])) {
      const SMIE_Wire* wire = AGraph->findInputWire(AContainer,ways.in[0]);
      if (wire) AGraph->wires.push_back({ wire->from_node, wire->from_pin, AContainer, ways.in[1] });
    }
    SMIE_Strings order;
    for (size_t i=0; i<effects.size(); i++) {
      if (is_stereo && effects[i].isMono() && !(has_sides && has(wired,effects[i].name))) effects[i] = makeStereo(AGraph,ALibrary,effects[i].name);
      order.push_back(effects[i].name);
    }
    SMIE_Node* node = &getNode(AGraph,AContainer);
    node->is_order = true;
    node->choices = order;
    AGraph->updateChoices();
    for (size_t i=0; i<effects.size(); i++) connect(AGraph,AContainer,ways,effects[i],is_right[i]);
    for (const Effect& effect : effects) SMIE_Choice::connectNotes(AGraph,ALibrary,effect.name);
    return "";
  }

  //----------

  // the effects in the order they have now. if some of them have to be together, they are put in a container, and it returns true: look again

  static bool putSomeTogether(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, std::vector<Effect>* AEffects, std::string* AError) {
    std::vector<Effect> all;
    for (const std::string& name : getInside(AGraph,AContainer)) {
      const Effect effect = getEffect(*AGraph,ALibrary,name);
      if (effect.isOk()) all.push_back(effect);
    }
    std::stable_sort(all.begin(),all.end(),[AGraph](const Effect& a, const Effect& b) {
      const SMIE_Node& first = getNode(AGraph,a.name);
      const SMIE_Node& second = getNode(AGraph,b.name);
      return (first.xpos != second.xpos) ? (first.xpos < second.xpos) : (first.ypos < second.ypos);
    });
    auto find = [&all](const std::string& AName) { for (size_t i=0; i<all.size(); i++) if (all[i].name == AName) return (int)i; return -1; };

    // how many there are before it, and the ones that are connected to each other have the same chain

    const int count = (int)all.size();
    std::vector<int> depth(count,0), chain(count);
    for (int i=0; i<count; i++) chain[i] = i;
    for (int i=0; i<=count; i++) {
      bool is_done = true;
      for (const SMIE_Wire& wire : AGraph->wires) {
        const int from = find(wire.from_node), to = find(wire.to_node);
        if ((from < 0) || (to < 0)) continue;
        if (depth[to] < depth[from] + 1) { depth[to] = depth[from] + 1; is_done = false; }
        const int least = std::min(chain[from],chain[to]);
        if ((chain[from] != least) || (chain[to] != least)) { chain[from] = chain[to] = least; is_done = false; }
      }
      if (is_done) break;
      if (i == count) { *AError = "they go in a ring, so there is no first one"; return false; }
    }

    // can there be a border after this depth? not if a wire goes past something, or to another pin than where the sound goes

    SMIE_Strings together;
    for (int first=0; (first<count) && together.empty(); first++) {
      if (chain[first] != first) continue;
      int deepest = 0;
      for (int i=0; i<count; i++) if (chain[i] == first) deepest = std::max(deepest,depth[i]);
      std::vector<bool> is_bound(deepest + 1,false);              // this depth and the next one
      SMIE_Strings sources;                                         // what the first ones get from the outside
      for (const SMIE_Wire& wire : AGraph->wires) {
        const int to = find(wire.to_node);
        if ((to >= 0) && (chain[to] == first) && (depth[to] == 0) && has(all[to].in,wire.to_pin)) sources.push_back(wire.from_node + "." + wire.from_pin);
      }
      for (const SMIE_Wire& wire : AGraph->wires) {
        const int from = find(wire.from_node), to = find(wire.to_node);
        if ((to < 0) || (chain[to] != first)) continue;
        if (from < 0) {
          if ((wire.from_node == AContainer) && (depth[to] > 0) && has(sources,wire.from_node + "." + wire.from_pin)) for (int i=0; i<depth[to]; i++) is_bound[i] = true;
          continue;
        }
        const bool is_sound = has(all[from].out,wire.from_pin) && has(all[to].in,wire.to_pin);
        if (!is_sound || (depth[to] > depth[from] + 1)) for (int i=depth[from]; i<depth[to]; i++) is_bound[i] = true;
      }
      for (int begin=0; (begin<=deepest) && together.empty(); ) {
        int end = begin;
        while ((end < deepest) && is_bound[end]) end++;
        for (int i=0; i<count; i++) if ((chain[i] == first) && (depth[i] >= begin) && (depth[i] <= end)) together.push_back(all[i].name);
        if (together.size() < 2) together.clear();
        begin = end + 1;
      }
    }

    // or the same things for the left and the right side

    auto getChain = [&](int AFirst) {
      std::vector<int> result;
      for (int d=0; d<count; d++) for (int i=0; i<count; i++) if ((chain[i] == AFirst) && (depth[i] == d)) result.push_back(i);
      return result;
    };
    auto getSide = [&](const std::vector<int>& AChain) -> std::string {
      const SMIE_Wire* wire = AGraph->findInputWire(all[AChain[0]].name,all[AChain[0]].in[0]);
      const std::string in = (wire && (wire->from_node == AContainer)) ? getSideOutside(*AGraph,AContainer,wire->from_pin,true) : "";
      if (SMIE_Drop::isSide(in)) return SMIE_Drop::base(in);
      for (const SMIE_Wire& w : AGraph->wires) if ((w.from_node == all[AChain.back()].name) && (w.to_node == AContainer)) {
        const std::string out = getSideOutside(*AGraph,AContainer,w.to_pin,false);
        if (SMIE_Drop::isSide(out)) return SMIE_Drop::base(out);
      }
      return "";
    };
    for (int a=0; (a<count) && together.empty(); a++) {
      if (chain[a] != a) continue;
      for (int b=a+1; (b<count) && together.empty(); b++) {
        if (chain[b] != b) continue;
        const std::vector<int> first = getChain(a), second = getChain(b);
        bool is_same = (first.size() == second.size());
        for (size_t i=0; is_same && (i<first.size()); i++) is_same = all[first[i]].isMono() && all[second[i]].isMono() && (getNode(AGraph,all[first[i]].name).module == getNode(AGraph,all[second[i]].name).module);
        if (!is_same) continue;
        const std::string side = getSide(first), other = getSide(second);
        if (side.empty() || other.empty() || (side == other)) continue;
        for (size_t i=0; i<first.size(); i++) putInside(AGraph,ALibrary,{ all[(side == "left") ? first[i] : second[i]].name, all[(side == "left") ? second[i] : first[i]].name });
        return true;
      }
    }
    if (!together.empty()) { putInside(AGraph,ALibrary,together); return true; }

    // each chain from its first to its last

    AEffects->clear();
    for (int i=0; i<count; i++) if (chain[i] == i) for (int index : getChain(i)) AEffects->push_back(all[index]);
    return false;
  }

  // which side is it on the outside of the container? a pin has often got its name from what is inside

  static std::string getSideOutside(const SMIE_Graph& AGraph, const std::string& AContainer, const std::string& APin, bool AIsInput) {
    const SMIE_Wire* wire = AIsInput ? AGraph.findInputWire(AContainer,APin) : nullptr;
    if (wire && SMIE_Drop::isSide(wire->from_pin)) return wire->from_pin;
    for (const SMIE_Wire& w : AGraph.wires) if (!AIsInput && (w.from_node == AContainer) && (w.from_pin == APin) && SMIE_Drop::isSide(w.to_pin)) return w.to_pin;
    return APin;
  }

  // the name says what they are: filters, if all of them are filters

  static void putInside(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const SMIE_Strings& ANames) {
    const std::string module = getNode(AGraph,ANames[0]).module;
    bool is_same = true;
    for (const std::string& name : ANames) is_same &= (getNode(AGraph,name).module == module);
    std::string name = (is_same && (module != "container")) ? module + "s" : SMIE_Choice::findFreeName(*AGraph,"container");
    if (AGraph->findNode(name) >= 0) name = SMIE_Choice::findFreeName(*AGraph,name);
    SMIE_Containers::pack(AGraph,ALibrary,ANames,name);
    const Effect effect = getEffect(*AGraph,ALibrary,name);
    std::string in[2], out[2];
    for (size_t i=0; i<effect.in.size(); i++) in[i] = effect.in[i];
    for (size_t i=0; i<effect.out.size(); i++) out[i] = effect.out[i];
    if (effect.isOk()) makePins(AGraph,name,effect.type,in,(int)effect.in.size(),true,true);
    if (effect.isOk()) makePins(AGraph,name,effect.type,out,(int)effect.out.size(),false,true);
  }

  //----------

  static bool isUsed(const SMIE_Graph& AGraph, const std::string& ANode, const std::string& APin, const std::string& ANotIn) {
    for (const SMIE_Wire& wire : AGraph.wires) if ((wire.from_node == ANode) && (wire.from_pin == APin) && (AGraph.getScope(wire) != ANotIn)) return true;
    return false;
  }

  // the pins that the sound goes through come before the others, because the first one in belongs to the first one out.
  // on a new container they also get names that say what they are. ANames: "" = there isn't one yet

  static void makePins(SMIE_Graph* AGraph, const std::string& AContainer, SMIE_PinType AType, std::string* ANames, int ACount, bool AIsInput, bool AIsNew) {
    SMIE_Module* box = &getNode(AGraph,AContainer).box;
    SMIE_Pins* pins = AIsInput ? &box->inputs : &box->outputs;
    for (int i=ACount; i-- > 0; ) {
      const std::string usual = (ACount == 1) ? (AIsInput ? "in" : "out") : (std::string(i ? "right" : "left") + (AIsInput ? "" : "_out"));
      SMIE_Pin pin;
      pin.name = usual;
      pin.type = AType;
      if (ANames[i].empty()) for (int j=2; (SMIE_Module::findPin(box->inputs,pin.name) >= 0) || (SMIE_Module::findPin(box->outputs,pin.name) >= 0); j++) pin.name = usual + std::to_string(j);
      else {
        pin.name = ANames[i];
        for (int j=1; AIsNew && (j < 100); j++) {
          const std::string name = usual + ((j > 1) ? std::to_string(j) : "");
          if (SMIE_Containers::renamePin(AGraph,AContainer,ANames[i],name).empty()) { pin.name = name; break; }
        }
        const int index = SMIE_Module::findPin(*pins,pin.name);
        pin = (*pins)[index];
        pins->erase(pins->begin() + index);
      }
      pins->insert(pins->begin(),pin);
      ANames[i] = pin.name;
    }
  }

  // the ones it has

  static Ways getWays(SMIE_Graph* AGraph, const std::string& AContainer) {
    Ways result;
    const SMIE_Node& node = getNode(AGraph,AContainer);
    for (size_t i=0; i<node.box.inputs.size(); i++) {
      const int pin = SMIE_Graph::findPairOut(node,(int)i);
      if ((pin < 0) || (!result.in.empty() && (node.box.inputs[i].type != result.type)) || (result.in.size() == 2)) continue;
      result.type = node.box.inputs[i].type;
      result.in.push_back(node.box.inputs[i].name);
      result.out.push_back(node.box.outputs[pin].name);
    }
    return result;
  }

  static Ways addWays(SMIE_Graph* AGraph, const std::string& AContainer, SMIE_PinType AType, bool AIsStereo) {
    std::string in[2], out[2];
    const int count = AIsStereo ? 2 : 1;
    makePins(AGraph,AContainer,AType,in,count,true,true);
    makePins(AGraph,AContainer,AType,out,count,false,true);
    Ways result;
    result.type = AType;
    for (int i=0; i<count; i++) { result.in.push_back(in[i]); result.out.push_back(out[i]); }
    return result;
  }

  // one way out with two in goes to both sides, but an effect with only one side is only on that side

  static void connect(SMIE_Graph* AGraph, const std::string& AContainer, const Ways& AWays, const Effect& AEffect, bool AIsRight=false) {
    const size_t count = AWays.in.size();
    const size_t right = (AIsRight && (count > 1)) ? 1 : 0;
    for (size_t i=0; (i<AEffect.in.size()) && (i<count); i++) {
      if (!AGraph->findInputWire(AEffect.name,AEffect.in[i])) AGraph->wires.push_back({ AContainer, AWays.in[(AEffect.in.size() == 1) ? right : i], AEffect.name, AEffect.in[i] });
    }
    auto connectOut = [&](const std::string& AFrom, const std::string& ATo) {
      for (const SMIE_Wire& wire : AGraph->wires) if ((wire.from_node == AEffect.name) && (wire.to_node == AContainer) && (wire.to_pin == ATo)) return;
      AGraph->wires.push_back({ AEffect.name, AFrom, AContainer, ATo });
    };
    for (size_t i=0; i<count; i++) {
      if (AEffect.isMono() && (i != right)) continue;
      connectOut(AEffect.out[std::min(i,AEffect.out.size() - 1)],AWays.out[i]);
    }
  }

  //----------

  // from the pins in, through all of these, and to the pins out. instead of each of them beside the others

  static void connectInOrder(SMIE_Graph* AGraph, const std::string& AContainer, const SMIE_Strings& ANames) {
    const SMIE_Node node = getNode(AGraph,AContainer);
    for (size_t i=0; i<node.box.inputs.size(); i++) {
      const int output = SMIE_Graph::findPairOut(node,(int)i);
      if (output < 0) continue;
      const std::string in = node.box.inputs[i].name, out = node.box.outputs[output].name;
      SMIE_Wire last = { AContainer, in, AContainer, out };
      for (const std::string& name : ANames) {
        int found = -1;
        for (size_t j=0; j<AGraph->wires.size(); j++) if ((AGraph->wires[j].from_node == name) && (AGraph->wires[j].to_node == AContainer) && (AGraph->wires[j].to_pin == out)) found = (int)j;
        for (SMIE_Wire& wire : AGraph->wires) {
          if ((wire.from_node != AContainer) || (wire.from_pin != in) || (wire.to_node != name)) continue;
          wire.from_node = last.from_node;
          wire.from_pin = last.from_pin;
        }
        if (found < 0) continue;
        last.from_node = name;
        last.from_pin = AGraph->wires[found].from_pin;
        AGraph->wires.erase(AGraph->wires.begin() + found);
      }
      if ((last.from_node != AContainer) || (ANames.size() == node.choices.size())) AGraph->wires.push_back(last);
    }
  }

  //----------

  // an effect with only one side becomes a container with two of them. its knobs are for both

  static Effect makeStereo(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AName) {
    const Effect effect = getEffect(*AGraph,ALibrary,AName);
    for (size_t i=0; i<AGraph->knobs.size(); i++) {                  // a knob for something deeper inside gets pins all the way out
      while (true) {
        const int node = AGraph->findNode(AGraph->knobs[i].node);
        if ((node < 0) || (AGraph->nodes[node].name == AName) || !AGraph->isInside(AGraph->nodes[node],AName)) break;
        const std::string parent = AGraph->nodes[node].parent, name = AGraph->nodes[node].name, pin = AGraph->knobs[i].pin;
        SMIE_Containers::exposePin(AGraph,ALibrary,parent,name,pin,true);
      }
    }
    const std::string left = findName(*AGraph,AName + "_left");
    AGraph->renameNode(AName,left);
    SMIE_Containers::pack(AGraph,ALibrary,{ left },AName);
    const SMIE_Module module = *SMIE_Graph::findModule(ALibrary,getNode(AGraph,left));         // a copy, because the graph changes
    for (const SMIE_Pin& pin : module.inputs) {
      if ((pin.type == SMIE_PIN_PARAM) && !AGraph->findInputWire(left,pin.name)) SMIE_Containers::exposePin(AGraph,ALibrary,AName,left,pin.name,true);
    }
    Effect result;
    result.name = AName;
    result.type = effect.type;
    std::string in[2], out[2];
    makePins(AGraph,AName,effect.type,in,2,true,true);
    makePins(AGraph,AName,effect.type,out,2,false,true);
    const std::string right = copyAll(AGraph,left,findName(*AGraph,AName + "_right"));
    const float width = 260.0f;
    getNode(AGraph,right).xpos += width;
    const std::vector<SMIE_Wire> wires = AGraph->wires;
    for (const SMIE_Wire& wire : wires) if ((wire.to_node == left) && (wire.from_node == AName)) AGraph->wires.push_back({ AName, wire.from_pin, right, wire.to_pin });
    for (int i=0; i<2; i++) {
      AGraph->wires.push_back({ AName, in[i], i ? right : left, effect.in[0] });
      AGraph->wires.push_back({ i ? right : left, effect.out[0], AName, out[i] });
      result.in.push_back(in[i]);
      result.out.push_back(out[i]);
    }
    return result;
  }

  static std::string findName(const SMIE_Graph& AGraph, const std::string& AName) { return (AGraph.findNode(AName) < 0) ? AName : SMIE_Choice::findFreeName(AGraph,AName); }

  // also what is inside, and the wires there. returns the new name

  static std::string copyAll(SMIE_Graph* AGraph, const std::string& AName, const std::string& ANew) {
    std::map<std::string,std::string> names = { { AName, ANew } };
    const std::vector<SMIE_Node> nodes = AGraph->nodes;
    for (const SMIE_Node& node : nodes) if (AGraph->isInside(node,AName)) names[node.name] = "";
    for (const SMIE_Node& node : nodes) {
      if (!names.count(node.name)) continue;
      if (names[node.name].empty()) names[node.name] = SMIE_Choice::findFreeName(*AGraph,node.name + "_");
      SMIE_Node copy = node;
      copy.name = names[node.name];
      AGraph->nodes.push_back(copy);
    }
    for (SMIE_Node& node : AGraph->nodes) {
      bool is_new = false;
      for (const auto& name : names) is_new |= (name.second == node.name);
      if (!is_new) continue;
      if (names.count(node.parent)) node.parent = names[node.parent];
      for (std::string& name : node.choices) if (names.count(name)) name = names[name];
    }
    const std::vector<SMIE_Wire> wires = AGraph->wires;
    for (const SMIE_Wire& wire : wires) {
      const bool is_inside = names.count(wire.from_node) && names.count(wire.to_node) && ((wire.from_node != AName) || (AGraph->getScope(wire) == AName));
      if (is_inside) AGraph->wires.push_back({ names[wire.from_node], wire.from_pin, names[wire.to_node], wire.to_pin });
    }
    return ANew;
  }

};

//----------------------------------------------------------------------
#endif
