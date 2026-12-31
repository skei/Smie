#ifndef smie_ext_text_included
#define smie_ext_text_included
//----------------------------------------------------------------------

/*
  extension "text": an editor for modules, configs, and other small text files.

  text that isn't saved is also written to ~/.local/state/smie/unsaved/ now and then, because
  modules can crash the program. it comes back when the file is opened again
*/

#include "app/smie_text_panel.h"

#define SMIE_TEXT_LIMIT (4 * 1024 * 1024)

//----------------------------------------------------------------------

class SMIE_EditorPanel
: public SMIE_TextPanel {

private:

  struct File {
    SMIE_TextBuffer                 buffer;
    std::string                     path          = "";     // empty = it has never been saved
    std::string                     title         = "";
    std::string                     directory     = "";     // for a new module: it is saved here, with the name in the text
    std::filesystem::file_time_type time          = {};     // of the file, when we read or wrote it
    std::string                     warned        = "";     // this file exists. saving there again writes over it
    bool                            has_conflict  = false;  // another program has changed it too
    bool                            windows_lines = false;  // \r\n
    uint32_t                        want_close    = 0;      // the version that closing again would lose
    double                          scroll_x      = 0.0;
    double                          scroll_y      = 0.0;
    uint32_t                        backup        = 0;      // the version that was written
  };

  enum Bar { NOTHING, FIND, SAVE_AS };

  std::vector<std::shared_ptr<File>>  MFiles      = {};
  File*                               MFile       = nullptr;    // the one that is shown
  Bar                                 MBar        = NOTHING;
  std::string                         MFind       = "";
  uint32_t                            MNumChecks  = 0;

  struct FileTab {
    SAT_Rect  rect;
    SAT_Rect  close;                  // the x, if it is shown
    File*     file;
  };

  std::vector<FileTab>                MFileTabs   = {};         // where they were drawn last time
  File*                               MDragFile   = nullptr;    // its tab is held with the mouse
  double                              MDragFrom   = 0.0;        // where the mouse was then
  double                              MDragGrab   = 0.0;        // from the left side of the tab
  bool                                MDragMoved  = false;

public:

  SMIE_EditorPanel(SMIE_App* AApp)
  : SMIE_TextPanel(AApp) {
    tellUnsaved();
  }

  ~SMIE_EditorPanel() override {
    writeBackups();
  }

//------------------------------
public: // files
//------------------------------

  // ALine: from 1, or 0 to stay where we were

  bool openText(const std::string& APath, int ALine) {
    std::error_code ec;
    std::string path = std::filesystem::absolute(APath,ec).lexically_normal().string();
    File* file = findFile(path);
    if (!file) {
      std::shared_ptr<File> fresh = std::make_shared<File>();
      std::string text;
      if (!readText(path,&text,fresh.get())) return false;
      fresh->path = path;
      fresh->title = std::filesystem::path(path).filename().string();
      fresh->buffer.setText(text);
      MFiles.push_back(fresh);
      file = fresh.get();
      restoreBackup(file);
      MNumChecks = MDocument->num_checks - 1;       // look for errors in this one too
    }
    show(file);
    if (ALine > 0) {
      file->buffer.setCursor(file->buffer.findPos(ALine - 1,0),false);
      file->buffer.moveKey("Home",false,false,1);
      MShowCursor = true;
    }
    return true;
  }

  //----------

  // the file is in another folder now. what isn't saved is still here

  void textMoved(const std::string& AFrom, const std::string& ATo) {
    for (const std::shared_ptr<File>& file : MFiles) {
      if (file->path != AFrom) continue;
      removeBackup(file.get());                     // its name has the folder in it. the next one is written soon
      file->path = ATo;
    }
  }

  //----------

  // a new text that is not a file yet. ASelect: this word is marked, so it can be typed over.
  // ADirectory: where to put it, if it is a module

  void newText(const std::string& ATitle, const std::string& AText, const std::string& ADirectory, const std::string& ASelect) {
    std::shared_ptr<File> fresh = std::make_shared<File>();
    fresh->title = ATitle;
    fresh->directory = ADirectory;
    fresh->buffer.setText(AText);
    size_t pos = AText.find(ASelect);
    if (!ASelect.empty() && (pos != std::string::npos)) fresh->buffer.select(pos,pos + ASelect.size());
    bool is_first = true;
    for (const std::shared_ptr<File>& file : MFiles) if (file->path.empty() && (file->title == ATitle)) is_first = false;
    MFiles.push_back(fresh);
    if (is_first) restoreBackup(fresh.get());
    show(fresh.get());
  }

  //----------

  void save() {
    if (!MFile) return;
    std::string path = MFile->path;
    if (path.empty()) {
      if (MFile->directory.empty()) { askPath(); return; }
      std::string name = findModuleName(MFile->buffer.getText());
      if (!SMIE_IsName(name)) { MDocument->fail("write a name after 'module' first. it is the name of the file too"); return; }
      path = MFile->directory + "/" + name + ".mod";
    }
    else if (isIncluded(path)) {                            // one that comes with smie: yours is saved in your folder
      std::string folder = MDocument->getFolders().get(MDocument->getFolders().findKind(path));
      std::string name = MFile->title;
      saveTo(folder + "/" + name);
      if (!MDocument->is_error) MDocument->say("saved your own " + name + " in " + SMIE_Folders::shorten(folder));
      return;
    }
    saveTo(path);
  }

  //----------

  bool isIncluded(const std::string& APath) const {
    std::string kind = MDocument->getFolders().findKind(APath);
    return !kind.empty() && (MDocument->getFolders().findPlace(kind,APath,true) == 1);
  }

  //----------

  void askPath() {
    if (!MFile) return;
    MBar = SAVE_AS;
    std::string path = MFile->path.empty() ? getDirectory() + "/" : MFile->path;
    startTyping(getTypingName("bar"),path,[this](const std::string& APath) {
      MBar = NOTHING;
      if (!MApp->typing_enter || !MFile || APath.empty()) return;
      std::string path = APath;
      const char* home = getenv("HOME");
      if (home && (path.compare(0,2,"~/") == 0)) path = home + path.substr(1);
      if (path[0] != '/') path = getDirectory() + "/" + path;
      saveTo(std::filesystem::path(path).lexically_normal().string());
    });
    MApp->typing.edit.setMaxSize(1000);
    MApp->typing.edit.setCursor(path.size(),false);
  }

  //----------

  // a menu with the files in a directory

  void browse(const std::string& ADirectory, double AXpos, double AYpos) {
    std::vector<std::string> directories, files;
    std::error_code ec;
    std::filesystem::directory_iterator it(ADirectory,ec);
    if (ec) { MDocument->fail(ADirectory + ": can't read directory"); return; }
    for (; it != std::filesystem::directory_iterator(); it.increment(ec)) {
      std::string name = it->path().filename().string();
      if (name[0] == '.') continue;
      std::error_code type_error;
      if (it->is_directory(type_error)) directories.push_back(name);
      else if (it->is_regular_file(type_error)) files.push_back(name);
    }
    std::sort(directories.begin(),directories.end());
    std::sort(files.begin(),files.end());
    std::string base = (ADirectory == "/") ? "" : ADirectory;
    SMIE_MenuItems items;
    auto add = [&](const std::string& ATitle, std::function<void()> ARun) {
      SMIE_MenuItem item;
      item.title = ATitle;
      item.run = ARun;
      item.enabled = (ARun != nullptr);
      items.push_back(item);
    };
    add(ADirectory,nullptr);
    std::string parent = std::filesystem::path(ADirectory).parent_path().string();
    if (parent != ADirectory) add("..",[=]() { browse(parent,AXpos,AYpos); });
    for (const std::string& name : directories) add(name + "/",[=]() { browse(base + "/" + name,AXpos,AYpos); });
    for (const std::string& name : files) add(name,[=]() { openText(base + "/" + name,0); });
    if (items.size() > 1) items[1].line = true;
    MApp->openPopup(AXpos,AYpos,items);
  }

  std::string getDirectory() const {
    if (MFile && !MFile->path.empty()) return std::filesystem::path(MFile->path).parent_path().string();
    std::error_code ec;
    std::string current = std::filesystem::current_path(ec).string();
    if (!MApp->findPanel("graph") && !ec) return current;
    return MDocument->getHome();
  }

  //----------

  void close() {
    if (MFile) closeFile(MFile);
  }

  // the one that was shown is still shown, if it was another one

  void closeFile(File* AFile) {
    File* shown = MFile;
    if (AFile != MFile) show(AFile);
    if (closeShown() && (shown != AFile)) show(shown);
  }

  // false: it isn't saved, and has said so

  bool closeShown() {
    if (MFile->buffer.isModified() && (MFile->want_close != MFile->buffer.getVersion())) {
      MFile->want_close = MFile->buffer.getVersion();
      MDocument->fail(MFile->title + " is not saved. close it again to lose the changes");
      return false;
    }
    MDocument->say("closed " + MFile->title);
    removeBackup(MFile);
    size_t index = 0;
    while (MFiles[index].get() != MFile) index++;
    MFileTabs.clear();
    MDragFile = nullptr;
    MFile = nullptr;                              // show() must not remember anything about this one
    MBuffer = nullptr;
    MFiles.erase(MFiles.begin() + index);
    if (index >= MFiles.size()) index = MFiles.size() - 1;
    if (!MFiles.empty()) show(MFiles[index].get());
    return true;
  }

  //----------

  void startFind() {
    if (!MBuffer) return;
    std::string marked = MBuffer->getSelected();
    if (!marked.empty() && (marked.size() < 60) && (marked.find('\n') == std::string::npos)) MFind = marked;
    MBar = FIND;
    startTyping(getTypingName("bar"),MFind,[this](const std::string& AText) {
      MFind = AText;
      MBar = NOTHING;
      if (!MApp->typing_enter) return;
      if (MFind.empty()) return;
      findNext(false);
      startFind();                                // so enter again finds the next one
    });
  }

  void findNext(bool ABackwards) {
    if (!MBuffer) return;
    if (MFind.empty()) { startFind(); return; }
    if (MBuffer->find(MFind,ABackwards)) MShowCursor = true;
    else MDocument->fail("there is no '" + MFind + "' here");
  }

  bool hasFile() const { return MFile != nullptr; }

//------------------------------
public: // panel
//------------------------------

  std::string getTitle() override {
    return MFile ? MFile->title + (MFile->buffer.isModified() ? " *" : "") : "Editor";
  }

  //----------

  void draw() override {
    if (MNumChecks != MDocument->num_checks) updateMarks();
    SAT_Rect rect = getRect();
    fill(rect,SMIE_ColorPanel);
    MFileTabs.clear();
    if (MFiles.size() > 1) drawFiles(takeTop(&rect,24));
    if ((MBar != NOTHING) && !isTypingHere()) MBar = NOTHING;     // escape
    if (MBar != NOTHING) {
      SAT_Rect bar = takeTop(&rect,28);
      drawText(SAT_Rect(bar.x + S(10),bar.y,S(60),bar.h),(MBar == FIND) ? "Find" : "Save as",SMIE_ColorDim);
      drawTyping(SAT_Rect(bar.x + S(62),bar.y + S(3),bar.w - S(70),S(22)));
    }
    if (MFile) { drawBuffer(rect); return; }
    MTextArea = SAT_Rect(0,0,0,0);
    fill(rect,SMIE_ColorBack);
    double x = rect.x + S(20);
    double y = rect.y + S(20);
    drawText(SAT_Rect(x,y,rect.w - S(30),S(16)),"no file is open",SMIE_ColorDim);
    for (const SMIE_MenuItem& item : MApp->makeItems({ "module.new", "module.edit", "text.new", "text.open" })) {
      y += S(28);
      if (item.enabled) drawButton(SAT_Rect(x,y,S(150),S(22)),item.title,item.run);
    }
  }

  //----------

  bool getAction(const std::string& AId, std::function<void()>* ARun) override {
    if (MFile && (AId == "file.save")) {
      *ARun = [this]() { save(); };
      return true;
    }
    return SMIE_TextPanel::getAction(AId,ARun);
  }

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    for (const FileTab& tab : MFileTabs) if (isHover(tab.rect)) { clickTab(tab,AButton); return; }
    SMIE_TextPanel::mouseClick(AButton,AState);
  }

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    if (MDragFile && (fabs(MMouse.x - MDragFrom) > S(4))) MDragMoved = true;        // drawFiles does the rest
    if (!MDragFile) SMIE_TextPanel::mouseMove(ADeltaX,ADeltaY,AState);
  }

  void mouseRelease(uint32_t AButton) override {
    MDragFile = nullptr;
    MDragMoved = false;
    SMIE_TextPanel::mouseRelease(AButton);
  }

  //----------

  // once a second. has another program changed a file?

  void timer() override {
    for (const std::shared_ptr<File>& file : MFiles) {
      if (file->path.empty()) continue;
      std::error_code ec;
      std::filesystem::file_time_type time = std::filesystem::last_write_time(file->path,ec);
      if (ec || (time == file->time)) continue;
      std::string text;
      if (file->buffer.isModified()) {
        file->time = time;
        file->has_conflict = true;
        MDocument->fail(file->title + " was changed by another program. your changes are still here");
        continue;
      }
      if (!readText(file->path,&text,file.get())) { file->time = time; continue; }
      file->buffer.replaceAll(text);
      file->buffer.setSaved();
      if (!MDocument->is_error) MDocument->say(file->title + " was changed by another program, and read again");
    }
    writeBackups();
  }

//------------------------------
private: // files
//------------------------------

  SAT_Rect takeTop(SAT_Rect* ARect, double AHeight) {
    SAT_Rect result = SAT_Rect(ARect->x,ARect->y,ARect->w,S(AHeight));
    ARect->y += result.h;
    ARect->h = fmax(ARect->h - result.h,0.0);
    return result;
  }

  // the tab that is dragged follows the mouse, and the others make room for it

  void drawFiles(SAT_Rect ARect) {
    double left = ARect.x + S(6);
    double most = (ARect.w - S(12)) / MFiles.size();
    auto getName = [](const File* AFile) { return AFile->title + (AFile->buffer.isModified() ? " *" : ""); };
    auto getWidth = [&](const File* AFile) { return fmin(textWidth(getName(AFile),S(12)) + S(34),most); };
    double drag_x = MMouse.x - MDragGrab;
    if (MDragMoved) moveFile(MDragFile,drag_x - left,getWidth);
    double x = left;
    SAT_Rect held = {};
    for (const std::shared_ptr<File>& shared : MFiles) {
      File* file = shared.get();
      double width = getWidth(file);
      SAT_Rect rect = SAT_Rect(x,ARect.y + S(2),width - S(3),S(20));
      if (MDragMoved && (file == MDragFile)) held = SAT_Rect(fmin(fmax(drag_x,left),ARect.x + ARect.w - rect.w),rect.y,rect.w,rect.h);
      else drawFile(rect,file,getName(file));
      x += width;
    }
    if (held.w > 0.0) drawFile(held,MDragFile,getName(MDragFile));
  }

  void drawFile(SAT_Rect ARect, File* AFile, const std::string& AName) {
    bool hover = isHover(ARect) && !MDragMoved;
    fill(ARect,hover ? SMIE_ColorHover : ((AFile == MFile) ? SMIE_ColorLine : SMIE_ColorButton),S(3));
    SAT_Rect name = SAT_Rect(ARect.x + S(8),ARect.y,ARect.w - S(16),ARect.h);
    SAT_Rect close = {};
    if (hover && (ARect.w > S(40))) {
      close = SAT_Rect(ARect.x + ARect.w - S(17),ARect.y + S(3),S(14),S(14));
      name.w = close.x - name.x;
      drawCross(close);
    }
    drawText(name,AName,SMIE_ColorText);
    hint(ARect,AFile->path.empty() ? "not saved yet" : SMIE_Folders::shorten(AFile->path));
    MFileTabs.push_back({ ARect, close, AFile });
  }

  //----------

  // AXpos: the left side of the tab. it goes past another one when it covers half of it

  void moveFile(File* AFile, double AXpos, const std::function<double(const File*)>& AWidth) {
    size_t from = 0, to = 0;
    double x = 0.0;
    for (size_t i=0; i<MFiles.size(); i++) {
      if (MFiles[i].get() == AFile) { from = i; continue; }
      double width = AWidth(MFiles[i].get());
      if (AXpos > x + width * 0.5) to++;
      x += width;
    }
    if (from == to) return;
    std::shared_ptr<File> file = MFiles[from];
    MFiles.erase(MFiles.begin() + from);
    MFiles.insert(MFiles.begin() + to,file);
  }

  //----------

  void clickTab(FileTab ATab, uint32_t AButton) {
    bool on_close = (ATab.close.w > 0.0) && isHover(ATab.close);
    if ((AButton == SAT_BUTTON_MIDDLE) || (on_close && (AButton == SAT_BUTTON_LEFT))) { closeFile(ATab.file); return; }
    if (AButton != SAT_BUTTON_LEFT) return;
    show(ATab.file);
    MDragFile = ATab.file;
    MDragFrom = MMouse.x;
    MDragGrab = MMouse.x - ATab.rect.x;
    MDragMoved = false;
  }

  //----------

  File* findFile(const std::string& APath) {
    for (const std::shared_ptr<File>& file : MFiles) {
      if (!file->path.empty() && SMIE_Document::isSameFile(file->path,APath)) return file.get();
    }
    return nullptr;
  }

  //----------

  void show(File* AFile) {
    if (MFile) {
      MFile->scroll_x = MScrollX;
      MFile->scroll_y = MScroll;
    }
    MFile = AFile;
    MBuffer = &AFile->buffer;
    MScrollX = AFile->scroll_x;
    MScroll = AFile->scroll_y;
    setLanguage(SMIE_Highlighter::findLanguage(AFile->directory.empty() ? AFile->path : "new.mod"));
  }

  //----------

  bool readText(const std::string& APath, std::string* AText, File* AFile) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(APath,ec)) { MDocument->fail(APath + ": can't read file"); return false; }
    if (std::filesystem::file_size(APath,ec) > SMIE_TEXT_LIMIT) { MDocument->fail(APath + " is too large for this editor"); return false; }
    AFile->time = std::filesystem::last_write_time(APath,ec);
    std::string text;
    if (!SMIE_ReadFile(APath,&text)) { MDocument->fail(APath + ": can't read file"); return false; }
    if (text.find('\0') != std::string::npos) { MDocument->fail(APath + " is not a text file"); return false; }
    AFile->windows_lines = (text.find("\r\n") != std::string::npos);
    AText->clear();
    for (size_t i=0; i<text.size(); i++) if (!AFile->windows_lines || (text[i] != '\r') || (text[i+1] != '\n')) *AText += text[i];
    return true;
  }

  //----------

  void saveTo(const std::string& APath) {
    std::error_code ec;
    if (!MFile->path.empty() && (APath == MFile->path)) timer();      // so we know if somebody else has changed it
    else if (std::filesystem::exists(APath,ec) && (MFile->warned != APath)) {
      MFile->warned = APath;
      if (MFile->directory.empty()) MDocument->fail(APath + " already exists. save there again to write over it");
      else MDocument->fail(std::filesystem::path(APath).filename().string() + " already exists. save again to write over it, or change the name after 'module'");
      return;
    }
    if (MFile->has_conflict && (APath == MFile->path)) {
      MFile->has_conflict = false;
      MDocument->fail(MFile->title + " was changed by another program too. save again to write over it");
      return;
    }
    std::string text = MFile->buffer.getText();
    if (MFile->windows_lines) {
      std::string lines;
      for (char c : text) lines += (c == '\n') ? std::string("\r\n") : std::string(1,c);
      text = lines;
    }
    std::filesystem::path path = APath;
    if ((path.parent_path() == MDocument->getFolders().get("modules")) || (path.parent_path() == MDocument->getFolders().get("units"))) std::filesystem::create_directories(path.parent_path(),ec);
    if (!SMIE_WriteFile(APath,text)) { MDocument->fail(APath + ": can't write file"); return; }
    removeBackup(MFile);
    MFile->path = APath;
    MFile->title = std::filesystem::path(APath).filename().string();
    MFile->directory = "";
    MFile->warned = "";
    MFile->has_conflict = false;
    MFile->time = std::filesystem::last_write_time(APath,ec);
    MFile->buffer.setSaved();
    setLanguage(SMIE_Highlighter::findLanguage(APath));
    if (!MDocument->getFolders().findKind(APath).empty()) MDocument->moduleSaved(APath);
    else MDocument->say("saved " + MFile->title);
  }

  //----------

  // the word after "module", or empty

  static std::string findModuleName(const std::string& AText) {
    std::stringstream stream(AText);
    std::string line;
    while (std::getline(stream,line)) {
      SMIE_Strings words = SMIE_Config::splitWords(line);
      if ((words.size() >= 2) && (words[0] == "module")) return words[1];
    }
    return "";
  }

  //----------

  void updateMarks() {
    MNumChecks = MDocument->num_checks;
    for (const std::shared_ptr<File>& file : MFiles) {
      file->buffer.marks.clear();
      if (file->path.empty()) continue;
      for (const SMIE_Problem& problem : MDocument->getProblems(file->path)) {
        size_t line = (problem.line > 0) ? problem.line - 1 : 0;
        if (line >= file->buffer.getNumLines()) line = file->buffer.getNumLines() - 1;
        file->buffer.marks.push_back({ line, problem.text });
      }
    }
  }

//------------------------------
private: // text that isn't saved
//------------------------------

  static std::string getBackupDirectory() {
    std::string state = SMIE_App::getStateDirectory();
    return state.empty() ? "" : state + "/unsaved";
  }

  // the name says which file it belongs to

  static std::string getBackupPath(const File* AFile) {
    std::string directory = getBackupDirectory();
    if (directory.empty()) return "";
    std::string name;
    for (char c : (AFile->path.empty() ? AFile->title : AFile->path)) {
      if (c == '%') name += "%25";
      else if (c == '/') name += "%2F";
      else name += c;
    }
    return (name.size() < 250) ? directory + "/" + name : "";
  }

  //----------

  void writeBackups() {
    for (const std::shared_ptr<File>& file : MFiles) {
      if (!file->buffer.isModified()) { if (file->backup) removeBackup(file.get()); continue; }
      if (file->backup == file->buffer.getVersion()) continue;
      std::string path = getBackupPath(file.get());
      if (path.empty()) continue;
      std::error_code ec;
      std::filesystem::create_directories(getBackupDirectory(),ec);
      SMIE_WriteFile(path,file->buffer.getText());
      file->backup = file->buffer.getVersion();
    }
  }

  // only our own. another smie may have the same file open

  void removeBackup(File* AFile) {
    std::string path = getBackupPath(AFile);
    std::error_code ec;
    if (AFile->backup && !path.empty()) std::filesystem::remove(path,ec);
    AFile->backup = 0;
  }

  //----------

  void restoreBackup(File* AFile) {
    std::string text;
    std::string path = getBackupPath(AFile);
    if (path.empty() || !SMIE_ReadFile(path,&text)) return;
    AFile->backup = AFile->buffer.getVersion();                   // so it is removed when it isn't needed
    if (text == AFile->buffer.getText()) return;
    AFile->buffer.replaceAll(text);
    AFile->backup = AFile->buffer.getVersion();
    MDocument->say("changes in " + AFile->title + " that were not saved are back. undo removes them");
  }

  //----------

  // the ones that belong to text that isn't open here

  std::vector<std::filesystem::path> findUnsaved() {
    std::vector<std::filesystem::path> result;
    std::error_code ec;
    std::filesystem::directory_iterator it(getBackupDirectory(),ec);
    if (ec) return result;
    for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
      bool is_open = false;
      for (const std::shared_ptr<File>& file : MFiles) if (file->backup && (it->path() == std::filesystem::path(getBackupPath(file.get())))) is_open = true;
      if (!is_open) result.push_back(it->path());
    }
    std::sort(result.begin(),result.end());
    return result;
  }

  static std::string getNames(const std::vector<std::filesystem::path>& APaths) {
    std::string result;
    for (const std::filesystem::path& path : APaths) {
      std::string name = path.filename().string();
      size_t slash = name.rfind("%2F");
      if (slash != std::string::npos) name = name.substr(slash + 3);
      result += (result.empty() ? "" : ", ") + name;
    }
    return result;
  }

  void tellUnsaved() {
    std::vector<std::filesystem::path> paths = findUnsaved();
    if (!paths.empty()) MDocument->say("not saved last time: " + getNames(paths) + ". open them to get it back, or use Text, Forget unsaved changes");
  }

public:

  // they are moved, in case it was a mistake. the ones from the time before are lost then

  void forgetUnsaved() {
    std::vector<std::filesystem::path> paths = findUnsaved();
    if (paths.empty()) { MDocument->say("there are no unsaved changes, except in what is open"); return; }
    std::string place = SMIE_App::getStateDirectory() + "/forgotten";
    std::error_code ec;
    std::filesystem::create_directories(place,ec);
    for (const std::filesystem::path& path : paths) {
      std::filesystem::rename(path,place + "/" + path.filename().string(),ec);
      if (ec) { MDocument->fail(path.string() + ": can't move file"); return; }
    }
    MDocument->say("forgot the changes in " + getNames(paths) + ". the files are as they were. if it was a mistake, they are in " + place);
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupText(SMIE_App* AApp) {
  SMIE_EditorPanel* editor = new SMIE_EditorPanel(AApp);
  AApp->addPanel("editor","Editor",editor);

  AApp->open_text = [AApp,editor](const std::string& APath, int ALine) {
    if (!editor->openText(APath,ALine)) return false;
    AApp->showPanel("editor");
    AApp->focus = editor;
    return true;
  };
  AApp->new_text = [AApp,editor](const std::string& ATitle, const std::string& AText, const std::string& ADirectory, const std::string& ASelect) {
    editor->newText(ATitle,AText,ADirectory,ASelect);
    AApp->showPanel("editor");
    AApp->focus = editor;
  };

  AApp->text_moved = [editor](const std::string& AFrom, const std::string& ATo) { editor->textMoved(AFrom,ATo); };

  std::function<bool()> any = [editor]() { return editor->hasFile(); };
  std::function<bool()> never = []() { return false; };
  std::function<void()> make = [AApp]() { AApp->new_text("untitled","","",""); };
  std::function<void()> browse = [AApp,editor]() { AApp->showPanel("editor"); editor->browse(editor->getDirectory(),40,40); };

  // these are for a program that is only an editor. with a graph, they belong to the graph,
  // and the editor takes them when it has the keyboard

  auto fallback = [AApp](SMIE_Action AAction) { AAction.fallback = true; AApp->actions.add(AAction); };
  fallback({ "file.new",        "New",        "File", "Ctrl+N", make });
  fallback({ "file.open",       "Open",       "File", "Ctrl+O", browse });
  fallback({ "file.save",       "Save",       "File", "Ctrl+S", [editor]() { editor->save(); }, any });
  fallback({ "edit.undo",       "Undo",       "Edit", "Ctrl+Z", []() {}, never });
  fallback({ "edit.redo",       "Redo",       "Edit", "Ctrl+Y", []() {}, never });
  fallback({ "edit.cut",        "Cut",        "Edit", "Ctrl+X", []() {}, never, nullptr, true });
  fallback({ "edit.copy",       "Copy",       "Edit", "Ctrl+C", []() {}, never });
  fallback({ "edit.paste",      "Paste",      "Edit", "Ctrl+V", []() {}, never });
  fallback({ "edit.select_all", "Select all", "Edit", "Ctrl+A", []() {}, never });
  AApp->actions.bind("Ctrl+Shift+Z","edit.redo");

  AApp->actions.add({ "text.new",       "New text",       "Text", "",         make });
  AApp->actions.add({ "text.open",      "Open text file", "Text", "",         browse });
  AApp->actions.add({ "text.save_as",   "Save text as",   "Text", "Ctrl+Shift+S", [editor]() { editor->askPath(); }, any });
  AApp->actions.add({ "text.close",     "Close text",     "Text", "Ctrl+W",   [editor]() { editor->close(); }, any });
  AApp->actions.add({ "text.forget",    "Forget unsaved changes", "Text", "", [editor]() { editor->forgetUnsaved(); } });
  AApp->actions.add({ "text.find",      "Find",           "Text", "Ctrl+F",   [editor]() { editor->startFind(); }, any, nullptr, true });
  AApp->actions.add({ "text.find_next", "Find next",      "Text", "F3",       [editor]() { editor->findNext(false); }, any });
  AApp->actions.add({ "text.find_previous", "Find previous", "Text", "Shift+F3", [editor]() { editor->findNext(true); }, any });
}

//----------------------------------------------------------------------
#endif
