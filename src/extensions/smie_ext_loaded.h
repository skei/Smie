#ifndef smie_ext_loaded_included
#define smie_ext_loaded_included
//----------------------------------------------------------------------

/*
  extensions that aren't part of smie, but loaded when a config asks for them. this is the other side
  of src/api/smie_api.h
*/

#include "app/smie_loader.h"
#include "app/smie_panel.h"
#include "front/smie_front.h"

//----------------------------------------------------------------------

class SMIE_LoadedPanel
: public SMIE_Panel {

private:

  smie_panel  MPanel;           // the text in it can't be used
  uint32_t    MButton = 0;      // the one that is held
  uint32_t    MWindow = 0;      // see SMIE_App::window
  SMIE_PictureDrawing MPictureDrawing = {};

public:

  SMIE_LoadedPanel(SMIE_App* AApp, const smie_panel& APanel)
  : SMIE_Panel(AApp) {
    MPanel = APanel;
    MPanel.id = nullptr;
    MPanel.title = nullptr;
  }

  //----------

  void draw() override {
    if (!MPanel.draw) return;
    SAT_Rect rect = getRect();
    if (MApp->window != MWindow) MPictureDrawing.forget();
    MWindow = MApp->window;
    MPictureDrawing.begin(MPainter);
    SMIE_PainterCanvas painter(MPainter,rect.x,rect.y,MApp->scale,SMIE_GetGraphTheme(&MApp->document.signs),&MPictureDrawing);
    SMIE_Canvas from = painter.getCanvas();
    smie_canvas canvas = { from.user, from.color, from.theme, from.width, from.begin, from.move, from.to, from.stroke, from.fill, from.text,
      from.time, from.curve, from.close, from.hole, from.ends, from.push, from.pop, from.shift, from.turn, from.scale, from.clip, from.alpha, from.blend, from.gradient, from.text_width, from.pixels };
    MPanel.draw(MPanel.self,&canvas,rect.w / MApp->scale,rect.h / MApp->scale);
  }

  //----------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    MButton = AButton;
    send(smie_mouse_down,AButton,AState);
  }

  void mouseDoubleClick() override { send(smie_mouse_double,SAT_BUTTON_LEFT,0); }
  void mouseWheel(double ASteps) override { send(smie_mouse_wheel,0,0,ASteps); }
  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override { send(smie_mouse_move,MButton,AState); }

  void mouseRelease(uint32_t AButton) override {
    MButton = 0;
    send(smie_mouse_up,AButton,0);
  }

  //----------

  bool wantsKeys() override { return MPanel.key != nullptr; }

  bool keyPress(const SMIE_Key& AKey) override {
    if (!MPanel.key) return false;
    smie_key key = { AKey.name.c_str(), AKey.text.c_str(), AKey.shift, AKey.ctrl, AKey.alt };
    return MPanel.key(MPanel.self,&key) != 0;
  }

  //----------

  bool isMoving() override { return MPanel.moving && MPanel.moving(MPanel.self); }

//------------------------------
private:
//------------------------------

  void send(int AWhat, uint32_t AButton, uint32_t AState, double ASteps=0.0) {
    if (!MPanel.mouse) return;
    SAT_Rect rect = getRect();
    smie_mouse mouse;
    mouse.what   = AWhat;
    mouse.x      = (MMouse.x - rect.x) / MApp->scale;
    mouse.y      = (MMouse.y - rect.y) / MApp->scale;
    mouse.w      = rect.w / MApp->scale;
    mouse.h      = rect.h / MApp->scale;
    mouse.button = (AButton == SAT_BUTTON_LEFT) ? 1 : (AButton == SAT_BUTTON_MIDDLE) ? 2 : (AButton == SAT_BUTTON_RIGHT) ? 3 : 0;
    mouse.steps  = ASteps;
    mouse.shift  = (AState & SAT_STATE_SHIFT) ? 1 : 0;
    mouse.ctrl   = (AState & SAT_STATE_CTRL) ? 1 : 0;
    mouse.alt    = (AState & SAT_STATE_ALT) ? 1 : 0;
    MPanel.mouse(MPanel.self,&mouse);
  }

};

//----------------------------------------------------------------------

// one extension in one program. the functions here are the ones in smie_host

class SMIE_LoadedExtension {

  struct PanelToAdd {
    std::string id;
    std::string title;
    smie_panel  panel;
  };

private:

  SMIE_App*       MApp        = nullptr;
  SMIE_Document*  MDocument   = nullptr;
  std::string     MName       = "";
  SMIE_Loader     MLoader;
  smie_host       MHost;
  void*           MSelf       = nullptr;
  bool            MIsStarting = false;
  std::vector<SMIE_Action> MActions = {};     // added when it has started. if it can't, they would point to nothing
  std::vector<PanelToAdd> MPanels = {};
  std::string     MGraph      = "";     // the text that was given away last
  std::string     MSelected   = "";
  std::string     MCode       = "";
  std::string     MHeader     = "";
  std::string     MCodeName   = "";
  std::string     MFolder     = "";

public:

  SMIE_LoadedExtension(SMIE_App* AApp, const std::string& AName) {
    MApp = AApp;
    MDocument = &AApp->document;
    MName = AName;
    MHost = {
      SMIE_API_VERSION, this, add_action, add_panel, say, fail, run_action, show_panel, get_home, get_graph, set_graph,
      get_selected, set_selected, get_code, get_code_header, get_code_name, get_num_knobs, get_knob, set_knob, end_edit,
      note_on, note_off, get_revision, get_folder
    };
  }

  ~SMIE_LoadedExtension() {
    if (MSelf && MLoader.getExtension()->stop) MLoader.getExtension()->stop(MSelf);
  }

  SMIE_LoadedExtension(const SMIE_LoadedExtension&) = delete;
  SMIE_LoadedExtension& operator = (const SMIE_LoadedExtension&) = delete;

  //----------

  // returns what went wrong, or nothing

  SMIE_Strings start(const std::string& ADirectory) {
    if (!MLoader.load(MDocument->getHome(),MName,ADirectory)) return MLoader.getErrors();
    MIsStarting = true;
    MSelf = MLoader.getExtension()->start(&MHost);
    MIsStarting = false;
    if (!MSelf) return { "the extension '" + MName + "' couldn't start" };
    for (const SMIE_Action& action : MActions) MApp->actions.add(action);
    for (const PanelToAdd& panel : MPanels) MApp->addPanel(panel.id,panel.title,new SMIE_LoadedPanel(MApp,panel.panel));
    return {};
  }

//------------------------------
private:
//------------------------------

  static SMIE_LoadedExtension* get(const smie_host* host) { return (SMIE_LoadedExtension*)host->data; }
  static std::string text(const char* AText) { return AText ? AText : ""; }

  //----------

  // things that are added later would not be in the menus and the layout

  bool canAdd(const char* AId) {
    if (MIsStarting && AId && AId[0]) return true;
    MDocument->fail("the extension '" + MName + "' can only add things, with an id, when it starts");
    return false;
  }

  //----------

  static int add_action(const smie_host* host, const smie_action* action) {
    if (!get(host)->canAdd(action->id) || !action->run) return 0;
    const SMIE_Action* old = get(host)->MApp->actions.find(action->id);
    if (old && !old->fallback) return 0;
    for (const SMIE_Action& other : get(host)->MActions) if (other.id == action->id) return 0;
    smie_action copy = *action;
    SMIE_Action result;
    result.id       = action->id;
    result.title    = text(action->title);
    result.menu     = text(action->menu);
    result.shortcut = text(action->shortcut);
    result.about    = SMIE_GetActionHelp(result.id).empty() ? "from the extension " + get(host)->MName : "";
    result.run      = [copy]() { copy.run(copy.self); };
    if (copy.enabled) result.enabled = [copy]() { return copy.enabled(copy.self) != 0; };
    if (copy.checked) result.checked = [copy]() { return copy.checked(copy.self) != 0; };
    get(host)->MActions.push_back(result);
    return 1;
  }

  static int add_panel(const smie_host* host, const smie_panel* panel) {
    if (!get(host)->canAdd(panel->id) || get(host)->MApp->findPanel(panel->id)) return 0;
    for (char c : text(panel->id)) if (!SMIE_IsNameChar(c)) return 0;             // it is used in configs
    for (const PanelToAdd& other : get(host)->MPanels) if (other.id == panel->id) return 0;
    get(host)->MPanels.push_back({ panel->id, panel->title ? panel->title : panel->id, *panel });
    return 1;
  }

  //----------

  static void say(const smie_host* host, const char* AText)  { get(host)->MDocument->say(text(AText)); }
  static void fail(const smie_host* host, const char* AText) { get(host)->MDocument->fail(text(AText)); }

  static int run_action(const smie_host* host, const char* id) {
    SMIE_App* app = get(host)->MApp;
    const SMIE_Action* action = app->actions.find(text(id));
    if (!action || !app->actions.isEnabled(*action)) return 0;
    app->actions.run(action->id);
    return 1;
  }

  static void show_panel(const smie_host* host, const char* id) {
    if (get(host)->MApp->findPanel(text(id))) get(host)->MApp->showPanel(id);
  }

  static const char* get_home(const smie_host* host) { return get(host)->MDocument->getHome().c_str(); }

  static const char* get_folder(const smie_host* host, const char* AName) {
    SMIE_LoadedExtension* self = get(host);
    self->MFolder = self->MDocument->getFolders().get(text(AName));
    if (self->MFolder.empty()) return nullptr;
    std::error_code ec;
    std::filesystem::create_directories(self->MFolder,ec);
    return self->MFolder.c_str();
  }

  //----------

  static const char* get_graph(const smie_host* host) {
    get(host)->MGraph = get(host)->MDocument->getState();
    return get(host)->MGraph.c_str();
  }

  static int set_graph(const smie_host* host, const char* AText) {
    std::string error = get(host)->MDocument->changeGraph(text(AText));
    if (error.empty()) return 1;
    get(host)->MDocument->fail("the extension '" + get(host)->MName + "' made a graph with a mistake: " + error);
    return 0;
  }

  static const char* get_selected(const smie_host* host) {
    std::string* result = &get(host)->MSelected;
    result->clear();
    for (const std::string& name : get(host)->MDocument->selection) *result += (result->empty() ? "" : " ") + name;
    return result->c_str();
  }

  static void set_selected(const smie_host* host, const char* names) {
    SMIE_Document* document = get(host)->MDocument;
    document->selection.clear();
    for (const std::string& name : SMIE_Config::splitWords(text(names))) {
      int node = document->graph.findNode(name);
      if ((node >= 0) && (document->graph.nodes[node].parent == document->scope) && !document->isSelected(name)) document->selection.push_back(name);
    }
    document->revision++;
  }

  //----------

  static const char* get_code(const smie_host* host) {
    return get(host)->MDocument->makeCode(&get(host)->MCode,nullptr) ? get(host)->MCode.c_str() : nullptr;
  }

  static const char* get_code_header(const smie_host* host) {
    return get(host)->MDocument->makeCode(nullptr,&get(host)->MHeader) ? get(host)->MHeader.c_str() : nullptr;
  }

  static const char* get_code_name(const smie_host* host) {
    get(host)->MCodeName = SMIE_CodeGenerator::makePrefix(get(host)->MDocument->graph.info.name);
    return get(host)->MCodeName.c_str();
  }

  //----------

  static int get_num_knobs(const smie_host* host) { return (int)get(host)->MDocument->graph.knobs.size(); }

  static int get_knob(const smie_host* host, int index, smie_knob* knob) {
    SMIE_Document* document = get(host)->MDocument;
    const SMIE_Pin* pin = (index >= 0) ? document->getKnobPin(index) : nullptr;
    if (!pin) return 0;
    *knob = {};
    snprintf(knob->title,sizeof(knob->title),"%s",document->graph.knobs[index].title.c_str());
    snprintf(knob->unit,sizeof(knob->unit),"%s",pin->unit.c_str());
    knob->position  = document->getKnobValue(index);
    knob->value     = SMIE_KnobToValue(*pin,knob->position);
    knob->min_value = pin->min_value;
    knob->max_value = pin->max_value;
    knob->is_log    = pin->is_log ? 1 : 0;
    return 1;
  }

  static void set_knob(const smie_host* host, int index, float position) {
    SMIE_Document* document = get(host)->MDocument;
    const SMIE_Pin* pin = (index >= 0) ? document->getKnobPin(index) : nullptr;
    if (!pin || !(position == position)) return;
    position = fminf(fmaxf(position,0.0f),1.0f);
    std::string node = document->graph.knobs[index].node;
    document->edit_group = "extension " + get(host)->MName;
    document->setValue(node,*pin,SMIE_KnobToValue(*pin,position));
    document->edit_group = "";
  }

  static void end_edit(const smie_host* host) { get(host)->MDocument->endEdit(); }

  //----------

  static void sendNote(const smie_host* host, SMIE_NoteEvent::Type AType, int AKey, float AVelocity) {
    if ((AKey < 0) || (AKey > 127)) return;
    SMIE_NoteEvent event;
    event.type  = AType;
    event.id    = SMIE_NOTE_FROM_WINDOW;
    event.key   = AKey;
    event.value = AVelocity;
    get(host)->MDocument->engine.sendNote(event);
  }

  static void note_on(const smie_host* host, int key, float velocity) { sendNote(host,SMIE_NoteEvent::ON,key,velocity); }
  static void note_off(const smie_host* host, int key) { sendNote(host,SMIE_NoteEvent::OFF,key,0.5f); }

  static unsigned int get_revision(const smie_host* host) { return get(host)->MDocument->revision; }

};

//----------------------------------------------------------------------

inline bool SMIE_LoadExtension(SMIE_App* AApp, const std::string& AName, SMIE_Strings* AErrors) {
  std::string directory = SMIE_Loader::find(AApp->document.getHome(),AName);
  if (directory.empty()) return false;
  std::shared_ptr<SMIE_LoadedExtension> extension = std::make_shared<SMIE_LoadedExtension>(AApp,AName);
  SMIE_Strings errors = extension->start(directory);
  AErrors->insert(AErrors->end(),errors.begin(),errors.end());
  if (errors.empty()) AApp->loaded.push_back(extension);
  return true;
}

//----------------------------------------------------------------------
#endif
