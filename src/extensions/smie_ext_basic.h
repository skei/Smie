#ifndef smie_ext_basic_included
#define smie_ext_basic_included
//----------------------------------------------------------------------

// the small extensions: files, edit, export and log

#include "app/smie_front_preview.h"
#include "app/smie_panel.h"
#include "extensions/smie_ext_browser.h"

//----------------------------------------------------------------------

class SMIE_FilesPanel
: public SMIE_BrowserPanel {

private:

  SMIE_Previews         MPreviews;
  SMIE_FrontPreview     MFront;
  const SMIE_Preview*   MShownNow   = nullptr;  // from getPictureHeight to drawPicture

public:

  SMIE_FilesPanel(SMIE_App* AApp)
  : SMIE_BrowserPanel(AApp)
  , MFront(AApp) {
  }

  bool isMoving() override { return MPreviews.isNew() || SMIE_BrowserPanel::isMoving(); }

  void timer() override {
    SMIE_BrowserPanel::timer();
    MFront.timer();
  }

//------------------------------
private: // under the list: the front
//------------------------------

  bool hasPictures() override { return true; }
  const char* getPictureAdvice() override { return "point at a graph"; }
  const char* getPictureTitle() override { return "the front"; }

  double getPictureHeight(const SMIE_BrowserItem& AItem, double AWidth, double AHeight) override {
    MShownNow = MPreviews.getGraph(MDocument,AItem.graph);
    if (!MShownNow || MShownNow->front.items.empty()) { MShownNow = nullptr; return 0.0; }
    const SMIE_Front& front = MShownNow->front;
    double zoom = fmin(AWidth / front.width,MApp->scale);
    return fmin(front.height * zoom,fmax(AHeight - S(6),S(60))) + S(6);
  }

  void drawPicture(const SMIE_BrowserItem& AItem, SAT_Rect ARect) override {
    if (MShownNow) MFront.draw(MPainter,SAT_Rect(ARect.x,ARect.y + S(3),ARect.w,ARect.h - S(6)),*MShownNow);
  }

  std::function<void()> getPictureClick(const SMIE_BrowserItem& AItem, std::string* AHint) override {
    *AHint = "Click to open " + AItem.title;
    return AItem.use;
  }

//------------------------------
public:
//------------------------------

  std::set<std::string>* getClosed() override { return &MApp->closed_folders; }

  void readItems(SMIE_BrowserItems* AItems) override {
    SMIE_Strings graphs = MApp->listGraphs();
    int open = MDocument->findOpen(graphs);
    for (const std::string& path : graphs) {
      SMIE_BrowserItem item;
      item.title = path.substr(path.rfind('/') + 1);
      item.graph = path;
      item.group = path.substr(0,path.rfind('/'));                // like examples/effects
      item.text  = MDocument->getGraphInfo(path).about;
      item.is_open = (open >= 0) && (graphs[open] == path);
      if (path.compare(0,7,"graphs/") == 0) item.own = MDocument->getFolders().find("graphs",path.substr(7) + ".graph");
      if (!item.own.empty()) item.place = "graphs";
      item.use   = [this,path]() { MDocument->open(path); };
      AItems->push_back(item);
    }
  }

};

//----------

// what a new graph begins with. and your own, in templates/

inline void SMIE_OpenNewMenu(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  SMIE_MenuItems items;
  auto add = [&items](const std::string& ATitle, const std::string& AAbout, std::function<void()> ARun) {
    SMIE_MenuItem item;
    item.title = ATitle;
    item.about = AAbout;
    item.run = ARun;
    items.push_back(item);
  };
  add("New effect","changes the sound that comes in",[document]() { document->newGraph("effect"); });
  add("New instrument","plays notes",[document]() { document->newGraph("instrument"); });
  add("New note effect","changes notes, or makes them, for the instrument after it",[document]() { document->newGraph("notes"); });
  add("New, empty","nothing, not even sound in and out",[document]() { document->newGraph("empty"); });
  bool first = true;
  for (const std::string& name : document->listTemplates()) {
    add(name,"a copy of templates/" + name + ".graph",[document,name]() { document->openTemplate(name); });
    items.back().line = first;
    first = false;
  }
  AApp->openPopup(AApp->mouse_x,AApp->mouse_y,items);
}

//----------

// a graph in any folder. begins where the last one was

inline void SMIE_AskOpen(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  std::string own = document->getFolders().get("graphs");
  std::shared_ptr<SMIE_FileList> files = std::make_shared<SMIE_FileList>(".graph",own);
  std::error_code ec;
  SMIE_App::Ask ask;
  ask.title  = "Open a graph";
  ask.text   = AApp->graph_folder;
  if (ask.text.empty() || !std::filesystem::is_directory(files->getPath(ask.text),ec)) ask.text = std::filesystem::is_directory(own,ec) ? SMIE_Folders::shorten(own) + "/" : "~/";
  ask.files  = files;
  ask.folder = &AApp->graph_folder;
  std::shared_ptr<SMIE_Strings> last = std::make_shared<SMIE_Strings>(3);         // the path, what is wrong with it, and what it is about
  auto look = [files,last](const std::string& AText) {                            // the box is drawn often, so the file is only read once
    std::string path = files->getPath(AText);
    std::error_code error;
    if (path == (*last)[0]) return;
    (*last)[0] = path;
    (*last)[1] = "nothing";
    (*last)[2] = "";
    if (std::filesystem::is_regular_file(path,error)) (*last)[2] = SMIE_Document::readFileAbout(path,&(*last)[1]);
  };
  ask.about = [files,last,look](const std::string& AText) -> std::string {
    look(AText);
    if ((*last)[1].empty()) return !(*last)[2].empty() ? (*last)[2] : SMIE_Folders::shorten((*last)[0]);
    if ((*last)[1] != "nothing") return (*last)[1];
    int count = files->countFiles();
    return (count == 0) ? "no .graph files here" : std::to_string(count) + ((count == 1) ? " .graph file here" : " .graph files here");
  };
  ask.button = [last,look](const std::string& AText) -> std::string { look(AText); return (*last)[1].empty() ? "Open" : ""; };
  ask.done = [document,files](const std::string& AText) {
    std::string path = files->getPath(AText);
    if (document->openFile(path) && !document->is_error) document->say("opened " + SMIE_Folders::shorten(path));
  };
  AApp->askText(ask);
  AApp->typing.edit.setCursor(ask.text.size(),false);
}

//----------

// asks for the new name, and tells which file it will be. a folder can be written before the name, or chosen in the list.
// a file in the list is written over, and then this plugin gets the name of that one

inline void SMIE_AskSaveAs(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  std::shared_ptr<SMIE_FileList> files = std::make_shared<SMIE_FileList>(".graph",document->getFolders().get("graphs"),true);
  auto getName = [files](const std::string& AText) {
    std::string name = SMIE_Config::trim(AText.substr(AText.rfind('/') + 1));
    return files->isFile(name) ? name.substr(0,name.size() - 6) : name;
  };
  auto getPath = [files,getName](const std::string& AText) {
    std::error_code ec;
    std::string path = files->getPath(SMIE_Config::trim(AText));
    if (files->isFile(path) && std::filesystem::exists(path,ec)) return path;
    return files->getPath(AText.substr(0,AText.rfind('/') + 1)) + "/" + SMIE_CodeGenerator::makePrefix(getName(AText)) + ".graph";
  };
  auto clean = [](const std::string& APath) { return std::filesystem::path(APath).lexically_normal().string(); };
  auto exists = [getPath](const std::string& AText) { std::error_code ec; return std::filesystem::exists(getPath(AText),ec); };
  SMIE_App::Ask ask;
  std::string folder = document->getOtherFolder(), name = document->graph.info.name;
  for (char& c : name) if (c == '/') c = ' ';                 // it isn't a folder
  ask.title = "Save as: the name of the new plugin";
  ask.text  = folder + name;
  ask.files = files;
  ask.about = [getName,getPath,clean,exists](const std::string& AText) -> std::string {
    if (getName(AText).empty()) return "write a name";
    return SMIE_Folders::shorten(clean(getPath(AText))) + (exists(AText) ? " is already there" : "");
  };
  ask.button = [getName,exists](const std::string& AText) -> std::string { return getName(AText).empty() ? "" : exists(AText) ? "Write over it" : "Save"; };
  ask.done = [AApp,document,files,getName,getPath,clean](const std::string& AText) {
    std::string path = clean(getPath(AText)), plugin = getName(AText), text;
    SMIE_Graph old;
    if (files->isFile(AText) && SMIE_ReadFile(path,&text) && old.parse(path,text).empty()) plugin = old.info.name;
    document->saveAs(plugin,path);
    if (document->is_error || document->getOtherFolder().empty()) return;
    AApp->graph_folder = document->getOtherFolder();          // open from begins there
    AApp->saveLayout();
  };
  AApp->askText(ask);
  AApp->typing.edit.setCursor(folder.size(),false);
  AApp->typing.edit.setCursor(ask.text.size(),true);          // so a new name replaces the old one, and not the folder
}

//----------

inline void SMIE_SetupFiles(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  AApp->addPanel("files","Files",new SMIE_FilesPanel(AApp));
  AApp->actions.add({ "file.new",  "New",  "File", "Ctrl+N", [AApp]() { SMIE_OpenNewMenu(AApp); } });
  AApp->actions.add({ "file.open", "Open", "File", "Ctrl+O", [AApp]() { AApp->showPanel("files"); } });
  AApp->actions.add({ "file.open_from", "Open from", "File", "Ctrl+Shift+O", [AApp]() { SMIE_AskOpen(AApp); } });
  AApp->actions.add({ "file.save", "Save", "File", "Ctrl+S", [document]() { document->save(); } });
  AApp->actions.add({ "file.save_as", "Save as", "File", "", [AApp]() { SMIE_AskSaveAs(AApp); } });
}

//----------

inline void SMIE_SetupEdit(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  AApp->actions.add({ "edit.undo", "Undo", "Edit", "Ctrl+Z", [document]() { document->undo(); }, [document]() { return document->canUndo(); } });
  AApp->actions.add({ "edit.redo", "Redo", "Edit", "Ctrl+Y", [document]() { document->redo(); }, [document]() { return document->canRedo(); } });
  AApp->actions.bind("Ctrl+Shift+Z","edit.redo");
}

//----------

inline void SMIE_SetupExport(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  AApp->actions.add({ "file.export_clap", "Export CLAP", "File", "Ctrl+E",
    [document]() { document->startExport(); },
    [document]() { return !document->isExporting(); }, nullptr, true
  });
  AApp->actions.add({ "file.export_vst3", "Export VST3", "File", "Ctrl+Shift+E",
    [document]() { document->startExport(true); },
    [document]() { return !document->isExporting(); }
  });
}

//----------------------------------------------------------------------

// the last messages, newest at the bottom

class SMIE_LogPanel
: public SMIE_Panel {

private:

  size_t MCount = 0;

public:

  SMIE_LogPanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

  void draw() override {
    SAT_Rect rect = getRect();
    MContentHeight = MDocument->log.size() * S(17) + S(12);
    if (MCount != MDocument->log.size()) MScroll = MContentHeight;    // something new
    MCount = MDocument->log.size();
    double y = beginScroll() + S(6);
    for (const auto& line : MDocument->log) {
      if ((y > rect.y - S(17)) && (y < rect.y + rect.h)) {
        drawText(SAT_Rect(rect.x + S(10),y,rect.w - S(20),S(17)),line.first,line.second ? SMIE_ColorError : SMIE_ColorDim);
        std::function<void()> place = line.second ? MApp->findPlace(line.first) : nullptr;
        if (place) addArea(SAT_Rect(rect.x,y,rect.w,S(17)),place);
      }
      y += S(17);
    }
  }

};

//----------

inline void SMIE_SetupLog(SMIE_App* AApp) {
  AApp->addPanel("log","Messages",new SMIE_LogPanel(AApp));
}

//----------------------------------------------------------------------
#endif
