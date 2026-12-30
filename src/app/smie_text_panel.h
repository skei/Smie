#ifndef smie_text_panel_included
#define smie_text_panel_included
//----------------------------------------------------------------------

/*
  a panel that shows a text with line numbers and colors. the text itself is in core/smie_text_buffer.h.
  the c code panel uses it for reading, and the editor for writing
*/

#include "app/smie_panel.h"
#include "core/smie_highlight.h"
#include "core/smie_text_buffer.h"

//----------------------------------------------------------------------

class SMIE_TextPanel
: public SMIE_Panel {

private:

  std::vector<SMIE_TextSpans> MSpans        = {};       // the colors of all lines
  const SMIE_TextBuffer*      MSpansBuffer  = nullptr;
  uint32_t                    MSpansVersion = 0;
  double                      MGutter       = 0.0;      // the line numbers
  bool                        MIsMarking    = false;    // with the mouse
  bool                        MMarkLines    = false;    // whole lines
  size_t                      MMarkFrom     = 0;
  size_t                      MWidest       = 0;        // columns in the longest line
  SAT_Rect                    MSideBar      = {};       // the scroll bar at the bottom. no size: everything can be seen
  double                      MSideSpeed    = 1.0;      // how much a pixel on it scrolls
  bool                        MSideDrag     = false;

protected:

  SMIE_TextBuffer*            MBuffer       = nullptr;  // what is shown, or nullptr
  SMIE_Highlighter::Language  MLanguage     = SMIE_Highlighter::PLAIN;
  bool                        MIsReadOnly   = false;
  double                      MScrollX      = 0.0;
  bool                        MShowCursor   = false;    // scroll so it can be seen
  SAT_Rect                    MTextArea     = {};       // where the text is, with the line numbers
  double                      MLineHeight   = 16.0;
  double                      MCharWidth    = 7.0;

public:

  SMIE_TextPanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

//------------------------------
public: // drawing
//------------------------------

  void drawBuffer(SAT_Rect ARect) {
    fill(ARect,SMIE_ColorBack);
    MTextArea = ARect;
    MSideBar = SAT_Rect(0,0,0,0);
    if (!MBuffer) return;
    updateColors();
    double size = S(12);
    if (MApp->mono_font >= 0) MPainter->selectFont(MApp->mono_font);
    MLineHeight = S(16);
    MCharWidth = textWidth("MMMMMMMMMM",size) / 10.0;
    MGutter = MCharWidth * (std::to_string(MBuffer->getNumLines()).size() + 2);
    if (MGutter < MCharWidth * 5) MGutter = MCharWidth * 5;
    double widest = getWidest() * MCharWidth;
    bool is_wide = (widest > ARect.w - MGutter - S(16));
    if (is_wide) ARect.h = MTextArea.h = fmax(ARect.h - S(12),0.0);      // so the bar isn't on top of the last line
    updateScroll(widest);
    if (is_wide) drawSideBar(widest);

    size_t cursor_line = MBuffer->findLine(MBuffer->getCursor());
    size_t first = (size_t)(MScroll / MLineHeight);
    double text_x = ARect.x + MGutter + S(4) - MScrollX;
    SAT_Rect text_rect = SAT_Rect(ARect.x + MGutter,ARect.y,ARect.w - MGutter,ARect.h);
    MPainter->pushOverlappingClip(ARect);
    for (size_t i=first; i<MBuffer->getNumLines(); i++) {
      double y = ARect.y + S(4) + (i * MLineHeight) - MScroll;
      if (y > ARect.y + ARect.h) break;
      bool here = hasFocus() && (i == cursor_line);
      if (here) fill(SAT_Rect(ARect.x,y,ARect.w,MLineHeight),SMIE_ColorPanel);
      const SMIE_TextMark* mark = findMark(i);
      if (mark) fill(SAT_Rect(ARect.x,y,ARect.w,MLineHeight),SMIE_ColorWrong);
      std::string number = std::to_string(i + 1);
      MPainter->setTextSize(size);
      MPainter->setTextColor(mark ? SMIE_ColorError : (here ? SMIE_ColorText : SMIE_ColorLine));
      MPainter->drawText(ARect.x + MGutter - MCharWidth * (number.size() + 1),y + MLineHeight * 0.5 + size * 0.35,number.c_str());
      MPainter->pushOverlappingClip(text_rect);
      drawMarked(i,text_x,y);
      double end = drawLine(i,text_x,y,size);
      if (mark) {
        MPainter->setTextColor(SMIE_ColorError);
        MPainter->drawText(end + MCharWidth * 3,y + MLineHeight * 0.5 + size * 0.35,mark->text.c_str());
      }
      MPainter->popClip();
    }
    if (hasFocus()) {
      double x = text_x + MBuffer->getColumn(MBuffer->getCursor()) * MCharWidth;
      double y = ARect.y + S(4) + (cursor_line * MLineHeight) - MScroll;
      if (x >= text_rect.x) fill(SAT_Rect(x,y,S(1.5),MLineHeight),SMIE_ColorSignal);
    }

    MPainter->popClip();
    if (MApp->mono_font >= 0) MPainter->selectFont(MPainter->getDefaultFont());
  }

//------------------------------
public: // mouse
//------------------------------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (clickSideBar(AButton)) return;
    if (!MBuffer || !MTextArea.contains(MMouse.x,MMouse.y)) return;
    size_t pos = findMousePos();
    if (AButton == SAT_BUTTON_LEFT) {
      MIsMarking = true;
      MMarkLines = (MMouse.x < MTextArea.x + MGutter);
      if (MMarkLines) {
        MMarkFrom = MBuffer->findLine(pos);
        MBuffer->selectLines(MMarkFrom,MMarkFrom);
      }
      else MBuffer->setCursor(pos,AState & SAT_STATE_SHIFT);
    }
    if (AButton == SAT_BUTTON_RIGHT) {
      if ((pos < MBuffer->getBegin()) || (pos > MBuffer->getEnd())) MBuffer->setCursor(pos,false);
      SMIE_MenuItems items = MApp->makeItems({ "edit.undo", "edit.redo", "edit.cut", "edit.copy", "edit.paste", "edit.select_all" });
      if (items.size() > 2) items[2].line = true;
      MApp->openPopup(MMouse.x,MMouse.y,items);
    }
  }

  void mouseDoubleClick() override {
    if (!MBuffer || !MTextArea.contains(MMouse.x,MMouse.y) || MMarkLines) return;
    MIsMarking = false;
    MBuffer->selectWord();
  }

  void mouseRelease(uint32_t AButton) override { MIsMarking = false; MSideDrag = false; }

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    if (MSideDrag) { MScrollX += ADeltaX * MSideSpeed; return; }
    if (!MIsMarking || !MBuffer || ((ADeltaX == 0.0) && (ADeltaY == 0.0))) return;
    size_t pos = findMousePos();
    if (MMarkLines) MBuffer->selectLines(MMarkFrom,MBuffer->findLine(pos));
    else MBuffer->setCursor(pos,true);
    MShowCursor = true;
  }

  void mouseWheel(double ASteps) override { MScroll -= ASteps * MLineHeight * 3.0; }

  SAT_Rect getScrollTrack() override { return MTextArea; }
  double getScrollView() override { return MTextArea.h; }

  int32_t getCursorShape() override {
    return (MBuffer && (MMouse.x > MTextArea.x + MGutter) && MTextArea.contains(MMouse.x,MMouse.y)) ? SAT_CURSOR_IBEAM : SAT_CURSOR_DEFAULT;
  }

//------------------------------
public: // keyboard
//------------------------------

  bool wantsKeys() override { return true; }

  bool keyPress(const SMIE_Key& AKey) override {
    if (!MBuffer || AKey.alt) return false;
    bool used = MBuffer->moveKey(AKey.name,AKey.ctrl,AKey.shift,getPage());
    if (!used && !MIsReadOnly) {
      used = MBuffer->editKey(AKey.name,AKey.ctrl,AKey.shift);
      if (!used && !AKey.text.empty()) {
        MBuffer->type(AKey.text);
        used = true;
      }
    }
    if (used) MShowCursor = true;
    return used;
  }

  //----------

  bool getAction(const std::string& AId, std::function<void()>* ARun) override {
    if (!MBuffer) return false;
    SMIE_TextBuffer* buffer = MBuffer;
    SMIE_Clipboard* clipboard = MApp->clipboard;
    bool can_write = !MIsReadOnly;
    bool marked = buffer->hasSelection();
    std::function<void()> run;
    if (AId == "edit.copy")             { if (marked) run = [=]() { clipboard->setText(buffer->getSelected()); }; }
    else if (AId == "edit.select_all")  run = [=]() { buffer->selectAll(); };
    else if (AId == "edit.cut")         { if (marked && can_write) run = [=]() { clipboard->setText(buffer->getSelected()); buffer->erase(); MShowCursor = true; }; }
    else if (AId == "edit.paste")       { if (can_write) run = [=]() { buffer->insert(clipboard->getText()); MShowCursor = true; }; }
    else if (AId == "edit.delete")      { if (marked && can_write) run = [=]() { buffer->erase(); MShowCursor = true; }; }
    else if (AId == "edit.duplicate")   {}
    else if (AId == "edit.undo")        { if (can_write && buffer->canUndo()) run = [=]() { buffer->undo(); MShowCursor = true; }; }
    else if (AId == "edit.redo")        { if (can_write && buffer->canRedo()) run = [=]() { buffer->redo(); MShowCursor = true; }; }
    else return false;
    *ARun = run;
    return true;
  }

//------------------------------
protected:
//------------------------------

  void setLanguage(SMIE_Highlighter::Language ALanguage) {
    MLanguage = ALanguage;
    MSpansBuffer = nullptr;           // find the colors again
  }

  size_t getPage() const {
    double lines = MTextArea.h / MLineHeight - 1.0;
    return (lines > 1.0) ? (size_t)lines : 1;
  }

  const SMIE_TextMark* findMark(size_t ALine) const {
    for (const SMIE_TextMark& mark : MBuffer->marks) if (mark.line == ALine) return &mark;
    return nullptr;
  }

//------------------------------
private:
//------------------------------

  size_t findMousePos() const {
    double line = (MMouse.y - MTextArea.y - S(4) + MScroll) / MLineHeight;
    double column = (MMouse.x - MTextArea.x - MGutter - S(4) + MScrollX) / MCharWidth;
    return MBuffer->findPos((line > 0.0) ? (size_t)line : 0,column);
  }

  //----------

  void updateColors() {
    if ((MSpansBuffer == MBuffer) && (MSpansVersion == MBuffer->getVersion())) return;
    MSpansBuffer = MBuffer;
    MSpansVersion = MBuffer->getVersion();
    MSpans.clear();
    MWidest = 0;
    SMIE_Highlighter highlighter(MLanguage);
    for (size_t i=0; i<MBuffer->getNumLines(); i++) {
      MSpans.push_back(highlighter.nextLine(MBuffer->getLine(i)));
      MWidest = std::max(MWidest,(size_t)MBuffer->getColumn(MBuffer->getLineEnd(i)));
    }
  }

  //----------

  // the text of a mistake is at the end of its line

  size_t getWidest() const {
    size_t result = MWidest;
    for (const SMIE_TextMark& mark : MBuffer->marks) if (mark.line < MBuffer->getNumLines()) result = std::max(result,(size_t)MBuffer->getColumn(MBuffer->getLineEnd(mark.line)) + 3 + mark.text.size());
    return result;
  }

  //----------

  // MTextArea stops above it

  void drawSideBar(double AWidest) {
    double view = MTextArea.w - MGutter;
    double all = AWidest + S(16);
    double track = view - S(12);
    if (track < S(40)) return;
    double length = fmax(track * view / all,S(24));
    MSideSpeed = (all - view) / (track - length);
    MSideBar = SAT_Rect(MTextArea.x + MGutter + MScrollX / MSideSpeed,MTextArea.y + MTextArea.h + S(3),length,S(6));
    fill(MSideBar,(MSideDrag || isOnSideBar()) ? SMIE_ColorDim : SMIE_ColorLine,S(3));
  }

  bool isOnSideBar() const {
    return (MSideBar.w > 0.0) && isHover(SAT_Rect(MTextArea.x + MGutter,MTextArea.y + MTextArea.h,MTextArea.w - MGutter,S(12)));
  }

  // beside the bar: it jumps to the mouse

  bool clickSideBar(uint32_t AButton) {
    if (!isOnSideBar()) return false;
    if (AButton != SAT_BUTTON_LEFT) return true;
    MSideDrag = true;
    if ((MMouse.x < MSideBar.x) || (MMouse.x > MSideBar.x + MSideBar.w)) MScrollX += (MMouse.x - MSideBar.x - MSideBar.w * 0.5) * MSideSpeed;
    return true;
  }

  //----------

  void updateScroll(double AWidest) {
    double width = MTextArea.w - MGutter - S(8);
    MContentHeight = MBuffer->getNumLines() * MLineHeight + S(8);
    if (MShowCursor) {
      double y = MBuffer->findLine(MBuffer->getCursor()) * MLineHeight;
      double x = MBuffer->getColumn(MBuffer->getCursor()) * MCharWidth;
      if (y < MScroll) MScroll = y;
      if (y > MScroll + MTextArea.h - MLineHeight - S(8)) MScroll = y - MTextArea.h + MLineHeight + S(8);
      if (x < MScrollX + MCharWidth * 4) MScrollX = x - MCharWidth * 4;
      if (x > MScrollX + width - MCharWidth * 2) MScrollX = x - width + MCharWidth * 2;
      MShowCursor = false;
    }
    if (MScroll > MContentHeight - MTextArea.h) MScroll = MContentHeight - MTextArea.h;
    if (MScroll < 0.0) MScroll = 0.0;
    MScrollX = fmin(MScrollX,AWidest + S(16) - (MTextArea.w - MGutter));
    if (MScrollX < 0.0) MScrollX = 0.0;
  }

  //----------

  void drawMarked(size_t ALine, double AXpos, double AYpos) {
    size_t begin = MBuffer->getLineStart(ALine);
    size_t end = MBuffer->getLineEnd(ALine);
    if (!MBuffer->hasSelection() || (MBuffer->getBegin() > end) || (MBuffer->getEnd() <= begin)) return;
    double first = (MBuffer->getBegin() > begin) ? MBuffer->getColumn(MBuffer->getBegin()) : 0.0;
    double last = (MBuffer->getEnd() > end) ? MBuffer->getColumn(end) + 0.5 : MBuffer->getColumn(MBuffer->getEnd());
    fill(SAT_Rect(AXpos + first * MCharWidth,AYpos,(last - first) * MCharWidth,MLineHeight),SMIE_ColorMarked);
  }

  //----------

  // returns where it ends. only what can be seen is drawn

  double drawLine(size_t ALine, double AXpos, double AYpos, double ASize) {
    const SAT_Color colors[] = { SMIE_ColorText, SMIE_ColorComment, SMIE_ColorWord, SMIE_ColorNumber, SMIE_ColorString, SMIE_ColorSection };
    std::string line = MBuffer->getLine(ALine);
    const SMIE_TextSpans& spans = MSpans[ALine];
    double y = AYpos + MLineHeight * 0.5 + ASize * 0.35;
    double left = MTextArea.x;
    double right = MTextArea.x + MTextArea.w;
    size_t column = 0;
    size_t span = 0;
    std::string part;
    size_t part_column = 0;
    int part_color = 0;
    auto flush = [&]() {
      if (part.find_first_not_of(' ') != std::string::npos) {
        MPainter->setTextColor(colors[part_color]);
        MPainter->drawText(AXpos + part_column * MCharWidth,y,part.c_str());
      }
      part.clear();
    };
    for (size_t i=0; i<line.size(); ) {
      while ((span < spans.size()) && (i >= spans[span].end)) span++;
      int color = ((span < spans.size()) && (i >= spans[span].begin)) ? spans[span].color : 0;
      if ((color != part_color) || (line[i] == '\t')) flush();
      size_t end = i + 1;
      while ((end < line.size()) && ((line[end] & 0xc0) == 0x80)) end++;
      double x = AXpos + column * MCharWidth;
      if ((line[i] != '\t') && (x > left - MCharWidth) && (x < right)) {
        if (part.empty()) { part_column = column; part_color = color; }
        part += line.substr(i,end - i);
      }
      column = SMIE_TextBuffer::nextColumn(column,line[i]);
      i = end;
    }
    flush();
    return AXpos + column * MCharWidth;
  }

};

//----------------------------------------------------------------------
#endif
