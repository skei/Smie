#ifndef smie_document_included
#define smie_document_included
//----------------------------------------------------------------------

/*
  what is being edited: the graph, the modules it can use, what is selected, undo,
  and the message at the bottom of the window. nothing about windows or widgets here.

  hold 'mutex' while using it. the gui thread and the main thread both do, the audio
  thread never does: it only sees the engine
*/

#include <functional>
#include <mutex>
#include <cstdlib>
#include <set>
#include <sstream>
#include <thread>
#include "app/smie_folders.h"
#include "core/smie_file_list.h"
#include "core/smie_theme.h"
#include "export/smie_export.h"
#include "front/smie_knob_sign.h"
#include "graph/smie_order.h"
#include "graph/smie_copies.h"
#include "graph/smie_container.h"
#include "graph/smie_closer.h"
#include "graph/smie_drop.h"
#include "live/smie_engine.h"

#define SMIE_MAX_UNDO   200
#define SMIE_MAX_LOG    200

//----------------------------------------------------------------------

// something wrong in a file

struct SMIE_Problem {
  std::string file;           // the whole path
  int         line = 0;       // from 1
  std::string text;

  // "path:12:5: error: text". false if it doesn't look like that

  bool parse(const std::string& AText) {
    size_t colon = AText.find(':');
    while ((colon != std::string::npos) && ((colon + 1 >= AText.size()) || !SMIE_IsDigit(AText[colon+1]))) colon = AText.find(':',colon + 1);
    if ((colon == std::string::npos) || (colon == 0)) return false;
    file = AText.substr(0,colon);
    line = atoi(AText.c_str() + colon + 1);
    size_t end = AText.find(": ",colon + 1);
    if (end == std::string::npos) return false;
    text = AText.substr(end + 2);
    if (text.compare(0,7,"error: ") == 0) text = text.substr(7);
    return line > 0;
  }

};

typedef std::vector<SMIE_Problem> SMIE_Problems;

//----------------------------------------------------------------------

class SMIE_Document {

public:

  std::mutex          mutex;
  SMIE_Library        library       = {};
  SMIE_Graph          graph         = {};
  SMIE_Engine         engine;
  SMIE_KnobSigns      signs;                    // what the host says about the knobs. has its own lock
  SMIE_Strings        selection     = {};       // names of nodes. the last one was selected last
  std::set<std::string> param_nodes = {};       // the ones that only got params, so what comes out is params too
  std::string         scope         = "";       // the container that is open, or empty. what is selected is in there
  std::string         message       = "";
  bool                is_error      = false;
  std::vector<std::pair<std::string,bool>> log = {};  // the last messages. true = error
  uint32_t            num_messages  = 0;
  uint32_t            num_checks    = 0;        // changes when getProblems() may do
  uint32_t            num_loads     = 0;        // how many times the modules have been loaded
  uint32_t            revision      = 0;        // changes when something should be redrawn
  bool                toggle_small  = false;    // the window should call toggleSmall, because it knows how high the modules are
  bool                show_all      = true;     // the window should show the whole graph
  std::string         show_node     = "";       // the window should move the graph, so this one is in the middle
  float               center_x      = 0.0f;     // what is in the middle of the graph panel. new modules go there
  float               center_y      = 0.0f;
  std::string         new_kind      = "effect"; // what a new graph is, if nobody says anything else
  std::function<void()> wake_host   = nullptr;  // the host can have stopped calling process(), when nothing is heard
  std::string         edit_group    = "";       // if this is set, all changes are undone together, see changed()

public:

  // about a graph in the list of files, see getGraphInfo()

  struct GraphInfo {
    std::string path;
    std::string name;             // of the plugin
    std::string about;
    std::string kind;             // effect, instrument, or notes
    std::filesystem::file_time_type time = {};
  };

private:

  SMIE_Folders        MFolders      = {};       // where the files are
  SMIE_Problems       MFileProblems = {};       // from reading the modules
  SMIE_Problems       MCodeProblems = {};       // from the compiler
  std::string         MToolkit      = "";
  SMIE_SharedValues   MValues       = {};
  SMIE_Strings        MUndo         = {};
  SMIE_Strings        MRedo         = {};
  std::string         MSaved        = "";       // the graph as it was after the last change
  std::string         MFileText     = "";       // the graph as it was when it was opened or saved
  std::string         MLastEdit     = "";       // changes with the same name become one undo step
  std::string         MSaveAnyway   = "";
  std::string         MPath         = "";       // the file it was opened from, or saved to
  std::string         MPathName     = "";       // what the plugin was called then
  size_t              MPathUndo     = 0;        // the size of MUndo then. with less, we are back in the graph before it, which isn't from that file
  std::map<std::string,GraphInfo> MInfos = {};
  std::map<std::string,SMIE_Theme> MThemes = {};  // the ones that have been used
  std::string         MThemeSignature = "";
  std::string         MWarning      = "";       // a sound file that isn't there
  std::string         MSignature    = "";       // which .mod files there are, and when they were changed
  std::thread         MExportThread;
  std::atomic<bool>   MIsExporting  { false };
  bool                MKnobsChanged = false;
  std::string         MPreset       = "";       // the name of the last one that was chosen
  mutable std::map<size_t,SMIE_Pin> MShownPins = {};    // the pins of knobs that show their values in another way than the module

public:

  SMIE_Document(const std::string& AHome, const std::string& AToolkit) {
    MFolders = SMIE_Folders(AHome);
    MToolkit = AToolkit;
    loadModules();
    newGraph();
  }

  //----------

  ~SMIE_Document() {
    if (MExportThread.joinable()) MExportThread.join();
  }

//------------------------------
public: // message
//------------------------------

  void say(const std::string& AText)  { addMessage(AText,false); }
  void fail(const std::string& AText) { addMessage(AText,true); }

  //----------

  // true once after the knobs have been changed from here: the host has to be told

  bool clearKnobsChanged() {
    bool result = MKnobsChanged;
    MKnobsChanged = false;
    return result;
  }

//------------------------------
public: // modules
//------------------------------

  // returns true if the files have changed since last time

  bool loadModules() {
    std::string signature = getSignature("modules",{ ".mod", ".h" }) + getSignature("units",{ ".h" });
    if (signature == MSignature) return false;
    MSignature = signature;
    SMIE_Library fresh;
    SMIE_Strings errors = fresh.loadPlaces(MFolders.getAll("modules"),MFolders.getAll("units"));
    library = fresh;
    library.sound_folders = MFolders.getAll("sounds");
    library.picture_folders = MFolders.getAll("pictures");
    library.link_folders = MFolders.getLibraries();
    num_loads++;
    MFileProblems = findProblems(errors);
    if (errors.empty()) say(std::to_string(library.size()) + " modules");
    else fail(errors[0]);
    return true;
  }

  //----------

  // a .mod or .h that is in use, from its name without the folder. or empty

  std::string findModuleFile(const std::string& AFile) const {
    std::filesystem::path path = AFile;
    const SMIE_Module* module = (path.extension() == ".mod") ? library.find(path.stem().string()) : nullptr;
    const SMIE_Shared* shared = (path.extension() == ".h") ? library.findShared(path.stem().string()) : nullptr;
    std::string found = module ? module->file : shared ? shared->file : "";
    return (std::filesystem::path(found).filename() == path) ? found : "";
  }

  //----------

  // called now and then. so any text editor can be used to write modules

  void checkModules() {
    std::string themes = getSignature("themes",{ ".cfg" });
    if (themes != MThemeSignature) {
      MThemeSignature = themes;
      MThemes.clear();
      revision++;
    }
    if (!loadModules()) return;
    if (is_error) return;
    if (compile()) say("modules loaded again");
  }

  //----------

  // the colors in themes/<name>.cfg. the ordinary ones if AName is empty, or there is no such file

  const SMIE_Theme& getTheme(const std::string& AName) {
    std::map<std::string,SMIE_Theme>::iterator it = MThemes.find(AName);
    if (it != MThemes.end()) return it->second;
    SMIE_Theme* theme = &MThemes[AName];
    if (AName.empty()) return *theme;
    SMIE_Strings errors = theme->load(MFolders.find("themes",AName + ".cfg"));
    if (!errors.empty() && (AName != "dark")) fail(errors[0]);
    return *theme;
  }

  SMIE_Strings listThemes() const { return listFiles("themes",".cfg"); }

  void setFrontTheme(const std::string& AName) {
    graph.info.theme = (AName == "dark") ? "" : AName;
    changed("",false);
  }

  //----------

  // functions that several modules use. tries all of them, together

  void sharedSaved(const std::string& AFile) {
    std::string name = std::filesystem::path(AFile).stem().string();
    SMIE_Graph small;
    for (const auto& module : library.getModules()) {
      for (const std::string& used : library.getUnits(module.second)) if (used == name) small.addNode("test_" + module.first,module.first,0,0);
    }
    if (small.nodes.empty()) { say("saved " + AFile + ". write 'uses " + name + "' in the modules that want it"); return; }
    SMIE_SharedValues values;
    SMIE_Program program;
    SMIE_Strings errors = program.compile(small,library,&values,engine.getSampleRate());
    if (!errors.empty()) { failCompile(errors); return; }
    if (compile()) say("saved " + AFile + ". " + std::to_string(small.nodes.size()) + ((small.nodes.size() == 1) ? " module uses it" : " modules use it"));
  }

  //----------

  // smie's own editor has written a file in a folder with modules or units. tries the module even if it isn't in the graph

  void moduleSaved(const std::string& APath) {
    std::string file = std::filesystem::path(APath).filename().string();
    MSignature = "";
    MCodeProblems.clear();
    loadModules();
    std::string name;
    std::string wrong;                        // what is wrong with this one, not with another
    for (const SMIE_Problem& problem : MFileProblems) {
      if (wrong.empty() && isSameFile(problem.file,APath)) wrong = file + ":" + std::to_string(problem.line) + ": " + problem.text;
    }
    for (const auto& module : library.getModules()) if (isSameFile(module.second.file,APath)) name = module.first;
    if (std::filesystem::path(APath).extension() == ".h") { sharedSaved(file); return; }
    if (name.empty()) {
      if (!wrong.empty()) fail(wrong);
      return;
    }
    bool used = false;
    for (const SMIE_Node& node : graph.nodes) if (node.module == name) used = true;
    if (!used) {
      SMIE_Graph small;
      small.addNode("test",name,0,0);
      SMIE_SharedValues values;
      SMIE_Program program;
      SMIE_Strings errors = program.compile(small,library,&values,engine.getSampleRate());
      if (!errors.empty()) { failCompile(errors); return; }
    }
    bool ok = compile();
    if (ok && !wrong.empty()) fail(wrong);    // it can be used, but there is a line we don't know
    else if (ok) say("saved " + file + (used ? ", and playing it" : ". it is in the list of modules now"));
  }

  //----------

  SMIE_Problems getProblems(const std::string& APath) const {
    SMIE_Problems result;
    for (const SMIE_Problems* list : { &MFileProblems, &MCodeProblems }) {
      for (const SMIE_Problem& problem : *list) if (isSameFile(problem.file,APath)) result.push_back(problem);
    }
    return result;
  }

  static bool isSameFile(const std::string& AOne, const std::string& ATwo) {
    std::error_code ec;
    return (AOne == ATwo) || std::filesystem::equivalent(AOne,ATwo,ec);
  }

//------------------------------
public: // changing the graph
//------------------------------

  // call this after every change to the graph.
  // AName: changes in a row with the same name are undone together (like dragging a knob)

  void changed(const std::string& AName="", bool ACompile=true) {
    graph.updateChoices();
    const std::string& AEdit = edit_group.empty() ? AName : edit_group;
    graph.fitThrus(library);
    std::string now = graph.toText();
    if (now == MSaved) return;
    if (!hasFile()) { MPath = ""; MPathUndo = 0; }        // the way forward to it is gone
    if (AEdit.empty() || (AEdit != MLastEdit)) {
      MUndo.push_back(MSaved);
      if (MUndo.size() > SMIE_MAX_UNDO) {
        MUndo.erase(MUndo.begin());
        if (MPathUndo > 0) MPathUndo--;
      }
    }
    MRedo.clear();
    MSaved = now;
    MLastEdit = AEdit;
    MSaveAnyway = "";
    revision++;
    if (ACompile) compile();
  }

  // so the next change is a new undo step

  void endEdit() { MLastEdit = ""; }

  //----------

  void undo() { step(&MUndo,&MRedo,"undo"); }
  void redo() { step(&MRedo,&MUndo,"redo"); }

  bool canUndo() const { return !MUndo.empty(); }
  bool canRedo() const { return !MRedo.empty(); }

  //----------

  // true if it is playing. if not, the old one still is

  bool compile() {
    revision++;
    graph.fitThrus(library);
    if (graph.knobs.size() > SMIE_MAX_KNOBS) {
      fail("there can't be more than " + std::to_string(SMIE_MAX_KNOBS) + " knobs");
      return false;
    }
    SMIE_Program* program = new SMIE_Program();
    SMIE_Strings errors = program->compile(graph,library,&MValues,engine.getSampleRate());
    if (!errors.empty()) {
      delete program;
      failCompile(errors);
      return false;
    }
    SMIE_Strings warnings = program->getWarnings();
    engine.play(program);
    findParamNodes();
    if (!MCodeProblems.empty()) num_checks++;
    MCodeProblems.clear();
    std::string warning = warnings.empty() ? "" : warnings[0];
    if (!warning.empty() && ((warning != MWarning) || !is_error)) fail(warning);
    else if (warning.empty() && is_error) say("ok");
    MWarning = warning;
    return true;
  }

//------------------------------
public: // selection
//------------------------------

  bool isSelected(const std::string& AName) const {
    return std::find(selection.begin(),selection.end(),AName) != selection.end();
  }

  // only this one, or nothing

  void select(const std::string& AName) {
    selection.clear();
    if (graph.findNode(AName) >= 0) selection.push_back(AName);
    revision++;
  }

  void toggleSelected(const std::string& AName) {
    if (isSelected(AName)) selection.erase(std::find(selection.begin(),selection.end(),AName));
    else if (graph.findNode(AName) >= 0) selection.push_back(AName);
    revision++;
  }

  void selectAll() {
    selection.clear();
    for (const SMIE_Node& node : graph.nodes) if (node.parent == scope) selection.push_back(node.name);
    revision++;
  }

  // if there is exactly one, else empty

  std::string getSelected() const {
    return (selection.size() == 1) ? selection[0] : "";
  }

//------------------------------
public: // copying
//------------------------------

  // the selected nodes, what is inside them, and the wires between them, in the same format as a file

  std::string copySelected() const {
    SMIE_Graph part;
    for (const SMIE_Node& node : graph.nodes) {
      bool found = isSelected(node.name);
      for (const std::string& name : selection) if (graph.isInside(node,name)) found = true;
      if (!found) continue;
      part.nodes.push_back(node);
      if (isSelected(node.name)) part.nodes.back().parent = "";
    }
    for (const SMIE_Wire& wire : graph.wires) {
      if ((part.findNode(wire.from_node) >= 0) && (part.findNode(wire.to_node) >= 0)) part.wires.push_back(wire);
    }
    return part.nodes.empty() ? "" : part.toText();
  }

  //----------

  // the new nodes get new names, and are selected. AMove: how far from the original

  void paste(const std::string& AText, float AMove) {
    SMIE_Graph part;
    if (AText.empty() || !part.parse("clipboard",AText).empty()) return;
    insert(part,AMove,AMove);
  }

  //----------

  void insert(const SMIE_Graph& APart, float AMoveX, float AMoveY) {
    insertPart(APart,AMoveX,AMoveY);
    if (selection.size() == 1) join(selection[0]);
    changed();
  }

  // what comes into a container that chooses, or with any order, is one of them

  void join(const std::string& AName) {
    if (!SMIE_Order::join(&graph,library,AName)) SMIE_Choice::join(&graph,library,AName);
  }

  void insertPart(const SMIE_Graph& APart, float AMoveX, float AMoveY) {
    const SMIE_Graph part = APart;
    std::map<std::string,std::string> names;
    selection.clear();
    size_t first = graph.nodes.size();
    for (SMIE_Node node : part.nodes) {
      std::string old = node.name;
      node.name = findFreeName(old);
      names[old] = node.name;
      graph.nodes.push_back(node);
      if (!node.parent.empty()) continue;
      graph.nodes.back().xpos += AMoveX;
      graph.nodes.back().ypos += AMoveY;
      selection.push_back(node.name);
    }
    for (size_t i=first; i<graph.nodes.size(); i++) {
      std::string* parent = &graph.nodes[i].parent;
      *parent = parent->empty() ? scope : names[*parent];
      for (std::string& name : graph.nodes[i].choices) name = names[name];
    }
    for (const SMIE_Wire& wire : part.wires) {
      graph.wires.push_back({ names[wire.from_node], wire.from_pin, names[wire.to_node], wire.to_pin });
    }
  }

//------------------------------
public: // nodes
//------------------------------

  const SMIE_Module* findModule(const SMIE_Node& ANode) const {
    return SMIE_Graph::findModule(library,ANode);
  }

  //----------

  void addNode(const std::string& AModule, float AXpos, float AYpos) {
    std::string name = findFreeName(AModule + "1");
    findFreePlace(&AXpos,&AYpos);
    std::string error = graph.addNode(name,AModule,AXpos,AYpos);
    if (!error.empty()) { fail(error); return; }
    graph.nodes.back().parent = scope;
    showAll(&graph.nodes.back());
    join(name);
    select(name);
    changed();
  }

  //----------

  // a new module, connected to one that is there. in AWire, the node that is empty is the new one.
  // AValues: for the new one. all of it is one step to undo

  void addConnected(const std::string& AModule, float AXpos, float AYpos, SMIE_Wire AWire, const std::vector<SMIE_Value>& AValues) {
    std::string name = findFreeName(AModule + "1");
    SMIE_Graph before = graph;
    findFreePlace(&AXpos,&AYpos);
    std::string error = graph.addNode(name,AModule,AXpos,AYpos);
    if (error.empty()) {
      graph.nodes.back().parent = scope;
      showAll(&graph.nodes.back());
      graph.nodes.back().values = AValues;
      if (AWire.from_node.empty()) AWire.from_node = name;
      else AWire.to_node = name;
      error = graph.connect(library,AWire);
    }
    if (!error.empty()) { graph = before; fail(error); return; }
    select(name);
    changed();
  }

  //----------

  // a loose pin, that holds a wire in place. AWire: one that is there, or a new one where the end that is empty goes to the pin

  void addLoosePin(const SMIE_Wire& AWire, float AXpos, float AYpos) {
    SMIE_Graph before = graph;
    std::string name = findFreeName("pin1");
    std::string error;
    if (!AWire.from_node.empty() && !AWire.to_node.empty()) error = graph.addThru(name,AWire,AXpos,AYpos);
    else {
      SMIE_Wire wire = AWire;
      if (wire.to_node.empty()) { wire.to_node = name; wire.to_pin = "in"; }
      else { wire.from_node = name; wire.from_pin = "out"; }
      if (findKnob(wire.to_node,wire.to_pin) >= 0) error = "this is a knob on the plugin. remove the knob first";
      if (error.empty()) error = graph.addNode(name,"thru",AXpos,AYpos);
      if (error.empty()) {
        graph.nodes.back().parent = scope;
        error = graph.connect(library,wire);
      }
    }
    if (!error.empty()) { graph = before; fail(error); return; }
    select(name);
    changed();
  }

  //----------

  void removeSelected() {
    if (selection.empty()) return;
    size_t knobs = graph.knobs.size();
    for (const std::string& name : selection) if (!graph.isThru(name)) graph.removeNode(name);
    for (const std::string& name : selection) graph.removeThru(name);         // the wire is still there, without the pin
    selection.clear();
    if (graph.knobs.size() != knobs) MKnobsChanged = true;
    changed();
  }

  //----------

  void connect(const SMIE_Wire& AWire) {
    if (hasWire(AWire)) return;
    int knob = findKnob(AWire.to_node,AWire.to_pin);
    if ((knob >= 0) && !graph.isMover(library,AWire)) { fail("this is a knob on the plugin. remove the knob first"); return; }
    std::string error = graph.connect(library,AWire);
    if (!error.empty()) { fail(error); return; }
    changed();
  }

  //----------

  // would this wire make a loop, that a module like delay1 makes possible?

  bool needsDelay(const SMIE_Wire& AWire, const std::string& AModule) const {
    if ((findKnob(AWire.to_node,AWire.to_pin) >= 0) && !graph.isMover(library,AWire)) return false;
    SMIE_Graph test = graph;
    return !test.connect(library,AWire).empty() && putBetween(&test,AWire,AModule,0,0).empty();
  }

  // the wire, with a new module in the middle of it. one step to undo

  void connectThrough(const SMIE_Wire& AWire, const std::string& AModule) {
    SMIE_Graph before = graph;
    int from = graph.findNode(AWire.from_node);
    int to = graph.findNode(AWire.to_node);
    if ((from < 0) || (to < 0)) return;
    float x = roundf(fminf(graph.nodes[from].xpos,graph.nodes[to].xpos) - 120.0f);       // on the left, where the wire goes back
    float y = roundf((graph.nodes[from].ypos + graph.nodes[to].ypos) * 0.5f);
    findFreePlace(&x,&y);
    std::string error = putBetween(&graph,AWire,AModule,x,y);
    if (!error.empty()) { graph = before; fail(error); return; }
    select(graph.nodes.back().name);
    changed();
  }

  //----------

  bool hasWire(const SMIE_Wire& AWire) const {
    for (const SMIE_Wire& wire : graph.wires) if ((wire.from_node == AWire.from_node) && (wire.from_pin == AWire.from_pin) && (wire.to_node == AWire.to_node) && (wire.to_pin == AWire.to_pin)) return true;
    return false;
  }

  void disconnect(const std::string& ANode, const std::string& APin) {
    const SMIE_Wire* wire = graph.findInputWire(ANode,APin);
    if (wire) disconnect(SMIE_Wire(*wire));
  }

  void disconnect(const SMIE_Wire& AWire) {
    graph.disconnect(AWire);
    changed();
  }

  // from one input to another. everything stays as it was if it can't be done

  void moveWire(const SMIE_Wire& AOld, const SMIE_Wire& ANew) {
    if ((AOld.to_node == ANew.to_node) && (AOld.to_pin == ANew.to_pin)) return;
    SMIE_Graph previous = graph;
    graph.disconnect(AOld);
    connect(ANew);
    if (!hasWire(ANew)) graph = previous;
    changed();
  }

  //----------

  void renameNode(const std::string& AOld, const std::string& ANew) {
    int node = graph.findNode(AOld);
    if ((node < 0) || (AOld == ANew)) return;
    if (!SMIE_IsName(ANew)) { fail("'" + ANew + "' can't be used as a name"); return; }
    if (graph.findNode(ANew) >= 0) { fail("there is already something called '" + ANew + "'"); return; }
    graph.renameNode(AOld,ANew);
    if (scope == AOld) scope = ANew;
    for (std::string& name : selection) if (name == AOld) name = ANew;
    changed();
  }

//------------------------------
public: // containers
//------------------------------

  bool isContainer(const std::string& AName) const {
    int node = graph.findNode(AName);
    return (node >= 0) && graph.nodes[node].isContainer();
  }

  //----------

  // show what is inside. empty = the outermost

  void openContainer(const std::string& AName) {
    if (!AName.empty() && !isContainer(AName)) return;
    scope = AName;
    selection.clear();
    show_all = true;
    revision++;
  }

  // opens the container it is in, and selects it

  void showNode(const std::string& AName) {
    int node = graph.findNode(AName);
    if (node < 0) return;
    if (graph.nodes[node].parent != scope) openContainer(graph.nodes[node].parent);
    select(AName);
    show_node = AName;
  }

  void leaveContainer() {
    if (scope.empty()) return;
    std::string inside = scope;
    openContainer(graph.nodes[graph.findNode(inside)].parent);
    select(inside);
  }

  //----------

  // the containers we are inside, the outermost first

  SMIE_Strings getPath() const {
    SMIE_Strings result;
    for (int node = graph.findNode(scope); node >= 0; node = graph.findNode(graph.nodes[node].parent)) result.insert(result.begin(),graph.nodes[node].name);
    return result;
  }

  //----------

  void packSelected() {
    if (selection.empty()) return;
    std::string name = findFreeName("container1");
    const int around = graph.findNode(scope);
    if ((around >= 0) && graph.nodes[around].is_order) SMIE_Order::putTogether(&graph,library,selection,name);      // with the order they have now
    else SMIE_Containers::pack(&graph,library,selection,name);
    showAll(&graph.nodes[graph.findNode(name)]);
    select(name);
    changed();
  }

  //----------

  // the same, but only one of them is on, and the container has a list to choose from

  void chooseSelected() {
    if (selection.empty()) return;
    SMIE_Graph before = graph;
    std::string name = findFreeName("choice1");
    bool was_ok = graph.check(library).empty();
    std::string error = SMIE_Choice::pack(&graph,library,selection,name);
    SMIE_Strings errors = graph.check(library);
    if (error.empty() && was_ok && !errors.empty()) error = errors[0];
    if (!error.empty()) { graph = before; fail(error); return; }
    graph.nodes[graph.findNode(name)].show = true;
    select(name);
    MKnobsChanged = true;
    changed();
  }

  // a container that is there

  void changeChoice(const std::string& AContainer) {
    if (!isContainer(AContainer)) return;
    SMIE_Graph before = graph;
    bool was_ok = graph.check(library).empty();
    std::string error;
    if (graph.nodes[graph.findNode(AContainer)].is_choice) SMIE_Choice::turnOff(&graph,library,AContainer);
    else error = SMIE_Choice::turnOn(&graph,AContainer);
    SMIE_Strings errors = graph.check(library);
    if (error.empty() && was_ok && !errors.empty()) error = errors[0];
    if (!error.empty()) { graph = before; fail(error); return; }
    MKnobsChanged = true;
    changed();
  }

  // the same, but all of them run, and the container has blocks that say which one comes first. a container is used as it is

  void orderSelected() {
    if (selection.empty()) return;
    SMIE_Graph before = graph;
    std::string name = getSelected();
    const bool was_ok = graph.check(library).empty();
    const bool is_there = isContainer(name) && !graph.nodes[graph.findNode(name)].hasChoices();
    std::string error;
    if (is_there) error = SMIE_Order::turnOn(&graph,library,name);
    else {
      name = findFreeName("order1");
      error = SMIE_Order::pack(&graph,library,selection,name);
    }
    if (!finishOrder(before,was_ok,error)) return;
    graph.nodes[graph.findNode(name)].show = true;
    select(name);
    changed();
  }

  // a container that is there

  void changeOrder(const std::string& AContainer) {
    if (!isContainer(AContainer)) return;
    SMIE_Graph before = graph;
    const bool was_ok = graph.check(library).empty();
    std::string error;
    if (graph.nodes[graph.findNode(AContainer)].is_choice) error = AContainer + " chooses one of them. turn that off first";
    else if (graph.nodes[graph.findNode(AContainer)].is_order) SMIE_Order::turnOff(&graph,library,AContainer);
    else error = SMIE_Order::turnOn(&graph,library,AContainer);
    if (finishOrder(before,was_ok,error)) changed();
  }

  bool finishOrder(const SMIE_Graph& ABefore, bool AWasOk, std::string AError) {
    SMIE_Strings errors = AError.empty() ? graph.check(library) : SMIE_Strings();
    if (AWasOk && !errors.empty()) AError = errors[0];
    if (!AError.empty()) { graph = ABefore; fail(AError); return false; }
    MKnobsChanged = true;
    return true;
  }

  // where it is in the container, from 0. -1 = it can't be moved, or something is connected to the order, so nobody knows

  int getPlace(const std::string& ANode) const {
    const int chooser = graph.findChooser(ANode);
    if ((chooser < 0) || !graph.nodes[chooser].is_order || graph.findDecider(library,graph.nodes[chooser].name,"order")) return -1;
    const SMIE_Strings names = SMIE_Graph::getOrder(graph.nodes[chooser]);
    return std::find(names.begin(),names.end(),ANode) - names.begin();
  }

  // ASteps: -1 = earlier

  void moveInOrder(const std::string& ANode, int ASteps) {
    const int chooser = graph.findChooser(ANode), place = getPlace(ANode);
    if ((chooser < 0) || !graph.nodes[chooser].is_order) return;
    const SMIE_Node& node = graph.nodes[chooser];
    if (place < 0) { fail("something is connected to " + node.name + ".order, and that is what moves them"); return; }
    if ((place + ASteps < 0) || (place + ASteps >= (int)node.choices.size())) return;
    const SMIE_Strings names = SMIE_Order::moveTo(SMIE_Graph::getOrder(node),ANode,place + ASteps);
    const SMIE_Pin pin = node.box.inputs[SMIE_Module::findPin(node.box.inputs,"order")];
    setValue(std::string(node.name),pin,(float)SMIE_Graph::getOrderNumber(names,node.choices));
    endEdit();
  }

  // several copies of what is selected. a container that is there already is used as it is

  void copySelectedInside() {
    if (selection.empty()) return;
    SMIE_Graph before = graph;
    std::string name = getSelected();
    bool was_ok = graph.check(library).empty();
    if (!isContainer(name) || (graph.nodes[graph.findNode(name)].copies > 1)) {
      name = findFreeName("copies1");
      SMIE_Containers::pack(&graph,library,selection,name);
    }
    if (!changeCopies(before,was_ok,name,SMIE_USUAL_COPIES)) return;
    graph.nodes[graph.findNode(name)].show = true;
    select(name);
    changed();
  }

  // a container that is there. 1 = only one of them, as usual

  void changeCopies(const std::string& AContainer, int ACopies) {
    if (!isContainer(AContainer) || (graph.nodes[graph.findNode(AContainer)].copies == ACopies)) return;
    SMIE_Graph before = graph;
    if (changeCopies(before,graph.check(library).empty(),AContainer,ACopies)) changed();
  }

  // the order in the list. ASteps: -1 = earlier

  void moveChoice(const std::string& ANode, int ASteps) {
    int number = 0;
    int chooser = graph.findChooser(ANode,&number);
    if (chooser < 0) return;
    SMIE_Strings names = graph.nodes[chooser].choices;
    int other = number + ASteps;
    if ((other < 0) || (other >= (int)names.size())) return;
    std::swap(names[number],names[other]);
    graph.setChoices(graph.nodes[chooser].name,names);
    MKnobsChanged = true;
    changed();
  }

  // the one that is heard now

  void chooseNode(const std::string& ANode) {
    int number = 0;
    int chooser = graph.findChooser(ANode,&number);
    if ((chooser < 0) || !graph.nodes[chooser].is_choice) return;
    const SMIE_Node& node = graph.nodes[chooser];
    const SMIE_Pin pin = node.box.inputs[SMIE_Module::findPin(node.box.inputs,"choice")];
    if (graph.findInputWire(node.name,pin.name)) { fail("something is connected to " + node.name + ".choice, and that is what chooses"); return; }
    setValue(std::string(node.name),pin,(float)number);
    endEdit();
  }

  // false: it is one of those that can be chosen, but another one is. if something is connected, nobody knows

  bool isHeard(const std::string& ANode) const {
    int number = 0;
    int chooser = graph.findChooser(ANode,&number);
    if ((chooser < 0) || !graph.nodes[chooser].is_choice || graph.findInputWire(graph.nodes[chooser].name,"choice")) return true;
    return SMIE_Choice::getChosen(graph.nodes[chooser]) == number;
  }

  //----------

  void unpackSelected() {
    std::string name = getSelected();
    if (!isContainer(name)) return;
    SMIE_Strings inside;
    for (const SMIE_Node& node : graph.nodes) if (node.parent == name) inside.push_back(node.name);
    const SMIE_Graph before = graph;
    if (graph.nodes[graph.findNode(name)].is_order) SMIE_Order::turnOff(&graph,library,name);       // as they are now
    std::string error = SMIE_Containers::unpack(&graph,library,name);
    if (!error.empty()) { graph = before; fail(error); return; }
    selection = inside;
    MKnobsChanged = true;
    changed();
  }

  //----------

  // a new pin on the container that is open, for one of the modules in it

  void addPin(const std::string& ANode, const std::string& APin, bool AIsInput) {
    if (!isContainer(scope) || (AIsInput && graph.findInputWire(ANode,APin))) return;
    if (SMIE_Containers::exposePin(&graph,library,scope,ANode,APin,AIsInput).empty()) return;
    MKnobsChanged = true;
    changed();
  }

  void removePin(const std::string& AContainer, const std::string& APin) {
    if (!isContainer(AContainer)) return;
    if (graph.nodes[graph.findNode(AContainer)].is_choice && (APin == "choice")) { fail("this is how one of them is chosen. turn off 'Chooses one' first"); return; }
    if (graph.nodes[graph.findNode(AContainer)].is_order && (APin == "order")) { fail("this is the order of what is inside. turn off 'Any order' first"); return; }
    if ((graph.nodes[graph.findNode(AContainer)].copies > 1) && (APin == "copies")) { fail("this is how many copies there are. choose one under 'Copies' first"); return; }
    SMIE_Containers::removePin(&graph,library,AContainer,APin);
    MKnobsChanged = true;
    changed();
  }

  void renamePin(const std::string& AContainer, const std::string& AOld, const std::string& ANew) {
    if (!isContainer(AContainer)) return;
    std::string error = SMIE_Containers::renamePin(&graph,AContainer,AOld,ANew);
    if (!error.empty()) { fail(error); return; }
    changed();
  }

  // where it is on the container. ASteps: -1 = earlier

  void movePin(const std::string& AContainer, const std::string& APin, int ASteps) {
    if (!isContainer(AContainer)) return;
    SMIE_Module* box = &graph.nodes[graph.findNode(AContainer)].box;
    for (SMIE_Pins* pins : { &box->inputs, &box->outputs }) {
      int index = SMIE_Module::findPin(*pins,APin);
      int other = index + ASteps;
      if ((index < 0) || (other < 0) || (other >= (int)pins->size())) continue;
      std::swap((*pins)[index],(*pins)[other]);
    }
    changed("",false);
  }

  // how a param looks on the container: the next kind each time

  void changeFace(const std::string& AContainer, const std::string& APin) {
    static const SMIE_Strings all = { "knob", "slider", "number", "switch", "button", "list", "none" };
    if (!isContainer(AContainer)) return;
    for (SMIE_Pin& pin : graph.nodes[graph.findNode(AContainer)].box.inputs) {
      if ((pin.name != APin) || (pin.type != SMIE_PIN_PARAM)) continue;
      const SMIE_Strings faces = SMIE_IsOrder(pin) ? SMIE_Strings{ "order", "knob", "slider", "number", "none" } : all;
      size_t index = std::find(faces.begin(),faces.end(),pin.face) - faces.begin();
      pin.face = faces[(index + 1) % faces.size()];
    }
    changed("",false);
  }

  //----------

  // a sound file or a picture for a module. APath is in one of the folders with them, or a whole path. empty takes it away

  void setFile(const std::string& ANode, const std::string& AName, const std::string& APath) {
    int index = graph.findNode(ANode);
    if ((index < 0) || (graph.nodes[index].getFile(AName) == APath)) return;
    graph.nodes[index].setFile(AName,APath);
    changed();
  }

  // where it is on the disk. also with ~, when somebody types it

  std::string findSound(const std::string& APath) const { return library.findSound(replaceHome(APath)); }
  std::string findPicture(const std::string& APath) const { return library.findPicture(replaceHome(APath)); }

  static std::string replaceHome(const std::string& APath) {
    std::string path = SMIE_Config::trim(APath);
    const char* user = getenv("HOME");
    return (user && (path.compare(0,2,"~/") == 0)) ? user + path.substr(1) : path;
  }

  // plays a file, and not the graph. empty = stop. returns what is wrong, or an empty text

  std::string listen(const std::string& APath) {
    if (APath.empty()) { engine.listen(nullptr); return ""; }
    std::error_code ec;
    std::string path = findSound(APath), error;
    if (std::filesystem::file_size(path,ec) > 100000000) error = "the file is too long to listen to here";
    SMIE_SoundPtr sound = error.empty() ? SMIE_SoundFile::load(path,&error) : nullptr;
    engine.listen(sound);
    if (sound && wake_host) wake_host();
    return error;
  }

  SMIE_Strings listSounds() const { return listNames("sounds",SMIE_SOUND_ENDINGS); }
  SMIE_Strings listPictures() const { return listNames("pictures",SMIE_PICTURE_ENDINGS); }

  // with the endings, from all the folders of that kind

  SMIE_Strings listNames(const std::string& AFolder, const std::string& AEndings) const {
    std::set<std::string> names;
    for (const std::string& folder : MFolders.getAll(AFolder)) {
      std::error_code ec;
      std::filesystem::directory_iterator it(folder,ec);
      for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
        std::string name = it->path().filename().string();
        if (SMIE_FileList::hasEnding(name,AEndings)) names.insert(name);
      }
    }
    return SMIE_Strings(names.begin(),names.end());
  }

  //----------

  // one of the latencies the module has. the usual one isn't saved in the graph

  void setLatency(const std::string& ANode, float ASeconds) {
    int index = graph.findNode(ANode);
    const SMIE_Module* module = (index >= 0) ? findModule(graph.nodes[index]) : nullptr;
    if (!module) return;
    graph.nodes[index].latency = (ASeconds == module->latency) ? -1.0f : ASeconds;
    changed();
  }

  //----------

  // off, 2, 4, 8, and off again

  void changeFast(const std::string& AContainer) {
    if (!isContainer(AContainer)) return;
    int* fast = &graph.nodes[graph.findNode(AContainer)].fast;
    int old = *fast;
    bool was_ok = graph.check(library).empty();
    *fast = (old < 8) ? old * 2 : 1;
    SMIE_Strings errors = graph.check(library);
    if (was_ok && !errors.empty()) {
      *fast = old;
      fail(errors[0]);
      return;
    }
    changed("",true);
  }

  //----------

  // can't be turned off, silent, the sound passes by, and the first again. the param is called on

  void changeSwitch(const std::string& AContainer) {
    if (!isContainer(AContainer)) return;
    SMIE_Graph old = graph;
    SMIE_Node* node = &graph.nodes[graph.findNode(AContainer)];
    bool has_signal = false;
    for (const SMIE_Pin& pin : node->box.inputs) if (pin.type == SMIE_PIN_SIGNAL) has_signal = true;
    int index = SMIE_Module::findPin(node->box.inputs,"on");
    if (node->can_switch == SMIE_SWITCH_NONE) {
      if ((index >= 0) && (node->box.inputs[index].type != SMIE_PIN_PARAM)) { fail("the pin called on must be a param. rename it first"); return; }
      if (SMIE_Module::findPin(node->box.outputs,"on") >= 0) { fail("there is already a pin out called on. rename it first"); return; }
      if (index < 0) {
        SMIE_Pin pin;
        pin.name      = "on";
        pin.type      = SMIE_PIN_PARAM;
        pin.value     = 1.0f;
        pin.min_value = 0.0f;
        pin.max_value = 1.0f;
        pin.face      = "switch";
        node->box.inputs.push_back(pin);
      }
      node->can_switch = SMIE_SWITCH_SILENT;
    }
    else if ((node->can_switch == SMIE_SWITCH_SILENT) && has_signal) node->can_switch = SMIE_SWITCH_PASS;
    else {
      node->can_switch = SMIE_SWITCH_NONE;
      bool is_used = false;
      for (const SMIE_Wire& wire : graph.wires) {
        is_used |= (wire.from_node == AContainer) && (wire.from_pin == "on");
        is_used |= (wire.to_node == AContainer) && (wire.to_pin == "on");
      }
      for (const SMIE_Knob& knob : graph.knobs) is_used |= (knob.node == AContainer) && (knob.pin == "on");
      if ((index >= 0) && !is_used) SMIE_Containers::removePin(&graph,library,AContainer,"on");
    }
    SMIE_Strings errors = graph.check(library);
    if (!errors.empty() && old.check(library).empty()) {
      graph = old;
      fail(errors[0]);
      return;
    }
    changed("",true);
  }

  //----------

  // containers/<name>.graph, to be used in other graphs. asks before writing over another one

  void saveContainer() {
    std::string name = getSelected();
    if (!isContainer(name)) return;
    std::string path = MFolders.get("containers") + "/" + name + ".graph";
    std::error_code ec;
    if ((path != MSaveAnyway) && std::filesystem::exists(path,ec)) {
      MSaveAnyway = path;
      fail("containers/" + name + " already exists. do it again to write over it, or change the name");
      return;
    }
    MSaveAnyway = "";
    SMIE_Graph part;
    part.parse("container",copySelected());
    part.nodes[part.findNode(name)].xpos = 0.0f;
    part.nodes[part.findNode(name)].ypos = 0.0f;
    std::filesystem::create_directories(MFolders.get("containers"),ec);
    if (!SMIE_WriteFile(path,part.toText())) { fail(path + ": can't write file"); return; }
    say("saved containers/" + name + ". it is in the list of modules now");
  }

  //----------

  SMIE_Strings listContainers() const { return listFiles("containers"); }

  // puts a copy in the graph. it doesn't change if the file does

  void addContainer(const std::string& AName, float AXpos, float AYpos) {
    SMIE_Graph part;
    std::string error = readContainer(AName,&part);
    if (!error.empty()) { fail(error); return; }
    findFreePlace(&AXpos,&AYpos);
    insert(part,AXpos,AYpos);
  }

  std::string readContainer(const std::string& AName, SMIE_Graph* APart) const {
    std::string path = MFolders.find("containers",AName + ".graph");
    std::string text;
    if (!SMIE_ReadFile(path,&text)) return path + ": can't read file";
    std::string error = APart->parse(path,text);
    APart->knobs.clear();
    return error;
  }

//------------------------------
public: // dropping a module on something. see graph/smie_drop.h
//------------------------------

  // AName: a module or a container from the list, or a module that is in the graph already.
  // AArrange: finds a place for it, with the size it has on the screen. all of it is one step to undo

  enum SMIE_DropKind { DROP_MODULE, DROP_CONTAINER, DROP_NODE };

  SMIE_DropResult drop(SMIE_DropKind AKind, const std::string& AName, const SMIE_DropPlace& APlace, const std::function<void(const std::string&)>& AArrange) {
    SMIE_Graph before = graph;
    SMIE_Strings selected = selection;
    SMIE_DropResult result = changeGraphForDrop(AKind,AName,APlace);
    if (!result.error.empty()) {
      graph = before;
      selection = selected;
      fail(result.error);
      return result;
    }
    select(result.name);
    AArrange(result.name);
    MKnobsChanged = true;
    changed();
    if (!result.lost.empty()) say("no place for " + listNames(result.lost) + ". undo brings the old module back");
    return result;
  }

  // what would happen. AAfter: the graph as it would be

  SMIE_DropResult tryDrop(SMIE_DropKind AKind, const std::string& AName, const SMIE_DropPlace& APlace, SMIE_Graph* AAfter=nullptr) {
    SMIE_Graph before = graph;
    SMIE_Strings selected = selection;
    SMIE_DropResult result = changeGraphForDrop(AKind,AName,APlace);
    if (AAfter) *AAfter = graph;
    graph = before;
    selection = selected;
    return result;
  }

  static std::string listNames(const SMIE_Strings& ANames) {
    std::string result;
    for (size_t i=0; i<ANames.size(); i++) result += ((i == 0) ? "" : ", ") + ANames[i];
    return result;
  }

private:

  SMIE_DropResult changeGraphForDrop(SMIE_DropKind AKind, const std::string& AName, const SMIE_DropPlace& APlace) {
    SMIE_DropResult result;
    std::string name = AName;
    if (AKind == DROP_CONTAINER) {
      SMIE_Graph part;
      result.error = readContainer(AName,&part);
      if (result.error.empty()) insertPart(part,0,0);
      if (result.error.empty() && (selection.size() != 1)) result.error = AName + " is more than one module";
      if (result.error.empty()) name = selection[0];
    }
    if (AKind == DROP_MODULE) {
      name = findFreeName(AName + "1");
      result.error = graph.addNode(name,AName,0,0);
      if (result.error.empty()) {
        graph.nodes.back().parent = scope;
        showAll(&graph.nodes.back());
      }
    }
    if (!result.error.empty()) return result;
    result = SMIE_Drop::use(&graph,library,name,APlace);
    int node = graph.findNode(result.name);
    if (result.error.empty() && (AKind == DROP_MODULE) && (APlace.type == SMIE_DROP_PIN) && APlace.is_input && !result.between) setRange(node,APlace);
    return result;
  }

  // a knob or a slider that is dropped on a param gets the range of it, and the value it has now

  void setRange(int ANode, const SMIE_DropPlace& APlace) {
    int target = graph.findNode(APlace.node);
    const SMIE_Module* module = findModule(graph.nodes[target]);
    int index = module ? SMIE_Module::findPin(module->inputs,APlace.pin) : -1;
    if ((index < 0) || (module->inputs[index].type != SMIE_PIN_PARAM)) return;
    const SMIE_Pin pin = module->inputs[index];
    graph.nodes[ANode].values = getRangeValues(graph.nodes[ANode].module,pin,SMIE_Graph::getValue(graph.nodes[target],pin));
  }

public:

  static std::vector<SMIE_Value> getRangeValues(const std::string& AModule, const SMIE_Pin& APin, float AValue) {
    if ((AModule == "knob") || (AModule == "slider")) return { { "value", (AValue - APin.min_value) / (APin.max_value - APin.min_value) }, { "low", APin.min_value }, { "high", APin.max_value } };
    if (AModule == "number") return { { "value", AValue } };
    if (AModule == "onoff") return { { "on", (AValue > 0.5f) ? 1.0f : 0.0f } };
    return {};
  }

//------------------------------
public: // values and knobs
//------------------------------

  // returns -1 if it isn't a knob on the plugin

  int findKnob(const std::string& ANode, const std::string& APin) const {
    for (size_t i=0; i<graph.knobs.size(); i++) {
      if ((graph.knobs[i].node == ANode) && (graph.knobs[i].pin == APin)) return (int)i;
    }
    return -1;
  }

  //----------

  // the pin a knob controls, or nullptr

  const SMIE_Pin* getKnobPin(size_t AIndex) const {
    if (AIndex >= graph.knobs.size()) return nullptr;
    const SMIE_Knob& knob = graph.knobs[AIndex];
    int node = graph.findNode(knob.node);
    const SMIE_Module* module = (node >= 0) ? findModule(graph.nodes[node]) : nullptr;
    int pin = module ? SMIE_Module::findPin(module->inputs,knob.pin) : -1;
    if (pin < 0) return nullptr;
    if (!knob.changesPin()) return &module->inputs[pin];
    SMIE_Pin* shown = &MShownPins[AIndex];
    *shown = module->inputs[pin];
    knob.changePin(shown);
    return shown;
  }

  // the same pin, but shown like the knob says, if it has one

  const SMIE_Pin& getShownPin(const std::string& ANode, const SMIE_Pin& APin) const {
    int knob = findKnob(ANode,APin.name);
    const SMIE_Pin* pin = ((knob >= 0) && graph.knobs[knob].changesPin()) ? getKnobPin(knob) : nullptr;
    return pin ? *pin : APin;
  }

  // the value, after the knob has been changed

  void keepKnobInside(size_t AIndex) {
    const SMIE_Pin* pin = getKnobPin(AIndex);
    int node = graph.findNode(graph.knobs[AIndex].node);
    if (!pin) return;
    float now = SMIE_Graph::getValue(graph.nodes[node],*pin);
    float inside = SMIE_SnapValue(*pin,fminf(fmaxf(now,pin->min_value),pin->max_value));
    if (inside != now) graph.setValue(node,pin->name,inside);
  }

  // whole numbers, off/on and so on, for one knob. empty = as the module says

  void setKnobShow(size_t AIndex, const std::string& AShow) {
    if ((AIndex >= graph.knobs.size()) || (graph.knobs[AIndex].show == AShow)) return;
    graph.knobs[AIndex].show = AShow;
    keepKnobInside(AIndex);
    MKnobsChanged = true;
    changed();
  }

  // from and to, for one knob. "0 to 0.3". empty = all that the module allows

  void setKnobRange(size_t AIndex, const std::string& AText) {
    if (AIndex >= graph.knobs.size()) return;
    SMIE_Knob* knob = &graph.knobs[AIndex];
    int node = graph.findNode(knob->node);
    const SMIE_Module* module = (node >= 0) ? findModule(graph.nodes[node]) : nullptr;
    int index = module ? SMIE_Module::findPin(module->inputs,knob->pin) : -1;
    if (index < 0) return;
    const SMIE_Pin& pin = module->inputs[index];
    float numbers[2] = { pin.min_value, pin.max_value };
    std::istringstream words(AText);
    std::string word;
    int count = 0;
    while (words >> word) {
      if ((word == "to") || (word == "-")) continue;
      if ((count == 2) || !SMIE_ParseFloat(word,&numbers[count])) { count = -1; break; }
      count++;
    }
    if (((count != 0) && (count != 2)) || !(numbers[0] < numbers[1])) { fail("write it like 0 to 0.3, with the lowest number first"); return; }
    if ((numbers[0] < pin.min_value) || (numbers[1] > pin.max_value)) { fail(pin.name + " can only be from " + SMIE_FloatToText(pin.min_value) + " to " + SMIE_FloatToText(pin.max_value)); return; }
    knob->low       = numbers[0];
    knob->high      = numbers[1];
    knob->has_range = (numbers[0] != pin.min_value) || (numbers[1] != pin.max_value);
    keepKnobInside(AIndex);
    MKnobsChanged = true;
    changed();
  }

  //----------

  // what somebody has written: a number, maybe with a unit after it, or a name

  void typeValue(const std::string& ANode, const SMIE_Pin& APin, const std::string& AText) {
    std::string text = AText.substr(0,AText.find(' '));
    for (char& c : text) if (c == ',') c = '.';
    float value = 0.0f;
    if (!SMIE_ReadShown(APin,AText,&value) && !SMIE_ParseFloat(text,&value)) { fail("'" + AText + "' is not a number"); return; }
    setValue(ANode,APin,value);
    endEdit();
  }

  //----------

  // where the knob is, 0 to 1

  float getKnobValue(size_t AIndex) const {
    const SMIE_Pin* pin = getKnobPin(AIndex);
    if (!pin) return 0.0f;
    return SMIE_ValueToKnob(*pin,SMIE_Graph::getValue(graph.nodes[graph.findNode(graph.knobs[AIndex].node)],*pin));
  }

  //----------

  // some knobs can only be at a few places. where it will be when the host says AValue

  float snapKnob(size_t AIndex, float AValue) const {
    const SMIE_Pin* pin = getKnobPin(AIndex);
    if (!pin || (SMIE_GetSteps(*pin) == 0)) return AValue;
    return SMIE_ValueToKnob(*pin,SMIE_KnobToValue(*pin,AValue));
  }

  //----------

  // the host has turned a knob. not an undo step: the host has its own

  void setKnobFromHost(size_t AIndex, float AValue) {
    const SMIE_Pin* pin = getKnobPin(AIndex);
    if (!pin || (fabsf(getKnobValue(AIndex) - snapKnob(AIndex,AValue)) < 1e-6f)) return;
    graph.setValue(graph.findNode(graph.knobs[AIndex].node),pin->name,SMIE_KnobToValue(*pin,AValue));
    MSaved = graph.toText();
    revision++;
  }

  //----------

  // heard at once, without compiling. outside of min and max is moved inside

  void setValue(const std::string& ANode, const SMIE_Pin& APin, float AValue) {
    int node = graph.findNode(ANode);
    if (node < 0) return;
    if (AValue < APin.min_value) AValue = APin.min_value;
    if (AValue > APin.max_value) AValue = APin.max_value;
    AValue = SMIE_SnapValue(getShownPin(ANode,APin),AValue);
    graph.setValue(node,APin.name,AValue);
    if (findKnob(ANode,APin.name) >= 0) MKnobsChanged = true;
    SMIE_SharedValues::iterator it = MValues.find(ANode + "." + APin.name);
    if (it != MValues.end()) it->second->store(AValue);
    changed("set " + ANode + "." + APin.name,false);
  }

  //----------

  // a number in one of the lists a module has. heard at once too. call changed() after the last one

  void setListValue(const std::string& ANode, const std::string& AList, int AIndex, float AValue) {
    int node = graph.findNode(ANode);
    const SMIE_Module* module = (node >= 0) ? findModule(graph.nodes[node]) : nullptr;
    const SMIE_List* list = module ? module->findList(AList) : nullptr;
    if (!list) return;
    graph.nodes[node].setListValue(*list,AIndex,AValue);
    SMIE_SharedValues::iterator it = MValues.find(ANode + "." + AList + "." + std::to_string(AIndex));
    if (it != MValues.end()) it->second->store(graph.nodes[node].getListValue(*list,AIndex));
  }

  // something has happened with the mouse in the picture of a module, and the module changes what it wants to.
  // AOnlyKnobs: as in the finished plugin, where the other params can't be changed.
  // call endEdit() when the button is released, so all of it is one undo step. false if the module doesn't use the mouse

  bool sendMouse(const std::string& ANode, SMIE_PictureMouse* AMouse, float AWidth, float AHeight, bool AOnlyKnobs=false) {
    struct Change { std::string node, name; int index; float value; };
    struct Changes { std::vector<Change> all; bool only_knobs, is_lost; } changes = { {}, AOnlyKnobs, false };
    AMouse->user = &changes;
    AMouse->set_param = [](void* AUser, const char* AName, int AKnob, float AValue) {
      Changes* to = (Changes*)AUser;
      std::string name = AName;
      if (to->only_knobs && (AKnob < 0)) to->is_lost = true;
      else to->all.push_back({ name.substr(0,name.find('.')), name.substr(name.find('.') + 1), -1, AValue });
    };
    AMouse->set_value = [](void* AUser, const char* AName, int, int AIndex, float AValue) {
      std::string name = AName;
      ((Changes*)AUser)->all.push_back({ name.substr(0,name.find('.')), name.substr(name.find('.') + 1), AIndex, AValue });
    };
    bool ok = engine.mouse(ANode,AMouse,AWidth,AHeight);
    std::string group = edit_group;
    edit_group = "mouse in " + ANode;
    for (const Change& change : changes.all) {
      if (change.index >= 0) { setListValue(change.node,change.name,change.index,change.value); continue; }
      int node = graph.findNode(change.node);
      const SMIE_Module* module = (node >= 0) ? findModule(graph.nodes[node]) : nullptr;
      int pin = module ? SMIE_Module::findPin(module->inputs,change.name) : -1;
      if ((pin >= 0) && !std::isnan(change.value)) setValue(change.node,module->inputs[pin],change.value);
    }
    if (!changes.all.empty()) changed("",false);
    edit_group = group;
    if (changes.is_lost) say(ANode + " changes something that isn't a knob, so it can't be changed in the finished plugin. right-click on it in the inspector to make it one");
    return ok;
  }

  // does this module take the clicks in its picture?

  bool hasMouse(const std::string& ANode, const std::string& AWord="") const {
    int node = graph.findNode(ANode);
    const SMIE_Module* module = (node >= 0) ? findModule(graph.nodes[node]) : nullptr;
    return module && module->hasMouse() && (AWord.empty() || (module->mouse.code.find(AWord) != std::string::npos));
  }

  //----------

  // a number for a signal that nothing is connected to. it is a part of the code, so this compiles

  void setSignal(const std::string& ANode, const std::string& APin, float AValue) {
    int node = graph.findNode(ANode);
    if (node < 0) return;
    graph.setValue(node,APin,AValue);
    changed();
  }

  // as the module says, again

  void clearSignal(const std::string& ANode, const std::string& APin) {
    int node = graph.findNode(ANode);
    if (node < 0) return;
    graph.clearValue(node,APin);
    changed();
  }

  // only while a button is held. it isn't saved, and can't be undone

  void pushValue(const std::string& ANode, const std::string& APin, float AValue) {
    SMIE_SharedValues::iterator it = MValues.find(ANode + "." + APin);
    if (it != MValues.end()) it->second->store(AValue);
  }

  //----------

  // 0 to 1, from a module that is playing

  float getMeter(const std::string& ANode, const std::string& AMeter) const {
    SMIE_SharedValues::const_iterator it = MValues.find(ANode + ".s." + AMeter);
    float value = (it == MValues.end()) ? 0.0f : it->second->load();
    return (value > 0.0f) ? fminf(value,1.0f) : 0.0f;
  }

  //----------

  // what a param gets from the one it is connected to. for a container: what the first module inside gets.
  // false if it isn't known

  bool getShown(const std::string& ANode, const std::string& APin, float* AValue, int ADepth=0) const {
    int node = graph.findNode(ANode);
    if ((node < 0) || (ADepth > 20)) return false;
    if (graph.nodes[node].isContainer()) {
      for (const SMIE_Wire& wire : graph.findTargets(ANode,APin)) if (getShown(wire.to_node,wire.to_pin,AValue,ADepth + 1)) return true;
      return false;
    }
    SMIE_SharedValues::const_iterator it = MValues.find(ANode + ".v." + APin);
    if (it == MValues.end()) return false;
    *AValue = it->second->load();
    return !std::isnan(*AValue);      // it hasn't been played yet
  }

  //----------

  // knobs and meters in the graph, for the selected modules

  void toggleShown() {
    bool any_hidden = false, any_main = false, can_main = false;
    for (const SMIE_Node& node : graph.nodes) {
      if (!isSelected(node.name) || node.isThru()) continue;
      if (!node.show) any_hidden = true;
      else if (node.show_main) any_main = true;
      if (hasMain(node)) can_main = true;
    }
    bool show = any_hidden, main = !any_hidden && !any_main && can_main;      // all, main, none, and all again
    for (SMIE_Node& node : graph.nodes) {
      if (!isSelected(node.name) || node.isThru()) continue;
      node.show_main = main && hasMain(node);
      if (main) continue;
      node.show = show;
      if (!hasPicture(node)) node.show_picture = show;
    }
    changed("",false);
  }

  bool hasMain(const SMIE_Node& ANode) const {
    const SMIE_Module* module = findModule(ANode);
    return module && !module->main_params.empty();
  }

  // an icon, or as large as it is

  // for the selected ones. AHeights: how high the modules are when they are large, for all of them in the container that is open.
  // what is below comes closer, and makes room again. see SMIE_Closer

  void toggleSmall(const std::map<std::string,float>& AHeights) {
    bool small = false;
    for (const SMIE_Node& node : graph.nodes) if (isSelected(node.name) && !node.isThru() && !node.is_small) small = true;
    SMIE_Closer closer;
    for (SMIE_Node& node : graph.nodes) {
      std::map<std::string,float>::const_iterator height = AHeights.find(node.name);
      if ((node.parent != scope) || (height == AHeights.end())) continue;
      bool changes = isSelected(node.name) && !node.isThru() && (node.is_small != small);
      closer.add(node.ypos,(node.is_small && !changes) ? SMIE_ICON_SIZE : height->second,changes);
      if (changes) node.is_small = small;
    }
    const float steps = small ? 100.0f : 1.0f;              // not in whole numbers now, so it can come back to exactly where it was
    for (SMIE_Node& node : graph.nodes) if (node.parent == scope) node.ypos = roundf(closer.move(node.ypos,small) * steps) / steps;
    changed("",false);
  }

  // what gfx: draws

  void togglePicture() {
    bool show = false;
    for (const SMIE_Node& node : graph.nodes) if (isSelected(node.name) && hasPicture(node) && !showsPicture(node)) show = true;
    for (SMIE_Node& node : graph.nodes) if (isSelected(node.name) && hasPicture(node)) { node.show_picture = show; node.picture_asked = show && findModule(node)->is_new_picture; }
    changed("",false);
  }

  // an older graph with a module that didn't have a picture then: there may be something below it, so it only shows the knobs

  bool showsPicture(const SMIE_Node& ANode) const {
    const SMIE_Module* module = findModule(ANode);
    return ANode.show_picture && (ANode.picture_asked || !module || !module->is_new_picture);
  }

  void showAll(SMIE_Node* ANode) const {
    if (ANode->isThru()) return;
    const SMIE_Module* module = findModule(*ANode);
    ANode->show = ANode->show_picture = true;
    ANode->picture_asked = module && module->is_new_picture;
  }

  bool hasPicture(const SMIE_Node& ANode) const {
    const SMIE_Module* module = findModule(ANode);
    return module && module->hasView();
  }

  bool canTogglePicture() const {
    for (const SMIE_Node& node : graph.nodes) if (isSelected(node.name) && hasPicture(node)) return true;
    return false;
  }

  //----------

  void toggleKnob(const std::string& ANode, const std::string& APin) {
    int index = findKnob(ANode,APin);
    if (index >= 0) graph.knobs.erase(graph.knobs.begin() + index);
    else {
      if (graph.knobs.size() >= SMIE_MAX_KNOBS) { fail("there can't be more than " + std::to_string(SMIE_MAX_KNOBS) + " knobs"); return; }
      if (graph.findDecider(library,ANode,APin)) { fail("something is connected to it"); return; }
      graph.knobs.push_back({ANode,APin,ANode + " " + APin});
      const SMIE_Pin* pin = getKnobPin(graph.knobs.size() - 1);
      if (pin) graph.knobs.back().presets.assign(graph.presets.size(),SMIE_Graph::getValue(graph.nodes[graph.findNode(ANode)],*pin));     // so the presets sound as they did
    }
    MKnobsChanged = true;
    changed();
  }

  //----------

  // after changing their names

  void changeKnobs() {
    MKnobsChanged = true;
    changed("",false);
  }

//------------------------------
public: // presets
//------------------------------

  // are the knobs as they are in this one?

  bool isPreset(size_t AIndex) const {
    if (AIndex >= graph.presets.size()) return false;
    for (size_t i=0; i<graph.knobs.size(); i++) {
      const SMIE_Pin* pin = getKnobPin(i);
      float value = graph.knobs[i].getPreset(AIndex);
      if (pin && !std::isnan(value) && (fabsf(getKnobValue(i) - SMIE_ValueToKnob(*pin,value)) > 1e-5f)) return false;
    }
    return true;
  }

  // the last one that was chosen or saved, or one that is the same. -1 = none.
  // the knobs can have been turned after that

  int getPreset() const {
    int last = graph.findPreset(MPreset);
    if ((last >= 0) && isPreset(last)) return last;
    for (size_t i=0; i<graph.presets.size(); i++) if (isPreset(i)) return i;
    return last;
  }

  //----------

  // heard at once, without compiling. one undo step

  void choosePreset(size_t AIndex) {
    if (AIndex >= graph.presets.size()) return;
    MPreset = graph.presets[AIndex];
    for (size_t i=0; i<graph.knobs.size(); i++) {
      const SMIE_Pin* pin = getKnobPin(i);
      float value = graph.knobs[i].getPreset(AIndex);
      if (!pin || std::isnan(value)) continue;
      value = SMIE_SnapValue(*pin,fminf(fmaxf(value,pin->min_value),pin->max_value));
      const std::string& node = graph.knobs[i].node;
      graph.setValue(graph.findNode(node),pin->name,value);
      SMIE_SharedValues::iterator it = MValues.find(node + "." + pin->name);
      if (it != MValues.end()) it->second->store(value);
    }
    MKnobsChanged = true;
    endEdit();
    changed("",false);
  }

  // the next one, or the one before (-1). around at the end

  void stepPreset(int AStep) {
    int count = graph.presets.size();
    if (count == 0) return;
    int now = getPreset();
    choosePreset((now < 0) ? ((AStep > 0) ? 0 : count - 1) : (now + AStep + count) % count);
  }

  //----------

  // the knobs as they are now. if there is one with this name already, it is changed

  void savePreset(const std::string& AName) {
    if (!checkPresetName(AName)) return;
    int index = graph.findPreset(AName);
    if (index < 0) index = graph.addPreset(AName);
    for (size_t i=0; i<graph.knobs.size(); i++) {
      const SMIE_Pin* pin = getKnobPin(i);
      if (!pin) continue;
      SMIE_Knob* knob = &graph.knobs[i];
      knob->presets.resize(graph.presets.size(),NAN);
      knob->presets[index] = SMIE_Graph::getValue(graph.nodes[graph.findNode(knob->node)],*pin);
    }
    MPreset = AName;
    changed("",false);
    say("the preset '" + AName + "' is in the graph. save the graph to keep it");
  }

  void renamePreset(size_t AIndex, const std::string& AName) {
    if ((AIndex >= graph.presets.size()) || (graph.presets[AIndex] == AName) || !checkPresetName(AName)) return;
    if (graph.findPreset(AName) >= 0) { fail("there is already a preset called '" + AName + "'"); return; }
    if (MPreset == graph.presets[AIndex]) MPreset = AName;
    graph.presets[AIndex] = AName;
    changed("",false);
  }

  void removePreset(size_t AIndex) {
    if (AIndex >= graph.presets.size()) return;
    std::string name = graph.presets[AIndex];
    graph.removePreset(AIndex);
    changed("",false);
    say("deleted the preset '" + name + "'. undo brings it back");
  }

//------------------------------
public: // files
//------------------------------

  const std::string& getHome() const { return MFolders.getHome(); }
  const SMIE_Folders& getFolders() const { return MFolders; }

  // when the settings have been read

  void setFolders(const SMIE_Folders& AFolders) {
    MFolders = AFolders;
    if (loadModules()) compile();
  }

  // true if there is something Save would write

  bool isModified() const { return MSaved != MFileText; }

  //----------

  // the c code as it is exported, or what is wrong

  std::string getCode() const {
    std::string result;
    SMIE_Strings errors;
    if (makeCode(&result,nullptr,&errors)) return result;
    for (const std::string& error : errors) result += "// " + error + "\n";
    return result;
  }

  // the same as an export. ACode and AHeader can be nullptr

  bool makeCode(std::string* ACode, std::string* AHeader, SMIE_Strings* AErrors=nullptr) const {
    SMIE_CodeOptions options;
    options.prefix = SMIE_CodeGenerator::makePrefix(graph.info.name);
    SMIE_CodeGenerator generator(graph,library,options);
    SMIE_Strings errors = generator.generate();
    if (AErrors) *AErrors = errors;
    if (!errors.empty()) return false;
    if (ACode) *ACode = generator.getSource();
    if (AHeader) *AHeader = generator.getHeader();
    return true;
  }

  //----------

  // AKind: effect, instrument, notes or empty. without it, the kind this program is for

  void newGraph(const std::string& AKind="") {
    std::string kind = AKind.empty() ? new_kind : AKind;
    SMIE_Graph fresh;
    fresh.info.name = "Untitled";
    signGraph(&fresh);
    if (kind == "empty") { replaceGraph(fresh,"",true); return; }
    if (kind == "notes") {
      fresh.parse("new",
        "smie-graph 1\nplugin name Untitled\n"
        "node notes1 notes 60 20\nnode out note_out 60 200\n"
        "set out.exact 1\nshow out\n"
        "wire notes1.gate out.gate\nwire notes1.freq out.freq\nwire notes1.velocity out.velocity\nwire notes1.pressure out.pressure\nwire notes1.timbre out.timbre\n");
      signGraph(&fresh);
      replaceGraph(fresh,"",true);
      return;
    }
    if (kind == "instrument") {
      fresh.parse("new",
        "smie-graph 1\nplugin name Untitled\nplugin type generator\n"
        "node notes1 notes 60 20\nnode saw1 saw 60 150\nnode envelope1 envelope 200 150\nnode vca multiply 60 300\nnode volume gain 60 390\nset volume.gain 0.2\nnode out audio_out 60 530\n"
        "show notes1\nshow envelope1\nshow volume\n"
        "wire notes1.freq saw1.freq\nwire notes1.gate envelope1.gate\nwire saw1.out vca.a\nwire envelope1.out vca.b\nwire vca.out volume.in\nwire volume.out out.left\n");
      signGraph(&fresh);
      replaceGraph(fresh,"",true);
      return;
    }
    fresh.addNode("in","audio_in",40,20);
    fresh.addNode("out","audio_out",40,300);
    fresh.wires.push_back({"in","left","out","left"});
    fresh.wires.push_back({"in","right","out","right"});
    replaceGraph(fresh,"",true);
  }

  //----------

  // who made it, from settings.cfg

  void signGraph(SMIE_Graph* AGraph) const {
    AGraph->info.vendor = MFolders.getExport("vendor");
    AGraph->info.url = MFolders.getExport("url");
  }

  // graphs in templates/, to begin with. they are opened as new graphs, so they aren't written over

  SMIE_Strings listTemplates() const { return listFiles("templates"); }

  void openTemplate(const std::string& AName) {
    std::string path = getHome() + "/templates/" + AName + ".graph";
    std::string text;
    SMIE_Graph fresh;
    if (!SMIE_ReadFile(path,&text)) { fail(path + ": can't read file"); return; }
    std::string error = fresh.parse(path,text);
    if (!error.empty()) { fail(error); return; }
    fresh.info.name = "Untitled";
    fresh.info.id = "";
    if (fresh.info.vendor.empty()) signGraph(&fresh);
    replaceGraph(fresh,"",true);
  }

  //----------

  // the names of the graphs that can be opened: graphs/name, and also the ones in folders, like examples/effects/echo

  SMIE_Strings listGraphs() const {
    SMIE_Strings result;
    for (const std::string directory : { "graphs", "examples" }) {
      std::set<std::pair<std::string,std::string>> found;         // the folder and the name. the ones that aren't in a folder are first
      for (const std::string& root : MFolders.getAll(directory)) {
        for (const SMIE_TreeFile& file : SMIE_GetTree(root)) {
          std::filesystem::path path = file.path;
          if (path.extension() == ".graph") found.insert({ file.folder, path.stem().string() });
        }
      }
      for (const auto& file : found) result.push_back(directory + "/" + (file.first.empty() ? "" : file.first + "/") + file.second);
    }
    return result;
  }

  //----------

  // the small graphs that the manual uses: one for each module, and the ones in "things to build"

  static bool isFromManual(const std::string& AName) {
    return (AName.compare(0,16,"examples/setups/") == 0) || (AName.compare(0,17,"examples/recipes/") == 0);
  }

  // the name of the small graph that shows AModule, or empty

  std::string findSetup(const std::string& AModule) const {
    std::error_code ec;
    std::string name = "setups/" + AModule;
    return (!AModule.empty() && std::filesystem::exists(MFolders.find("examples",name + ".graph"),ec)) ? "examples/" + name : "";
  }

  // about the graphs in the list. a file is only read again when it has changed

  const GraphInfo& getGraphInfo(const std::string& AName) {
    std::error_code ec;
    GraphInfo& info = MInfos[AName];
    std::string path = findGraph(AName), text;
    std::filesystem::file_time_type time = std::filesystem::last_write_time(path,ec);
    if ((info.path == path) && (info.time == time)) return info;
    info = {};
    info.path = path;
    info.time = time;
    info.about = readFileAbout(path);
    SMIE_Graph other;
    if (!SMIE_ReadFile(path,&text) || !other.parse(path,text).empty()) return info;
    info.name = other.info.name;
    info.kind = getKind(other);
    return info;
  }

  // the same words as "type" in the configs

  std::string getKind(const SMIE_Graph& AGraph) const {
    return AGraph.isNoteEffect(library) ? "notes" : (AGraph.info.type == "generator") ? "instrument" : "effect";
  }

  // which one of these is open? by the file, or by the name when it comes from a project. -1 = none of them

  int findOpen(const SMIE_Strings& AGraphs) {
    std::error_code ec;
    std::string path = hasFile() ? std::filesystem::weakly_canonical(MPath,ec).string() : "";
    for (size_t i=0; !path.empty() && (i<AGraphs.size()); i++) if (std::filesystem::weakly_canonical(getGraphInfo(AGraphs[i]).path,ec) == path) return (int)i;
    for (size_t i=0; path.empty() && (i<AGraphs.size()); i++) if (getGraphInfo(AGraphs[i]).name == graph.info.name) return (int)i;
    return -1;
  }

  bool isOpenFile(const std::string& APath) const {
    std::error_code ec;
    return hasFile() && std::filesystem::equivalent(MPath,APath,ec) && !ec;
  }

  // the open graph is still that file, when it is in another folder

  void setMoved(const std::string& ATo) { MPath = ATo; }

  // AError: what is wrong with the file, or empty

  static std::string readFileAbout(const std::string& APath, std::string* AError=nullptr) {
    std::string text;
    SMIE_Graph other;
    if (!SMIE_ReadFile(APath,&text)) { if (AError) *AError = "can't read file"; return ""; }
    std::string about = SMIE_GetAbout(text);
    if (!about.empty() && !AError) return about;
    std::string error = other.parse(std::filesystem::path(APath).filename().string(),text);
    if (AError) *AError = error;
    return !about.empty() ? about : error.empty() ? other.info.description : "";
  }

  //----------

  // "graphs/name" -> the file. if it has been moved to one of the folders in there, it is found anyway

  std::string findGraph(const std::string& AName) const {
    size_t slash = AName.find('/');
    if (slash == std::string::npos) return getHome() + "/" + AName + ".graph";
    std::string folder = AName.substr(0,slash);
    std::string file = AName.substr(slash + 1) + ".graph";
    std::string path = MFolders.find(folder,file);
    std::error_code ec;
    if (std::filesystem::exists(path,ec)) return path;
    std::string name = std::filesystem::path(file).filename().string();
    for (const std::string& root : MFolders.getAll(folder)) {
      for (const SMIE_TreeFile& other : SMIE_GetTree(root)) if (std::filesystem::path(other.path).filename() == name) return other.path;
    }
    return path;
  }

  void open(const std::string& AName) {
    if (openFile(findGraph(AName)) && !is_error) say("opened " + AName);
  }

  // any file. returns false if it can't be read

  bool openFile(const std::string& APath) {
    std::string text;
    SMIE_Graph fresh;
    if (!SMIE_ReadFile(APath,&text)) { fail(APath + ": can't read file"); return false; }
    std::string error = fresh.parse(APath,text);
    if (!error.empty()) { fail(error); return false; }
    replaceGraph(fresh,APath,true);
    return true;
  }

  //----------

  // a new name is a new plugin, unless the id was written by hand

  void renamePlugin(const std::string& AName) {
    if (AName.empty() || (AName == graph.info.name)) return;
    if (graph.info.id == "smie." + SMIE_CodeGenerator::makePrefix(graph.info.name)) graph.info.id = "";
    graph.info.name = AName;
    changed("",false);
  }

  // the name in the id changes too, so the old plugin and this one can be used at the same time

  void renameCopy(const std::string& AName) {
    std::string old = graph.info.id;
    if (AName == graph.info.name) return;
    renamePlugin(AName);
    size_t dot = old.rfind('.');
    if (graph.info.id.empty() || (dot == std::string::npos)) return;
    graph.info.id = old.substr(0,dot + 1) + SMIE_CodeGenerator::makePrefix(AName);
    changed("",false);
  }

  //----------

  // the file for a plugin with this name

  std::string getSavePath(const std::string& AName) const {
    return MFolders.get("graphs") + "/" + SMIE_CodeGenerator::makePrefix(AName) + ".graph";
  }

  // an example or a template. they are never written over

  bool isIncluded(const std::string& APath) const {
    return (MFolders.findPlace("examples",APath,true) >= 0) || (MFolders.findPlace("templates",APath,true) >= 0);
  }

  // where the graph comes from, if it isn't one of ours. ends with /. a folder in graphs/ is like any other folder

  std::string getOtherFolder() const {
    if (!hasFile()) return "";
    if (isIncluded(MPath) || (MFolders.findPlace("graphs",MPath) >= 0)) return "";
    return SMIE_Folders::shorten(std::filesystem::path(MPath).parent_path().string()) + "/";
  }

  // with another name. writes over the file if there is one, so ask first

  void saveAs(const std::string& AName, const std::string& APath="") {
    renameCopy(AName);
    MSaveAnyway = APath.empty() ? getSavePath(graph.info.name) : APath;
    saveTo(MSaveAnyway);
  }

  //----------

  // to graphs/<name>.graph. but a graph from another folder goes back there, to the same file if the plugin has the same name.
  // the examples and the templates are left as they are

  void save() {
    bool is_ours = !hasFile() || isIncluded(MPath) || (MFolders.findPlace("graphs",MPath) >= 0);
    if (is_ours) saveTo(getSavePath(graph.info.name));
    else if (MPathName == graph.info.name) saveTo(MPath);
    else saveTo((std::filesystem::path(MPath).parent_path() / (SMIE_CodeGenerator::makePrefix(graph.info.name) + ".graph")).string());
  }

  // asks before writing over another one

  void saveTo(const std::string& APath) {
    std::string path = APath;
    bool is_ours = (MFolders.findPlace("graphs",path) == 0);
    std::string name = is_ours ? "graphs/" + std::filesystem::path(path).filename().string() : SMIE_Folders::shorten(path);
    std::error_code ec;
    if (!(hasFile() && (path == MPath)) && (path != MSaveAnyway) && std::filesystem::exists(path,ec)) {
      MSaveAnyway = path;
      fail(name + " already exists. press Save again to write over it, or change the name");
      return;
    }
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(),ec);
    if (!SMIE_WriteFile(path,graph.toText())) { fail(path + ": can't write file"); return; }
    MPath = path;
    MPathUndo = 0;
    MPathName = graph.info.name;
    MFileText = graph.toText();
    MSaveAnyway = "";
    say("saved " + name);
  }

  //----------

  // for the project in the host

  // how many notes there can be at the same time. at least 1, because hosts want that

  int getNumVoices() const { return ((graph.info.mode == "poly") && graph.hasNotes(library)) ? graph.info.voices : 1; }

  //----------

  std::string getState() const { return graph.toText(); }

  bool setState(const std::string& AText) {
    SMIE_Graph fresh;
    if (!fresh.parse("project",AText).empty()) return false;
    replaceGraph(fresh,"",false);
    return true;
  }

  // the same graph, but something has edited the text of it. one undo step. returns what is wrong, or empty

  std::string changeGraph(const std::string& AText) {
    SMIE_Graph fresh;
    std::string error = fresh.parse("graph",AText);
    if (!error.empty()) return error;
    graph = fresh;
    forgetRemoved();
    MKnobsChanged = true;
    changed();
    return "";
  }

//------------------------------
public: // export
//------------------------------

  // writes export/<name>/, builds it, and puts the plugin where hosts find it, see smie_folders.h.
  // takes a few seconds, so it has its own thread

  void startExport(bool AIsVst3 = false) {
    if (MIsExporting) { say("already exporting"); return; }
    if (MExportThread.joinable()) MExportThread.join();
    SMIE_Graph copy = graph;
    SMIE_Library modules = library;
    std::string prefix = SMIE_CodeGenerator::makePrefix(copy.info.name);
    if (copy.info.id.empty()) copy.info.id = "smie." + prefix;
    SMIE_ExportOptions options;
    options.directory = MFolders.get("export") + "/" + prefix;
    options.templates = getHome() + "/templates/clap";
    options.toolkit   = MToolkit;
    options.optimize  = MFolders.getExport("optimize");
    options.theme     = getTheme(copy.info.theme);
    for (const std::string& name : copy.getBoxThemes()) options.box_themes[name] = getTheme(name);
    MIsExporting = true;
    say("exporting " + copy.info.name + " ...");
    std::string folder = MFolders.get(AIsVst3 ? "vst3" : "clap");
    MExportThread = std::thread([this,copy,modules,prefix,options,AIsVst3,folder]() {
      std::string result;
      std::string error = runExport(copy,modules,prefix,options,AIsVst3,folder,&result);
      std::lock_guard<std::mutex> lock(mutex);
      MIsExporting = false;
      if (error.empty()) say(result);
      else fail(error);
    });
  }

  bool isExporting() const { return MIsExporting; }

//------------------------------
private:
//------------------------------

  // the names of the files in a directory

  SMIE_Strings listFiles(const std::string& ADirectory, const char* AType=".graph", const std::string& AInside="") const {
    std::set<std::string> names;
    for (const std::string& folder : MFolders.getAll(ADirectory)) {
      std::error_code ec;
      std::filesystem::directory_iterator it(folder + "/" + AInside,ec);
      if (ec) continue;
      for (; it != std::filesystem::directory_iterator(); it.increment(ec)) {
        if (it->path().extension() == AType) names.insert(it->path().stem().string());
      }
    }
    return SMIE_Strings(names.begin(),names.end());
  }

  //----------

  // not exactly on top of another one

  void findFreePlace(float* AXpos, float* AYpos) const {
    for (size_t i=0; i<graph.nodes.size(); i++) {
      const SMIE_Node& node = graph.nodes[i];
      if ((node.parent != scope) || (fabsf(node.xpos - *AXpos) >= 10.0f) || (fabsf(node.ypos - *AYpos) >= 10.0f)) continue;
      *AXpos += 20.0f;
      *AYpos += 20.0f;
      i = (size_t)-1;     // look again
    }
  }

  //----------

  // AFolder: ~/.clap or ~/.vst3, or what the settings say

  static std::string runExport(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& APrefix, const SMIE_ExportOptions& AOptions, bool AIsVst3, const std::string& AFolder, std::string* AResult) {
    std::string needs;
    SMIE_Strings errors = SMIE_Exporter::write(AGraph,ALibrary,APrefix,AOptions,&needs);
    if (!errors.empty()) return errors[0];
    std::string log = AOptions.directory + "/build.log";
    std::string plugin = AOptions.directory + "/" + APrefix + ".clap";
    std::error_code ec;
    std::filesystem::remove(plugin,ec);
    SMIE_RunCommand("bash " + SMIE_ShellQuote(AOptions.directory + "/build.sh"),log);
    if (!std::filesystem::exists(plugin,ec)) {
      std::string text;
      SMIE_ReadFile(log,&text);
      if (text.compare(0,7,"error: ") == 0) return text.substr(7,text.find('\n') - 7);       // from the script itself
      return "the build failed, see " + log;
    }
    if (AFolder.empty()) return "built " + AOptions.directory + ", but there is no $HOME to put it in";
    std::string library = APrefix + ".clap";
    std::string target = AFolder + "/" + library;
    if (AIsVst3) {
      std::filesystem::path bundle;                       // name.vst3/Contents/x86_64-linux
      std::filesystem::directory_iterator it(AOptions.directory + "/" + APrefix + ".vst3/Contents",ec);
      if (!ec && (it != std::filesystem::directory_iterator())) bundle = it->path();
      plugin = bundle.string() + "/" + APrefix + ".so";
      if (bundle.empty() || !std::filesystem::exists(plugin,ec)) return "the build failed, see " + log;
      target = AFolder + "/" + APrefix + ".vst3/Contents/" + bundle.filename().string() + "/" + APrefix + ".so";
      library = APrefix + ".vst3";
    }
    std::filesystem::create_directories(std::filesystem::path(target).parent_path(),ec);
    if (std::filesystem::is_symlink(target,ec)) target = std::filesystem::canonical(target,ec).string();     // keep the link
    if (target.empty()) return AFolder + "/" + library + " is a link to a file that isn't there";

    // the host may be using the old one. a new file with the same name is safe, writing in the old one is not

    std::string temp = target + ".new";
    std::filesystem::copy_file(plugin,temp,std::filesystem::copy_options::overwrite_existing,ec);
    if (!ec) std::filesystem::rename(temp,target,ec);
    if (ec) return target + ": can't write file";
    *AResult = "exported to " + SMIE_Folders::shorten(AFolder) + "/" + library;
    if (!needs.empty()) *AResult += ". it only works where this is installed: " + needs;
    return "";
  }

  //----------

  void failCompile(const SMIE_Strings& AErrors) {
    MCodeProblems = findProblems(AErrors);
    std::string text = AErrors[0];
    size_t end = std::min(text.find(".mod:"),text.find(".h:"));
    size_t slash = text.rfind('/',end);                   // the path is long, and the file name is enough
    if ((end != std::string::npos) && (slash != std::string::npos)) text = text.substr(slash + 1);
    fail(text.substr(0,text.find('\n')));
  }

  //----------

  // gcc puts all its errors in one text

  SMIE_Problems findProblems(const SMIE_Strings& AErrors) {
    SMIE_Problems result;
    for (const std::string& error : AErrors) {
      std::stringstream lines(error);
      std::string line;
      SMIE_Problem problem;
      while (std::getline(lines,line)) if (problem.parse(line)) result.push_back(problem);
    }
    num_checks++;
    return result;
  }

  //----------

  void addMessage(const std::string& AText, bool AIsError) {
    message = AText;
    is_error = AIsError;
    num_messages++;
    log.push_back({AText,AIsError});
    if (log.size() > SMIE_MAX_LOG) log.erase(log.begin());
    revision++;
  }

  //----------

  std::string putBetween(SMIE_Graph* AGraph, const SMIE_Wire& AWire, const std::string& AModule, float AXpos, float AYpos) const {
    const SMIE_Module* module = library.find(AModule);
    if (!module || module->inputs.empty() || module->outputs.empty()) return "there is no module called '" + AModule + "'";
    std::string name = findFreeName(AModule + "1");
    std::string error = AGraph->addNode(name,AModule,AXpos,AYpos);
    if (!error.empty()) return error;
    AGraph->nodes.back().parent = scope;
    showAll(&AGraph->nodes.back());
    error = AGraph->connect(library,{ AWire.from_node, AWire.from_pin, name, module->inputs[0].name });
    return error.empty() ? AGraph->connect(library,{ name, module->outputs[0].name, AWire.to_node, AWire.to_pin }) : error;
  }

  //----------

  // the same name if nobody has it, else with another number at the end

  std::string findFreeName(const std::string& AName) const {
    if (graph.findNode(AName) < 0) return AName;
    std::string base = AName;
    while (!base.empty() && SMIE_IsDigit(base.back())) base.pop_back();
    for (int i=1; ; i++) {
      std::string name = base + std::to_string(i);
      if (graph.findNode(name) < 0) return name;
    }
  }

  //----------

  // which files there are, in folders too, and when they were changed

  std::string getSignature(const char* AFolder, const std::set<std::string>& ATypes) const {
    std::set<std::string> files;
    for (const std::string& folder : MFolders.getAll(AFolder)) {
      for (const SMIE_TreeFile& file : SMIE_GetTree(folder)) {
        if (!ATypes.count(std::filesystem::path(file.path).extension().string())) continue;
        std::error_code ec;
        std::filesystem::file_time_type time = std::filesystem::last_write_time(file.path,ec);
        files.insert(file.path + " " + std::to_string(time.time_since_epoch().count()));
      }
    }
    std::string result = "files";
    for (const std::string& file : files) result += "\n" + file;
    return result;
  }

  //----------

  // is the graph from MPath? not if opening it was undone

  bool hasFile() const { return !MPath.empty() && (MUndo.size() >= MPathUndo); }

  //----------

  // ABefore comes back if it can't be done

  bool changeCopies(const SMIE_Graph& ABefore, bool AWasOk, const std::string& AContainer, int ACopies) {
    std::string error = SMIE_Copies::change(&graph,library,AContainer,ACopies);
    SMIE_Strings errors = graph.check(library);
    if (error.empty() && AWasOk && !errors.empty()) error = errors[0];
    if (!error.empty()) { graph = ABefore; fail(error); return false; }
    MKnobsChanged = true;
    return true;
  }

  //----------

  // the same as the code generator does

  void findParamNodes() {
    SMIE_Graph flat = graph;
    param_nodes.clear();
    if (graph.needsFlatten() && !graph.flatten(library,&flat).empty()) return;
    flat.useParams(library);
    for (const SMIE_Node& node : flat.nodes) if (node.is_param) param_nodes.insert(node.name);
  }

  //----------

  void replaceGraph(const SMIE_Graph& AGraph, const std::string& APath, bool ACanUndo) {
    graph = AGraph;
    MPath = APath;
    MPathName = graph.info.name;
    MSaveAnyway = "";
    MPreset = "";
    selection.clear();
    scope = "";
    show_all = true;
    if (ACanUndo) { if (!MSaved.empty()) MUndo.push_back(MSaved); }
    else MUndo.clear();
    MPathUndo = MUndo.size();
    MRedo.clear();
    MLastEdit = "";
    MSaved = graph.toText();
    MFileText = MSaved;
    MKnobsChanged = true;
    is_error = false;
    compile();
  }

  //----------

  // it is one line in the file, and the DAW shows it

  bool checkPresetName(const std::string& AName) {
    if ((AName.find_first_not_of(' ') != std::string::npos) && (AName.size() <= 100)) return true;
    fail("the name of a preset is 1 to 100 letters");
    return false;
  }

  //----------

  void step(SMIE_Strings* AFrom, SMIE_Strings* ATo, const char* AName) {
    if (AFrom->empty()) { say(std::string("nothing to ") + AName); return; }
    ATo->push_back(MSaved);
    MSaved = AFrom->back();
    AFrom->pop_back();
    graph.parse("undo",MSaved);
    forgetRemoved();
    MLastEdit = "";
    MKnobsChanged = true;
    if (compile()) say(AName);
  }

  //----------

  // what is selected, or open, may not be there any more

  void forgetRemoved() {
    if (!scope.empty() && !isContainer(scope)) { scope = ""; show_all = true; }
    for (size_t i=selection.size(); i-- > 0; ) {
      int node = graph.findNode(selection[i]);
      if ((node < 0) || (graph.nodes[node].parent != scope)) selection.erase(selection.begin() + i);
    }
  }

};

//----------------------------------------------------------------------
#endif
