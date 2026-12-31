#ifndef smie_front_input_included
#define smie_front_input_included
//----------------------------------------------------------------------

/*
  what the right button opens on the front of an exported plugin: a box to type a value in, and a list of sound files.
  they are drawn over everything else, in the same units. smie itself has menus instead
*/

#include <functional>
#include <string>
#include "app/smie_keyboard.h"
#include "core/smie_file_list.h"
#include "core/smie_text_edit.h"
#include "front/smie_front.h"

//----------------------------------------------------------------------
// a value
//----------------------------------------------------------------------

class SMIE_ValueBox {

private:

  SMIE_Keyboard*  MKeyboard = nullptr;
  xcb_window_t    MBefore   = 0;          // the window that had the keys, so it can have them back
  SMIE_TextEdit   MEdit     = {};
  SMIE_Clipboard  MClipboard = {};
  int             MKnob     = -1;

public:

  ~SMIE_ValueBox() { delete MKeyboard; }

  bool isOpen() const { return (MKnob >= 0); }
  int  getKnob() const { return MKnob; }
  const std::string& getText() const { return MEdit.getText(); }

  //----------

  void open(SAT_Window* AWindow, int AKnob, const std::string& AText) {
    if (!MKeyboard) MKeyboard = new SMIE_Keyboard(AWindow);
    if (!isOpen()) MBefore = getFocus();
    MKnob = AKnob;
    MEdit.start(AText);
    MKeyboard->grabFocus();
  }

  // the space bar should be for the host again

  void close() {
    if (!isOpen()) return;
    MKnob = -1;
    if (MBefore > XCB_INPUT_FOCUS_POINTER_ROOT) {
      xcb_set_input_focus(MKeyboard->getConnection(),XCB_INPUT_FOCUS_PARENT,MBefore,XCB_CURRENT_TIME);
      xcb_flush(MKeyboard->getConnection());
    }
  }

  // the window is gone, and its connection too

  void forget() {
    close();
    delete MKeyboard;
    MKeyboard = nullptr;
  }

  // returns true when it was enter. then the text should be used, before close

  bool press(uint32_t AKey, uint32_t AState) {
    SMIE_Key key = MKeyboard->translate(AKey,AState);
    if (key.name == "Enter") return true;
    if (key.name == "Escape") close();
    else if (!MEdit.keyPress(key.name,key.ctrl,key.shift,&MClipboard) && !key.text.empty()) MEdit.insert(key.text);
    return false;
  }

  //----------

  void draw(SAT_Painter* APainter, SAT_Rect ARect, double AZoom, const SMIE_FrontTheme& ATheme) const {
    const std::string& text = MEdit.getText();
    double size = 12.0 * AZoom;
    APainter->setFillColor(ATheme.colors[SMIE_THEME_BACK]);
    APainter->fillRoundedRect(ARect.x,ARect.y,ARect.w,ARect.h,3.0 * AZoom);
    APainter->setDrawColor(ATheme.colors[SMIE_THEME_ACCENT]);
    APainter->setLineWidth(AZoom);
    APainter->drawRoundedRect(ARect.x,ARect.y,ARect.w,ARect.h,3.0 * AZoom);
    APainter->setTextSize(size);
    auto where = [&](size_t APos) {                                 // the dot, because spaces at the end don't count
      double bounds[4];
      return (double)APainter->getTextBounds((text.substr(0,APos) + ".").c_str(),bounds) - (double)APainter->getTextBounds(".",bounds);
    };
    double width = ARect.w - 10.0 * AZoom;
    double left = ARect.x + 5.0 * AZoom - fmax(where(MEdit.getCursor()) - width,0.0);
    APainter->pushOverlappingClip(SAT_Rect(ARect.x + 4.0 * AZoom,ARect.y,ARect.w - 8.0 * AZoom,ARect.h));
    if (MEdit.hasSelection()) {
      double begin = where(MEdit.getBegin());
      APainter->setFillColor(ATheme.line);
      APainter->fillRect(left + begin,ARect.y + 3.0 * AZoom,where(MEdit.getEnd()) - begin,ARect.h - 6.0 * AZoom);
    }
    APainter->setTextColor(ATheme.colors[SMIE_THEME_BRIGHT]);
    APainter->drawText(left,ARect.y + ARect.h * 0.5 + size * 0.35,text.c_str());
    APainter->setFillColor(ATheme.colors[SMIE_THEME_ACCENT]);
    APainter->fillRect(left + where(MEdit.getCursor()),ARect.y + 3.0 * AZoom,fmax(AZoom,1.0),ARect.h - 6.0 * AZoom);
    APainter->popClip();
  }

private:

  xcb_window_t getFocus() {
    xcb_connection_t* connection = MKeyboard->getConnection();
    xcb_get_input_focus_reply_t* reply = xcb_get_input_focus_reply(connection,xcb_get_input_focus(connection),nullptr);
    xcb_window_t result = reply ? reply->focus : 0;
    ::free(reply);
    return result;
  }

};

//----------------------------------------------------------------------
// sound files
//----------------------------------------------------------------------

/*
  a click on a sound uses it at once, and the list is still there, so it is easy to hear many of them.
  a click outside closes it
*/

class SMIE_FileBox {

public:

  static constexpr double LINE = 20.0;

  enum { NOTHING = -1, ORIGINAL = -2, NEXT = -3, OUTSIDE = -4 };        // what is under the mouse. else a line

private:

  SMIE_FileList MFiles    = SMIE_FileList("","");
  std::string   MFolder   = "";     // ends with /
  bool          MIsOpen   = false;
  int           MFirst    = 0;

public:

  std::vector<int> choices = {};    // the module can have several files
  int              which   = 0;     // the one that is being chosen
  std::string      error   = "";

  bool isOpen() const { return MIsOpen; }
  void close() { MIsOpen = false; }
  int  getFile() const { return choices[which]; }

  //----------

  // APath: the one that is used now, or empty. then it is where it was the last time

  void open(const std::string& AEndings, const std::vector<int>& AChoices, const std::string& APath) {
    MFiles = SMIE_FileList(AEndings,"/");
    choices = AChoices;
    which = 0;
    MIsOpen = true;
    show(APath);
  }

  void setEndings(const std::string& AEndings) { MFiles = SMIE_FileList(AEndings,"/"); }     // before show, for a file of another kind

  void show(const std::string& APath) {
    error = "";
    size_t slash = APath.rfind('/');
    std::error_code ec;
    if ((slash != std::string::npos) && std::filesystem::is_directory(APath.substr(0,slash + 1),ec)) MFolder = APath.substr(0,slash + 1);
    if (MFolder.empty()) MFolder = "~/";
    MFiles.update(MFolder);
    MFirst = 0;
    int count = MFiles.getItems().size();
    for (int i=0; i<count; i++) if (getPath(i) == APath) MFirst = i - 3;      // so it can be seen
  }

  std::string getPath(int ALine) const { return MFiles.getPath(MFiles.getItems()[ALine].text); }

  // returns true if it was a folder, and now it is that one

  bool enter(int ALine) {
    const SMIE_FileList::Item item = MFiles.getItems()[ALine];
    if (!item.is_folder) return false;
    MFolder = item.text;
    MFiles.update(MFolder);
    MFirst = 0;
    error = "";
    return true;
  }

  void turn(double ASteps) { MFirst -= (ASteps > 0.0) ? 3 : -3; }

  //----------

  // where it is, in units

  static SAT_Rect getRect(double AFrontWidth, double AFrontHeight) {
    double width = fmin(AFrontWidth - 8.0,340.0);
    double height = fmin(AFrontHeight - 8.0,340.0);
    return SAT_Rect((AFrontWidth - width) * 0.5,(AFrontHeight - height) * 0.5,width,height);
  }

  // two lines above, and one below

  int countVisible(SAT_Rect ARect) const { return (int)fmax(floor((ARect.h - 8.0) / LINE) - 3.0,1.0); }

  int getFirst(int AVisible) {
    int count = MFiles.getItems().size();
    MFirst = (int)fmax(fmin(MFirst,count - AVisible),0.0);
    return MFirst;
  }

  int find(SAT_Rect ARect, double AX, double AY) {
    if ((AX < ARect.x) || (AY < ARect.y) || (AX >= ARect.x + ARect.w) || (AY >= ARect.y + ARect.h)) return OUTSIDE;
    int visible = countVisible(ARect);
    int line = (int)floor((AY - ARect.y - 4.0) / LINE);
    if (line == 0) return (choices.size() > 1) ? NEXT : NOTHING;
    if (line == visible + 2) return ORIGINAL;
    if ((line < 2) || (line > visible + 2)) return NOTHING;
    line += getFirst(visible) - 2;
    return (line < (int)MFiles.getItems().size()) ? line : NOTHING;
  }

  const std::vector<SMIE_FileList::Item>& getItems() const { return MFiles.getItems(); }
  const std::string& getFolder() const { return MFolder; }
  bool canRead() const { return MFiles.canRead(); }

};

//----------------------------------------------------------------------
#endif
