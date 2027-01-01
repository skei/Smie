#ifndef smie_app_included
#define smie_app_included
//----------------------------------------------------------------------

/*
  one running smie: the document, and what a config file made of it (panels, actions, layout).
  it is there also when the window is closed.

  extensions are functions that add panels and actions, see src/extensions/. others can be loaded,
  see src/api/smie_api.h
*/

#include <set>
#include <functional>
#include <memory>
#include "app/smie_document.h"
#include "app/smie_picture_files.h"
#include "core/smie_actions.h"
#include "core/smie_file_list.h"
#include "core/smie_layout.h"
#include "core/smie_text_edit.h"

// closed in the list of files until somebody opens them. there are hundreds of setups

#define SMIE_CLOSED_FOLDERS "examples/effects, examples/instruments, examples/other, examples/recipes, examples/setups"
#define SMIE_ABOUT_HEIGHT 76.0f
#define SMIE_ABOUT_HEIGHT_PICTURE 200.0f

class SMIE_App;
class SMIE_Panel;
class SMIE_Shell;

//----------------------------------------------------------------------

struct SMIE_MenuItem;
typedef std::vector<SMIE_MenuItem> SMIE_MenuItems;

struct SMIE_MenuItem {
  std::string           title;
  std::string           shortcut  = "";
  std::function<void()> run       = nullptr;    // nullptr: only text
  bool                  enabled   = true;
  bool                  checked   = false;
  bool                  line      = false;      // a line above it
  std::string           about     = "";         // at the bottom of the window, when the mouse is over it
  SMIE_MenuItems        more      = {};         // another menu, beside this line. then run isn't used
};

//----------

struct SMIE_Extension {
  const char* name;
  void        (*setup)(SMIE_App* AApp);
};

const SMIE_Extension* SMIE_FindExtension(const std::string& AName);   // src/extensions/smie_extensions.h
SMIE_Strings SMIE_GetExtensions();

// one that isn't part of smie. returns false if there is no such extension. src/extensions/smie_ext_loaded.h

bool SMIE_LoadExtension(SMIE_App* AApp, const std::string& AName, SMIE_Strings* AErrors);

//----------------------------------------------------------------------

// panels that have been taken out of the main window, and have a window of their own. it is here also when no
// window is open. the windows are made in smie_shell_widget.h

struct SMIE_Float {
  SMIE_Layout layout;
  double      x         = NAN;      // on the screen, in pixels. NAN: anywhere
  double      y         = NAN;
  double      w         = 400.0;
  double      h         = 300.0;
  bool        raise     = false;    // it should come to the front
  bool        move      = false;    // to x and y
};

typedef std::shared_ptr<SMIE_Float> SMIE_FloatPtr;

//----------------------------------------------------------------------

class SMIE_App {

public:

  // the window that something is being dragged over now, also when it comes from another one

  struct Over {
    SMIE_Shell*   shell = nullptr;
    SMIE_Panel*   panel = nullptr;
    double        x = 0.0;                      // in that window
    double        y = 0.0;
    double        screen_x = 0.0;
    double        screen_y = 0.0;
  };

private:

  struct PanelInfo {
    std::string                 id;
    std::string                 title;
    std::shared_ptr<SMIE_Panel> panel;
  };

  // the text that is being typed. only one at a time

  struct Typing {
    std::string   name;                         // empty = not typing
    SMIE_TextEdit edit;
    std::function<void(const std::string&)> done;
    std::function<void(int)>                move;   // up and down, if they mean something
  };

  // something on its way from one panel to another, with the mouse

  struct Drag {
    std::string   title;                        // empty = nothing
    std::function<void(float,float)> drop;      // where in the graph
    std::string   module;                       // if it is one, or a container, the graph can put it in the middle of something
    bool          is_container = false;
  };

  struct Popup {
    SMIE_MenuItems  items;                      // empty = no popup
    double          x = 0.0;
    double          y = 0.0;
    SMIE_Shell*     shell = nullptr;            // the window it is in
  };

public:

  // a question in the middle of the window, that is answered with a text

  struct Ask {
    std::string                                     title;
    std::string                                     text;                 // so far
    std::function<std::string(const std::string&)>  about;                // what will happen, for this text
    std::function<std::string(const std::string&)>  button;               // empty = this text can't be used
    std::function<void(const std::string&)>         done;
    std::shared_ptr<SMIE_FileList>                  files = nullptr;      // if it is a file: a list to choose from
    std::string*                                    folder = nullptr;     // is set to where that file was
    bool                                            can_listen = false;   // to the files in the list
    std::function<std::string()>                    instead = nullptr;    // nothing to type, only this text. it can change
    std::function<void()>                           skip = nullptr;       // one more button
    std::function<std::string()>                    skip_title = nullptr;
    int                                             chosen = -1;          // in the list, with the arrow keys. -1 = nothing
    SMIE_Shell*                                     shell = nullptr;      // the window it is in
  };

  SMIE_Document           document;
  SMIE_Actions            actions;
  SMIE_Layout             layout;                 // of the main window
  std::vector<SMIE_FloatPtr> floats   = {};       // the other windows
  std::vector<SMIE_Shell*> shells     = {};       // all the windows that are open
  SMIE_Shell*             shell       = nullptr;  // the one the mouse or the keyboard was used in last
  uint32_t                num_inputs  = 0;        // changes when the mouse or the keyboard has done something, so the other windows are drawn too
  std::vector<PanelInfo>  panels      = {};
  Typing                  typing      = {};
  std::string             sound_folder = "~/";    // where a file was chosen last
  std::string             picture_folder = "~/";  // the same, for pictures
  uint32_t                num_windows = 0;        // how many times one has been opened
  uint32_t                window      = 0;        // while drawing: which one it is, from num_windows
  SMIE_PictureFiles       picture_files = {};
  std::string             graph_folder = "";      // the same. empty = in our own graphs
  int                     knob_size   = 1;        // the largest in the panel "knobs", see smie_ext_knobs.h
  std::set<std::string>   open_groups = {};       // in the list of modules
  std::set<std::string>   closed_folders = readNames(SMIE_CLOSED_FOLDERS);     // in the list of files
  double                  about_height[2] = { SMIE_ABOUT_HEIGHT, SMIE_ABOUT_HEIGHT_PICTURE };    // of what is under those lists: only text, and with a picture of the module
  bool                    about_closed = false;   // the picture is hidden
  bool                    can_listen  = true;     // play the files that are looked at, before they are chosen
  Popup                   popup       = {};
  Ask                     ask         = {};     // use isAsking() to see if there is one
  Drag                    drag        = {};
  std::string             drag_tab    = "";     // a panel that is being dragged, or empty
  Over                    over        = {};     // where one of them is
  double                  mouse_x     = 0.0;    // in the window. for popups
  double                  mouse_y     = 0.0;
  std::vector<size_t>     chosen_knobs = {};    // the ones that are selected on the front, while it can be seen
  std::string             hint        = "";     // about what is under the mouse. set again each time the window is drawn
  std::string             other_hint  = "";     // the same, but in one of the other windows
  std::string             theme       = "dark"; // the colors, a file in themes/
  double                  scale       = 1.0;    // how large everything is drawn
  int                     mono_font   = -1;     // for code. -1 if there isn't one
  double                  peak        = 0.0;
  SMIE_OwnHost* own_host         = nullptr;  // only when smie is a program of its own
  std::shared_ptr<SMIE_KnobLearner> learner = nullptr;                    // while it learns the knobs on a keyboard, see smie_app_knobs.h
  bool                    is_sound_changed = false; // something in own_host, in the window
  SMIE_Panel*             focus       = nullptr;  // was clicked last, and gets the keys. use getFocus()
  bool                    typing_enter = false;   // while typing.done runs: it ended with the enter key
  SMIE_Clipboard          own_clipboard;
  SMIE_Clipboard*         clipboard   = &own_clipboard;     // the window has a better one

  std::vector<std::function<void()>> after_setup = {};      // when all the other extensions are there

  // from the text editor, if there is one

  std::function<bool(const std::string& APath, int ALine)> open_text = nullptr;
  std::function<void(const std::string& ATitle, const std::string& AText, const std::string& ADirectory, const std::string& ASelect)> new_text = nullptr;
  std::function<void(const std::string& AFrom, const std::string& ATo)> text_moved = nullptr;      // to another folder

  // from the config

  std::string             name        = "Smie";
  std::string             id          = "";
  int                     width       = 1100;
  int                     height      = 720;
  bool                    show_menu   = true;
  SMIE_Strings            menus       = {};     // only these. empty = all of them
  bool                    only_kind   = false;  // list only the graphs that are the same as "type": effects, instruments or notes
  bool                    show_status = true;
  bool                    show_tabs   = true;   // also when there is only one panel
  bool                    has_sound   = true;   // else it is something like a text editor
  SMIE_Strings            toolbar     = {};     // names of actions, or |

  std::vector<std::shared_ptr<void>> loaded = {};           // extensions that were loaded. they stop before everything else is gone

private:

  SMIE_Config             MConfig     = {};
  std::string             MStatePath  = "";     // where changes to the layout are saved
  std::string             MOriginal   = "";     // the layout in the config, to see if it has changed

public:

  SMIE_App(const std::string& AHome, const std::string& AToolkit, const std::string& AConfigPath, SMIE_OwnHost* AOwnHost=nullptr)
  : document(AHome,AToolkit) {
    own_host = AOwnHost;
    std::string error = MConfig.load(AConfigPath);
    SMIE_Folders folders(AHome);
    SMIE_Strings errors = folders.readSettings();
    SMIE_Strings more = folders.read(MConfig);
    errors.insert(errors.end(),more.begin(),more.end());
    if (own_host) for (const auto& option : own_host->options) {
      std::string wrong = folders.setSound(option.first,option.second);
      if (!wrong.empty()) errors.push_back(wrong);
    }
    document.setFolders(folders);
    theme = folders.getTheme();
    readSong();
    setup();
    for (const std::string& text : errors) document.fail(text);
    if (!error.empty()) document.fail(error);
  }

  SMIE_App(const SMIE_App&) = delete;
  SMIE_App& operator = (const SMIE_App&) = delete;

//------------------------------
public: // for the extensions
//------------------------------

  void addPanel(const std::string& AId, const std::string& ATitle, SMIE_Panel* APanel);

  //----------

  SMIE_Panel* findPanel(const std::string& AId) const {
    for (const PanelInfo& info : panels) if (info.id == AId) return info.panel.get();
    return nullptr;
  }

  std::string getPanelTitle(const std::string& AId) const;

  // in the order of the config, if it chooses

  SMIE_Strings getMenus() const {
    SMIE_Strings all = actions.getMenus(), result;
    for (const std::string& menu : menus) if (std::find(all.begin(),all.end(),menu) != all.end()) result.push_back(menu);
    return menus.empty() ? all : result;
  }

  // the graphs that can be opened here

  SMIE_Strings listGraphs() {
    SMIE_Strings all = document.listGraphs(), result;
    for (const std::string& graph : all) {
      if (only_kind && SMIE_Document::isFromManual(graph)) continue;      // they are for learning, and have no front
      if (!only_kind || (document.getGraphInfo(graph).kind == document.new_kind)) result.push_back(graph);
    }
    return result;
  }

  void chooseFocus();             // the first one that can be seen, and wants the keys

  // the panel that gets the keys, or nullptr

  SMIE_Panel* getFocus() {
    for (const PanelInfo& info : panels) if ((info.panel.get() == focus) && isPanelVisible(info.id)) return focus;
    return nullptr;
  }

  std::string getFocusId() {
    SMIE_Panel* panel = getFocus();
    for (const PanelInfo& info : panels) if (panel && (info.panel.get() == panel)) return info.id;
    return "";
  }

  // a file, from the command line

  bool openFile(const std::string& APath) {
    bool is_graph = (std::filesystem::path(APath).extension() == ".graph") && findPanel("graph");
    return (is_graph || !open_text) ? document.openFile(APath) : open_text(APath,0);
  }

  // "filter.mod:12: ..." -> what to do when it is clicked, or nullptr

  std::function<void()> findPlace(const std::string& AMessage) {
    SMIE_Problem problem;
    if (!open_text || !problem.parse(AMessage)) return nullptr;
    std::string path = problem.file;
    if (path[0] != '/') path = document.getFolders().find("modules",path);
    std::error_code ec;
    if (!std::filesystem::exists(path,ec)) path = document.findModuleFile(problem.file);         // in a folder there
    if (path.empty()) return nullptr;
    int line = problem.line;
    return [this,path,line]() { open_text(path,line); };
  }

  //----------

  // opens it if it is closed, where it was

  void showPanel(const std::string& AId) {
    SMIE_FloatPtr window = findFloat(AId);
    if (window) {
      window->layout.showPanel(AId);
      window->raise = true;
    }
    else openInMain(AId);
    saveLayout();
  }

  void closePanel(const std::string& AId) {
    SMIE_Layout* from = findLayout(AId);
    if (from) from->removePanel(AId);
    removeEmptyFloats();
    saveLayout();
  }

  // is it on the screen now?

  bool isPanelVisible(const std::string& AId) {
    SMIE_Layout* from = findLayout(AId);
    SMIE_LayoutNode* tabs = from ? from->findPanel(AId) : nullptr;
    return tabs && (tabs->panels[tabs->active] == AId);
  }

//------------------------------
public: // panels in their own windows
//------------------------------

  // nullptr if it isn't open, or is in the main window

  SMIE_FloatPtr findFloat(const std::string& AId) {
    for (const SMIE_FloatPtr& window : floats) if (window->layout.findPanel(AId)) return window;
    return nullptr;
  }

  // the window it is in. nullptr if it isn't open

  SMIE_Layout* findLayout(const std::string& AId) {
    if (layout.findPanel(AId)) return &layout;
    SMIE_FloatPtr window = findFloat(AId);
    return window ? &window->layout : nullptr;
  }

  //----------

  // as large as it is now. AWidth and AHeight: the inside of the window

  void getDetachedSize(const std::string& AId, double* AWidth, double* AHeight) {
    SMIE_Layout* from = findLayout(AId);
    SMIE_FloatPtr old = findFloat(AId);
    SMIE_Box box = from ? from->findPanel(AId)->box : SMIE_Box();
    bool is_alone = old && (old->layout.getPanels().size() == 1);
    *AWidth  = is_alone ? old->w : fmax(box.w,200.0);
    *AHeight = is_alone ? old->h : fmax(box.h,150.0);
  }

  // out of the window it is in. the main window remembers where it was. AXpos: on the screen, or NAN

  void detachPanel(const std::string& AId, double AXpos=NAN, double AYpos=NAN) {
    SMIE_Layout* from = findLayout(AId);
    if (!from) return;
    SMIE_FloatPtr old = findFloat(AId);
    if (old && (old->layout.getPanels().size() == 1)) {     // it is alone already
      if (std::isnan(AXpos)) return;
      old->x = AXpos;
      old->y = AYpos;
      old->move = true;
      return;
    }
    SMIE_FloatPtr window = std::make_shared<SMIE_Float>();
    getDetachedSize(AId,&window->w,&window->h);
    from->removePanel(AId);
    window->x = AXpos;
    window->y = AYpos;
    window->layout.dock(AId,window->layout.getRoot(),SMIE_DOCK_TAB);
    floats.push_back(window);
    saveLayout();
  }

  // back to where it was

  void attachPanel(const std::string& AId) {
    SMIE_FloatPtr window = findFloat(AId);
    if (!window) return;
    window->layout.removePanel(AId);
    openInMain(AId);
    removeEmptyFloats();
    saveLayout();
  }

  // when the window is closed

  void attachAll(const SMIE_FloatPtr& AFloat) {
    for (const std::string& id : AFloat->layout.getPanels()) attachPanel(id);
  }

  //----------

  // to another place, in the same window or another one. see SMIE_Layout::dock

  void movePanel(const std::string& AId, SMIE_Layout* ALayout, SMIE_LayoutNode* ATarget, SMIE_DockSide ASide, int AIndex) {
    SMIE_Layout* from = findLayout(AId);
    if (from && (from != ALayout)) from->removePanel(AId);
    ALayout->dock(AId,ATarget,ASide,AIndex);
    ALayout->showPanel(AId);
    removeEmptyFloats();
    saveLayout();
  }

//------------------------------
public: // menus
//------------------------------

  SMIE_MenuItem makeItem(const SMIE_Action& AAction) const {
    SMIE_MenuItem item;
    item.title    = AAction.title;
    item.shortcut = actions.getShortcut(AAction.id);
    item.enabled  = actions.isEnabled(AAction);
    item.checked  = AAction.checked && AAction.checked();
    item.line     = AAction.line;
    item.about    = SMIE_Actions::getAbout(AAction);
    std::string id = AAction.id;
    item.run = [this,id]() { actions.run(id); };
    return item;
  }

  SMIE_MenuItems makeMenu(const std::string& AMenu) const {
    SMIE_MenuItems result;
    for (const SMIE_Action& action : actions.getMenu(AMenu)) result.push_back(makeItem(action));
    return result;
  }

  // the ones that don't exist are left out

  SMIE_MenuItems makeItems(const SMIE_Strings& AIds) const {
    SMIE_MenuItems result;
    for (const std::string& id : AIds) {
      const SMIE_Action* action = actions.find(id);
      if (action) result.push_back(makeItem(*action));
    }
    return result;
  }

  // a file with a picture. nullptr if it can't be used, and then smie says why, once

  SMIE_PicturePtr getPicture(const std::string& AFile) {
    std::string error;
    SMIE_PicturePtr picture = picture_files.get(document.findPicture(AFile),&error);
    if (!error.empty()) document.fail(error);
    return picture;
  }

  // the ones that modules draw. the number is the one the code uses

  SMIE_PicturePtr getViewPicture(int AWhich) {
    std::string file = document.engine.getPicture(AWhich);
    return file.empty() ? nullptr : getPicture(file);
  }

  void openPopup(double AXpos, double AYpos, const SMIE_MenuItems& AItems) {
    popup.items = AItems;
    popup.x = AXpos;
    popup.y = AYpos;
    popup.shell = shell;
  }

  // the files in themes/. AThen: what to do with the name. AFirst: a line at the top that gives an empty name

  void openThemes(const std::string& ANow, std::function<void(const std::string&)> AThen, const std::string& AFirst="") {
    SMIE_MenuItems items;
    if (!AFirst.empty()) {
      SMIE_MenuItem item;
      item.title   = AFirst;
      item.checked = ANow.empty();
      item.run     = [AThen]() { AThen(""); };
      items.push_back(item);
    }
    for (const std::string& name : document.listThemes()) {
      SMIE_MenuItem item;
      item.title   = name;
      item.about   = "the colors in themes/" + name + ".cfg";
      item.checked = (name == ANow);
      item.run     = [AThen,name]() { AThen(name); };
      items.push_back(item);
    }
    if (items.empty()) document.fail("there are no files in themes/");
    else openPopup(mouse_x,mouse_y,items);
  }

//------------------------------
public: // typing
//------------------------------

  void startTyping(const std::string& AName, const std::string& AText, std::function<void(const std::string&)> ADone) {
    typing.name = AName;
    typing.edit.start(AText);
    typing.done = ADone;
    typing.move = nullptr;
  }

  void endTyping(bool AKeep, bool AEnter=false) {
    if (typing.name.empty()) return;
    std::function<void(const std::string&)> done = typing.done;
    std::string text = SMIE_Config::trim(typing.edit.getText());
    typing.name = "";
    typing.done = nullptr;
    typing.move = nullptr;
    typing_enter = AEnter;
    if (AKeep && done) done(text);
    typing_enter = false;
  }

  //----------

  // asks for a text. enter or the button is yes, and everything else is no. see Ask

  void askText(const Ask& AAsk) {
    ask = AAsk;
    ask.shell = shell;
    startAsk();
  }

  // also goes on after a click in the box, with the cursor at the end

  void startAsk() {
    startTyping("ask",ask.text,[this](const std::string& AText) {
      ask.text = AText;                           // the button comes afterwards
      if (typing_enter) finishAsk();
    });
    if (!ask.files) return;
    typing.edit.setMaxSize(1000);
    typing.move = [this](int ALines) {
      int last = (int)ask.files->getItems().size() - 1;
      if (ask.chosen < 0) ask.chosen = ask.files->find(typing.edit.getText());
      ask.chosen = std::min(std::max(ask.chosen + ALines,0),last);
    };
  }

  void continueAsk() {
    startAsk();
    typing.edit.setCursor(ask.text.size(),false);
  }

  bool isAsking() const { return ask.done && (typing.name == "ask"); }

  // a folder is opened, and the box is still there

  void finishAsk() {
    if (ask.files) {
      ask.files->update(ask.text);
      bool only_folder = ask.files->isNew() && ask.files->isFolder(ask.chosen);     // the next enter saves
      ask.text = ask.files->pick(ask.text,ask.chosen);
      ask.chosen = -1;
      if (only_folder || ask.button(ask.text).empty()) { continueAsk(); return; }
      if (ask.folder) *ask.folder = SMIE_Folders::shorten(std::filesystem::path(ask.files->getPath(ask.text)).parent_path().string()) + "/";
      saveLayout();
    }
    Ask copy = ask;
    ask = {};
    if (copy.done && !copy.button(copy.text).empty()) copy.done(copy.text);
  }

//------------------------------
public: // what the user changed in the layout. the config file is never changed
//------------------------------

  void setScale(double AScale) {
    if (AScale < 0.5) AScale = 0.5;
    if (AScale > 3.0) AScale = 3.0;
    scale = AScale;
    saveLayout();
  }

  //----------

  void setTheme(const std::string& ATheme) {
    theme = ATheme;
    document.revision++;
    saveLayout();
  }

  //----------

  // the song, in smie as a program of its own

  void readSong() {
    if (!own_host) return;
    own_host->sound = document.getFolders().getSound();
    float tempo = 120.0f;
    SMIE_ParseFloat(own_host->sound["tempo"],&tempo);
    own_host->tempo = tempo;
    own_host->follow_jack = (own_host->sound["transport"] == "jack");
  }

  void setSound(const std::string& AKind, const std::string& AValue) {
    own_host->sound[AKind] = AValue;
    is_sound_changed = true;
    if (own_host->connect) own_host->connect(AKind,AValue);
    saveLayout();
  }

  // a menu with the sound cards, or what there is for this kind

  void openPlaces(const std::string& AKind) {
    if (!own_host->getPlaces) { document.fail("there is nothing to choose from: jack or pipewire isn't running"); return; }
    std::string now = own_host->sound[AKind];
    SMIE_Strings places = own_host->getPlaces(AKind);
    bool has_auto = (AKind == "out") || (AKind == "midi_in");
    if ((now != "auto") && (now != "none") && (std::find(places.begin(),places.end(),now) == places.end())) places.insert(places.begin(),now);
    places.insert(places.begin(),"none");
    if (has_auto) places.insert(places.begin(),"auto");
    SMIE_MenuItems items;
    for (size_t i=0; i<places.size(); i++) {
      std::string place = places[i];
      SMIE_MenuItem item;
      item.title   = (place == "none") ? "Nothing" : (place != "auto") ? place : (AKind == "out") ? "The first sound card" : "All keyboards";
      item.about   = (place == "none") ? "connect it yourself, or let a session manager do it" : (place == "auto") ? "found by smie" : "connect to this, also the next time";
      item.checked = (place == now);
      item.line    = (i == (has_auto ? 2u : 1u));
      item.run     = [this,AKind,place]() { setSound(AKind,place); };
      items.push_back(item);
    }
    openPopup(mouse_x,mouse_y,items);
  }

  void setTempo(float ATempo) {
    if (!own_host) return;
    own_host->tempo = limit(ATempo,SMIE_OwnHost::MIN_TEMPO,SMIE_OwnHost::MAX_TEMPO);
    is_sound_changed = true;
    saveLayout();
  }

  void askTempo() {
    auto read = [](const std::string& AText, float* ATempo) {
      return SMIE_ParseFloat(SMIE_Config::trim(AText),ATempo) && (*ATempo >= SMIE_OwnHost::MIN_TEMPO) && (*ATempo <= SMIE_OwnHost::MAX_TEMPO);
    };
    Ask question;
    question.title = "Tempo";
    question.text = SMIE_FloatToText(own_host->tempo);
    question.about = [this](const std::string&) -> std::string {
      if (own_host->getTempo() != own_host->tempo) return "another program in JACK decides now: " + SMIE_FloatToText(own_host->getTempo()) + " bpm. this is for when it doesn't";
      return "beats per minute, from 10 to 999";
    };
    question.button = [read](const std::string& AText) -> std::string { float tempo; return read(AText,&tempo) ? "Set" : ""; };
    question.done = [this,read](const std::string& AText) { float tempo = 120.0f; if (read(AText,&tempo)) setTempo(tempo); };
    askText(question);
  }

  //----------

  // "one, two"

  static std::set<std::string> readNames(const std::string& AText) {
    std::set<std::string> names;
    std::stringstream all(AText);
    for (std::string name; std::getline(all,name,','); ) if (!SMIE_Config::trim(name).empty()) names.insert(SMIE_Config::trim(name));
    return names;
  }

  static std::string joinNames(const std::set<std::string>& ANames) {
    std::string text;
    for (const std::string& name : ANames) text += (text.empty() ? "" : ", ") + name;
    return text;
  }

  //----------

  void saveLayout() {
    if (MStatePath.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(MStatePath).parent_path(),ec);
    std::string text = "# changes made in the window. delete this file to go back to the config\n[app]\n";
    text += "scale = " + SMIE_FloatToText((float)scale) + "\n";
    if (theme != document.getFolders().getTheme()) text += "theme = " + SMIE_Quote(theme) + "\n";
    if (sound_folder != "~/") text += "sounds = " + SMIE_Quote(sound_folder) + "\n";
    if (picture_folder != "~/") text += "pictures = " + SMIE_Quote(picture_folder) + "\n";
    if (!graph_folder.empty()) text += "graphs = " + SMIE_Quote(graph_folder) + "\n";
    if (!can_listen) text += "listen = 0\n";
    if (knob_size != 1) text += "knobs = " + std::to_string(knob_size) + "\n";
    if (!open_groups.empty()) text += "groups = " + SMIE_Quote(joinNames(open_groups)) + "\n";
    if (joinNames(closed_folders) != SMIE_CLOSED_FOLDERS) text += "closed = " + SMIE_Quote(joinNames(closed_folders)) + "\n";
    if (about_height[0] != SMIE_ABOUT_HEIGHT) text += "about = " + SMIE_FloatToText((float)about_height[0]) + "\n";
    if (about_height[1] != SMIE_ABOUT_HEIGHT_PICTURE) text += "about_picture = " + SMIE_FloatToText((float)about_height[1]) + "\n";
    if (about_closed) text += "about_closed = 1\n";
    text += "original = " + MOriginal + "\n";
    if (is_sound_changed) {
      own_host->sound["tempo"] = SMIE_FloatToText(own_host->tempo);
      own_host->sound["transport"] = own_host->follow_jack ? "jack" : "own";
      text += "[sound]\nsettings = " + getSoundSettings() + "\n";
      for (const auto& item : own_host->sound) text += item.first + " = " + SMIE_Quote(item.second) + "\n";
    }
    SMIE_WriteFile(MStatePath,text + layout.toText() + layout.placesToText() + floatsToText() + actions.changesToText());
  }

  //----------

  void resetLayout() {
    scale = MConfig.getFloat("app","scale",1.0f);
    about_height[0] = SMIE_ABOUT_HEIGHT;
    about_height[1] = SMIE_ABOUT_HEIGHT_PICTURE;
    about_closed = false;
    loadLayout(MConfig);
    saveLayout();
  }

  //----------

  // ~/.local/state/smie, or empty

  static std::string getStateDirectory() {
    const char* state = getenv("XDG_STATE_HOME");
    if (state && state[0]) return std::string(state) + "/smie";
    const char* home = getenv("HOME");
    return (home && home[0]) ? std::string(home) + "/.local/state/smie" : "";
  }

//------------------------------
private:
//------------------------------

  bool redirect(const std::string& AId, std::function<void()>* ARun);

  //----------

  void openInMain(const std::string& AId) {
    if (!layout.openPanel(AId)) {
      SMIE_LayoutNode* largest = nullptr;
      for (SMIE_LayoutNode* tabs : layout.getTabs()) {
        if (tabs->is_kept) { largest = tabs; break; }
        if (!largest || (tabs->box.w * tabs->box.h > largest->box.w * largest->box.h)) largest = tabs;
      }
      layout.dock(AId,largest,SMIE_DOCK_TAB);
    }
    layout.showPanel(AId);
  }

  void removeEmptyFloats() {
    for (size_t i=floats.size(); i-- > 0; ) if (floats[i]->layout.getPanels().empty()) floats.erase(floats.begin() + i);
  }

  //----------

  // one line for each window, with x, y, width and height, and then a layout for each of them

  std::string floatsToText() const {
    if (floats.empty()) return "";
    std::string places = "[windows]\n";
    std::string layouts;
    for (size_t i=0; i<floats.size(); i++) {
      const SMIE_Float& window = *floats[i];
      std::string number = std::to_string(i + 1);
      std::string place = std::isnan(window.x) ? "* *" : std::to_string((int)window.x) + " " + std::to_string((int)window.y);
      places += number + " = " + place + " " + std::to_string((int)window.w) + " " + std::to_string((int)window.h) + "\n";
      layouts += window.layout.toText("window." + number);
    }
    return places + layouts;
  }

  SMIE_Strings loadFloats(const SMIE_Config& AConfig, const SMIE_Strings& AIds, SMIE_Strings* AUsed) {
    SMIE_Strings errors;
    floats.clear();
    for (const SMIE_ConfigItem& item : AConfig.getSection("windows")) {
      SMIE_Strings words = SMIE_Config::splitWords(item.value);
      float values[4] = { NAN, NAN, 0.0f, 0.0f };
      bool ok = (words.size() == 4);
      for (size_t i=0; ok && (i<4); i++) if ((i > 1) || (words[i] != "*")) ok = SMIE_ParseFloat(words[i],&values[i]);
      if (!ok || !(values[2] > 0.0f) || !(values[3] > 0.0f)) {
        errors.push_back(AConfig.error(item,"expected: number = x y width height. x and y can be *"));
        continue;
      }
      SMIE_FloatPtr window = std::make_shared<SMIE_Float>();
      window->x = std::isnan(values[1]) ? NAN : values[0];
      window->y = std::isnan(values[0]) ? NAN : values[1];
      window->w = limit(values[2],100,16000);
      window->h = limit(values[3],60,16000);
      SMIE_Strings more = window->layout.load(AConfig,AIds,"window." + item.key,AUsed);
      errors.insert(errors.end(),more.begin(),more.end());
      if (window->layout.getPanels().empty()) continue;
      floats.push_back(window);
    }
    return errors;
  }

  //----------

  void setup() {
    name        = MConfig.get("app","name",name);
    id          = MConfig.get("app","id",id);
    width       = (int)limit(MConfig.getFloat("app","width",width),200,8000);
    height      = (int)limit(MConfig.getFloat("app","height",height),150,8000);
    show_menu   = MConfig.getBool("app","menu",show_menu);
    std::string which = MConfig.get("app","menu");
    if (show_menu && (which != "yes") && (which != "true") && (which != "on") && (which != "1")) menus = SMIE_Config::splitWords(which);
    only_kind   = (MConfig.get("app","graphs") == "matching");
    show_status = MConfig.getBool("app","status",show_status);
    has_sound   = MConfig.getBool("app","sound",has_sound);
    show_tabs   = MConfig.getBool("app","tabs",show_tabs);
    toolbar     = SMIE_Config::splitWords(MConfig.get("app","toolbar"));
    scale       = limit(MConfig.getFloat("app","scale",1.0f),0.5f,3.0f);

    SMIE_Strings errors;
    const SMIE_ConfigItem* extensions = MConfig.find("app","extensions");
    for (const std::string& name : (extensions ? SMIE_Config::splitWords(extensions->value) : SMIE_GetExtensions())) {
      const SMIE_Extension* extension = SMIE_FindExtension(name);
      if (extension) extension->setup(this);
      else if (!SMIE_LoadExtension(this,name,&errors)) errors.push_back(MConfig.error(*extensions,"there is no extension called '" + name + "'"));
    }
    for (const std::function<void()>& run : after_setup) run();
    addViewActions();
    addSoundActions();
    actions.redirect = [this](const std::string& AId, std::function<void()>* ARun) { return redirect(AId,ARun); };

    SMIE_Strings more = actions.setShortcuts(MConfig);
    errors.insert(errors.end(),more.begin(),more.end());
    actions.keepOriginal();
    for (const std::string& item : toolbar) {
      if ((item != "|") && !actions.find(item)) errors.push_back(MConfig.error(*MConfig.find("app","toolbar"),"there is no action called '" + item + "'"));
    }
    more = loadLayout(MConfig);
    errors.insert(errors.end(),more.begin(),more.end());
    MOriginal = getHash(layout.toText() + floatsToText());

    document.new_kind = MConfig.get("app","type","effect");
    std::string start = MConfig.get("app","start");
    if (!start.empty()) document.open(start);
    else if (document.new_kind != "effect") document.newGraph();
    loadState();
    if (!has_sound) {                             // how many modules there are isn't interesting
      document.message = "";
      document.log.clear();
    }
    chooseFocus();
    for (const std::string& error : errors) document.fail(error);
  }

  //----------

  static float limit(float AValue, float AMin, float AMax) {
    return (AValue < AMin) ? AMin : (AValue > AMax) ? AMax : AValue;
  }

  //----------

  SMIE_Strings loadLayout(const SMIE_Config& AConfig) {
    SMIE_Strings ids;
    for (const PanelInfo& info : panels) ids.push_back(info.id);
    if (AConfig.find("layout","root")) {
      SMIE_Strings used;
      SMIE_Strings errors = layout.load(AConfig,ids,"layout",&used);
      SMIE_Strings more = loadFloats(AConfig,ids,&used);
      errors.insert(errors.end(),more.begin(),more.end());
      return errors;
    }

    // no layout: everything as tabs

    floats.clear();
    std::string text = "[layout]\nroot = tabs";
    for (const std::string& id : ids) text += " " + id;
    SMIE_Config simple;
    simple.parse("",text);
    return layout.load(simple,ids);
  }

  //----------

  // not used if the config has got another layout since then

  void loadState() {
    std::string directory = getStateDirectory();
    if (directory.empty() || id.empty()) return;
    MStatePath = directory + "/" + id + ".cfg";
    SMIE_Config state;
    if (!state.load(MStatePath).empty()) return;
    scale = limit(state.getFloat("app","scale",scale),0.5f,3.0f);
    theme = state.get("app","theme",theme);
    sound_folder = state.get("app","sounds",sound_folder);
    picture_folder = state.get("app","pictures",picture_folder);
    graph_folder = state.get("app","graphs",graph_folder);
    knob_size = (int)limit(state.getFloat("app","knobs",(float)knob_size),0.0f,9.0f);
    open_groups = readNames(state.get("app","groups"));
    closed_folders = readNames(state.get("app","closed",SMIE_CLOSED_FOLDERS));
    about_height[0] = limit(state.getFloat("app","about",SMIE_ABOUT_HEIGHT),20.0f,2000.0f);
    about_height[1] = limit(state.getFloat("app","about_picture",SMIE_ABOUT_HEIGHT_PICTURE),20.0f,2000.0f);
    about_closed = (state.getFloat("app","about_closed",0.0f) != 0.0f);
    can_listen = (state.getFloat("app","listen",1.0f) != 0.0f);
    if (own_host && (state.get("sound","settings") == getSoundSettings())) {       // else the settings have changed since then
      for (auto& item : own_host->sound) item.second = state.get("sound",item.first,item.second);
      own_host->tempo = limit(state.getFloat("sound","tempo",own_host->tempo),SMIE_OwnHost::MIN_TEMPO,SMIE_OwnHost::MAX_TEMPO);
      own_host->follow_jack = (own_host->sound["transport"] == "jack");
      is_sound_changed = true;
    }
    actions.setShortcuts(state);                  // an action that isn't there any more, is no problem
    if (state.get("app","original") == MOriginal) loadLayout(state);
  }

  //----------

  static std::string getHash(const std::string& AText) {    // fnv-1a
    uint64_t result = 14695981039346656037ull;
    for (char c : AText) result = (result ^ (unsigned char)c) * 1099511628211ull;
    return std::to_string(result);
  }

  //----------

  std::string getSoundSettings() const {
    std::string text;
    for (const auto& item : document.getFolders().getSound()) text += item.second + "\n";
    return getHash(text);
  }

  void addKnobActions();                          // in smie_app_knobs.h

  // in a plugin the daw has all of this

  void addSoundActions() {
    if (!own_host || !has_sound) return;
    actions.add({ "song.play",   "Play",        "Sound", "Space", [this]() { own_host->want = own_host->is_playing ? SMIE_OwnHost::STOP : SMIE_OwnHost::PLAY; }, nullptr, [this]() { return (bool)own_host->is_playing; } });
    actions.add({ "song.tempo",  "Tempo...",    "Sound", "",      [this]() { askTempo(); } });
    actions.add({ "song.follow", "Follow JACK", "Sound", "",
      [this]() { own_host->follow_jack = !own_host->follow_jack; is_sound_changed = true; saveLayout(); },
      nullptr,
      [this]() { return (bool)own_host->follow_jack; }
    });
    actions.add({ "sound.out",     "Sound out...", "Sound", "", [this]() { openPlaces("out"); }, nullptr, nullptr, true });
    actions.add({ "sound.in",      "Sound in...",  "Sound", "", [this]() { openPlaces("in"); } });
    actions.add({ "sound.midi_in", "MIDI in...",   "Sound", "", [this]() { openPlaces("midi_in"); } });
    actions.add({ "sound.midi_out","MIDI out...",  "Sound", "", [this]() { openPlaces("midi_out"); } });
    addKnobActions();
  }

  //----------

  void addViewActions() {
    for (const PanelInfo& info : panels) {
      std::string id = info.id;
      actions.add({ "view." + id, info.title, "View", "",
        [this,id]() { if (isPanelVisible(id)) closePanel(id); else showPanel(id); },
        nullptr,
        [this,id]() { return isPanelVisible(id); },
        false, false, (id == "front") ? "" : "show or hide this panel"
      });
    }
    actions.add({ "view.larger",  "Larger",       "View", "Ctrl+Plus",  [this]() { setScale(scale * 1.1); }, nullptr, nullptr, true });
    actions.add({ "view.smaller", "Smaller",      "View", "Ctrl+Minus", [this]() { setScale(scale / 1.1); } });
    actions.add({ "view.theme",   "Colors",       "View", "",           [this]() { openThemes(theme,[this](const std::string& AName) { setTheme(AName); }); } });
    actions.add({ "view.reset",   "Reset layout", "View", "",           [this]() { resetLayout(); } });
    actions.add({ "view.window",  "Own window",   "View", "",
      [this]() {
        std::string id = getFocusId();
        if (findFloat(id)) attachPanel(id);
        else detachPanel(id);
      },
      [this]() { return !getFocusId().empty(); },
      [this]() { return findFloat(getFocusId()) != nullptr; }
    });
  }

};

//----------------------------------------------------------------------
#endif
