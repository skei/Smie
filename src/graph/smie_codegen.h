#ifndef smie_codegen_included
#define smie_codegen_included
//----------------------------------------------------------------------

/*
  graph -> c source. plain c99, one .c and one .h file.
  the result is meant to be read by people, and to be used outside of smie
*/

#include <set>
#include "graph/smie_gfx.h"
#include "graph/smie_graph.h"
#include "graph/smie_fast.h"
#include "graph/smie_midi.h"
#include "graph/smie_notes.h"

//----------------------------------------------------------------------

struct SMIE_CodeOptions {
  std::string prefix      = "patch";  // all public names start with this
  bool        live        = false;    // to be compiled and played at once: errors point at the .mod files,
                                      // and there are tables with where the params and states are
};

//----------------------------------------------------------------------

class SMIE_CodeGenerator {

private:

  SMIE_Graph                MGraph;                 // without containers
  const SMIE_Library&       MLibrary;
  SMIE_CodeOptions          MOptions;
  std::vector<int>          MOrder  = {};           // for what is done for each sample
  std::vector<int>          MBlockOrder = {};       // and once per block
  std::vector<std::vector<SMIE_Group>> MPaths = {}; // for each node: what it must be together with in the code
  std::vector<bool>         MIsVoice = {};      // for each node: does it run once for each voice?
  std::vector<bool>         MIsAfter = {};      // or after all of them?
  bool                      MHasNotes = false;
  std::string               MHeader = "";
  std::string               MSource = "";
  size_t                    MLines = 0;                     // in the first MCounted letters of it
  size_t                    MCounted = 0;

public:

  SMIE_CodeGenerator(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const SMIE_CodeOptions& AOptions)
  : MGraph(AGraph)
  , MLibrary(ALibrary)
  , MOptions(AOptions) {
  }

  //----------

  // does anything follow the tempo?

  bool usesSong() const {
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      for (const char* name : { "song_tempo", "song_beat", "song_playing" }) {
        if (scanCode(module.block.code,name) || scanCode(module.sample.code,name) || scanCode(module.early.code,name)) return true;
      }
    }
    return false;
  }

  // is there a module that can use a sound file?

  bool hasFiles() const {
    for (const SMIE_Node& node : MGraph.nodes) if (!getModule(node).files.empty()) return true;
    return false;
  }

  //----------

  //----------

  const std::string& getHeader() const { return MHeader; }
  const std::string& getSource() const { return MSource; }

  bool hasSounds() const {
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const std::string& file : getModule(node).files) if (!node.getFile(file).empty()) return true;
    }
    return false;
  }

  // the files with pictures that gfx: draws, once each. "which" in the canvas is the place in this list

  SMIE_Strings getPictures() const {
    SMIE_Strings result;
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      for (const SMIE_ModulePicture& picture : module.pictures) {
        const std::string path = MLibrary.getPicture(module,picture,node.getFile(picture.name));
        if (!path.empty() && (std::find(result.begin(),result.end(),path) == result.end())) result.push_back(path);
      }
    }
    return result;
  }

  // the libraries the code needs, once each

  SMIE_Links getLinks() const {
    SMIE_Links result;
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      addLinks(module.links,&result);
      for (const std::string& name : MLibrary.getUnits(module)) {
        const SMIE_Shared* shared = MLibrary.findShared(name);
        if (shared) addLinks(shared->links,&result);
      }
    }
    return result;
  }

  // the ones that must be there when it is used too: sndfile, fftw3f

  static std::string getNeeded(const SMIE_Links& ALinks) {
    std::string result;
    for (const SMIE_Link& link : ALinks) if (!link.isInside()) result += (result.empty() ? "" : ", ") + link.name;
    return result;
  }

  bool hasClose() const {
    for (const SMIE_Node& node : MGraph.nodes) if (getModule(node).hasClose()) return true;
    return false;
  }

  // what the code was made from. there are no containers or loose pins in it

  const SMIE_Graph& getGraph() const { return MGraph; }

  //----------

  // is it one of several in a container? the first of them has the knobs, lists, files and pictures, and the others use those

  static bool isCopy(const SMIE_Node& ANode) { return !ANode.copy_of.empty(); }

  const std::string& getOwner(const std::string& AName) const {
    int node = MGraph.findNode(AName);
    return (node >= 0) ? MGraph.nodes[node].getOwner() : AName;
  }

  //----------

  // empty if ok

  SMIE_Strings generate() {
    MHeader = "";
    MSource = "";
    MLines = MCounted = 0;
    SMIE_Strings errors = MGraph.check(MLibrary);
    if (!errors.empty()) return errors;
    if (MGraph.needsFlatten()) {
      SMIE_Graph flat;
      std::string error = MGraph.flatten(MLibrary,&flat);
      if (!error.empty()) return { error };
      MGraph = flat;
    }
    errors = checkNames();
    if (errors.empty()) errors = checkShared();
    if (!errors.empty()) return errors;
    MGraph.useParams(MLibrary);
    MGraph.sort(MLibrary,&MOrder,&MBlockOrder);
    MIsVoice = MGraph.findVoiceNodes(MLibrary);
    MPaths = MGraph.findPaths(MLibrary,MIsVoice);
    MIsAfter = MGraph.findNodesAfterVoices(MLibrary,MIsVoice);
    MHasNotes = MGraph.hasNotes(MLibrary);
    std::string fast = findFastParts();
    if (!fast.empty()) return { fast };
    writeHeader();
    writeSource();
    return errors;
  }

  //----------

  // can knob number AIndex be different for each note? call this after generate()

  bool isNoteKnob(int AIndex) const {
    if ((AIndex < 0) || (AIndex >= (int)MGraph.knobs.size())) return false;
    const SMIE_Node& node = MGraph.nodes[MGraph.findNode(MGraph.knobs[AIndex].node)];
    const SMIE_Module& module = getModule(node);
    return getNoteKnob(node,module.inputs[SMIE_Module::findPin(module.inputs,MGraph.knobs[AIndex].pin)]) >= 0;
  }

  // in stereo. the first is main_out, and more_out has the others

  int getNumOutputs() const {
    int result = 1;
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      if (!usesMoreOut(module)) continue;
      if (MOptions.live) return SMIE_MAX_OUTPUTS;
      int pin = SMIE_Module::findPin(module.inputs,"number");             // if it never changes, we know
      bool changes = (pin < 0) || MGraph.findInputWire(node.name,"number");
      for (const SMIE_Knob& knob : MGraph.knobs) if ((knob.node == node.name) && (knob.pin == "number")) changes = true;
      if (changes) return SMIE_MAX_OUTPUTS;
      result = std::max(result,std::min((int)(MGraph.getValue(node,module.inputs[pin]) + 0.5f),SMIE_MAX_OUTPUTS));
    }
    return result;
  }

  // how many notes there can be at the same time

  int getNumVoices() const {
    if (!MHasNotes) return 0;
    return (MGraph.info.mode == "poly") ? MGraph.info.voices : 1;
  }

  //----------

  // turns any text into something that can be used as prefix

  static std::string makePrefix(const std::string& AText) {
    std::string result;
    for (char c : AText) {
      if ((c >= 'A') && (c <= 'Z')) c = c - 'A' + 'a';
      if (SMIE_IsNameChar(c)) result += c;
      else if (!result.empty() && (result.back() != '_')) result += '_';
    }
    while (!result.empty() && (result.back() == '_')) result.pop_back();
    while (!result.empty() && (result[0] == '_')) result.erase(0,1);
    if (!SMIE_IsName(result)) result = "patch_" + result;
    return result;
  }

//------------------------------
public: // code snippets
//------------------------------

  // looks for a name in c code. skips comments, strings, and members of other things (x.name, x->name).
  // if AReplace is given, the name is replaced, and the result is put in AResult

  static bool scanCode(const std::string& ACode, const std::string& AName, const std::string* AReplace=nullptr, std::string* AResult=nullptr) {
    bool found = false;
    size_t i = 0;
    size_t size = ACode.size();
    char previous = 0;    // last character that isn't a space
    char previous2 = 0;   // the one before that
    while (i < size) {
      size_t start = i;
      char c = ACode[i];
      bool is_match = false;
      bool is_blank = false;
      if ((c == '/') && (i + 1 < size) && (ACode[i+1] == '/')) {
        while ((i < size) && (ACode[i] != '\n')) i++;
        is_blank = true;
      }
      else if ((c == '/') && (i + 1 < size) && (ACode[i+1] == '*')) {
        size_t end = ACode.find("*/",i+2);
        i = (end == std::string::npos) ? size : end + 2;
        is_blank = true;
      }
      else if ((c == '"') || (c == '\'')) {
        i++;
        while ((i < size) && (ACode[i] != c) && (ACode[i] != '\n')) i += (ACode[i] == '\\') ? 2 : 1;
        i = (i < size) ? i + 1 : size;
      }
      else if (SMIE_IsDigit(c)) {
        while ((i < size) && (SMIE_IsNameChar(ACode[i]) || (ACode[i] == '.'))) i++;
      }
      else if (SMIE_IsNameStart(c)) {
        while ((i < size) && SMIE_IsNameChar(ACode[i])) i++;
        bool is_member = (previous == '.') || ((previous == '>') && (previous2 == '-'));
        is_match = !is_member && (ACode.compare(start,i-start,AName) == 0);
      }
      else {
        is_blank = (c == ' ') || (c == '\t') || (c == '\n');
        i++;
      }
      if (is_match) found = true;
      if (AResult) {
        if (is_match && AReplace) *AResult += *AReplace;
        else AResult->append(ACode,start,i-start);
      }
      if (!is_blank) {
        previous2 = (i - start > 1) ? ACode[i-2] : previous;
        previous = ACode[i-1];
      }
    }
    return found;
  }

//------------------------------
private:
//------------------------------

  const SMIE_Module& getModule(const SMIE_Node& ANode) const {
    return *SMIE_Graph::findModule(MLibrary,ANode);
  }

  //----------

  // two different things must not end up with the same name in the generated code

  SMIE_Strings checkNames() {
    SMIE_Strings errors;
    std::set<std::string> names;
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      for (int i=0; i<2; i++) {
        for (const SMIE_Pin& pin : (i == 0) ? module.inputs : module.outputs) {
          std::string name = node.name + "_" + pin.name;
          if (!names.insert(name).second) errors.push_back(node.name + ": '" + name + "' is already used by something else. rename it");
        }
      }
      for (const SMIE_List& list : module.lists) {
        std::string name = node.name + "_" + list.name;
        if (!names.insert(name).second) errors.push_back(node.name + ": '" + name + "' is already used by something else. rename it");
      }
    }
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      for (int i=0; i<2; i++) {
        for (const SMIE_Pin& pin : (i == 0) ? module.inputs : module.outputs) {
          if (names.count(pin.name)) errors.push_back(node.name + ": the pin '" + pin.name + "' has the same name as something else in the graph");
        }
      }
    }
    return errors;
  }

  //----------

  int countFiles() const {
    size_t result = 0;
    for (const SMIE_Node& node : MGraph.nodes) if (!isCopy(node)) result += getModule(node).files.size();
    return (int)result;
  }

  //----------

  static void addLinks(const SMIE_Links& AFrom, SMIE_Links* ATo) {
    for (const SMIE_Link& link : AFrom) {
      bool found = false;
      for (const SMIE_Link& other : *ATo) if ((other.name == link.name) && (other.is_package == link.is_package)) found = true;
      if (!found) ATo->push_back(link);
    }
  }

  //----------

  // are the units there?

  SMIE_Strings checkShared() {
    SMIE_Strings errors;
    std::set<std::string> done;
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      if (!done.insert(module.name).second) continue;
      for (const std::string& name : MLibrary.getUnits(module)) {
        const SMIE_Shared* shared = MLibrary.findShared(name);
        if (!shared) errors.push_back(SMIE_Error(module.file,module.uses_line,"there is no unit called " + name + ": no " + name + ".h in the folder with modules"));
        else if (!shared->error.empty() && (std::find(errors.begin(),errors.end(),shared->error) == errors.end())) errors.push_back(shared->error);
      }
    }
    return errors;
  }

  //----------

  // is anything listening to midi controllers? they are always there with notes

  bool hasControls() const {
    return MHasNotes || usesLastNote() || isAnywhere("midi_controls");
  }

  bool usesLastNote() const {
    for (const char* name : { "key", "gate", "velocity", "bend", "number", "held", "keys", "velocities" }) if (isAnywhere(std::string("last_note_") + name)) return true;
    return false;
  }

  static bool isIn(const SMIE_Module& AModule, const std::string& AName) {
    return scanCode(AModule.block.code,AName) || scanCode(AModule.sample.code,AName) || scanCode(AModule.early.code,AName);
  }

  bool isAnywhere(const std::string& AName) const {
    for (const SMIE_Node& node : MGraph.nodes) if (isIn(getModule(node),AName)) return true;
    return false;
  }

  //----------

  // does anything go out? and the nodes that can start notes. each has a place for the note, or one in each voice

  bool hasSends() const { return isAnywhere("note_send") || isAnywhere("midi_send"); }

  SMIE_Strings getSenders(bool AVoices) const {
    SMIE_Strings result;
    for (const SMIE_Node& node : MGraph.nodes) {
      if ((isVoice(node) == AVoices) && isIn(getModule(node),"note_send")) result.insert(result.end(),countSent(getModule(node)),node.name);
    }
    return result;
  }

  // how many notes a module can have at the same time

  int countSent(const SMIE_Module& AModule) const { return isIn(AModule,"note_send_part") ? 16 : 1; }

  std::string getSenderPlace(const SMIE_Node& ANode) const {
    SMIE_Strings names = getSenders(isVoice(ANode));
    return (isVoice(ANode) ? "voice->sent_notes[" : "self->sent_notes[") + std::to_string(std::find(names.begin(),names.end(),ANode.name) - names.begin()) + "]";
  }

  // does midi that nobody uses go straight through?

  bool hasPass() const { return MGraph.info.pass && hasControls() && MGraph.isNoteEffect(MLibrary); }

  // is somebody using it? c code that is true then, for what comes in: type is the status without the channel

  std::string getTaken() const {
    std::string result = MHasNotes ? "((type == 0xb0) && (data1 == 64))" : "0";                 // the pedal
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      for (const SMIE_Taken& taken : module.takes) {
        int index = SMIE_Module::findPin(module.inputs,taken.pin);
        if (index < 0) continue;
        const SMIE_Pin& pin = module.inputs[index];
        bool is_wired = false, is_controller = (taken.what == "controller");
        for (const SMIE_Wire& wire : MGraph.wires) if ((wire.to_node == node.name) && (wire.to_pin == pin.name)) is_wired = is_controller || !isMoved(node,pin);
        std::string value = isMoved(node,pin) ? getMovedName(node,pin) : isParamValue(node,pin) ? "self->params." + node.getOwner() + "_" + pin.name : SMIE_FloatToCode(SMIE_Graph::getValue(node,pin));
        if (is_controller && is_wired) continue;                                                  // it can be any of them
        std::string text = (taken.what == "bend") ? "(type == 0xe0)" : (taken.what == "pressure") ? "(type == 0xd0)" : (taken.what == "timbre") ? "(type == 0xb0) && (data1 == 74)" : "(type == 0xb0) && (data1 == (int)(" + value + " + 0.5f))";
        if (!is_controller && !is_wired) text += " && (" + value + " > 0.5f)";
        result += "\n      || (" + text + ")";
      }
    }
    return result;
  }

  // lines that end with this are only there when they are needed

  std::string pickLines(const std::string& AText) const {
    std::string result, line;
    std::istringstream stream(AText);
    while (std::getline(stream,line)) {
      bool use = true;
      for (const char* mark : { "  /*last*/", "  /*send*/", "  /*pass*/" }) {
        size_t at = line.find(mark);
        if (at == std::string::npos) continue;
        use = (mark[4] == 'l') ? usesLastNote() : (mark[4] == 'p') ? hasPass() : !getSenders(true).empty();
        line.resize(at);
      }
      if (use) result += line + "\n";
    }
    return replacePrefix(result);
  }

  //----------

  bool isVoice(const SMIE_Node& ANode) const { return MIsVoice[MGraph.findNode(ANode.name)]; }

  bool hasState(const SMIE_Node& ANode) const {
    return getModule(ANode).state.code.find_first_not_of(" \t\r\n") != std::string::npos;
  }

  // where the state is

  std::string getStateName(const SMIE_Node& ANode) const {
    return (isVoice(ANode) ? "voice->" : "self->") + ANode.name;
  }

  //----------

  // a node called last_note, with the pin velocity, would get the name of something else

  static std::string getLocalName(const std::string& ANode, const std::string& APin) {
    std::string name = ANode + "_" + APin;
    return SMIE_IsName(name) ? name : name + "_pin";
  }

  // where an output is. params from voices are remembered until all samples are done

  std::string getOutputName(const std::string& ANode, const SMIE_Pin& APin) const {
    bool is_kept = (APin.type == SMIE_PIN_PARAM) && MIsVoice[MGraph.findNode(ANode)];
    return is_kept ? "voice->voice_values." + ANode + "_" + APin.name : getLocalName(ANode,APin.name);
  }

  std::string getOutputName(const SMIE_Wire& AWire) const {
    const SMIE_Module& module = getModule(MGraph.nodes[MGraph.findNode(AWire.from_node)]);
    return getOutputName(AWire.from_node,module.outputs[SMIE_Module::findPin(module.outputs,AWire.from_pin)]);
  }

  // signals that go to params: what the last sample was. kept in the struct called held_values

  bool isHeld(const SMIE_Wire& AWire) const { return MGraph.isHeld(MLibrary,AWire); }

  bool hasHeld(bool AVoices) const {
    for (const SMIE_Wire& wire : MGraph.wires) if (isHeld(wire) && (isHeldByVoice(wire) == AVoices)) return true;
    return false;
  }

  // one for each voice, if it both comes from and goes to a voice

  bool isHeldByVoice(const SMIE_Wire& AWire) const {
    return MIsVoice[MGraph.findNode(AWire.from_node)] && MIsVoice[MGraph.findNode(AWire.to_node)];
  }

  std::string getHeldName(const SMIE_Wire& AWire) const {
    return (isHeldByVoice(AWire) ? "voice->held_values." : "self->held_values.") + AWire.to_node + "_" + AWire.to_pin;
  }

  const SMIE_Pin& getInputPin(const SMIE_Wire& AWire) const {
    const SMIE_Module& module = getModule(MGraph.nodes[MGraph.findNode(AWire.to_node)]);
    return module.inputs[SMIE_Module::findPin(module.inputs,AWire.to_pin)];
  }

  // only after the last sample, so a param is the same through the whole block

  void writeHeld(bool AVoices, const std::string& AIndent) {
    if (!hasHeld(AVoices)) return;
    MSource += AIndent + "if (frame == frames - 1) {\n";
    for (const SMIE_Wire& wire : MGraph.wires) {
      if (!isHeld(wire) || (isHeldByVoice(wire) != AVoices)) continue;
      MSource += AIndent + "  " + getHeldName(wire) + " = " + (isMixed(wire) ? "voice_sum." + wire.to_node + "_" + wire.to_pin : getOutputName(wire)) + ";\n";
    }
    MSource += AIndent + "}\n";
  }

  // until there has been a block, it is the value of the param. one that moves it doesn't move it yet

  void writeHeldResets(bool AVoices) {
    for (const SMIE_Wire& wire : MGraph.wires) {
      if (!isHeld(wire) || (isHeldByVoice(wire) != AVoices)) continue;
      MSource += "  " + getHeldName(wire) + " = " + (MGraph.isMover(MLibrary,wire) ? "0.0f" : SMIE_FloatToCode(SMIE_Graph::getValue(MGraph.nodes[MGraph.findNode(wire.to_node)],getInputPin(wire)))) + ";\n";
    }
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) if (isMoved(node,pin) && (isVoice(node) == AVoices)) MSource += "  " + getMovedName(node,pin) + " = self->params." + node.getOwner() + "_" + pin.name + ";\n";
    }
  }

  void writeHeldStruct(bool AVoices) {
    if (!hasHeld(AVoices)) return;
    MSource += "  struct {\n";
    for (const SMIE_Wire& wire : MGraph.wires) if (isHeld(wire) && (isHeldByVoice(wire) == AVoices)) MSource += "    float " + wire.to_node + "_" + wire.to_pin + ";\n";
    MSource += "  } held_values;  /* signals that go to params: the last sample */\n";
    std::string moved;
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) if (isMoved(node,pin) && (isVoice(node) == AVoices)) moved += "    float " + node.name + "_" + pin.name + ";\n";
    }
    if (!moved.empty()) MSource += "  struct {\n" + moved + "  } moved_values;  /* knobs that something moves: where they are now */\n";
  }

  //----------

  // a param with a wire that moves it from where the knob is (moves). it still has its own value, and can be a knob.
  // where it is, is calculated once for each block, before anything else

  bool isMoved(const SMIE_Node& ANode, const SMIE_Pin& APin) const {
    return (APin.type == SMIE_PIN_PARAM) && MGraph.findInputWire(ANode.name,APin.name) && !MGraph.findDecider(MLibrary,ANode.name,APin.name);
  }

  // a signal that is the value of a param

  bool hasDecided() const {
    for (const SMIE_Wire& wire : MGraph.wires) if (isHeld(wire) && MGraph.findDecider(MLibrary,wire.to_node,wire.to_pin)) return true;
    return false;
  }

  bool hasMoved() const {
    for (const SMIE_Node& node : MGraph.nodes) for (const SMIE_Pin& pin : getModule(node).inputs) if (isMoved(node,pin)) return true;
    return false;
  }

  std::string getMovedName(const SMIE_Node& ANode, const SMIE_Pin& APin) const {
    return (isVoice(ANode) ? "voice->moved_values." : "self->moved_values.") + ANode.name + "_" + APin.name;
  }

  // ATurned: also what the host has turned for this note

  void writeMoved(const SMIE_Node& ANode, const std::string& AIndent, bool ATurned) {
    for (const SMIE_Pin& pin : getModule(ANode).inputs) {
      if (!isMoved(ANode,pin)) continue;
      const SMIE_Pin range = MGraph.getShownPin(ANode.name,pin);                // not further than the knob
      const std::string name = ANode.getOwner() + "_" + pin.name;            // copies share the knob, but not what moves it
      const std::string from = (ATurned && (getNoteKnob(ANode,pin) >= 0)) ? "voice->knob_values." : "self->params.";
      MSource += AIndent + getMovedName(ANode,pin) + " = " + MOptions.prefix + "_move(" + from + name + "," + getHeldName(*MGraph.findInputWire(ANode.name,pin.name)) + "," + SMIE_FloatToCode(range.min_value) + "," + SMIE_FloatToCode(range.max_value) + (range.is_log ? ",1);\n" : ",0);\n");
    }
  }

  //----------

  // from a voice to something that isn't: all the voices are added together

  bool isMixed(const SMIE_Wire& AWire) const {
    return MIsVoice[MGraph.findNode(AWire.from_node)] && !MIsVoice[MGraph.findNode(AWire.to_node)];
  }

  //----------

  // is there anything called ANode_APin in the params struct?

  bool isParamValue(const SMIE_Node& ANode, const SMIE_Pin& APin) const {
    return (APin.type == SMIE_PIN_PARAM) && !MGraph.findDecider(MLibrary,ANode.name,APin.name);
  }

  // a knob on something that is there once for each note, can be turned for one note.
  // returns the number of the knob, or -1

  int getNoteKnob(const SMIE_Node& ANode, const SMIE_Pin& APin) const {
    if (!isVoice(ANode) || !isParamValue(ANode,APin)) return -1;
    for (size_t i=0; i<MGraph.knobs.size(); i++) {
      if ((MGraph.knobs[i].node == ANode.getOwner()) && (MGraph.knobs[i].pin == APin.name)) return i;
    }
    return -1;
  }

  //----------

  // a module that only wants the last voice

  bool isFromLast(const SMIE_Wire& AWire) const {
    return isMixed(AWire) && (getModule(MGraph.nodes[MGraph.findNode(AWire.to_node)]).voices == SMIE_VOICES_LAST);
  }

  bool usesLast() const {
    for (const SMIE_Wire& wire : MGraph.wires) if (isFromLast(wire)) return true;
    return false;
  }

  //----------

  bool hasOwnValue(const SMIE_Node& ANode, const std::string& APin) const {
    if (MGraph.findInputWire(ANode.name,APin)) return true;
    for (const SMIE_Value& v : ANode.values) if (v.pin == APin) return true;
    return false;
  }

  //----------

  // where an input gets its value from

  std::string getInputCode(const SMIE_Node& ANode, const SMIE_Pin& APin) const {
    const SMIE_Wire* wire = MGraph.findInputWire(ANode.name,APin.name);
    if (!wire && SMIE_IsPointer(APin.type)) return "0";
    if (isMoved(ANode,APin)) return getMovedName(ANode,APin);
    if (wire && isHeld(*wire)) return MOptions.prefix + "_limit(" + getHeldName(*wire) + "," + SMIE_FloatToCode(APin.min_value) + "," + SMIE_FloatToCode(APin.max_value) + ")";
    if (wire) return isMixed(*wire) ? "voice_sum." + wire->to_node + "_" + wire->to_pin : getOutputName(*wire);
    if (getNoteKnob(ANode,APin) >= 0) return "voice->knob_values." + ANode.getOwner() + "_" + APin.name;
    if (APin.type == SMIE_PIN_PARAM) return "self->params." + ANode.getOwner() + "_" + APin.name;
    for (const SMIE_Value& v : ANode.values) if (v.pin == APin.name) return SMIE_FloatToCode(v.value);
    if (!APin.same_as.empty()) {
      const SMIE_Module& module = getModule(ANode);
      std::string other = APin.same_as;
      if (!APin.or_same_as.empty() && !hasOwnValue(ANode,other)) other = APin.or_same_as;
      return getInputCode(ANode,module.inputs[SMIE_Module::findPin(module.inputs,other)]);
    }
    return SMIE_FloatToCode(APin.value);
  }

  //----------

  static std::string clean(const std::string& AText) {
    std::string result;
    for (char c : AText) {
      if ((unsigned char)c < 32) c = ' ';
      if ((c == '/') && !result.empty() && (result.back() == '*')) result += ' ';   // don't end the comment
      result += c;
    }
    return result;
  }

//------------------------------
private: // header
//------------------------------

  void writeHeader() {
    const std::string& p = MOptions.prefix;
    std::string guard = p + "_included";
    std::string& h = MHeader;
    h += "/* " + clean(MGraph.info.name) + ". made with smie */\n\n";
    h += "#ifndef " + guard + "\n#define " + guard + "\n\n";
    h += "#include <stddef.h>\n\n";
    h += "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
    h += "/*\n";
    h += "  " + p + "* self = (" + p + "*)malloc(" + p + "_size());\n";
    h += "  " + p + "_init(self,48000.0f);\n";
    h += "  " + p + "_process(self,inputs,outputs,frames);   (stereo, any number of times)\n";
    if (hasClose()) h += "  " + p + "_close(self);   (also before " + p + "_init is called again)\n";
    h += "  free(self);\n\n";
    const std::string libraries = SMIE_LinkFlags::getLibraries(getLinks());
    const std::string packages = SMIE_LinkFlags::getPackages(getLinks());
    if (!libraries.empty()) h += "  link the program with: " + libraries + "\n\n";
    if (!packages.empty()) h += "  build the program with what this says: pkg-config --cflags --libs " + packages + "\n\n";
    if (usesSide()) h += "  inputs[2] and inputs[3] are the other sound that comes in, the side input.\n";
    if (getNumOutputs() > 1) h += "  outputs has a left and a right for each of the " + std::to_string(getNumOutputs()) + " outputs.\n";
    if (hasControls()) h += "  call the note functions between two calls to " + p + "_process, from the same thread.\n";
    if (getLinks().empty()) h += "  no function here allocates memory, or waits for anything.\n";
    else h += "  no function here allocates memory, or waits for anything, but a library can.\n";
    h += "  use each instance from one thread at a time.\n";
    h += "  turn on flush-to-zero in the audio thread, or very quiet sound can be slow to process.\n";
    h += "*/\n\n";
    h += "typedef struct " + p + " " + p + ";\n\n";
    h += "size_t " + p + "_size(void);\n";
    h += "void   " + p + "_init(" + p + "* self, float sample_rate);\n";
    if (hasClose()) h += "void   " + p + "_close(" + p + "* self);  /* gives back what init has got */\n";
    h += "void   " + p + "_reset(" + p + "* self);  /* silence, but keep the knobs */\n";
    h += "void   " + p + "_process(" + p + "* self, const float* const* inputs, float* const* outputs, int frames);\n\n";
    h += "/* for how many seconds it can be heard after the sound, or the last note, has stopped. it follows the knobs. 1e9 is forever */\n";
    h += "float  " + p + "_get_tail(const " + p + "* self);\n\n";
    h += "enum { " + p + "_num_outputs = " + std::to_string(getNumOutputs()) + " };  /* in stereo */\n\n";
    if (usesSong()) {
      h += "/* where the song is. call it before process, as often as you like, else it is 120 beats per minute.\n";
      h += "   beat: from the start of the song, in quarter notes. it goes on by itself until the next call */\n";
      h += "void   " + p + "_set_song(" + p + "* self, float tempo, double beat, int is_playing);\n\n";
    }
    if (hasFiles() && !MOptions.live) {
      h += "/* sound files. " + p + "_init uses the ones that are built in. here is a way to use others: one for each, and length 0 for the one that is built in.\n";
      h += "   the samples must be there until init is called again. the names are like sampler1.file */\n";
      h += "typedef struct {\n  const float* left;\n  const float* right;  /* the same as left if there is one channel */\n  int length;          /* 0 if there is no sound */\n  float rate;\n} " + p + "_file;\n\n";
      h += "enum { " + p + "_num_files = " + std::to_string(countFiles()) + " };\n";
      h += "const char* " + p + "_get_file_name(int index);\n";
      h += "int    " + p + "_file_is_picture(int index);  /* 1 = a .png or .jpg. then left is light, red, green and blue after each other, and rate is how wide it is */\n";
      h += "void   " + p + "_init_with_files(" + p + "* self, float sample_rate, const " + p + "_file* files);\n\n";
    }
    h += "typedef struct " + p + "_knob {\n  const char* name;\n  const char* unit;\n  float min_value;\n  float max_value;\n  float default_value;\n  int is_log;     /* 1 = turning it multiplies the value */\n  int per_note;   /* 1 = it can be different for each note */\n  int steps;      /* it can only be at so many places after the first. 0 = anywhere */\n  int is_whole;   /* 1 = show it without decimals */\n  const char* names;  /* \"off/on\": what the places are called, or empty */\n} " + p + "_knob;\n\n";
    h += "enum { " + p + "_num_knobs = " + std::to_string(MGraph.knobs.size()) + " };\n\n";
    h += "const " + p + "_knob* " + p + "_get_knob(int index);\n";
    h += "void  " + p + "_set_value(" + p + "* self, int index, float value);\n";
    h += "float " + p + "_get_value(const " + p + "* self, int index);\n\n";
    if (MHasNotes) h += replacePrefix(SMIE_NOTES_HEADER) + "enum { " + p + "_num_voices = " + std::to_string(getNumVoices()) + " };  /* how many notes there can be at the same time */\n\n";
    else if (hasControls()) h += replacePrefix(SMIE_MIDI_HEADER);
    if (hasSends()) h += replacePrefix(SMIE_SEND_HEADER);
    if (hasViews()) h += replacePrefix(SMIE_GFX_HEADER) + "enum { " + p + "_num_views = " + std::to_string(countViews()) + " };\n\n";
    if (!getPictures().empty()) h += "/* the names of the files with pictures, for gfx->picture */\nenum { " + p + "_num_pictures = " + std::to_string(getPictures().size()) + " };\nconst char* " + p + "_get_picture(int which);\n\n";
    if (hasMouse()) h += replacePrefix(SMIE_MOUSE_HEADER);
    if (countLists() > 0) h += replacePrefix(SMIE_LIST_HEADER) + "enum { " + p + "_num_lists = " + std::to_string(countLists()) + " };\n\n";
    h += "#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
  }

//------------------------------
private: // source
//------------------------------

  // PATCH_ -> the prefix

  std::string replacePrefix(const std::string& AText) const {
    std::string result = AText;
    for (size_t i=0; (i = result.find("PATCH",i)) != std::string::npos; i+=MOptions.prefix.size()) result.replace(i,5,MOptions.prefix);
    return result;
  }

  // code from a .mod file. adds a newline at the end if it isn't there

  // ANode: whose latency it can use

  void writeSnippet(const SMIE_Module& AModule, const SMIE_Section& ASection, const std::string& AStateName, const SMIE_Node* ANode=nullptr) {
    std::string code;
    scanCode(ASection.code,"s",AStateName.empty() ? nullptr : &AStateName,&code);
    if (AModule.hasTables() && !AStateName.empty()) {
      std::string name = "self->" + getTablePlace(AModule,getOwner(AStateName.substr(AStateName.find("->") + 2))), text;
      scanCode(code,"tables",&name,&text);
      code = text;
    }
    if (!AModule.files.empty() && !AStateName.empty()) {
      std::string name = "self->files." + getOwner(AStateName.substr(AStateName.find("->") + 2)), text;
      scanCode(code,"files",&name,&text);
      code = text;
    }
    if (!AModule.latencies.empty() && ANode) {
      std::string number = SMIE_FloatToCode(SMIE_Graph::getLatency(*ANode,AModule)), text;
      scanCode(code,"latency",&number,&text);
      code = text;
    }
    while ((code.size() > 1) && (code[code.size()-1] == '\n') && (code[code.size()-2] == '\n')) code.pop_back();
    if (!MOptions.live) std::replace(code.begin(),code.end(),'\v','\n');      // from "smooth" on a param
    writeCode(AModule.file,ASection.line,code);
  }

  // errors point at the line in the file, when it is played at once

  void writeCode(const std::string& AFile, int ALine, std::string code) {
    if (!code.empty() && (code.back() != '\n')) code += '\n';
    if (MOptions.live) MSource += "#line " + std::to_string(ALine) + " " + SMIE_Quote(AFile) + "\n";
    while (!MOptions.live && (code.size() > 1) && (code[code.size()-2] == '\n')) code.pop_back();
    MSource += code;
    if (MOptions.live) {
      if (MCounted > MSource.size()) MLines = MCounted = 0;            // some of it has been taken away
      MLines += std::count(MSource.begin() + MCounted,MSource.end(),'\n');
      MCounted = MSource.size();
      MSource += "#line " + std::to_string(MLines + 2) + " \"" + MOptions.prefix + ".c\"\n";
    }
  }

  //----------

  // the type of the variable, for a pin

  static std::string getPinCode(const SMIE_Pin& APin) { return SMIE_GetPinType(APin.type).code; }

  //----------

  // a { } block with the pins this code uses, the code itself, and the outputs copied out

  void writeNode(const SMIE_Node& ANode, const SMIE_Section& ASection, const std::string& AIndent, bool ASignals, SMIE_PinType AOutputs) {
    if (ASection.code.find_first_not_of(" \t\r\n") == std::string::npos) return;
    const SMIE_Module& module = getModule(ANode);
    std::string inner = AIndent + "  ";
    std::string copy;
    MSource += AIndent + "{ /* " + ANode.name + ": " + module.name + " */\n";
    writeNoteNames(ASection.code,inner,module.voices == SMIE_VOICES_START,isVoice(ANode));
    if (scanCode(ASection.code,"last_note_key"))      MSource += inner + "const float last_note_key = self->last_note_state.key;\n";
    if (scanCode(ASection.code,"last_note_gate"))     MSource += inner + "const float last_note_gate = (self->last_note_state.num_held > 0) ? 1.0f : 0.0f;\n";
    if (scanCode(ASection.code,"last_note_velocity")) MSource += inner + "const float last_note_velocity = self->last_note_state.velocity;\n";
    if (scanCode(ASection.code,"last_note_bend"))     MSource += inner + "const float last_note_bend = self->last_note_state.bend;\n";
    if (scanCode(ASection.code,"last_note_number"))   MSource += inner + "const int last_note_number = self->last_note_state.number;\n";
    if (scanCode(ASection.code,"last_note_held"))     MSource += inner + "const int last_note_held = self->last_note_state.num_held;\n";
    if (scanCode(ASection.code,"last_note_keys"))     MSource += inner + "const int* const last_note_keys = self->last_note_state.held_keys;\n";
    if (scanCode(ASection.code,"last_note_velocities")) MSource += inner + "const float* const last_note_velocities = self->last_note_state.held_velocities;\n";
    if (scanCode(ASection.code,"note_send")) MSource += inner + (scanCode(ASection.code,"note_send_part") ? "int* const send_first = &" + getSenderPlace(ANode) + ";\n" + inner + "int* send_note = send_first;\n" : "int* const send_note = &" + getSenderPlace(ANode) + ";\n");
    if (scanCode(ASection.code,"note_send") || scanCode(ASection.code,"midi_send")) MSource += inner + "const int send_time = " + ((&ASection == &module.block) ? "0" : "frame") + ";\n";
    if (scanCode(ASection.code,"midi_controls")) MSource += inner + "const float* const midi_controls = self->note_controls;\n";
    writeFastRate(ANode,ASection,inner);
    writeListNames(ANode,ASection,inner);
    writeCopyNames(ANode,ASection,inner);
    writeWired(ANode,ASection,inner);
    if (!isVoice(ANode) && scanCode(ASection.code,"voice_busy")) MSource += inner + "int voice_busy = 0;\n";
    for (const SMIE_Pin& pin : module.inputs) {
      if ((pin.type != SMIE_PIN_PARAM) && !ASignals) continue;
      if (!scanCode(ASection.code,pin.name)) continue;
      MSource += inner + getPinCode(pin) + pin.name + " = " + getInputCode(ANode,pin) + ";\n";
    }
    for (const SMIE_Pin& pin : module.outputs) {
      if ((pin.type != AOutputs) && !(SMIE_IsPointer(pin.type) && (AOutputs == SMIE_PIN_SIGNAL))) continue;
      if (!scanCode(ASection.code,pin.name)) continue;
      MSource += inner + getPinCode(pin) + pin.name + (SMIE_IsPointer(pin.type) ? " = 0;\n" : " = 0.0f;\n");
      copy += inner + getOutputName(ANode.name,pin) + " = " + pin.name + ";\n";
    }
    writeSnippet(module,ASection,getStateName(ANode),&ANode);
    if ((module.voices == SMIE_VOICES_START) && scanCode(ASection.code,"note_pitch")) copy += inner + "voice->note_data.pitch = note_pitch;\n";
    MSource += copy + AIndent + "}\n";
  }

  //----------

  // the lists of values, as pointers

  void writeListNames(const SMIE_Node& ANode, const SMIE_Section& ASection, const std::string& AIndent) {
    for (const SMIE_List& list : getModule(ANode).lists) {
      if (scanCode(ASection.code,list.name)) MSource += AIndent + "const float* const " + list.name + " = self->value_lists." + ANode.getOwner() + "_" + list.name + ";\n";
    }
  }

  // which copy it is, in a container with several. AIsStart: nobody has counted yet, so it is how many there can be

  void writeCopyNames(const SMIE_Node& ANode, const SMIE_Section& ASection, const std::string& AIndent, bool AIsStart=false) {
    if (ASection.code.find("copy_") == std::string::npos) return;
    const int number = std::max(ANode.copy,0);
    const int source = ANode.copy_switch.empty() ? -1 : MGraph.findNode(ANode.copy_switch);
    const std::string count = (AIsStart || (source < 0)) ? std::to_string(ANode.copy_most) : getStateName(MGraph.nodes[source]) + ".count";
    const double start = ANode.copy_all * 0.6180339887498949;
    if (scanCode(ASection.code,"copy_number")) MSource += AIndent + "const int copy_number = " + std::to_string(number) + ";\n";
    if (scanCode(ASection.code,"copy_count"))  MSource += AIndent + "const int copy_count = " + count + ";\n";
    if (scanCode(ASection.code,"copy_start"))  MSource += AIndent + "const float copy_start = " + SMIE_FloatToCode((float)(start - floor(start))) + ";\n";
    if (scanCode(ASection.code,"copy_seed"))   MSource += AIndent + "const unsigned int copy_seed = " + std::to_string((uint32_t)ANode.copy_all * 2654435769u) + "u;\n";
  }

  // wired_<pin> is 1 when something is connected, at_<pin> is the name of what it is, or an empty text, and pin_<pin> is the pin there. for an output it is the first one

  void writeWired(const SMIE_Node& ANode, const SMIE_Section& ASection, const std::string& AIndent) {
    if ((ASection.code.find("wired_") == std::string::npos) && (ASection.code.find("at_") == std::string::npos) && (ASection.code.find("pin_") == std::string::npos)) return;
    for (int out=0; out<2; out++) {
      for (const SMIE_Pin& pin : out ? getModule(ANode).outputs : getModule(ANode).inputs) {
        std::string other, other_pin;
        for (const SMIE_Wire& wire : MGraph.wires) {
          if (!other.empty()) break;
          if (out ? ((wire.from_node == ANode.name) && (wire.from_pin == pin.name)) : ((wire.to_node == ANode.name) && (wire.to_pin == pin.name))) { other = out ? wire.to_node : wire.from_node; other_pin = out ? wire.to_pin : wire.from_pin; }
        }
        if (scanCode(ASection.code,"wired_" + pin.name)) MSource += AIndent + "const int wired_" + pin.name + " = " + (other.empty() ? "0" : "1") + ";\n";
        if (scanCode(ASection.code,"at_" + pin.name)) MSource += AIndent + "const char* const at_" + pin.name + " = " + SMIE_Quote(other) + ";\n";
        if (scanCode(ASection.code,"pin_" + pin.name)) MSource += AIndent + "const char* const pin_" + pin.name + " = " + SMIE_Quote(other_pin) + ";\n";
      }
    }
  }

public:

  int countLists() const {
    int result = 0;
    for (const SMIE_Node& node : MGraph.nodes) if (!isCopy(node)) result += (int)getModule(node).lists.size();
    return result;
  }

private:

  void writeListStruct() {
    if (countLists() == 0) return;
    MSource += "  struct {\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_List& list : getModule(node).lists) MSource += "    float " + node.name + "_" + list.name + "[" + std::to_string(list.count) + "];\n";
    }
    MSource += "  } value_lists;\n";
  }

  void writeListValues() {
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_List& list : getModule(node).lists) {
        std::string name = "self->value_lists." + node.name + "_" + list.name;
        MSource += "  { /* " + node.name + ": " + list.name + " */\n    static const float values[] = {";
        for (int i=0; i<list.count; i++) MSource += ((i == 0) ? " " : (i % 16 == 0) ? ",\n      " : ", ") + SMIE_FloatToCode(node.getListValue(list,i));
        MSource += " };\n    memcpy(" + name + ",values,sizeof(values));\n  }\n";
      }
    }
  }

  // for the one who uses the code

  void writeListFunctions() {
    if (countLists() == 0) return;
    const std::string& p = MOptions.prefix;
    std::string table, places;
    int number = 0;
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_List& list : getModule(node).lists) {
        table += "  { " + SMIE_Quote(node.name + "." + list.name) + ", " + std::to_string(list.count) + ", " + SMIE_FloatToCode(list.min_value) + ", " + SMIE_FloatToCode(list.max_value) + " },\n";
        places += "    case " + std::to_string(number++) + ": return self->value_lists." + node.name + "_" + list.name + ";\n";
      }
    }
    MSource += "/* lists of values */\n\nstatic const " + p + "_list lists[] = {\n" + table + "};\n\n";
    MSource += "const " + p + "_list* " + p + "_get_list(int list) {\n  return ((list >= 0) && (list < " + p + "_num_lists)) ? &lists[list] : 0;\n}\n\n";
    MSource += "const float* " + p + "_get_list_values(const " + p + "* self, int list) {\n  switch (list) {\n" + places + "  }\n  return 0;\n}\n\n";
    MSource += "void " + p + "_set_list(" + p + "* self, int list, int index, float value) {\n  float* values = (float*)" + p + "_get_list_values(self,list);\n";
    MSource += "  if (values && (index >= 0) && (index < lists[list].count)) values[index] = value;\n}\n\n";
  }

  //----------

  // what a module can know about the note. AIsStart: it can move the pitch. AIsVoice: else it isn't connected to any notes, and everything is 0

  void writeNoteNames(const std::string& ACode, const std::string& AIndent, bool AIsStart, bool AIsVoice) {
    const char* names[][2] = {
      { "note_key",       "(float)voice->note_data.note.key" },
      { "note_velocity",  "voice->note_data.velocity" },
      { "note_release",   "voice->note_data.release" },
      { "note_gate",      "voice->note_data.gate ? 1.0f : 0.0f" },
      { "note_bend",      "voice->note_data.note.bend + self->note_channels[voice->note_data.note.from].bend + self->note_channels[voice->note_data.note.zone].bend" },
      { "note_pressure",  "fminf(voice->note_data.note.pressure + self->note_channels[voice->note_data.note.from].pressure + self->note_channels[voice->note_data.note.zone].pressure,1.0f)" },
      { "note_timbre",    "fmaxf(voice->note_data.note.timbre + self->note_channels[voice->note_data.note.from].timbre,self->note_channels[voice->note_data.note.zone].timbre)" }
    };
    for (const auto& name : names) if (scanCode(ACode,name[0])) MSource += AIndent + "const float " + name[0] + " = " + (AIsVoice ? name[1] : "0.0f") + ";\n";
    if (scanCode(ACode,"note_pitch")) MSource += AIndent + (AIsStart ? "" : "const ") + "float note_pitch = " + (AIsVoice ? "voice->note_data.pitch" : "0.0f") + ";\n";
  }

  //----------

  // is there a second sound input?

  bool usesSide() const { return isUsed("main_side_left") || isUsed("main_side_right"); }

  bool usesMoreOut(const SMIE_Module& AModule) const {
    return scanCode(AModule.sample.code,"more_out_left") || scanCode(AModule.sample.code,"more_out_right");
  }

  bool usesMoreOutInVoices() const {
    for (size_t i=0; i<MGraph.nodes.size(); i++) if (MIsVoice[i] && usesMoreOut(getModule(MGraph.nodes[i]))) return true;
    return false;
  }

  // the variables for them

  std::string getMoreOut(const std::string& AIndent, const std::string& AZero) const {
    std::string size = "[" + std::to_string(getNumOutputs() - 1) + "]" + AZero + ";\n";
    return AIndent + "float more_out_left" + size + AIndent + "float more_out_right" + size;
  }

  int getNumInputs() const { return usesSide() ? 4 : (isUsed("main_in_left") || isUsed("main_in_right")) ? 2 : 0; }

  bool isUsed(const std::string& AName) const {
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      if (scanCode(module.sample.code,AName) || scanCode(module.early.code,AName)) return true;
    }
    return false;
  }

  //----------

  void writeOutputVariables(SMIE_PinType AType, const std::string& AIndent, bool AVoices) {
    for (int index : MOrder) {
      if (MIsVoice[index] != AVoices) continue;
      const SMIE_Node& node = MGraph.nodes[index];
      for (const SMIE_Pin& pin : getModule(node).outputs) {
        if (pin.type == AType) MSource += AIndent + "float " + getLocalName(node.name,pin.name) + " = 0.0f;\n";
        if (SMIE_IsPointer(pin.type) && (AType == SMIE_PIN_SIGNAL)) MSource += AIndent + getPinCode(pin) + getLocalName(node.name,pin.name) + " = 0;\n";
      }
    }
  }

  //----------

  void writeSource() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "/* " + clean(MGraph.info.name) + ". made with smie */\n\n";
    c += "#include <math.h>\n#include <stdint.h>\n#include <string.h>\n";
    if (isDrawnWith("gfx_number") || isDrawnWith("snprintf")) c += "#include <stdio.h>\n";
    if (!MOptions.live) c += "#include \"" + p + ".h\"\n";
    else c += MHeader;
    c += "\n";

    if (hasFiles()) {
      if (MOptions.live) c += "typedef struct {\n  const float* left;\n  const float* right;  /* the same as left if there is one channel */\n  int length;          /* 0 if there is no sound */\n  float rate;\n} " + p + "_file;\n\n";
      c += "static const float no_sound[1] = { 0.0f };\n";
      if (!MOptions.live && hasSounds()) c += "#include \"" + p + "_sounds.h\"\n";
      c += "\n";
    }

    writeGfxFunctions();

    // the units, once each

    std::set<std::string> done;
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const std::string& name : MLibrary.getUnits(getModule(node))) {
        if (!done.insert(name).second) continue;
        const SMIE_Shared* shared = MLibrary.findShared(name);
        if (!hasViews() && scanCode(shared->code,"gfx_canvas")) continue;     // it only draws, and nobody looks
        writeCode(shared->file,1,shared->code);
        c += "\n";
      }
    }

    // shared code, once per module type

    done.clear();
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      if (module.include.code.empty() || !done.insert(module.name).second) continue;
      c += "/* " + module.name + " */\n\n";
      writeSnippet(module,module.include,"");
      c += "\n";
    }

    if (!MFastParts.empty()) c += replacePrefix(SMIE_FAST_SOURCE);
    if (hasSends()) {
      size_t places = getSenders(false).size() + getSenders(true).size() * (getNumVoices() + 4);
      c += "enum { note_send_most = " + std::to_string(SMIE_SEND_MOST) + ", note_send_size = " + std::to_string(SMIE_SEND_MOST * 3 + places) + " };\n\n";
    }
    writeStruct();
    if (hasSends()) c += replacePrefix(SMIE_SEND_SOURCE);
    if (usesLastNote()) c += replacePrefix(SMIE_LAST_SOURCE);
    if (hasHeld(false) || hasHeld(true)) {
      if (hasDecided()) {
        c += "/* a signal can be anything, but a param has a min and a max */\n\n";
        c += "static float " + p + "_limit(float value, float min_value, float max_value) {\n";
        c += "  return (value > min_value) ? ((value < max_value) ? value : max_value) : min_value;\n}\n\n";
      }
      if (hasMoved()) {
        c += "/* a knob that something moves. amount is how much of the way from min to max */\n\n";
        c += "static float " + p + "_move(float value, float amount, float min_value, float max_value, int is_log) {\n";
        c += "  if (amount == 0.0f) return value;\n";
        c += "  amount += is_log ? logf(value / min_value) / logf(max_value / min_value) : (value - min_value) / (max_value - min_value);\n";
        c += "  if (!(amount > 0.0f)) return min_value;\n  if (amount >= 1.0f) return max_value;\n";
        c += "  return is_log ? min_value * powf(max_value / min_value,amount) : min_value + amount * (max_value - min_value);\n}\n\n";
      }
    }
    writeKnobs();
    writeInit();
    if (hasPass()) {
      c += "/* midi that nothing here uses goes straight through. not notes, or what belongs to one of them */\n\n";
      c += "static void " + p + "_pass(" + p + "* self, int status, int data1, int data2) {\n  const int type = status & 0xf0;\n";
      c += "  const int taken = " + getTaken() + ";\n";
      c += "  if (taken || (type < 0xb0) || (type > 0xe0) || ((type == 0xb0) && ((data1 == 120) || (data1 == 123)))) return;\n";
      c += "  " + p + "_send(self,0,status & 255,data1 & 127,data2 & 127,note_send_most);\n}\n\n";
    }
    if (MHasNotes) c += pickLines(SMIE_NOTES_SOURCE);
    else if (hasControls()) c += pickLines(SMIE_MIDI_SOURCE);
    writeProcess();
    writeTail();
    writeListFunctions();
    if (hasViews()) writeViews();
  }

  //----------

  void writeStruct() {
    std::string& c = MSource;
    std::string params;
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (isParamValue(node,pin)) params += "    float " + node.name + "_" + pin.name + ";\n";
      }
    }
    const std::string& p = MOptions.prefix;
    if (MHasNotes) {
      std::string values;
      for (const SMIE_Node& node : MGraph.nodes) {
        if (!isVoice(node)) continue;
        for (const SMIE_Pin& pin : getModule(node).outputs) if (pin.type == SMIE_PIN_PARAM) values += "    float " + node.name + "_" + pin.name + ";\n";
      }
      // some more than there can be notes, so the ones that have to stop can fade out
      const std::string& mode = MGraph.info.mode;
      int voices = getNumVoices();
      c += "enum { voice_count = " + std::to_string(voices) + ", voice_list_size = " + std::to_string(voices + 4) + " };\n";
      c += "enum { note_knobs = " + std::to_string(std::max(MOptions.live ? SMIE_MAX_KNOBS : 1,(int)MGraph.knobs.size())) + " };\n";
      c += "enum { voice_mode = " + std::string((mode == "poly") ? "0" : (mode == "mono") ? "1" : "2") + " };  /* 0 = several notes, 1 = one note, 2 = one note, legato */\n\n";
      c += replacePrefix(SMIE_NOTES_VOICE);
      if (!values.empty()) c += "  struct {\n" + values + "  } voice_values;\n";
      std::string knobs;
      for (const SMIE_Node& node : MGraph.nodes) {
        for (const SMIE_Pin& pin : getModule(node).inputs) if (!isCopy(node) && (getNoteKnob(node,pin) >= 0)) knobs += "    float " + node.name + "_" + pin.name + ";\n";
      }
      if (!knobs.empty()) c += "  struct {\n" + knobs + "  } knob_values;\n";
      if (!getSenders(true).empty()) c += "  int sent_notes[" + std::to_string(getSenders(true).size()) + "];\n";
      writeFastStruct(true);
      writeHeldStruct(true);
      writeShownStruct(true);
      writeStates(true);
      c += "} " + p + "_voice;\n\n";
    }
    c += "struct " + p + " {\n  float sr;\n";
    if (hasControls()) c += "  float note_controls[128];  /* midi controllers, 0 to 1, from any channel. -1 = never moved */\n";
    if (usesLastNote()) c += SMIE_LAST_STRUCT;
    if (hasSends()) c += SMIE_SEND_STRUCT;
    if (!getSenders(false).empty()) c += "  int sent_notes[" + std::to_string(getSenders(false).size()) + "];  /* which note they have started */\n";
    if (usesSong()) c += "  double song_beat;\n  float song_tempo;\n  int song_playing;\n";
    if (!params.empty()) c += "  struct {\n" + params + "  } params;\n";
    writeListStruct();
    std::string tails;
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) if (isTailValue(node,pin)) tails += "    float " + node.name + "_" + pin.name + ";\n";
    }
    if (!tails.empty()) c += "  struct {\n" + tails + "  } tail_values;\n";
    writeFastStruct(false);
    writeHeldStruct(false);
    writeShownStruct(false);
    writeFilesStruct();
    writeModuleTables();
    writeStates(false);
    if (MHasNotes) c += replacePrefix(SMIE_NOTES_STRUCT);
    c += "};\n\n";
    if (MOptions.live) writeTables();
  }

  //----------

  // what the connected params are, for gfx:. and when it is live, so the window can show it

  bool isShown(const SMIE_Node& ANode, const SMIE_Pin& APin, bool AVoices) const {
    if (isCopy(ANode)) return false;
    if (!MOptions.live && !scanCode(getModule(ANode).gfx.code,APin.name) && !scanCode(getModule(ANode).mouse.code,APin.name)) return false;
    return (APin.type == SMIE_PIN_PARAM) && (isVoice(ANode) == AVoices) && MGraph.findInputWire(ANode.name,APin.name);
  }

  std::vector<std::string> getShown(bool AVoices) const {
    std::vector<std::string> result;
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) if (isShown(node,pin,AVoices)) result.push_back(node.name + "_" + pin.name);
    }
    return result;
  }

  void writeShownStruct(bool AVoices) {
    if (getShown(AVoices).empty()) return;
    MSource += "  struct {\n";
    for (const std::string& name : getShown(AVoices)) MSource += "    float " + name + ";\n";
    MSource += "  } shown_values;\n";
  }

  void writeShownResets() {
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (isShown(node,pin,false)) MSource += "  self->shown_values." + node.name + "_" + pin.name + " = " + SMIE_FloatToCode(SMIE_Graph::getValue(node,pin)) + ";\n";
      }
    }
  }

  void writeShown(const SMIE_Node& ANode, const SMIE_Pin& APin, const std::string& AIndent) {
    MSource += AIndent + (isVoice(ANode) ? "voice->shown_values." : "self->shown_values.") + ANode.name + "_" + APin.name + " = " + getInputCode(ANode,APin) + ";\n";
  }

  //----------

  void writeStates(bool AVoices) {
    for (const SMIE_Node& node : MGraph.nodes) {
      if (!hasState(node) || (isVoice(node) != AVoices)) continue;
      MSource += "  struct {\n";
      writeSnippet(getModule(node),getModule(node).state,"");
      MSource += "  } " + node.name + ";\n";
    }
  }

  //----------

  // the names are the ones from the graph. a state is called the same as its node.
  // in the states, the last two numbers are: how far it is to the next voice, and how many there are

  void writeTables() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "typedef struct { const char* name; size_t offset; size_t size; size_t step; size_t count; } " + p + "_item;\n\n";
    c += "const " + p + "_item " + p + "_params[] = {\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (isParamValue(node,pin)) c += "  { \"" + node.name + "." + pin.name + "\", offsetof(" + p + ",params." + node.name + "_" + pin.name + "), sizeof(float), 0, 1 },\n";
      }
    }
    c += "  { 0, 0, 0, 0, 0 }\n};\n\nconst " + p + "_item " + p + "_lists[] = {\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_List& list : getModule(node).lists) c += "  { \"" + node.name + "." + list.name + "\", offsetof(" + p + ",value_lists." + node.name + "_" + list.name + "), sizeof(float), sizeof(float), " + std::to_string(list.count) + " },\n";
    }
    c += "  { 0, 0, 0, 0, 0 }\n};\n\nconst " + p + "_item " + p + "_files[] = {\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const std::string& file : getModule(node).files) c += "  { \"" + node.name + "." + file + "\", offsetof(" + p + ",files." + node.name + "." + file + "), sizeof(" + p + "_file), 0, 1 },\n";
    }
    c += "  { 0, 0, 0, 0, 0 }\n};\n\nconst " + p + "_item " + p + "_states[] = {\n";
    if (MHasNotes) {
      c += "  { \"#voices\", offsetof(" + p + ",voice_list[0].note_data), sizeof(((" + p + "*)0)->voice_list[0].note_data), sizeof(" + p + "_voice), voice_list_size },\n";
      c += "  { \"#channels\", offsetof(" + p + ",note_channels), sizeof(((" + p + "*)0)->note_channels), 0, 1 },\n";
      c += "  { \"#state\", offsetof(" + p + ",note_state), sizeof(((" + p + "*)0)->note_state), 0, 1 },\n";
    }
    if (hasControls()) c += "  { \"#controls\", offsetof(" + p + ",note_controls), sizeof(((" + p + "*)0)->note_controls), 0, 1 },\n";
    if (usesLastNote()) c += "  { \"#last\", offsetof(" + p + ",last_note_state), sizeof(((" + p + "*)0)->last_note_state), 0, 1 },\n";
    if (hasSends()) {                         // all of them, or nothing. see the engine
      std::string names = std::to_string(getNumVoices());
      for (const std::string& name : getSenders(false)) names += " " + name;
      for (const std::string& name : getSenders(true)) names += " voice " + name;
      c += "  { \"#sends " + names + "\", offsetof(" + p + ",note_sends), sizeof(((" + p + "*)0)->note_sends), 0, 1 },\n";
      if (!getSenders(false).empty()) c += "  { \"#sent " + names + "\", offsetof(" + p + ",sent_notes), sizeof(((" + p + "*)0)->sent_notes), 0, 1 },\n";
      if (!getSenders(true).empty()) c += "  { \"#sent voice " + names + "\", offsetof(" + p + ",voice_list[0].sent_notes), sizeof(((" + p + "*)0)->voice_list[0].sent_notes), sizeof(" + p + "_voice), voice_list_size },\n";
    }
    for (const SMIE_Node& node : MGraph.nodes) {
      if (!hasState(node)) continue;
      std::string where = (isVoice(node) ? "voice_list[0]." : "") + node.name;
      c += "  { \"" + node.name + "\", offsetof(" + p + "," + where + "), sizeof(((" + p + "*)0)->" + where + "), ";
      c += isVoice(node) ? "sizeof(" + p + "_voice), voice_list_size },\n" : "0, 1 },\n";
    }
    for (const SMIE_Wire& wire : MGraph.wires) {
      if (!isHeld(wire)) continue;
      std::string where = (isHeldByVoice(wire) ? "voice_list[0].held_values." : "held_values.") + wire.to_node + "_" + wire.to_pin;
      c += "  { \"#held " + wire.to_node + "." + wire.to_pin + "\", offsetof(" + p + "," + where + "), sizeof(float), ";
      c += isHeldByVoice(wire) ? "sizeof(" + p + "_voice), voice_list_size },\n" : "0, 1 },\n";
    }
    for (int voices=0; voices<2; voices++) {
      if (!hasFast(voices)) continue;
      std::string names;
      for (const FastPart& part : MFastParts) {
        if (part.voice != (bool)voices) continue;
        names += " " + std::to_string(MGraph.nodes[part.nodes[0]].fast);
        for (const std::string& name : part.in) names += " " + name;
        for (const std::string& name : part.out) names += " -" + name;
      }
      std::string where = std::string(voices ? "voice_list[0]." : "") + "fast_filters";
      c += "  { \"#fast" + names + "\", offsetof(" + p + "," + where + "), sizeof(((" + p + "*)0)->" + where + "), ";
      c += voices ? "sizeof(" + p + "_voice), voice_list_size },\n" : "0, 1 },\n";
    }
    c += "  { 0, 0, 0, 0, 0 }\n};\n\nconst " + p + "_item " + p + "_shown[] = {\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (!isShown(node,pin,isVoice(node))) continue;
        c += "  { \"" + node.name + ".v." + pin.name + "\", offsetof(" + p + "," + (isVoice(node) ? "voice_list[0]." : "") + "shown_values." + node.name + "_" + pin.name + "), sizeof(float), ";
        c += isVoice(node) ? "sizeof(" + p + "_voice), voice_list_size },\n" : "0, 1 },\n";
      }
    }
    c += "  { 0, 0, 0, 0, 0 }\n};\n\nconst " + p + "_item " + p + "_meters[] = {\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const std::string& meter : getModule(node).meters) {
        std::string where = (isVoice(node) ? "voice_list[0]." : "") + node.name + "." + meter;
        c += "  { \"" + node.name + ".s." + meter + "\", offsetof(" + p + "," + where + "), sizeof(float), ";
        c += isVoice(node) ? "sizeof(" + p + "_voice), voice_list_size },\n" : "0, 1 },\n";
      }
    }
    c += "  { 0, 0, 0, 0, 0 }\n};\n\n";
  }

  //----------

  void writeKnobs() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    std::string table, set, get;
    bool has_note_knobs = false, has_steps = false;
    for (size_t i=0; i<MGraph.knobs.size(); i++) {
      const SMIE_Knob& knob = MGraph.knobs[i];
      const SMIE_Node& node = MGraph.nodes[MGraph.findNode(knob.node)];
      const SMIE_Module& module = getModule(node);
      const SMIE_Pin pin = MGraph.getShownPin(knob.node,module.inputs[SMIE_Module::findPin(module.inputs,knob.pin)]);
      std::string number = std::to_string(i);
      std::string name = "self->params." + knob.node + "_" + knob.pin;
      table += "  { " + SMIE_Quote(knob.title) + ", " + SMIE_Quote(pin.unit) + ", " + SMIE_FloatToCode(pin.min_value) + ", " + SMIE_FloatToCode(pin.max_value) + ", " + SMIE_FloatToCode(SMIE_SnapValue(pin,SMIE_Graph::getValue(node,pin))) + (pin.is_log ? ", 1" : ", 0") + ((getNoteKnob(node,pin) >= 0) ? ", 1" : ", 0");
      table += ", " + std::to_string(SMIE_GetSteps(pin)) + (SMIE_IsWhole(pin) ? ", 1, " : ", 0, ") + SMIE_Quote(SMIE_HasNames(pin) ? SMIE_GetShow(pin) : "") + " },\n";
      has_steps |= (SMIE_GetSteps(pin) > 0);
      has_note_knobs |= (getNoteKnob(node,pin) >= 0);
      set += "    case " + number + ": " + name + " = value; break;\n";
      get += "    case " + number + ": return " + name + ";\n";
    }
    c += "static const " + p + "_knob knobs[] = {\n" + table + "  { 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0, 0 }\n};\n\n";
    c += "const " + p + "_knob* " + p + "_get_knob(int index) {\n";
    c += "  return ((index >= 0) && (index < " + p + "_num_knobs)) ? &knobs[index] : 0;\n}\n\n";
    if (has_note_knobs || has_steps) c += replacePrefix(SMIE_KNOB_SNAP);
    c += "void " + p + "_set_value(" + p + "* self, int index, float value) {\n";
    if (set.empty()) c += "  (void)self; (void)index; (void)value;\n}\n\n";
    else {
      c += "  const " + p + "_knob* knob = " + p + "_get_knob(index);\n  if (!knob) return;\n";
      c += "  if (value < knob->min_value) value = knob->min_value;\n  if (value > knob->max_value) value = knob->max_value;\n";
      if (has_steps) c += "  value = " + p + "_snap(value,knob);\n";
      c += "  switch (index) {\n" + set + "  }\n}\n\n";
    }
    c += "float " + p + "_get_value(const " + p + "* self, int index) {\n";
    if (get.empty()) c += "  (void)self; (void)index;\n";
    else c += "  switch (index) {\n" + get + "  }\n";
    c += "  return 0.0f;\n}\n\n";
    if (has_note_knobs) c += replacePrefix(SMIE_NOTES_TURN);
  }

  //----------

  // the tables are there once for each type of module, or each module if it has files, because then they can be different.
  // also with close:, because then it is often something from a library that remembers what it does

  static std::string getTablePlace(const SMIE_Module& AModule, const std::string& ANode) {
    return !AModule.hasOwnTables() ? "module_tables." + AModule.name : "node_tables." + ANode;
  }

  std::vector<const SMIE_Node*> getTableNodes() const {
    std::vector<const SMIE_Node*> result;
    std::set<std::string> done;
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      const SMIE_Module& module = getModule(node);
      if (module.hasTables() && done.insert(getTablePlace(module,node.name)).second) result.push_back(&node);
    }
    return result;
  }

  void writeModuleTables() {
    for (const char* place : { "module_tables", "node_tables" }) {
      size_t begin = MSource.size();
      MSource += "  struct {  /* the same for all voices */\n";
      size_t empty = MSource.size();
      for (const SMIE_Node* node : getTableNodes()) {
        const SMIE_Module& module = getModule(*node);
        if (module.hasOwnTables() != (place[0] == 'n')) continue;
        MSource += "    struct {\n";
        writeSnippet(module,module.tables,"");
        MSource += "    } " + (!module.hasOwnTables() ? module.name : node->name) + ";\n";
      }
      if (MSource.size() == empty) { MSource.resize(begin); MLines = MCounted = 0; }
      else MSource += std::string("  } ") + place + ";\n";
    }
  }

  //----------

  // sound files. when it is live, the program puts the sounds here before init. else they are in a file beside the code

  void writeFilesStruct() {
    if (!hasFiles()) return;
    MSource += "  struct {  /* sound files */\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      const SMIE_Module& module = getModule(node);
      if (module.files.empty()) continue;
      MSource += "    struct {\n";
      for (const std::string& file : module.files) MSource += "      " + MOptions.prefix + "_file " + file + ";\n";
      MSource += "    } " + node.name + ";\n";
    }
    MSource += "  } files;\n";
  }

  void writeFiles() {
    int index = 0;
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const std::string& file : getModule(node).files) {
        std::string name = "self->files." + node.name + "." + file;
        std::string data = "sound_" + node.name + "_" + file;
        if (MOptions.live) { MSource += "  if (!" + name + ".left) " + name + ".left = " + name + ".right = no_sound;\n"; continue; }
        std::string number = std::to_string(index++);
        MSource += "  if (files && (files[" + number + "].length > 0)) " + name + " = files[" + number + "];\n  else {\n";
        if (node.getFile(file).empty()) MSource += "    " + name + ".left = " + name + ".right = no_sound;\n    " + name + ".length = 0;\n    " + name + ".rate = 48000.0f;\n";
        else MSource += "    " + name + ".left = " + data + "_left;\n    " + name + ".right = " + data + "_right;\n    " + name + ".length = " + data + "_length;\n    " + name + ".rate = " + data + "_rate;\n";
        MSource += "  }\n";
      }
    }
  }

  //----------

  void writeInit() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "size_t " + p + "_size(void) {\n  return sizeof(" + p + ");\n}\n\n";
    if (usesSong()) {
      c += "void " + p + "_set_song(" + p + "* self, float tempo, double beat, int is_playing) {\n";
      c += "  self->song_tempo = tempo;\n  self->song_beat = beat;\n  self->song_playing = is_playing;\n}\n\n";
    }
    bool can_change = hasFiles() && !MOptions.live;
    if (can_change) {
      c += "const char* " + p + "_get_file_name(int index) {\n  static const char* const names[] = {";
      for (const SMIE_Node& node : MGraph.nodes) if (!isCopy(node)) for (const std::string& file : getModule(node).files) c += " \"" + node.name + "." + file + "\",";
      c += " };\n  return ((index >= 0) && (index < " + p + "_num_files)) ? names[index] : \"\";\n}\n\n";
      c += "int " + p + "_file_is_picture(int index) {\n  static const char is_picture[] = {";
      for (const SMIE_Node& node : MGraph.nodes) if (!isCopy(node)) for (const std::string& file : getModule(node).files) c += getModule(node).isImageFile(file) ? " 1," : " 0,";
      c += " };\n  return ((index >= 0) && (index < " + p + "_num_files)) ? is_picture[index] : 0;\n}\n\n";
      c += "void " + p + "_init(" + p + "* self, float sample_rate) {\n  " + p + "_init_with_files(self,sample_rate,0);\n}\n\n";
    }
    c += "void " + p + (can_change ? "_init_with_files(" : "_init(") + p + "* self, float sample_rate" + (can_change ? ", const " + p + "_file* files" : "") + ") {\n  self->sr = sample_rate;\n";
    if (usesSong()) c += "  " + p + "_set_song(self,120.0f,0.0,0);\n";
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (isTailValue(node,pin)) c += "  self->tail_values." + node.name + "_" + pin.name + " = " + SMIE_FloatToCode(pin.value) + ";\n";
        if (isParamValue(node,pin) && !isCopy(node)) c += "  self->params." + node.name + "_" + pin.name + " = " + SMIE_FloatToCode(SMIE_Graph::getValue(node,pin)) + ";\n";
      }
    }
    writeListValues();
    if (hasControls()) c += "  { /* the wheels and knobs of the keyboard */\n    int i;\n    for (i=0; i<128; i++) self->note_controls[i] = -1.0f;\n  }\n";
    if (MHasNotes) c += "  memset(&self->note_zones,0,sizeof(self->note_zones));\n";
    if (hasSends()) c += "  memset(&self->note_sends,0,sizeof(self->note_sends));\n";
    if (!getSenders(false).empty()) c += "  memset(self->sent_notes,0,sizeof(self->sent_notes));\n";
    if (!getSenders(true).empty()) c += "  {\n    int i;\n    for (i=0; i<voice_list_size; i++) memset(self->voice_list[i].sent_notes,0,sizeof(self->voice_list[i].sent_notes));\n  }\n";
    writeFiles();
    for (const SMIE_Node* node : getTableNodes()) {
      const SMIE_Module* module = &getModule(*node);
      c += "  { /* the tables of " + (!module->hasOwnTables() ? module->name : node->name) + " */\n    const float sr = self->sr;\n    (void)sr;\n";
      writeSnippet(*module,module->prepare,"self->" + node->name);
      c += "  }\n";
    }
    c += "  " + p + "_reset(self);\n}\n\n";
    if (hasClose()) {
      c += "void " + p + "_close(" + p + "* self) {\n";
      for (const SMIE_Node* node : getTableNodes()) {
        const SMIE_Module& module = getModule(*node);
        if (!module.hasClose()) continue;
        c += "  { /* " + node->name + " */\n    const float sr = self->sr;\n    (void)sr;\n";
        writeSnippet(module,module.close,"self->" + node->name);
        c += "  }\n";
      }
      c += "}\n\n";
    }
    if (MHasNotes) {
      c += "/* a new note. everything in the voice starts from the beginning */\n\n";
      c += "static void " + p + "_clear_voice(" + p + "* self, " + p + "_voice* voice) {\n  const float sr = self->sr;\n  (void)sr;\n";
      for (size_t i=0; i<getSenders(true).size(); i++) c += "  " + p + "_end_sent(self,&voice->sent_notes[" + std::to_string(i) + "],0);\n";
      c += "  memset(voice,0,sizeof(*voice));\n";
      writeHeldResets(true);
      for (const std::string& name : getShown(true)) c += "  voice->shown_values." + name + " = NAN;\n";
      writeResets(true);
      c += "}\n\n";
    }
    c += "void " + p + "_reset(" + p + "* self) {\n  const float sr = self->sr;\n  (void)sr;\n";
    if (hasFast(false)) c += "  memset(&self->fast_filters,0,sizeof(self->fast_filters));\n";
    for (size_t i=0; i<getSenders(false).size(); i++) c += "  " + p + "_end_sent(self,&self->sent_notes[" + std::to_string(i) + "],0);\n";
    if (usesLastNote()) c += "  memset(&self->last_note_state,0,sizeof(self->last_note_state));\n  self->last_note_state.key = 60.0f;\n";
    writeHeldResets(false);
    writeShownResets();
    writeResets(false);
    if (MHasNotes) {
      c += "  { /* voices */\n    int i;\n    memset(self->note_channels,0,sizeof(self->note_channels));\n    memset(&self->note_state,0,sizeof(self->note_state));\n    memset(&self->note_ends,0,sizeof(self->note_ends));\n";
      c += "    for (i=0; i<voice_list_size; i++) " + p + "_clear_voice(self,&self->voice_list[i]);\n  }\n";
    }
    c += "}\n\n";
  }

  //----------

  // ASwitch: only what this one turns off

  void writeResets(bool AVoices, const std::string& ASwitch="", const std::string& AIndent="  ") {
    for (int index : MOrder) {
      const SMIE_Node& node = MGraph.nodes[index];
      const SMIE_Module& module = getModule(node);
      if (!hasState(node) || (isVoice(node) != AVoices)) continue;
      if (!ASwitch.empty() && !MGraph.isSwitchedBy(MLibrary,index,ASwitch)) continue;
      std::string state = getStateName(node);
      if (!ASwitch.empty() && isIn(module,"note_send")) {
        for (int i=0; i<countSent(module); i++) MSource += AIndent + MOptions.prefix + "_end_sent(self,&" + getSenderPlace(node) + " + " + std::to_string(i) + ",0);\n";
      }
      if (!AVoices || !ASwitch.empty()) MSource += AIndent + "memset(&" + state + ",0,sizeof(" + state + "));\n";
      if (module.init.code.empty()) continue;
      MSource += AIndent + "{ /* " + node.name + ": " + module.name + " */\n";
      writeFastRate(node,module.init,AIndent + "  ");
      writeListNames(node,module.init,AIndent + "  ");
      writeCopyNames(node,module.init,AIndent + "  ",true);
      writeSnippet(module,module.init,state,&node);
      MSource += AIndent + "}\n";
    }
  }

  // what is turned off is cleared at once, so the old sound isn't there when it is turned on again

  // AVoices: what is in the voice that is calculated now. the switch can be in it too, or there is one for all of them

  void writeSwitchResets(bool AVoices, const std::string& AIndent) {
    for (const SMIE_Node& node : MGraph.nodes) {
      if (!node.isSwitch() || (isVoice(node) && !AVoices)) continue;
      size_t begin = MSource.size();
      MSource += AIndent + "if (" + getStateName(node) + ".is_ended) {\n";
      size_t empty = MSource.size();
      writeResets(AVoices,node.name,AIndent + "  ");
      if (MSource.size() == empty) { MSource.resize(begin); MLines = MCounted = 0; }
      else MSource += AIndent + "}\n";
    }
  }

  // "a && b" for the switches that must be on for this node to run, or empty. ASkip: the ones that are checked already

  std::string getSwitchCode(int ANode, const SMIE_Strings& ASkip={}) const {
    std::string result;
    for (const std::string& name : MGraph.nodes[ANode].switches) {
      if (!MGraph.isSwitchedBy(MLibrary,ANode,name) || (std::find(ASkip.begin(),ASkip.end(),name) != ASkip.end())) continue;
      result += (result.empty() ? "" : " && ") + getStateName(MGraph.nodes[MGraph.findNode(name)]) + ".is_running";
    }
    return result;
  }

  // begins and ends an if around the nodes that have the same switches. ACode: what it is now

  void changeSwitch(std::string* ACode, const std::string& ANew, const std::string& AIndent) {
    if (*ACode == ANew) return;
    if (!ACode->empty()) MSource += AIndent + "}\n";
    if (!ANew.empty()) MSource += AIndent + "if (" + ANew + ") {\n";
    *ACode = ANew;
  }

  //----------

  void writeProcess() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "static void " + p + "_process_block(" + p + "* self, const float* const* inputs, float* const* outputs, int frames) {\n";
    c += "  const float sr = self->sr;\n  int frame;\n";
    if (getNumOutputs() > 1) c += "  int more_out;\n";
    if (usesSong()) {
      c += "  const float song_tempo = self->song_tempo;\n  const float song_playing = self->song_playing ? 1.0f : 0.0f;\n";
      c += "  const double song_step = song_tempo / (60.0 * sr);  /* beats for each sample */\n  const double song_beat = self->song_beat;\n";
    }
    if (MHasNotes) c += "  " + p + "_voice* playing[voice_list_size];\n  const float fade_step = 1.0f / (0.005f * sr);\n  int num_playing = 0;\n  int i;\n";
    if (MHasNotes && usesLast()) c += "  const " + p + "_voice* last_voice = 0;  /* the one that was started last */\n";
    writeOutputVariables(SMIE_PIN_PARAM,"  ",false);
    c += "  (void)sr;\n  (void)inputs;\n";
    c += "\n";
    for (const SMIE_Node& node : MGraph.nodes) if (!isVoice(node)) writeMoved(node,"  ",false);
    for (int index : MBlockOrder) if (!MIsVoice[index]) writeNode(MGraph.nodes[index],getModule(MGraph.nodes[index]).block,"  ",MGraph.nodes[index].is_param,SMIE_PIN_PARAM);
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) if (isShown(node,pin,false)) writeShown(node,pin,"  ");
    }
    writeTailValues(false,"  ");
    writeSwitchResets(false,"  ");
    if (MHasNotes) {
      c += "  for (i=0; i<voice_list_size; i++) {\n    " + p + "_voice* voice = &self->voice_list[i];\n";
      c += "    if (!voice->note_data.is_active) continue;\n    playing[num_playing++] = voice;\n    voice->note_data.is_busy = 0;\n";
      if (usesLast()) c += "    if (!last_voice || (voice->note_data.number > last_voice->note_data.number)) last_voice = voice;\n";
      writeVoiceBlocks(false);
      writeSwitchResets(true,"    ");
      writeTailValues(true,"    ");
      c += "  }\n";
      if (!getShown(true).empty()) {
        c += "  if (num_playing == 0) {  /* nothing is heard, but the window shows what knobs and numbers are */\n";
        c += "    " + p + "_voice* voice = &self->voice_list[0];\n";
        writeVoiceBlocks(true);
        c += "  }\n";
      }
    }
    c += "\n  for (frame=0; frame<frames; frame++) {\n";
    if (usesSong()) c += "    const double song_beat = self->song_beat + song_step * frame;\n";
    if (isUsed("main_in_left"))  c += "    const float main_in_left = inputs[0][frame];\n";
    if (isUsed("main_in_right")) c += "    const float main_in_right = inputs[1][frame];\n";
    if (isUsed("main_side_left"))  c += "    const float main_side_left = inputs[2][frame];\n";
    if (isUsed("main_side_right")) c += "    const float main_side_right = inputs[3][frame];\n";
    c += "    float main_out_left = 0.0f;\n    float main_out_right = 0.0f;\n";
    if (getNumOutputs() > 1) c += getMoreOut("    "," = {0.0f}");
    writeOutputVariables(SMIE_PIN_SIGNAL,"    ",false);
    if (MHasNotes) writeSums();
    c += "\n";
    writeEarly("    ",false);
    writeSamples("    ",false,false);
    if (MHasNotes) {
      writeVoices();
      writeSamples("    ",false,true);
    }
    writeHeld(false,"    ");
    c += "\n    outputs[0][frame] = main_out_left;\n    outputs[1][frame] = main_out_right;\n";
    if (getNumOutputs() > 1) {
      c += "    for (more_out=0; more_out<" + std::to_string(getNumOutputs() - 1) + "; more_out++) {\n";
      c += "      outputs[2 + more_out * 2][frame] = more_out_left[more_out];\n      outputs[3 + more_out * 2][frame] = more_out_right[more_out];\n    }\n";
    }
    c += "  }\n";
    if (usesSong()) c += "  self->song_beat = song_beat + song_step * frames;\n  (void)song_playing;\n";
    if (MHasNotes) c += pickLines(SMIE_NOTES_END);
    c += "}\n\n";

    // the block: sections run at least this often, so things they move sound smooth

    c += "void " + p + "_process(" + p + "* self, const float* const* inputs, float* const* outputs, int frames) {\n";
    c += "  int done = 0;\n  while (done < frames) {\n";
    c += "    const int length = (frames - done > 64) ? 64 : frames - done;\n";
    const int num_inputs = getNumInputs();
    if (num_inputs > 0) c += "    const float* in[" + std::to_string(num_inputs) + "];\n";
    else c += "    const float* const* in = inputs;\n";
    const int num_outputs = getNumOutputs() * 2;
    c += "    float* out[" + std::to_string(num_outputs) + "];\n";
    for (int i=0; i<num_inputs; i++) c += "    in[" + std::to_string(i) + "] = inputs[" + std::to_string(i) + "] + done;\n";
    for (int i=0; i<num_outputs; i++) c += "    out[" + std::to_string(i) + "] = outputs[" + std::to_string(i) + "] + done;\n";
    if (hasSends()) c += "    self->note_sends.start = done;\n";
    c += "    " + p + "_process_block(self,in,out,length);\n    done += length;\n  }\n";
    if (hasSends()) c += "  self->note_sends.start = 0;\n";
    c += "}\n";
  }

  //----------

  // a param that something is connected to, and that tail needs. it is copied each time the module runs.
  // notes can have one each, and then it is the last of them

  bool isTailValue(const SMIE_Node& ANode, const SMIE_Pin& APin) const {
    return (APin.type == SMIE_PIN_PARAM) && MGraph.findInputWire(ANode.name,APin.name) && scanCode(getModule(ANode).tail.code,APin.name);
  }

  void writeTailValues(bool AVoices, const std::string& AIndent) {
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isVoice(node) != AVoices) continue;
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (isTailValue(node,pin)) MSource += AIndent + "self->tail_values." + node.name + "_" + pin.name + " = " + getInputCode(node,pin) + ";\n";
      }
    }
  }

  //----------

  // what each module says, added together along the slowest way through the graph

  void writeTail() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "\nfloat " + p + "_get_tail(const " + p + "* self) {\n";
    bool has_input = hasControls();
    std::vector<int> ends;
    for (size_t i=0; i<MGraph.nodes.size(); i++) {
      const std::string& code = getModule(MGraph.nodes[i]).sample.code;
      if (scanCode(code,"main_out_left") || scanCode(code,"main_out_right") || usesMoreOut(getModule(MGraph.nodes[i]))) ends.push_back(i);
      for (const char* name : { "main_in_left", "main_in_right", "main_side_left", "main_side_right" }) has_input |= scanCode(code,name);
    }
    size_t begin = c.size();
    std::vector<std::string> names(MGraph.nodes.size(),"?");
    std::vector<std::string> last;
    bool is_forever = !has_input;                                       // it plays by itself
    c += "  const float sr = self->sr;\n  (void)sr;\n";
    for (int end : ends) {
      if (is_forever || !writeTail(end,&names)) { is_forever = true; break; }
      if (!names[end].empty() && (std::find(last.begin(),last.end(),names[end]) == last.end())) last.push_back(names[end]);
    }
    if (is_forever || last.empty()) {
      c.resize(begin);
      c += std::string("  (void)self;\n  return ") + (is_forever ? "1e9f" : "0.0f") + ";\n}\n";
      return;
    }
    std::string most = getLongest(last);
    c += "  return (" + most + " < 1e9f) ? " + most + " : 1e9f;\n}\n";
  }

  static std::string getLongest(const std::vector<std::string>& ANames) {
    std::string result;
    for (const std::string& name : ANames) result = result.empty() ? name : "fmaxf(" + result + "," + name + ")";
    return result;
  }

  // everything before the module, and then itself. false if it goes in a loop: nobody knows how long that is heard.
  // AResults: the name of the variable with the result, empty if there is none, "?" if we haven't been there, and "!" if we are there now

  bool writeTail(int ANode, std::vector<std::string>* AResults) {
    std::string& result = (*AResults)[ANode];
    if (result == "!") return false;
    if (result != "?") return true;
    result = "!";
    const SMIE_Node& node = MGraph.nodes[ANode];
    const SMIE_Module& module = getModule(node);
    std::vector<std::string> before;
    if (!node.order_start.empty()) return writeOrderTail(ANode,AResults);
    for (const SMIE_Wire& wire : MGraph.wires) {
      if (wire.to_node != node.name) continue;
      int from = MGraph.findNode(wire.from_node);
      if (from < 0) continue;
      if (!writeTail(from,AResults)) return false;
      const std::string& name = (*AResults)[from];
      if (!name.empty() && (std::find(before.begin(),before.end(),name) == before.end())) before.push_back(name);
    }
    if (module.tail.code.empty()) {
      if (before.size() < 2) result = before.empty() ? "" : before[0];
      else {
        result = "tail_" + node.name;
        MSource += "  float " + result + " = " + getLongest(before) + ";\n";
      }
      return true;
    }
    result = "tail_" + node.name;
    MSource += "  float " + result + " = 0.0f;\n";
    MSource += "  { /* " + node.name + ": " + module.name + " */\n";
    for (const SMIE_Pin& pin : module.inputs) {
      if ((pin.type != SMIE_PIN_PARAM) || !scanCode(module.tail.code,pin.name)) continue;
      MSource += "    const float " + pin.name + " = " + (isTailValue(node,pin) ? "self->tail_values." + node.name : "self->params." + node.getOwner()) + "_" + pin.name + ";\n";
    }
    writeListNames(node,module.tail,"    ");
    writeCopyNames(node,module.tail,"    ",true);
    MSource += "    " + result + " = fmaxf(0.0f,\n";
    writeSnippet(module,module.tail,module.files.empty() ? "" : "self->" + node.name,&node);     // it can use the length of a file
    MSource += "    );\n  }\n";
    if (!before.empty()) MSource += "  " + result + " += " + getLongest(before) + ";\n";
    return true;
  }

  // things that can come in any order: they are heard after each other, so each of them makes it longer

  bool writeOrderTail(int ANode, std::vector<std::string>* AResults) {
    const SMIE_Node& node = MGraph.nodes[ANode];
    const int start = MGraph.findNode(node.order_start);
    if (!writeTail(start,AResults)) return false;
    const std::string first = (*AResults)[start];
    std::map<std::string,std::vector<std::string>> stages;
    for (const SMIE_Wire& wire : MGraph.wires) {
      if ((wire.to_node != node.name) || (wire.to_pin.compare(0,4,"from") != 0)) continue;
      const int from = MGraph.findNode(wire.from_node);
      if (!writeTail(from,AResults)) return false;
      const std::string& name = (*AResults)[from];
      std::vector<std::string>* names = &stages[wire.to_pin.substr(0,wire.to_pin.find('_'))];
      if (!name.empty() && (name != first) && (std::find(names->begin(),names->end(),name) == names->end())) names->push_back(name);
    }
    std::string sum = first;
    for (const auto& stage : stages) {
      if (stage.second.empty()) continue;
      const std::string longest = getLongest(stage.second);
      sum += sum.empty() ? longest : first.empty() ? " + " + longest : " + fmaxf(0.0f,fminf(" + longest + ",1e9f) - fminf(" + first + ",1e9f))";
    }
    std::string& result = (*AResults)[ANode];
    result = sum;
    if (sum == first) return true;
    result = "tail_" + node.name;
    MSource += "  float " + result + " = " + sum + ";\n";
    return true;
  }

  //----------

  // everything a voice does once per block. AOnlyValues: only the modules that don't need a note

  void writeVoiceBlocks(bool AOnlyValues) {
    std::vector<bool> use(MGraph.nodes.size(),!AOnlyValues);
    for (int index : MBlockOrder) {
      if (!AOnlyValues || !MIsVoice[index] || !MGraph.isOnlyValues(MLibrary,index)) continue;
      use[index] = true;
      for (const SMIE_Wire& wire : MGraph.wires) if ((wire.to_node == MGraph.nodes[index].name) && !hasValue(wire,use)) use[index] = false;
    }
    for (size_t i=0; i<MGraph.nodes.size(); i++) {
      const SMIE_Node& node = MGraph.nodes[i];
      if (!use[i]) continue;
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        int knob = isCopy(node) ? -1 : getNoteKnob(node,pin);        // the copies use the value of the first
        std::string name = node.name + "_" + pin.name;
        if (knob >= 0) MSource += "    voice->knob_values." + name + " = " + MOptions.prefix + "_turn(self->params." + name + ",&knobs[" + std::to_string(knob) + "],voice->note_data.note.knobs[" + std::to_string(knob) + "]);\n";
      }
    }
    for (size_t i=0; i<MGraph.nodes.size(); i++) if (MIsVoice[i]) writeMoved(MGraph.nodes[i],"    ",use[i]);
    for (int index : MBlockOrder) if (MIsVoice[index] && use[index]) writeNode(MGraph.nodes[index],getModule(MGraph.nodes[index]).block,"    ",MGraph.nodes[index].is_param,SMIE_PIN_PARAM);
    for (const SMIE_Node& node : MGraph.nodes) {
      for (const SMIE_Pin& pin : getModule(node).inputs) {
        if (isShown(node,pin,true) && (isMoved(node,pin) || hasValue(*MGraph.findInputWire(node.name,pin.name),use))) writeShown(node,pin,"    ");
      }
    }
  }

  // has the source been calculated?

  bool hasValue(const SMIE_Wire& AWire, const std::vector<bool>& AUsed) const {
    int from = MGraph.findNode(AWire.from_node);
    return AUsed[from] || !MIsVoice[from];
  }

  //----------

  void writeEarly(const std::string& AIndent, bool AVoices) {
    std::string on;
    for (int index : MOrder) {
      if ((MIsVoice[index] == AVoices) && !isFast(MGraph.nodes[index])) writeNodeEarly(index,&on,{},AIndent);
    }
    changeSwitch(&on,"",AIndent);
  }

  void writeNodeEarly(int ANode, std::string* AOn, const SMIE_Strings& ASkip, const std::string& AIndent) {
    const SMIE_Module& module = getModule(MGraph.nodes[ANode]);
    if (!module.hasEarly()) return;
    changeSwitch(AOn,getSwitchCode(ANode,ASkip),AIndent);
    writeNode(MGraph.nodes[ANode],module.early,AIndent + (AOn->empty() ? "" : "  "),false,SMIE_PIN_SIGNAL);
  }

  void writeSamples(const std::string& AIndent, bool AVoices, bool AAfter) {
    std::string on;
    std::vector<int> nodes;
    for (int index : MOrder) if ((MIsVoice[index] == AVoices) && (MIsAfter[index] == AAfter)) nodes.push_back(index);
    writeGroups(nodes,0,&on,{},AIndent);
    changeSwitch(&on,"",AIndent);
  }

  // ADepth: how many groups around these we have been in

  void writeGroups(const std::vector<int>& ANodes, size_t ADepth, std::string* AOn, const SMIE_Strings& ASkip, const std::string& AIndent) {
    std::set<std::string> done;
    for (int index : ANodes) {
      if (MPaths[index].size() <= ADepth) { writeSample(index,AOn,ASkip,AIndent); continue; }
      const SMIE_Group& group = MPaths[index][ADepth];
      if (!done.insert(group.name).second) continue;
      if (!group.is_fast) { writeOrder(getGroup(ANodes,ADepth,group.name),ADepth + 1,AOn,ASkip,AIndent); continue; }
      for (size_t i=0; i<MFastParts.size(); i++) if (MFastParts[i].nodes[0] == index) writeFastPart(i,ADepth + 1,AOn,ASkip,AIndent);
    }
  }

  std::vector<int> getGroup(const std::vector<int>& ANodes, size_t ADepth, const std::string& AName) const {
    std::vector<int> result;
    for (int index : ANodes) if ((MPaths[index].size() > ADepth) && (MPaths[index][ADepth].name == AName)) result.push_back(index);
    return result;
  }

  // what can come in any order: a loop over the places, and a case for each of the things. what comes out of one is what goes into the next

  void writeOrder(const std::vector<int>& ANodes, size_t ADepth, std::string* AOn, SMIE_Strings ASkip, std::string AIndent) {
    const SMIE_Node& start = MGraph.nodes[MGraph.findNode(MPaths[ANodes[0]][ADepth - 1].start)];
    const SMIE_Node* end = nullptr;
    for (int index : ANodes) if (MGraph.nodes[index].order_start == start.name) end = &MGraph.nodes[index];
    const int start_index = MGraph.findNode(start.name);
    writeSample(start_index,AOn,ASkip,AIndent);
    if (!AOn->empty()) AIndent += "  ";                   // the switch is the same for all of it
    ASkip.insert(ASkip.end(),start.switches.begin(),start.switches.end());
    std::string& c = MSource;
    const std::string state = getStateName(start), place = start.name + "_place";
    const int count = start.order_count;
    c += AIndent + "{ /* " + start.groups.back().name + ": in any order */\n" + AIndent + "  int " + place + ";\n";
    c += AIndent + "  for (" + place + "=0; " + place + "<" + std::to_string(count) + "; " + place + "++) {\n";
    c += AIndent + "    switch (" + state + ".list[" + place + "]) {\n";
    const std::string inside = AIndent + "        ";
    for (int stage=0; stage<count; stage++) {
      std::vector<int> nodes;
      for (int index : ANodes) if ((MPaths[index].size() > ADepth) && (MPaths[index][ADepth].stage == stage)) nodes.push_back(index);
      c += AIndent + "      case " + std::to_string(stage) + ": {\n";
      std::string on, copy;
      writeGroups(nodes,ADepth + 1,&on,ASkip,inside);
      changeSwitch(&on,"",inside);
      const std::string from = "from" + std::to_string(stage) + "_";
      for (const SMIE_Pin& pin : getModule(*end).inputs) {
        const SMIE_Wire* wire = (pin.name.compare(0,from.size(),from) == 0) ? MGraph.findInputWire(end->name,pin.name) : nullptr;
        if (!wire) continue;
        const std::string way = pin.name.substr(from.size());
        c += inside + (SMIE_IsPointer(pin.type) ? getPinCode(pin) : "const float ") + "next" + way + " = " + (SMIE_IsPointer(pin.type) ? "" : state + ".level * ") + getOutputName(*wire) + ";\n";
        copy += inside + getLocalName(start.name,"now" + way) + " = next" + way + ";\n";
      }
      c += copy + inside + "break;\n" + AIndent + "      }\n";
    }
    c += AIndent + "    }\n" + AIndent + "  }\n" + AIndent + "}\n";
    std::string on;
    for (int index : ANodes) if (MPaths[index].size() <= ADepth && (index != start_index)) writeSample(index,&on,ASkip,AIndent);
    changeSwitch(&on,"",AIndent);
  }

  void writeSample(int ANode, std::string* AOn, const SMIE_Strings& ASkip, std::string AIndent) {
    const SMIE_Module& module = getModule(MGraph.nodes[ANode]);
    if (!SMIE_HasCode(module.sample.code)) return;
    changeSwitch(AOn,getSwitchCode(ANode,ASkip),AIndent);
    if (!AOn->empty()) AIndent += "  ";
    // the outputs are already set by early:
    writeNode(MGraph.nodes[ANode],module.sample,AIndent,true,module.hasEarly() ? SMIE_PIN_PARAM : SMIE_PIN_SIGNAL);
  }

//------------------------------
private: // containers that run faster
//------------------------------

  // what is in one container, and runs at the same place in the code. usually that is all of it,
  // but what is inside can be both before, in and after the voices

  struct FastPart {
    std::vector<int>  nodes = {};       // in the order they run
    SMIE_Strings      in    = {};       // signals from the outside
    SMIE_Strings      out   = {};
    bool              voice = false;
  };

  std::vector<FastPart> MFastParts = {};

  bool isFast(const SMIE_Node& ANode) const { return (ANode.fast > 1) && MGraph.isFast(MLibrary,MGraph.findNode(ANode.name)); }

  bool hasFast(bool AVoices) const {
    for (const FastPart& part : MFastParts) if ((part.voice == AVoices) && !(part.in.empty() && part.out.empty())) return true;
    return false;
  }

  //----------

  // returns what is wrong, or an empty text

  std::string findFastParts() {
    MFastParts.clear();
    std::vector<int> part_of(MGraph.nodes.size(),-1);
    for (int index : MOrder) {
      if (!isFast(MGraph.nodes[index])) continue;
      for (size_t i=0; i<MFastParts.size(); i++) {
        int first = MFastParts[i].nodes[0];
        if ((MGraph.nodes[first].fast_name == MGraph.nodes[index].fast_name) && (MIsVoice[first] == MIsVoice[index]) && (MIsAfter[first] == MIsAfter[index])) part_of[index] = i;
      }
      if (part_of[index] < 0) {
        part_of[index] = MFastParts.size();
        MFastParts.push_back(FastPart());
        MFastParts.back().voice = MIsVoice[index];
      }
      MFastParts[part_of[index]].nodes.push_back(index);
    }
    for (const SMIE_Wire& wire : MGraph.wires) {
      int from = MGraph.findNode(wire.from_node), to = MGraph.findNode(wire.to_node);
      const SMIE_Module& module = getModule(MGraph.nodes[from]);
      const SMIE_PinType type = module.outputs[SMIE_Module::findPin(module.outputs,wire.from_pin)].type;
      if ((part_of[from] == part_of[to]) || (type == SMIE_PIN_PARAM)) continue;
      if (SMIE_IsPointer(type)) return wire.to_node + "." + wire.to_pin + ": " + SMIE_GetPinType(type).one + " can't go in or out of a container that runs faster";
      if ((part_of[to] >= 0) && !isHeld(wire)) addName(&MFastParts[part_of[to]].in,getOutputName(wire));
      if (part_of[from] >= 0) addName(&MFastParts[part_of[from]].out,getOutputName(wire));
    }
    return "";
  }

  static void addName(SMIE_Strings* ANames, const std::string& AName) {
    if (std::find(ANames->begin(),ANames->end(),AName) == ANames->end()) ANames->push_back(AName);
  }

  //----------

  void writeFastStruct(bool AVoices) {
    if (!hasFast(AVoices)) return;
    MSource += "  struct {\n";
    for (size_t i=0; i<MFastParts.size(); i++) {
      if (MFastParts[i].voice != AVoices) continue;
      for (const std::string& name : MFastParts[i].in)  MSource += "    " + MOptions.prefix + "_fast up" + std::to_string(i) + "_" + name + ";\n";
      for (const std::string& name : MFastParts[i].out) MSource += "    " + MOptions.prefix + "_fast down" + std::to_string(i) + "_" + name + ";\n";
    }
    MSource += "  } fast_filters;\n";
  }

  // these modules have more samples in a second

  void writeFastRate(const SMIE_Node& ANode, const SMIE_Section& ASection, const std::string& AIndent) {
    if ((MFastParts.size() > 0) && isFast(ANode) && scanCode(ASection.code,"sr")) MSource += AIndent + "const float sr = self->sr * " + std::to_string(ANode.fast) + ".0f;\n";
  }

  //----------

  // the signals inside the loop have the same names as the ones outside

  void writeFastPart(int APart, size_t ADepth, std::string* AOn, const SMIE_Strings& ASkip, std::string AIndent) {
    const FastPart& part = MFastParts[APart];
    SMIE_Strings common;                    // the switches that all of it has
    int first_node = part.nodes[0];
    for (const std::string& name : MGraph.nodes[first_node].switches) {
      bool all = true;
      for (int node : part.nodes) all = all && MGraph.isSwitchedBy(MLibrary,node,name);
      if (all) common.push_back(name);
    }
    SMIE_Strings others;
    for (const std::string& name : MGraph.nodes[first_node].switches) if (std::find(common.begin(),common.end(),name) == common.end()) others.push_back(name);
    others.insert(others.end(),ASkip.begin(),ASkip.end());
    common.insert(common.end(),ASkip.begin(),ASkip.end());
    changeSwitch(AOn,getSwitchCode(first_node,others),AIndent);
    if (!AOn->empty()) AIndent += "  ";
    std::string on;
    const SMIE_Node& first = MGraph.nodes[part.nodes[0]];
    std::string& c = MSource;
    std::string times = std::to_string(first.fast);
    std::string filters = std::string(part.voice ? "voice" : "self") + "->fast_filters.";
    std::string number = std::to_string(APart);
    c += AIndent + "{ /* " + first.fast_name + ": " + times + " times as fast */\n";
    c += AIndent + "  int fast_step;\n";
    for (const std::string& name : part.in)  c += AIndent + "  float fast_in_" + name + "[" + times + "];\n";
    for (const std::string& name : part.out) c += AIndent + "  float fast_out_" + name + "[" + times + "];\n";
    for (const std::string& name : part.in)  c += AIndent + "  " + MOptions.prefix + "_fast_up(&" + filters + "up" + number + "_" + name + "," + name + ",fast_in_" + name + "," + times + ");\n";
    c += AIndent + "  for (fast_step=0; fast_step<" + times + "; fast_step++) {\n";
    for (const std::string& name : part.in)  c += AIndent + "    const float " + name + " = fast_in_" + name + "[fast_step];\n";
    for (int node : part.nodes) writeNodeEarly(node,&on,common,AIndent + "    ");
    changeSwitch(&on,"",AIndent + "    ");
    writeGroups(part.nodes,ADepth,&on,common,AIndent + "    ");
    changeSwitch(&on,"",AIndent + "    ");
    for (const std::string& name : part.out) c += AIndent + "    fast_out_" + name + "[fast_step] = " + name + ";\n";
    c += AIndent + "  }\n";
    for (const std::string& name : part.out) c += AIndent + "  " + name + " = " + MOptions.prefix + "_fast_down(&" + filters + "down" + number + "_" + name + ",fast_out_" + name + "," + times + ");\n";
    c += AIndent + "}\n";
  }

  //----------

  // where the voices are added together

  void writeSums() {
    std::string& c = MSource;
    std::string zeros = "0.0f, 0.0f";
    c += "    struct {\n      float main_out_left;\n      float main_out_right;\n";
    for (const SMIE_Wire& wire : MGraph.wires) {
      if (!isMixed(wire)) continue;
      c += "      float " + wire.to_node + "_" + wire.to_pin + ";\n";
      zeros += ", 0.0f";
    }
    if (usesMoreOutInVoices()) {
      c += getMoreOut("      ","");
      zeros += ", {0.0f}, {0.0f}";
    }
    c += "    } voice_sum = { " + zeros + " };\n";
  }

  //----------

  // one sample from each voice

  void writeVoices() {
    std::string& c = MSource;
    c += "    for (i=0; i<num_playing; i++) {\n      " + MOptions.prefix + "_voice* voice = playing[i];\n";
    c += "      const float voice_level = voice->note_data.level;\n      int voice_busy = 0;\n";
    c += "      float main_out_left = 0.0f;\n      float main_out_right = 0.0f;\n";
    if (usesMoreOutInVoices()) c += getMoreOut("      "," = {0.0f}");
    writeOutputVariables(SMIE_PIN_SIGNAL,"      ",true);
    writeEarly("      ",true);
    writeSamples("      ",true,false);
    writeHeld(true,"      ");
    c += "      voice->note_data.is_busy |= voice_busy;\n";
    c += "      if (voice->note_data.is_ending) voice->note_data.level = (voice_level > fade_step) ? voice_level - fade_step : 0.0f;\n";
    c += "      voice_sum.main_out_left += voice_level * main_out_left;\n      voice_sum.main_out_right += voice_level * main_out_right;\n";
    const std::string each = "for (more_out=0; more_out<" + std::to_string(getNumOutputs() - 1) + "; more_out++) {\n";
    if (usesMoreOutInVoices()) {
      c += "      " + each + "        voice_sum.more_out_left[more_out] += voice_level * more_out_left[more_out];\n";
      c += "        voice_sum.more_out_right[more_out] += voice_level * more_out_right[more_out];\n      }\n";
    }
    for (const SMIE_Wire& wire : MGraph.wires) {
      if (isFromLast(wire)) c += "      if (voice == last_voice) voice_sum." + wire.to_node + "_" + wire.to_pin + " = " + getOutputName(wire) + ";\n";
      else if (isMixed(wire)) c += "      voice_sum." + wire.to_node + "_" + wire.to_pin + " += voice_level * " + getOutputName(wire) + ";\n";
    }
    c += "    }\n    main_out_left += voice_sum.main_out_left;\n    main_out_right += voice_sum.main_out_right;\n";
    if (usesMoreOutInVoices()) {
      c += "    " + each + "      more_out_left[more_out] += voice_sum.more_out_left[more_out];\n";
      c += "      more_out_right[more_out] += voice_sum.more_out_right[more_out];\n    }\n";
    }
  }

//------------------------------
private: // drawing
//------------------------------

  int countViews() const {
    int result = 0;
    for (const SMIE_Node& node : MGraph.nodes) if (getModule(node).hasView() && !isCopy(node)) result++;
    return result;
  }

  bool hasViews() const { return countViews() > 0; }

public:

  bool hasMouse() const {
    for (const SMIE_Node& node : MGraph.nodes) if (getModule(node).hasMouse()) return true;
    return false;
  }

private:

  // also the functions in include:, and in units, can draw, when they get the canvas

  bool isDrawnWith(const std::string& AName) const {
    if (!hasViews()) return false;
    std::set<std::string> done;
    for (const SMIE_Node& node : MGraph.nodes) {
      const SMIE_Module& module = getModule(node);
      if (!done.insert("." + module.name).second) continue;
      if (scanCode(module.gfx.code,AName) || scanCode(module.include.code,AName)) return true;
      for (const std::string& name : MLibrary.getUnits(module)) if (done.insert(name).second && scanCode(MLibrary.findShared(name)->code,AName)) return true;
    }
    return false;
  }

  bool isDrawnWithAny(const std::string& AName) const {
    if (isDrawnWith(AName)) return true;
    static const char* others[] = { "gfx_fade_round", "gfx_fade_box", "gfx_picture_part", "gfx_picture_frame", "gfx_picture_colored", "gfx_picture_w", "gfx_picture_h" };
    for (const char* other : others) if ((SMIE_GetGfxFamily(other) == AName) && isDrawnWith(other)) return true;
    return false;
  }

  // gfx_mouse, for the units that need it. they are compiled also when nothing in the graph can be clicked

  std::string getMouseType() const {
    bool used = false;
    for (const SMIE_Node& node : MGraph.nodes) for (const std::string& name : MLibrary.getUnits(getModule(node))) used |= scanCode(MLibrary.findShared(name)->code,"gfx_mouse");
    if (!used) return "";
    if (hasMouse()) return "typedef " + MOptions.prefix + "_mouse gfx_mouse;\n\n";
    const std::string text = SMIE_MOUSE_HEADER, end = "} PATCH_mouse;";
    const size_t from = text.find("  void* user;"), until = text.find(end);
    return "typedef struct {\n" + replacePrefix(text.substr(from,until - from)) + "} gfx_mouse;\n\n";
  }

  // before the units, so they can use them

  void writeGfxFunctions() {
    if (!hasViews()) return;
    MSource += "/* for drawing */\n\ntypedef " + MOptions.prefix + "_canvas gfx_canvas;\n\n" + getMouseType();
    for (const SMIE_GfxFunction& function : SMIE_GFX_FUNCTIONS) {
      bool used = isDrawnWithAny(function.name);
      for (const SMIE_GfxFunction& other : SMIE_GFX_FUNCTIONS) if ((std::string(other.needs) == function.name) && isDrawnWith(other.name)) used = true;
      if (used) MSource += replacePrefix(function.code);
    }
  }

  //----------

  void writeViews() {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "\n/* pictures. the window draws them, and nothing here changes the sound */\n\n";
    bool has_voices = false;
    for (const SMIE_Node& node : MGraph.nodes) if (getModule(node).hasView() && isVoice(node)) has_voices = true;
    if (has_voices) {
      c += "/* the note that was played last */\n\n";
      c += "static const " + p + "_voice* " + p + "_last_voice(const " + p + "* self) {\n  const " + p + "_voice* result = 0;\n  int i;\n";
      c += "  for (i=0; i<voice_list_size; i++) {\n    const " + p + "_voice* voice = &self->voice_list[i];\n";
      c += "    if (voice->note_data.is_active && (!result || (voice->note_data.number > result->note_data.number))) result = voice;\n  }\n";
      c += "  return result ? result : &self->voice_list[0];\n}\n\n";
    }
    std::string table, calls, clicks;
    int number = 0;
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      const SMIE_Module& module = getModule(node);
      if (!module.hasView()) continue;
      table += "  { " + SMIE_Quote(node.name) + ", " + SMIE_FloatToCode(module.width) + ", " + SMIE_FloatToCode(module.height) + " },\n";
      calls += "    case " + std::to_string(number++) + ": " + p + "_draw_" + node.name + "(self,gfx,gfx_w,gfx_h); break;\n";
      writeView(node,module);
      if (!module.hasMouse()) continue;
      clicks += "    case " + std::to_string(number - 1) + ": " + p + "_mouse_" + node.name + "(self,mouse,gfx_w,gfx_h); break;\n";
      writeMouse(node,module);
    }
    c += "static const " + p + "_view views[] = {\n" + table + "  { 0, 0.0f, 0.0f }\n};\n\n";
    c += "const " + p + "_view* " + p + "_get_view(int index) {\n  return ((index >= 0) && (index < " + p + "_num_views)) ? &views[index] : 0;\n}\n\n";
    c += "void " + p + "_draw_view(const " + p + "* self, int index, const " + p + "_canvas* gfx, float gfx_w, float gfx_h) {\n";
    c += "  switch (index) {\n" + calls + "  }\n}\n";
    const SMIE_Strings pictures = getPictures();
    if (!pictures.empty()) {
      c += "\nconst char* " + p + "_get_picture(int which) {\n  static const char* const names[] = {";
      for (size_t i=0; i<pictures.size(); i++) c += (i ? ", " : " ") + SMIE_Quote(MOptions.live ? pictures[i] : std::filesystem::path(pictures[i]).filename().string());
      c += " };\n  return ((which >= 0) && (which < " + p + "_num_pictures)) ? names[which] : 0;\n}\n";
    }
    if (clicks.empty()) return;
    c += "\nvoid " + p + "_mouse_view(const " + p + "* self, int index, " + p + "_mouse* mouse, float gfx_w, float gfx_h) {\n";
    c += "  switch (index) {\n" + clicks + "  }\n}\n";
  }

  //----------

  void writeView(const SMIE_Node& ANode, const SMIE_Module& AModule) {
    const std::string& p = MOptions.prefix;
    std::string& c = MSource;
    c += "static void " + p + "_draw_" + ANode.name + "(const " + p + "* self, const " + p + "_canvas* gfx, float gfx_w, float gfx_h) {\n";
    c += "  const float sr = self->sr" + (isFast(ANode) ? " * " + std::to_string(ANode.fast) + ".0f" : "") + ";\n";
    if (isVoice(ANode)) c += "  const " + p + "_voice* voice = " + p + "_last_voice(self);\n";
    writeWindowParams(ANode,AModule.gfx);
    writeListNames(ANode,AModule.gfx,"  ");
    writeCopyNames(ANode,AModule.gfx,"  ",true);
    writeWired(ANode,AModule.gfx,"  ");
    for (const char* name : { "x", "y", "over", "down" }) {
      if (scanCode(AModule.gfx.code,std::string("mouse_") + name)) c += std::string("  const ") + ((name[1] == 0) ? "float" : "int") + " mouse_" + name + " = gfx->mouse_" + name + ";\n";
    }
    if (scanCode(AModule.gfx.code,"mouse_keep")) c += "  const float* const mouse_keep = gfx->mouse_keep;\n";
    const SMIE_Strings pictures = getPictures();
    for (const SMIE_ModulePicture& picture : AModule.pictures) {
      if (!scanCode(AModule.gfx.code,picture.name)) continue;
      const std::string path = MLibrary.getPicture(AModule,picture,ANode.getFile(picture.name));
      const size_t index = std::find(pictures.begin(),pictures.end(),path) - pictures.begin();
      c += "  const int " + picture.name + " = " + (path.empty() ? "-1" : std::to_string(index)) + ";\n";
    }
    c += "  (void)sr;\n  (void)gfx;\n  (void)gfx_w;\n  (void)gfx_h;\n";
    if (isVoice(ANode)) c += "  (void)voice;\n";
    c += "  {\n";
    writeSnippet(AModule,AModule.gfx,getStateName(ANode),&ANode);
    c += "  }\n}\n\n";
  }

  //----------

  // the params that gfx: and mouse: use, as they are now. the mouse turns the knob, also when something moves it

  void writeWindowParams(const SMIE_Node& ANode, const SMIE_Section& ASection, bool AIsMouse=false) {
    for (const SMIE_Pin& pin : getModule(ANode).inputs) {
      if ((pin.type != SMIE_PIN_PARAM) || !scanCode(ASection.code,pin.name)) continue;
      std::string name = ANode.name + "_" + pin.name;
      if (isMoved(ANode,pin) && !AIsMouse) { MSource += "  float " + pin.name + " = " + getMovedName(ANode,pin) + ";\n"; continue; }
      if (isMoved(ANode,pin) || !isShown(ANode,pin,isVoice(ANode))) { MSource += "  float " + pin.name + " = self->params." + name + ";\n"; continue; }
      std::string from = (isVoice(ANode) ? "voice->shown_values." : "self->shown_values.") + name;
      MSource += "  float " + pin.name + " = isnan(" + from + ") ? " + SMIE_FloatToCode(SMIE_Graph::getValue(ANode,pin)) + " : " + from + ";\n";    // it may not have been played yet
    }
  }

  //----------

  // the code gets copies of the params and the lists, and what it has changed is told afterwards

  void writeMouse(const SMIE_Node& ANode, const SMIE_Module& AModule) {
    const std::string& p = MOptions.prefix;
    const std::string& code = AModule.mouse.code;
    std::string& c = MSource;
    c += "static void " + p + "_mouse_" + ANode.name + "(const " + p + "* self, " + p + "_mouse* mouse, float gfx_w, float gfx_h) {\n";
    c += "  const float sr = self->sr" + (isFast(ANode) ? " * " + std::to_string(ANode.fast) + ".0f" : "") + ";\n";
    if (isVoice(ANode)) c += "  const " + p + "_voice* voice = " + p + "_last_voice(self);\n";
    writeWindowParams(ANode,AModule.mouse,true);
    writeWired(ANode,AModule.mouse,"  ");
    std::string before, after;
    for (const SMIE_Pin& pin : AModule.inputs) {
      if ((pin.type != SMIE_PIN_PARAM) || !scanCode(code,pin.name) || (isShown(ANode,pin,isVoice(ANode)) && !isMoved(ANode,pin))) continue;    // a wire decides
      int knob = -1;
      for (size_t i=0; i<MGraph.knobs.size(); i++) if ((MGraph.knobs[i].node == ANode.name) && (MGraph.knobs[i].pin == pin.name)) knob = (int)i;
      before += "  const float mouse_old_" + pin.name + " = " + pin.name + ";\n";
      after += "  if (" + pin.name + " != mouse_old_" + pin.name + ") mouse->set_param(mouse->user," + SMIE_Quote(ANode.name + "." + pin.name) + "," + std::to_string(knob) + "," + pin.name + ");\n";
    }
    int number = 0;
    for (const SMIE_Node& node : MGraph.nodes) {
      if (isCopy(node)) continue;
      for (const SMIE_List& list : getModule(node).lists) {
        int index = number++;
        if ((node.name != ANode.name) || !scanCode(code,list.name)) continue;
        std::string size = std::to_string(list.count), from = "self->value_lists." + node.name + "_" + list.name;
        before += "  float " + list.name + "[" + size + "];\n";
        after += "  for (mouse_index=0; mouse_index<" + size + "; mouse_index++) {\n    if (" + list.name + "[mouse_index] != " + from + "[mouse_index]) mouse->set_value(mouse->user,";
        after += SMIE_Quote(node.name + "." + list.name) + "," + std::to_string(index) + ",mouse_index," + list.name + "[mouse_index]);\n  }\n";
      }
    }
    for (const char* name : { "x", "y", "start_x", "start_y", "move_x", "move_y", "wheel" }) if (scanCode(code,std::string("mouse_") + name)) before += std::string("  const float mouse_") + name + " = mouse->" + name + ";\n";
    for (const char* name : { "down", "begin", "end", "twice", "shift", "ctrl" }) if (scanCode(code,std::string("mouse_") + name)) before += std::string("  const int mouse_") + name + " = mouse->" + name + ";\n";
    if (scanCode(code,"mouse_keep")) before += "  float* const mouse_keep = mouse->keep;\n";
    c += before;
    if (after.find("mouse_index") != std::string::npos) c += "  int mouse_index;\n";
    for (const SMIE_List& list : AModule.lists) if (scanCode(code,list.name)) c += "  memcpy(" + list.name + ",self->value_lists." + ANode.name + "_" + list.name + ",sizeof(" + list.name + "));\n";
    c += "  (void)sr;\n  (void)gfx_w;\n  (void)gfx_h;\n";
    if (isVoice(ANode)) c += "  (void)voice;\n";
    c += "  {\n";
    writeSnippet(AModule,AModule.mouse,getStateName(ANode),&ANode);
    c += "  }\n" + after + "}\n\n";
  }

};

//----------------------------------------------------------------------
#endif
