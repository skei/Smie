#ifndef smie_copies_included
#define smie_copies_included
//----------------------------------------------------------------------

/*
  making a container that runs several copies of what is inside. see smie_graph.h for what it is.

  copies that are exactly the same are only louder, so what makes sound in there is tuned a little differently in each.
  if there is nothing to tune, a module that knows which copy it is comes in, to be connected to something
*/

#include "graph/smie_container.h"
#include "graph/smie_drop.h"

#define SMIE_USUAL_COPIES 4

//----------------------------------------------------------------------

class SMIE_Copies {

public:

  // returns "" if ok, else why not. AGraph can be half changed then. 1 = an ordinary container again

  static std::string change(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer, int ACopies) {
    SMIE_Node* node = &AGraph->nodes[AGraph->findNode(AContainer)];
    const bool was_one = (node->copies < 2);
    if (was_one && (ACopies < 2)) return "";
    if (was_one && ((SMIE_Module::findPin(node->box.inputs,"copies") >= 0) || (SMIE_Module::findPin(node->box.outputs,"copies") >= 0))) return "there is already a pin called copies. rename it first";
    AGraph->setCopies(AContainer,ACopies);
    if (ACopies < 2) SMIE_Containers::removePin(AGraph,ALibrary,AContainer,"copies");
    else if (was_one && !usesNumber(*AGraph,ALibrary,AContainer)) makeDifferent(AGraph,ALibrary,AContainer);
    return "";
  }

private:

  // is there something inside that is different in each copy? what only begins in another place isn't enough

  static bool usesNumber(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& AContainer) {
    for (const SMIE_Node& node : AGraph.nodes) {
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      if (module && AGraph.isInside(node,AContainer) && (SMIE_Graph::uses(*module,"copy_number") || SMIE_Graph::uses(*module,"copy_count"))) return true;
    }
    return false;
  }

  // does it make a tone? a filter has freq too, but something comes into it

  static bool isTone(const SMIE_Module& AModule) {
    int pin = SMIE_Module::findPin(AModule.inputs,"freq");
    if ((pin < 0) || (AModule.inputs[pin].type != SMIE_PIN_PARAM)) return false;
    for (const SMIE_Pin& input : AModule.inputs) if (SMIE_Drop::isForSound(input)) return false;
    return true;
  }

  static std::string findFreeName(const SMIE_Graph& AGraph, const std::string& ABase) {
    int number = 1;
    while (AGraph.findNode(ABase + std::to_string(number)) >= 0) number++;
    return ABase + std::to_string(number);
  }

  //----------

  static std::string add(SMIE_Graph* AGraph, const std::string& AModule, float AXpos, float AYpos, const std::string& AParent) {
    const std::string name = findFreeName(*AGraph,AModule);
    AGraph->addNode(name,AModule,AXpos,AYpos);
    AGraph->nodes.back().parent = AParent;
    AGraph->nodes.back().show = true;
    return name;
  }

  // the ones that get their freq from the same place share one copy_tune

  static void makeDifferent(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, const std::string& AContainer) {
    SMIE_Strings tones;
    float x = 1e9f, y = 1e9f, top = 1e9f;
    for (const SMIE_Node& node : AGraph->nodes) {
      if (node.parent != AContainer) continue;
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      x = fminf(x,node.xpos);
      top = fminf(top,node.ypos);
      if (!module || !isTone(*module)) continue;
      tones.push_back(node.name);
      y = fminf(y,node.ypos);
    }
    if (tones.empty() || !ALibrary.find("copy_tune")) {
      if ((x < 1e9f) && ALibrary.find("copy")) add(AGraph,"copy",x,top - 120.0f,AContainer);
      return;
    }
    for (SMIE_Node& node : AGraph->nodes) if ((node.parent == AContainer) && (node.ypos >= y)) node.ypos += 120.0f;       // room for it
    std::map<std::string,std::string> made;         // where freq comes from -> the module that is put there
    for (const std::string& tone : tones) {
      const SMIE_Wire* wire = AGraph->findInputWire(tone,"freq");
      const bool is_moved = wire && AGraph->isMover(ALibrary,*wire);      // then it has its own value too, so it can't share
      const std::string source = wire ? wire->from_node + "." + wire->from_pin : "";
      if (wire && !is_moved && made.count(source)) {
        AGraph->connect(ALibrary,{ made[source], "out", tone, "freq" });
        continue;
      }
      const SMIE_Wire from = wire ? *wire : SMIE_Wire();
      const int node = AGraph->findNode(tone);
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,AGraph->nodes[node]);
      const float value = SMIE_Graph::getValue(AGraph->nodes[node],module->inputs[SMIE_Module::findPin(module->inputs,"freq")]);
      const std::string tune = add(AGraph,"copy_tune",AGraph->nodes[node].xpos,y,AContainer);
      if (wire && !is_moved) made[source] = tune;
      if (!wire || is_moved) {
        AGraph->setValue(AGraph->findNode(tune),"freq",value);
        for (SMIE_Knob& knob : AGraph->knobs) if ((knob.node == tone) && (knob.pin == "freq")) knob.node = tune;
      }
      if (!source.empty()) AGraph->connect(ALibrary,{ from.from_node, from.from_pin, tune, "freq" });
      AGraph->connect(ALibrary,{ tune, "out", tone, "freq" });
    }
  }

};

//----------------------------------------------------------------------
#endif
