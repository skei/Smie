#ifndef smie_front_widget_included
#define smie_front_widget_included
//----------------------------------------------------------------------

/*
  the window of an exported plugin: the front, and nothing else. it is as large as the window.
  the plugin inherits from this, and says what the knobs do. see templates/clap/plugin.cpp
*/

#include "gui/sat_widget.h"
#include "gui/widget/sat_visual_widget.h"
#include "front/smie_front.h"
#include "front/smie_front_input.h"
#include "front/smie_opengl.h"

//----------------------------------------------------------------------

class SMIE_FrontWidget
: public SAT_VisualWidget
, public SMIE_FrontDrawing {

private:

  std::vector<double> MShown  = {};       // where the knobs were, the last time they were drawn
  uint32_t            MSignsRevision = 0; // the same, for what the host says about them
  double              MMouseX = 0.0;
  double              MMouseY = 0.0;
  double              MClickX = -100.0;
  double              MClickY = -100.0;
  bool                MSamePlace = false; // as the click before
  SAT_Window*         MWindow = nullptr;  // for the keys
  bool                MHand = false;      // the mouse pointer is a hand
  SMIE_ValueBox       MValueBox = {};
  SMIE_FileBox        MFileBox = {};

public:

  SMIE_FrontWidget(double AWidth, double AHeight, const std::vector<SMIE_FrontItem>& AItems)
  : SAT_VisualWidget(SAT_Rect(0,0,0,0)) {
    MFrontWidth = AWidth;
    MFrontHeight = AHeight;
    MAllItems = AItems;
    findSeen();
    Options.wantHoverEvents = true;
    Options.autoCursor = false;
    Layout.flags = SAT_WIDGET_LAYOUT_ANCHOR_TOP_LEFT | SAT_WIDGET_LAYOUT_STRETCH_ALL;
  }

  virtual ~SMIE_FrontWidget() {
  }

  void setWindow(SAT_Window* AWindow) { MWindow = AWindow; }

//------------------------------
public: // for the one that uses it: what the right button does
//------------------------------

  virtual std::string getTyped(int AKnob) { return ""; }                              // the value, as it is typed
  virtual void        typeKnob(int AKnob, const std::string& AText) {}
  virtual std::vector<int> getFiles(const SMIE_FrontItem& AItem) { return {}; }       // the sound files of a picture, as numbers
  virtual std::string getFileTitle(int AFile) { return ""; }                          // what it is for
  virtual std::string getFilePath(int AFile) { return ""; }                           // empty: the one that is built in
  virtual std::string getFileError(int AFile) { return ""; }                          // when it can't be read, and what is built in is used
  virtual std::string getFileEndings(int AFile) { return ""; }                        // ".wav .flac"
  virtual std::string chooseFile(int AFile, const std::string& APath) { return ""; }  // returns what is wrong, or an empty text

//------------------------------
public: // from the window
//------------------------------

  void on_Widget_open(SAT_WidgetOwner* AOwner) override {
    SAT_VisualWidget::on_Widget_open(AOwner);
    forgetPictures();
    do_Widget_want_timer(this,true);
  }

  void on_Widget_close(SAT_WidgetOwner* AOwner) override {
    MValueBox.forget();
    MFileBox.close();
    do_Widget_want_timer(this,false);
    SAT_VisualWidget::on_Widget_close(AOwner);
  }

  //----------

  // pictures can always change. else only when the host has turned a knob

  void on_Widget_timer(double ADelta) override {
    std::vector<double> knobs;
    bool changed = false;
    for (const SMIE_FrontItem& item : MItems) {
      if (item.kind == SMIE_FRONT_VIEW) changed = true;
      if (item.kind == SMIE_FRONT_KNOB) knobs.push_back(getKnob(item.knob));
    }
    knobs.push_back(getPreset());
    knobs.push_back(isPresetChanged());
    uint32_t signs = MSigns ? MSigns->getRevision() : 0;
    if (!changed && (knobs == MShown) && (signs == MSignsRevision)) return;
    MSignsRevision = signs;
    MShown = knobs;
    do_Widget_redraw(this);
  }

  //----------

  void on_Widget_paint(SAT_PaintContext* AContext) override {
    SAT_Painter* painter = AContext->painter;
    SAT_Rect rect = getRect();
    SMIE_ClearStencil();
    painter->pushOverlappingClip(rect);
    painter->setFillColor(MTheme.panel);
    painter->fillRect(rect.x,rect.y,rect.w,rect.h);
    drawFront(painter,rect);
    painter->popClip();
  }

  //----------

  void on_Widget_mouse_click(int32_t AXpos, int32_t AYpos, uint32_t AButton, uint32_t AState, uint32_t ATime) override {
    setMouse(AXpos,AYpos);
    setKeys(AState);
    if (MValueBox.isOpen()) finishTyping();
    if (MFileBox.isOpen()) {
      if ((AButton == SAT_BUTTON_SCROLL_UP) || (AButton == SAT_BUTTON_SCROLL_DOWN)) MFileBox.turn((AButton == SAT_BUTTON_SCROLL_UP) ? 1.0 : -1.0);
      else if (AButton == SAT_BUTTON_LEFT) pressFiles();
      else MFileBox.close();
      do_Widget_redraw(this);
      return;
    }
    if ((AButton == SAT_BUTTON_RIGHT) && !isTurning()) openRight();
    if (AButton == SAT_BUTTON_SCROLL_UP) turnWheel(1.0,AState & SAT_STATE_SHIFT);
    if (AButton == SAT_BUTTON_SCROLL_DOWN) turnWheel(-1.0,AState & SAT_STATE_SHIFT);
    if (AButton == SAT_BUTTON_LEFT) {
      MSamePlace = (fabs(AXpos - MClickX) < 4.0) && (fabs(AYpos - MClickY) < 4.0);
      MClickX = AXpos;
      MClickY = AYpos;
      pressFront();
    }
    do_Widget_redraw(this);
  }

  void on_Widget_mouse_dblclick(int32_t AXpos, int32_t AYpos, uint32_t AButton, uint32_t AState, uint32_t ATime) override {
    if ((AButton == SAT_BUTTON_LEFT) && MSamePlace && !MFileBox.isOpen()) doubleClickFront();
    do_Widget_redraw(this);
  }

  void on_Widget_mouse_release(int32_t AXpos, int32_t AYpos, uint32_t AButton, uint32_t AState, uint32_t ATime) override {
    setMouse(AXpos,AYpos);
    if (AButton == SAT_BUTTON_LEFT) releaseFront();
    showCursor();
    do_Widget_redraw(this);
  }

  void on_Widget_mouse_move(int32_t AXpos, int32_t AYpos, uint32_t AState, uint32_t ATime) override {
    double dx = AXpos - MMouseX;
    double dy = AYpos - MMouseY;
    setMouse(AXpos,AYpos);
    setKeys(AState);
    moveFront(dx,dy,AState & SAT_STATE_SHIFT);
    showCursor();
    do_Widget_redraw(this);
  }

  void on_Widget_key_press(uint32_t AKey, uint32_t AChar, uint32_t AState, uint32_t ATime) override {
    if (!MValueBox.isOpen()) return;
    if (MValueBox.press(AKey,AState)) finishTyping();
    if (!MValueBox.isOpen()) do_Widget_key_capture(nullptr);
    do_Widget_redraw(this);
  }

  void on_Widget_leave(SAT_Widget* ATo, int32_t AXpos, int32_t AYpos, uint32_t ATime) override {
    SAT_VisualWidget::on_Widget_leave(ATo,AXpos,AYpos,ATime);
    if (isTurning()) return;
    leaveFront();
    if (MHand) do_Widget_set_cursor(this,SAT_CURSOR_DEFAULT);
    MHand = false;
    do_Widget_redraw(this);
  }

//------------------------------
private:
//------------------------------

  void setKeys(uint32_t AState) { setFrontKeys(AState & SAT_STATE_SHIFT,AState & SAT_STATE_CTRL); }

  void showCursor() {
    bool hand = !MValueBox.isOpen() && !MFileBox.isOpen() && wantsHand();
    if (hand != MHand) do_Widget_set_cursor(this,hand ? SAT_CURSOR_FINGER : SAT_CURSOR_DEFAULT);
    MHand = hand;
  }

  void finishTyping() {
    int knob = MValueBox.getKnob();
    std::string text = MValueBox.getText();
    MValueBox.close();
    do_Widget_key_capture(nullptr);
    if (text != getTyped(knob)) typeKnob(knob,text);
  }

  // the one on top that has something

  void openRight() {
    if (isListOpen()) { closeList(); return; }
    for (size_t i=MItems.size(); i-- > 0; ) {
      const SMIE_FrontItem& item = MItems[i];
      if (!isOver(item)) continue;
      std::vector<int> files = getFiles(item);
      if (!files.empty()) { MFileBox.open(getFileEndings(files[0]),files,getFilePath(files[0])); MFileBox.error = getFileError(files[0]); return; }
      if ((item.kind != SMIE_FRONT_KNOB) || (item.knob < 0) || !MWindow) continue;
      MValueBox.open(MWindow,item.knob,getTyped(item.knob));
      do_Widget_key_capture(this);
      return;
    }
  }

  void pressFiles() {
    SAT_Rect rect = SMIE_FileBox::getRect(MFrontWidth,MFrontHeight);
    int line = MFileBox.find(rect,getFrontX(),getFrontY());
    if (line == SMIE_FileBox::OUTSIDE) MFileBox.close();
    if (line == SMIE_FileBox::NEXT) {
      MFileBox.which = (MFileBox.which + 1) % MFileBox.choices.size();
      MFileBox.setEndings(getFileEndings(MFileBox.getFile()));
      MFileBox.show(getFilePath(MFileBox.getFile()));
      MFileBox.error = getFileError(MFileBox.getFile());
    }
    if (line == SMIE_FileBox::ORIGINAL) MFileBox.error = chooseFile(MFileBox.getFile(),"");
    if ((line >= 0) && !MFileBox.enter(line)) MFileBox.error = chooseFile(MFileBox.getFile(),MFileBox.getPath(line));
  }

  //----------

  void drawOver(const SMIE_FrontTheme& ATheme) override {
    if (MValueBox.isOpen()) drawValueBox(ATheme);
    if (MFileBox.isOpen()) drawFileBox(ATheme);
  }

  // below the knob, where the value is

  void drawValueBox(const SMIE_FrontTheme& ATheme) {
    for (const SMIE_FrontItem& item : MItems) {
      if ((item.kind != SMIE_FRONT_KNOB) || (item.knob != MValueBox.getKnob())) continue;
      double width = fmin(fmax(item.w,70.0),MFrontWidth);
      double x = fmin(fmax(item.x + (item.w - width) * 0.5,0.0),MFrontWidth - width);
      SAT_Rect rect = getFrontRect(x,fmax(item.y + item.h - 20.0,item.y),width,20.0);
      MValueBox.draw(getFrontPainter(),rect,getFrontZoom(),ATheme);
      return;
    }
  }

  static std::string getNameOnly(const std::string& APath) { return APath.substr(APath.rfind('/') + 1); }    // npos + 1 is 0

  void drawFileBox(const SMIE_FrontTheme& ATheme) {
    const double line = SMIE_FileBox::LINE;
    SAT_Rect rect = SMIE_FileBox::getRect(MFrontWidth,MFrontHeight);
    SAT_Color bright = ATheme.colors[SMIE_THEME_BRIGHT], dim = ATheme.colors[SMIE_THEME_DIM], accent = ATheme.colors[SMIE_THEME_ACCENT];
    int over = isTurning() ? (int)SMIE_FileBox::NOTHING : MFileBox.find(rect,getFrontX(),getFrontY());
    std::string now = getFilePath(MFileBox.getFile());
    fillPart(rect.x,rect.y,rect.w,rect.h,ATheme.colors[SMIE_THEME_BACK],4.0);
    framePart(rect.x,rect.y,rect.w,rect.h,ATheme.line,4.0);
    double x = rect.x + 10.0, y = rect.y + 4.0, width = rect.w - 20.0;
    std::string title = getFileTitle(MFileBox.getFile()) + ": " + (now.empty() ? "the one that is built in" : getNameOnly(now));
    if (MFileBox.choices.size() > 1) title += "  (click for the next)";
    drawLabel(x,y,width,line,title,12.0,(over == SMIE_FileBox::NEXT) ? accent : bright,-1);
    drawLabel(x,y + line,width,line,MFileBox.error.empty() ? MFileBox.getFolder() : MFileBox.error,11.0,MFileBox.error.empty() ? dim : accent,-1);
    int visible = MFileBox.countVisible(rect);
    int first = MFileBox.getFirst(visible);
    int count = MFileBox.getItems().size();
    y += line * 2.0;
    for (int i=first; (i<count) && (i < first + visible); i++) {
      const SMIE_FileList::Item& item = MFileBox.getItems()[i];
      double top = y + (i - first) * line;
      if (i == over) fillPart(rect.x + 3.0,top,rect.w - 6.0,line,ATheme.dial,3.0);
      bool is_now = !item.is_folder && (MFileBox.getPath(i) == now);
      drawLabel(x,top,width,line,item.title + (item.is_folder ? "/" : ""),12.0,is_now ? accent : item.is_folder ? dim : bright,-1);
    }
    if (!MFileBox.canRead()) drawLabel(x,y + line,width,line,"this folder can't be read",12.0,dim,-1);
    if (visible < count) {
      double room = visible * line;
      fillPart(rect.x + rect.w - 6.0,y + room * first / count,3.0,room * visible / count,ATheme.line,1.5);
    }
    if (over == SMIE_FileBox::ORIGINAL) fillPart(rect.x + 3.0,y + visible * line,rect.w - 6.0,line,ATheme.dial,3.0);
    drawLabel(x,y + visible * line,width,line,"Back to the one that is built in",12.0,now.empty() ? accent : dim,-1);
  }

  //----------

  void setMouse(double AXpos, double AYpos) {
    MMouseX = AXpos;
    MMouseY = AYpos;
    setFrontMouse(AXpos,AYpos);
  }

};

//----------------------------------------------------------------------
#endif
