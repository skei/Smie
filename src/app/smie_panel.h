#ifndef smie_panel_included
#define smie_panel_included
//----------------------------------------------------------------------

/*
  what all panels have in common: colors, text, and areas that can be clicked.

  a panel draws itself from the document every time, and remembers where it put the things
  that can be clicked. so there are no widgets to add or remove when something changes.
  panels are not widgets themselves either. the shell (smie_shell_widget.h) is the only widget

  all sizes are in 'units'. S() gives pixels
*/

#include "sat.h"
#include "gui/sat_widget.h"
#include "app/smie_app.h"
#include "app/smie_colors.h"
#include "app/smie_keyboard.h"

//----------------------------------------------------------------------

//----------------------------------------------------------------------
//
// drawing. the shell uses it too
//
//----------------------------------------------------------------------

class SMIE_Drawing {

protected:

  struct Area {
    SAT_Rect              rect;
    std::function<void()> click;
  };

  SMIE_App*         MApp        = nullptr;
  SMIE_Document*    MDocument   = nullptr;
  SAT_Painter*      MPainter    = nullptr;    // only while painting
  std::vector<Area> MAreas      = {};         // what can be clicked, where it was drawn last time
  SAT_Point         MMouse      = {-1,-1};
  uint32_t          MState      = 0;        // the keys that were held when the mouse moved, or was let go: SAT_STATE_ALT and so on

protected:

  double S(double AUnits) const { return AUnits * MApp->scale; }

  //----------

  double textWidth(const std::string& AText, double ASize) {
    double bounds[4];
    MPainter->setTextSize(ASize);
    return AText.empty() ? 0.0 : MPainter->getTextBounds(AText.c_str(),bounds);
  }

  //----------

  // AAlign: -1 left, 0 center, 1 right. too long text is cut off at the end

  void drawText(SAT_Rect ARect, const std::string& AText, SAT_Color AColor, int AAlign=-1, double ASize=0.0) {
    if (ASize == 0.0) ASize = S(12);
    std::string text = AText;
    double width = textWidth(text,ASize);
    while ((width > ARect.w) && (text.size() > 1)) {
      do text.pop_back(); while ((text.size() > 1) && ((text.back() & 0xc0) == 0x80));
      width = textWidth(text + "..",ASize);
      if (width <= ARect.w) { text += ".."; break; }
    }
    double x = ARect.x;
    if (AAlign == 0) x += (ARect.w - width) * 0.5;
    if (AAlign == 1) x += (ARect.w - width);
    MPainter->setTextColor(AColor);
    MPainter->drawText(x,ARect.y + (ARect.h * 0.5) + (ASize * 0.35),text.c_str());
  }

  //----------

  void fill(SAT_Rect ARect, SAT_Color AColor, double ARadius=0.0) {
    MPainter->setFillColor(AColor);
    if (ARadius > 0.0) MPainter->fillRoundedRect(ARect.x,ARect.y,ARect.w,ARect.h,ARadius);
    else MPainter->fillRect(ARect.x,ARect.y,ARect.w,ARect.h);
  }

  //----------

  void frame(SAT_Rect ARect, SAT_Color AColor, double AWidth, double ARadius=0.0) {
    MPainter->setDrawColor(AColor);
    MPainter->setLineWidth(AWidth);
    MPainter->drawRoundedRect(ARect.x,ARect.y,ARect.w,ARect.h,ARadius);
  }

  //----------

  bool isHover(SAT_Rect ARect) const {
    return ARect.contains(MMouse.x,MMouse.y);
  }

  //----------

  void addArea(SAT_Rect ARect, std::function<void()> AClick) {
    MAreas.push_back({ARect,AClick});
  }

  //----------

  void drawButton(SAT_Rect ARect, const std::string& AText, std::function<void()> AClick, bool AIsOn=false, int AAlign=0, bool AIsEnabled=true) {
    fill(ARect,(isHover(ARect) && AIsEnabled) ? SMIE_ColorHover : ((AIsOn && AIsEnabled) ? SMIE_ColorLine : SMIE_ColorButton),S(3));
    SAT_Rect inner = ARect;
    inner.x += S(6);
    inner.w -= S(12);
    drawText(inner,AText,AIsEnabled ? SMIE_ColorText : SMIE_ColorLine,AAlign);
    if (AIsEnabled) addArea(ARect,AClick);
  }

  //----------

  // a small button with an arrow

  void drawArrow(SAT_Rect ARect, bool AUp, std::function<void()> AClick) {
    fill(ARect,isHover(ARect) ? SMIE_ColorHover : SMIE_ColorButton,S(3));
    double x = ARect.x + ARect.w * 0.5;
    double y = ARect.y + ARect.h * 0.5;
    double r = AUp ? S(-2) : S(2);
    MPainter->setDrawColor(SMIE_ColorText);
    MPainter->setLineWidth(S(1.5));
    MPainter->drawLine(x - S(4),y - r,x,y + r);
    MPainter->drawLine(x,y + r,x + S(4),y - r);
    addArea(ARect,AClick);
  }

  //----------

  // the x that closes something

  void drawCross(SAT_Rect ARect) {
    bool hover = isHover(ARect);
    if (hover) fill(ARect,SMIE_ColorLine,S(3));
    double x = ARect.x + ARect.w * 0.5;
    double y = ARect.y + ARect.h * 0.5;
    double r = S(3);
    MPainter->setDrawColor(hover ? SMIE_ColorText : SMIE_ColorDim);
    MPainter->setLineWidth(S(1.5));
    MPainter->drawLine(x - r,y - r,x + r,y + r);
    MPainter->drawLine(x - r,y + r,x + r,y - r);
  }

  //----------

  // for the line at the bottom of the window, while the mouse is here

  void hint(SAT_Rect ARect, const std::string& AText) {
    if (isHover(ARect)) MApp->hint = AText;
  }

  //----------

  // copied, because the click may change everything

  std::function<void()> findClick() const {
    for (size_t i=MAreas.size(); i-- > 0; ) if (isHover(MAreas[i].rect)) return MAreas[i].click;
    return nullptr;
  }

};

//----------------------------------------------------------------------
//
// panel
//
//----------------------------------------------------------------------

class SMIE_Panel
: public SMIE_Drawing {

private:

  SAT_Rect  MRect           = {};
  double    MTextClick      = -1.0;     // clicked in the text being typed. the place can only be found while painting
  bool      MTextSelect     = false;
  bool      MTextDrag       = false;
  SAT_Rect  MTextRect       = {};
  bool      MScrollDrag     = false;
  double    MScrollGrab     = 0.0;      // where on the scroll bar the mouse holds it

protected:

  double    MScroll         = 0.0;      // for the panels that scroll
  double    MContentHeight  = 0.0;

public:

  SMIE_Panel(SMIE_App* AApp) {
    MApp = AApp;
    MDocument = &AApp->document;
  }

  virtual ~SMIE_Panel() {}

//------------------------------
public: // for the panels to override
//------------------------------

  virtual void draw() = 0;
  virtual void mouseClick(uint32_t AButton, uint32_t AState) {}
  virtual void mouseDoubleClick() {}
  virtual void mouseRelease(uint32_t AButton) {}
  virtual void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) {}
  virtual void mouseWheel(double ASteps) { MScroll -= ASteps * S(30); }
  virtual SAT_Rect getScrollTrack() { return MRect; }           // where the scroll bar is
  virtual double getScrollView() { return MRect.h; }            // how much of MContentHeight can be seen
  virtual int32_t getCursorShape() { return SAT_CURSOR_DEFAULT; }

  // something was dragged here from another panel. it is in MApp->drag

  virtual void drop() {}

  virtual std::string getTitle() { return ""; }     // on the tab. empty = the one it was added with
  virtual bool isMoving() { return false; }         // has something changed by itself, so it must be drawn again?
  virtual void timer() {}                           // once a second, also when it can't be seen

  // for panels with text. keyPress returns false if the key isn't used, and then it can be a shortcut.
  // getAction can take over an action like edit.copy, see SMIE_Actions::redirect

  virtual bool wantsKeys() { return false; }
  virtual bool keyPress(const SMIE_Key& AKey) { return false; }
  virtual void keyRelease(uint32_t ACode) {}        // the same number as in SMIE_Key. all panels are told
  virtual bool getAction(const std::string& AId, std::function<void()>* ARun) { return false; }

//------------------------------
public: // from the shell
//------------------------------

  void paint(SAT_Painter* APainter, SAT_Rect ARect) {
    MPainter = APainter;
    MRect = ARect;
    MAreas.clear();
    MPainter->pushOverlappingClip(ARect);
    draw();
    if ((MScroll > 0.0) && (MScroll > MContentHeight - getScrollView() + 1.0)) {    // there is less to see than before
      MAreas.clear();
      draw();
    }
    drawScrollBar();
    MPainter->popClip();
    MPainter = nullptr;
  }

  //----------

  void click(double AXpos, double AYpos, uint32_t AButton, uint32_t AState) {
    MMouse = SAT_Point(AXpos,AYpos);
    if ((AButton == SAT_BUTTON_LEFT) && clickScrollBar()) return;
    if (isTypingHere() && isHover(MTextRect) && (AButton == SAT_BUTTON_LEFT)) {
      MTextClick = AXpos;
      MTextSelect = (AState & SAT_STATE_SHIFT);
      MTextDrag = true;
      return;
    }
    std::function<void()> click = (AButton == SAT_BUTTON_LEFT) ? findClick() : nullptr;
    MApp->endTyping(true);
    if (click) click();
    mouseClick(AButton,AState);
  }

  void doubleClick() {
    if (MScrollDrag) return;
    if (isTypingHere() && isHover(MTextRect)) { MApp->typing.edit.selectAll(); MTextDrag = false; }
    else mouseDoubleClick();
  }

  void release(double AXpos, double AYpos, uint32_t AButton, uint32_t AState) {
    MMouse = SAT_Point(AXpos,AYpos);
    MState = AState;
    MTextDrag = false;
    if (MScrollDrag) { MScrollDrag = false; return; }
    mouseRelease(AButton);
  }

  void move(double AXpos, double AYpos, uint32_t AState) {
    double dx = AXpos - MMouse.x;
    double dy = AYpos - MMouse.y;
    MMouse = SAT_Point(AXpos,AYpos);
    MState = AState;
    if (MScrollDrag) moveScrollBar();
    else if (MTextDrag) { MTextClick = AXpos; MTextSelect = true; }
    else mouseMove(dx,dy,AState);
  }

  void dropAt(double AXpos, double AYpos) {
    MMouse = SAT_Point(AXpos,AYpos);
    drop();
  }

  void leave() { MMouse = SAT_Point(-1,-1); }

//------------------------------
private: // scroll bar. for all panels that set MContentHeight
//------------------------------

  // the part that can be dragged. false if everything can be seen

  bool getThumb(SAT_Rect* AThumb) {
    SAT_Rect track = getScrollTrack();
    double view = getScrollView();
    if ((MContentHeight <= view + 1.0) || (track.h < S(30))) return false;
    double height = fmax(track.h * view / MContentHeight,S(20));
    *AThumb = SAT_Rect(track.x + track.w - S(8),track.y + (track.h - height) * MScroll / (MContentHeight - view),S(6),height);
    return true;
  }

  void drawScrollBar() {
    SAT_Rect thumb;
    if (!getThumb(&thumb)) return;
    SAT_Rect track = getScrollTrack();
    bool bright = MScrollDrag || isHover(SAT_Rect(track.x + track.w - S(11),track.y,S(11),track.h));
    fill(thumb,bright ? SMIE_ColorDim : SMIE_ColorLine,S(3));
  }

  // beside the thumb: it jumps to the mouse

  bool clickScrollBar() {
    SAT_Rect thumb;
    SAT_Rect track = getScrollTrack();
    if (!getThumb(&thumb) || !isHover(SAT_Rect(track.x + track.w - S(11),track.y,S(11),track.h))) return false;
    if (!MApp->isAsking()) MApp->endTyping(true);
    MScrollDrag = true;
    MScrollGrab = MMouse.y - thumb.y;
    if ((MScrollGrab < 0.0) || (MScrollGrab > thumb.h)) MScrollGrab = thumb.h * 0.5;
    moveScrollBar();
    return true;
  }

  void moveScrollBar() {
    SAT_Rect thumb;
    if (!getThumb(&thumb)) return;
    double most = MContentHeight - getScrollView();
    MScroll = (MMouse.y - MScrollGrab - getScrollTrack().y) * most / (getScrollTrack().h - thumb.h);
    MScroll = fmin(fmax(MScroll,0.0),most);
  }

//------------------------------
protected:
//------------------------------

  SAT_Rect getRect() const { return MRect; }
  bool     hasFocus()      { return MApp->getFocus() == this; }

  //----------

  // call this first in draw(), and set MContentHeight afterwards. returns where to begin

  double beginScroll() {
    if (MScroll > MContentHeight - MRect.h) MScroll = MContentHeight - MRect.h;
    if (MScroll < 0.0) MScroll = 0.0;
    return MRect.y - MScroll;
  }

  //----------

  // a text that can be clicked, and then changed

  void drawEdit(SAT_Rect ARect, const std::string& AName, const std::string& AText, std::function<void(const std::string&)> ADone) {
    std::string name = getTypingName(AName);
    if (MApp->typing.name == name) { drawTyping(ARect); return; }
    fill(ARect,SMIE_ColorBack,S(3));
    if (isHover(ARect)) frame(ARect,SMIE_ColorLine,S(1),S(3));
    SAT_Rect inner = ARect;
    inner.x += S(6);
    inner.w -= S(12);
    drawText(inner,AText,SMIE_ColorText);
    addArea(ARect,[this,name,AText,ADone]() { startTyping(name,AText,ADone); });
  }

  //----------

  std::string getTypingName(const std::string& AName) const {
    return std::to_string((size_t)this) + " " + AName;
  }

  bool isTypingHere() const {
    return MApp->typing.name.compare(0,getTypingName("").size(),getTypingName("")) == 0;
  }

  void startTyping(const std::string& AName, const std::string& AText, std::function<void(const std::string&)> ADone) {
    MTextRect = SAT_Rect(0,0,0,0);
    MApp->startTyping(AName,AText,ADone);
  }

  //----------

  void drawTyping(SAT_Rect ARect) {
    SMIE_TextEdit* edit = &MApp->typing.edit;
    const std::string& text = edit->getText();
    double size = S(12);
    MTextRect = ARect;
    fill(ARect,SMIE_ColorBack,S(3));
    frame(ARect,SMIE_ColorSignal,S(1),S(3));
    double left = ARect.x + S(5);
    double width = ARect.w - S(10);
    auto where = [&](size_t APos) { return textWidth(text.substr(0,APos) + ".",size) - textWidth(".",size); };  // the dot, because spaces at the end don't count

    // long texts are moved, so the cursor can be seen

    double offset = where(edit->getCursor()) - width;
    if (offset < 0.0) offset = 0.0;

    if (MTextClick >= 0.0) {
      size_t best = 0;
      double distance = 1e9;
      for (size_t i=0; i<=text.size(); i++) {
        if ((i < text.size()) && ((text[i] & 0xc0) == 0x80)) continue;
        double d = fabs(left - offset + where(i) - MTextClick);
        if (d < distance) { distance = d; best = i; }
      }
      edit->setCursor(best,MTextSelect);
      MTextClick = -1.0;
    }

    MPainter->pushOverlappingClip(SAT_Rect(left,ARect.y,width + S(1),ARect.h));
    if (edit->hasSelection()) {
      double begin = where(edit->getBegin());
      fill(SAT_Rect(left - offset + begin,ARect.y + S(3),where(edit->getEnd()) - begin,ARect.h - S(6)),SMIE_ColorLine);
    }
    MPainter->setTextSize(size);
    MPainter->setTextColor(SMIE_ColorText);
    MPainter->drawText(left - offset,ARect.y + (ARect.h * 0.5) + (size * 0.35),text.c_str());
    fill(SAT_Rect(left - offset + where(edit->getCursor()),ARect.y + S(3),S(1),ARect.h - S(6)),SMIE_ColorSignal);
    MPainter->popClip();
  }

};

//----------------------------------------------------------------------
//
// panel with values that can be dragged
//
//----------------------------------------------------------------------

class SMIE_ValuePanel
: public SMIE_Panel {

protected:

  std::string MDragNode   = "";
  std::string MDragPin    = "";       // the value being dragged, or empty
  double      MDragKnob   = 0.0;
  double      MDragLength = 200.0;    // pixels from min to max
  bool        MDragUp     = false;    // else to the right
  bool        MDragNumber = false;    // a number: double-click types
  bool        MDragWide   = false;    // the range is so large that the steps depend on the value
  double      MDragValue  = 0.0;

  struct Watched {                    // values that change by themselves, and how they were drawn
    std::string node;
    std::string pin;
    float       value;
  };

  std::vector<Watched> MWatched = {}; // clear it before drawing

public:

  SMIE_ValuePanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

  //----------

  // shift: slowly

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    if (MDragPin.empty()) return;
    const SMIE_Pin* pin = findInput(MDragNode,MDragPin);
    if (!pin) return;
    if (MDragWide) {
      bool slow = (AState & SAT_STATE_SHIFT);
      bool snaps = (SMIE_GetSteps(*pin) > 0);
      double size = fmax(fabs(MDragValue),1.0);
      double speed = snaps ? fmin(fmax(size * 0.01,0.2),fmax((pin->max_value - pin->min_value) / 600.0,0.2)) : size * 0.01;
      MDragValue += (ADeltaX - ADeltaY) * speed * (slow ? 0.1 : 1.0);
      MDragValue = fmin(fmax(MDragValue,pin->min_value),pin->max_value);
      if (snaps) { MDocument->setValue(MDragNode,*pin,(float)MDragValue); return; }
      double step = pow(10.0,floor(log10(size)) - (slow ? 3.0 : 2.0));      // no more digits than you can see
      MDocument->setValue(MDragNode,*pin,(float)(round(MDragValue / step) * step));
      return;
    }
    MDragKnob += ((MDragUp ? -ADeltaY : ADeltaX) / MDragLength) * ((AState & SAT_STATE_SHIFT) ? 0.1 : 1.0);
    if (MDragKnob < 0.0) MDragKnob = 0.0;
    if (MDragKnob > 1.0) MDragKnob = 1.0;
    MDocument->setValue(MDragNode,*pin,SMIE_KnobToValue(*pin,MDragKnob));
  }

  //----------

  void mouseRelease(uint32_t AButton) override {
    if (MDragPin.empty()) return;
    MDragPin = "";
    MDocument->endEdit();
  }

  //----------

  // back to the default value. or type a number

  void mouseDoubleClick() override {
    const SMIE_Pin* pin = findInput(MDragNode,MDragPin);
    if (!pin) return;
    if (MDragNumber) {
      MDragPin = "";
      typeValue(MDragNode,*pin,SMIE_Graph::getValue(MDocument->graph.nodes[MDocument->graph.findNode(MDragNode)],*pin));
      return;
    }
    MDocument->setValue(MDragNode,*pin,pin->value);
    MDragPin = "";
    MDocument->endEdit();
  }

//------------------------------
protected:
//------------------------------

  const SMIE_Pin* findInput(const std::string& ANode, const std::string& APin) {
    int node = MDocument->graph.findNode(ANode);
    if (node < 0) return nullptr;
    const SMIE_Module* module = MDocument->findModule(MDocument->graph.nodes[node]);
    int pin = module ? SMIE_Module::findPin(module->inputs,APin) : -1;
    return (pin >= 0) ? &MDocument->getShownPin(ANode,module->inputs[pin]) : nullptr;
  }

  //----------

  void startDrag(const std::string& ANode, const SMIE_Pin& APin, float AValue, double ALength, bool AUp) {
    MDragNode   = ANode;
    MDragPin    = APin.name;
    MDragKnob   = SMIE_ValueToKnob(APin,AValue);
    MDragLength = ALength;
    MDragUp     = AUp;
    MDragNumber = false;
    MDragWide   = false;
  }

  //----------

  // up and to the right is more. up to 10 it is like a knob

  void startNumber(const std::string& ANode, const SMIE_Pin& APin, float AValue) {
    startDrag(ANode,APin,AValue,S(300),true);
    MDragNumber = true;
    MDragWide   = !APin.is_log && (APin.max_value - APin.min_value > 10.0f);
    MDragValue  = AValue;
  }

  //----------

  void typeValue(const std::string& ANode, const SMIE_Pin& APin, float AValue) {
    std::string now = SMIE_HasNames(APin) ? SMIE_ShowValue(APin,AValue) : SMIE_FloatToText(AValue);
    std::string node = ANode;
    std::string pin_name = APin.name;
    startTyping(getTypingName(node + "." + pin_name),now,[this,node,pin_name](const std::string& AText) {
      const SMIE_Pin* pin = findInput(node,pin_name);
      if (pin) MDocument->typeValue(node,*pin,AText);
    });
  }

  //----------

  // what comes into a param from something else, as text. it is drawn again when it changes

  bool getWatched(const std::string& ANode, const std::string& APin, float* AValue) {
    if (!MDocument->getShown(ANode,APin,AValue)) return false;
    MWatched.push_back({ ANode, APin, *AValue });
    return true;
  }

  bool isMoving() override {
    for (const Watched& watched : MWatched) {
      float value = 0.0f;
      if (MDocument->getShown(watched.node,watched.pin,&value) && (formatWatched(watched,value) != formatWatched(watched,watched.value))) return true;
    }
    return false;
  }

  //----------

  std::string formatWatched(const Watched& AWatched, float AValue) {
    const SMIE_Pin* pin = findInput(AWatched.node,AWatched.pin);
    return pin ? formatPin(*pin,AValue) : formatValue(AValue);
  }

  //----------

  // "saws1.detune: param, 0 to 1. what the module says about it"

  std::string describePin(const std::string& ANode, const SMIE_Pin& AModulePin, bool AIsInput) {
    const SMIE_Pin& APin = AIsInput ? MDocument->getShownPin(ANode,AModulePin) : AModulePin;
    std::string text = ANode + "." + APin.name + ": " + SMIE_GetPinTypeName(APin.type) + (AIsInput ? " in" : " out");
    std::string unit = APin.unit.empty() ? "" : " " + APin.unit;
    const SMIE_Wire* wire = AIsInput ? MDocument->graph.findInputWire(ANode,APin.name) : nullptr;
    if (AIsInput && (APin.type == SMIE_PIN_PARAM)) {
      if (SMIE_HasNames(APin)) text += std::string(", ") + SMIE_GetShow(APin);
      else text += ", " + SMIE_FloatToText(APin.min_value) + " to " + SMIE_FloatToText(APin.max_value) + unit;
      int node = MDocument->graph.findNode(ANode);
      float value = 0.0f;
      if (!wire && (node >= 0)) text += ", is " + formatPin(APin,SMIE_Graph::getValue(MDocument->graph.nodes[node],APin)) + unit;
      const bool is_moved = wire && !MDocument->graph.findDecider(MDocument->library,ANode,APin.name);
      if (is_moved && (node >= 0)) text += ", the knob is at " + formatPin(APin,SMIE_Graph::getValue(MDocument->graph.nodes[node],APin)) + unit;
      if (wire && getWatched(ANode,APin.name,&value)) text += ", is " + formatPin(APin,value) + unit;
    }
    if (AIsInput && !wire && (APin.type == SMIE_PIN_SIGNAL)) {
      int node = MDocument->graph.findNode(ANode);
      if (node >= 0) text += ", is " + formatSignal(MDocument->graph.nodes[node],APin);
    }
    if (wire) text += std::string(MDocument->graph.isMover(MDocument->library,*wire) ? ", moved by " : ", from ") + wire->from_node + "." + wire->from_pin;
    if (!APin.about.empty()) text += ". " + APin.about;
    return text;
  }

  //----------

  // the value as text. drag it, or double-click to type. AWholeBox: the mouse can be anywhere in ARect, not only on the text

  void drawValue(SAT_Rect ARect, const std::string& ANode, const SMIE_Pin& APin, float AValue, int AAlign, double ASize=0.0, bool AWholeBox=false) {
    std::string name = getTypingName(ANode + "." + APin.name);
    if (MApp->typing.name == name) { drawTyping(ARect); return; }
    std::string text = formatPin(APin,AValue) + (APin.unit.empty() ? "" : " " + APin.unit);
    if (ASize == 0.0) ASize = S(11);
    double width = textWidth(text,ASize) + S(8);
    if (AWholeBox || (width > ARect.w)) width = ARect.w;
    SAT_Rect rect = ARect;
    if (AAlign == 1) rect.x += rect.w - width;
    if (AAlign == 0) rect.x += (rect.w - width) * 0.5;
    rect.w = width;
    drawText(ARect,text,isHover(rect) ? SMIE_ColorText : SMIE_ColorDim,AAlign,ASize);
    SMIE_Pin pin = APin;
    addArea(rect,[this,ANode,pin,AValue]() { startNumber(ANode,pin,AValue); });
    hint(rect,describePin(ANode,APin,true) + "  (drag it, or double-click to type)");
  }

  //----------

  // AAmount: 0 to 1. ABright: the mouse is there

  void drawDial(double AX, double AY, double ARadius, double AAmount, bool ABright) {
    double r = ARadius;
    double begin = M_PI * 0.75;                       // down to the left
    double end = begin + M_PI * 1.5 * AAmount;
    MPainter->setLineWidth(r * 0.16);
    MPainter->setDrawColor(SMIE_ColorBack);
    MPainter->drawArc(AX,AY,r * 0.9,begin,begin + M_PI * 1.5);
    MPainter->setDrawColor(ABright ? SMIE_ColorSignal : SMIE_ColorParam);
    if (AAmount > 0.001) MPainter->drawArc(AX,AY,r * 0.9,begin,end);
    MPainter->setFillColor(SMIE_ColorButton);
    MPainter->fillCircle(AX,AY,r * 0.7);
    MPainter->setDrawColor(SMIE_ColorText);
    MPainter->setLineWidth(r * 0.12);
    MPainter->drawLine(AX + cos(end) * r * 0.3,AY + sin(end) * r * 0.3,AX + cos(end) * r * 0.62,AY + sin(end) * r * 0.62);
  }

  //----------

public:

  // what a signal is when nothing is connected: "0.5", or "the same as left"

  static std::string formatSignal(const SMIE_Node& ANode, const SMIE_Pin& APin) {
    if (SMIE_Graph::hasValue(ANode,APin.name) || APin.same_as.empty()) return SMIE_FloatToText(SMIE_Graph::getValue(ANode,APin));
    return "the same as " + APin.same_as + (APin.or_same_as.empty() ? "" : " or " + APin.or_same_as);
  }

  // as the module wants it: "440.0", "3" or "off"

  static std::string formatPin(const SMIE_Pin& APin, float AValue) {
    std::string text = SMIE_ShowValue(APin,AValue);
    return text.empty() ? formatValue(AValue) : text;
  }

  static std::string formatValue(float AValue) {
    char text[32];
    float size = fabsf(AValue);
    snprintf(text,sizeof(text),(size >= 1000.0f) ? "%.0f" : (size >= 100.0f) ? "%.1f" : (size >= 1.0f) ? "%.2f" : "%.3f",AValue);
    return text;
  }

};

//----------------------------------------------------------------------

inline void SMIE_App::addPanel(const std::string& AId, const std::string& ATitle, SMIE_Panel* APanel) {
  panels.push_back({AId,ATitle,std::shared_ptr<SMIE_Panel>(APanel)});
  if (!focus && APanel->wantsKeys()) focus = APanel;
}

inline void SMIE_App::chooseFocus() {
  if (getFocus()) return;
  for (const PanelInfo& info : panels) {
    if (!info.panel->wantsKeys() || !isPanelVisible(info.id)) continue;
    focus = info.panel.get();
    return;
  }
}

inline std::string SMIE_App::getPanelTitle(const std::string& AId) const {
  for (const PanelInfo& info : panels) {
    if (info.id != AId) continue;
    std::string title = info.panel->getTitle();
    return title.empty() ? info.title : title;
  }
  return AId;
}

inline bool SMIE_App::redirect(const std::string& AId, std::function<void()>* ARun) {
  SMIE_Panel* panel = getFocus();
  return panel && panel->getAction(AId,ARun);
}

//----------------------------------------------------------------------
#endif
