#ifndef smie_dialog_included
#define smie_dialog_included
//----------------------------------------------------------------------

/*
  the box in the middle of the window, when smie asks for something. see SMIE_App::askText

  it is a panel, but the shell draws it on top of the others, and it isn't in the layout
*/

#include "app/smie_panel.h"

//----------------------------------------------------------------------

class SMIE_Dialog
: public SMIE_Panel {

public:

  SMIE_Dialog(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

  double getHeight() { return MApp->ask.files ? S(440) : S(140); }

  // a click in the box doesn't end it. this comes after the click has done what it should

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (MApp->ask.done) MApp->continueAsk();
  }

  // the first click has already chosen it

  void mouseDoubleClick() override {
    if (!MApp->ask.files || MApp->ask.files->isNew() || !isHover(MListRect) || (MApp->ask.files->find(MApp->ask.text) < 0)) return;
    MApp->finishAsk();
  }

  void mouseWheel(double ASteps) override { if (MApp->ask.files) SMIE_Panel::mouseWheel(ASteps); }
  SAT_Rect getScrollTrack() override { return MListRect; }
  double getScrollView() override { return MListRect.h; }

  //----------

  void draw() override {
    SMIE_App::Ask* ask = &MApp->ask;
    SAT_Rect rect = getRect();
    fill(rect,SMIE_ColorNode,S(4));
    frame(rect,SMIE_ColorSignal,S(1),S(4));
    double x = rect.x + S(16);
    double width = rect.w - S(32);
    double y = rect.y + rect.h - S(38);
    std::string text = SMIE_Config::trim(MApp->typing.edit.getText()), now = text;
    if (ask->files) {
      if (SMIE_FileList::clean(text) != text) {
        text = SMIE_FileList::clean(text);
        MApp->typing.edit.start(text);
        MApp->typing.edit.setMaxSize(1000);
        MApp->typing.edit.setCursor(text.size(),false);
      }
      if (text != MText) ask->chosen = -1;
      ask->files->update(text);
      now = ask->files->pick(text,ask->chosen);
      listen(now);
      drawFiles(SAT_Rect(x,rect.y + S(96),width,y - rect.y - S(108)),text);
    }
    else MContentHeight = 0.0;
    if (ask->files && ask->can_listen) {
      SAT_Rect listen(x,y,S(100),S(24));
      hint(listen,"plays the file you point out, before you choose it");
      drawButton(listen,MApp->can_listen ? "Listen: on" : "Listen: off",[this]() {
        MApp->can_listen = !MApp->can_listen;
        MApp->saveLayout();
        MHeard = "";
        if (!MApp->can_listen) MDocument->listen("");
      });
    }
    std::string button = ask->button(now);
    if (ask->files && ask->files->isNew() && ask->files->isFolder(ask->chosen)) button = "Open";
    if (button.empty() && ask->files && (now != text) && (now.back() == '/')) button = "Open";
    drawText(SAT_Rect(x,rect.y + S(12),width,S(20)),ask->title,SMIE_ColorText,-1,S(14));
    if (ask->instead) drawText(SAT_Rect(x,rect.y + S(40),width,S(26)),ask->instead(),SMIE_ColorSignal,-1,S(16));
    else drawTyping(SAT_Rect(x,rect.y + S(40),width,S(26)));
    drawText(SAT_Rect(x,rect.y + S(72),width,S(18)),MWrong.empty() ? ask->about(now) : MWrong,SMIE_ColorDim,-1,S(11));
    double size = fmax(textWidth(button,S(12)) + S(24),S(80));
    double right = rect.x + rect.w - S(16);
    drawButton(SAT_Rect(right - size,y,size,S(24)),button.empty() ? ((!ask->files || ask->files->isNew()) ? "Save" : ask->can_listen ? "Use it" : "Open") : button,[this]() { MApp->finishAsk(); },true,0,!button.empty());
    drawButton(SAT_Rect(right - size - S(88),y,S(80),S(24)),"Cancel",[this]() { MApp->ask = {}; });
    if (ask->skip) drawButton(SAT_Rect(x,y,S(110),S(24)),ask->skip_title(),[this]() { MApp->ask.skip(); });
  }

private:

  SAT_Rect    MListRect = {};
  std::string MText     = "";         // the last time it was drawn
  std::string MFolder   = "";
  int         MChosen   = -1;
  std::shared_ptr<SMIE_FileList> MFiles = nullptr;    // the box we were in the last time
  std::string MHeard    = "";         // the file that is, or was, played
  std::string MWrong    = "";         // why it can't be played

  // a file is played when it is marked or typed, but not the one that is there from the beginning

  void listen(const std::string& AText) {
    bool is_new = (MApp->ask.files != MFiles);
    MFiles = MApp->ask.files;
    if (!is_new && (AText == MHeard)) return;
    MHeard = AText;
    MWrong = "";
    if (is_new || !MApp->ask.can_listen || !MApp->can_listen) return;
    bool is_file = !MApp->ask.button(AText).empty();
    std::string error = MDocument->listen(is_file ? AText : "");
    if (!error.empty()) MWrong = error.substr(error.rfind(": ") == std::string::npos ? 0 : error.rfind(": ") + 2);
  }

  // one click opens a folder, or writes the name of a file

  void drawFiles(SAT_Rect ARect, const std::string& AText) {
    const std::vector<SMIE_FileList::Item>& items = MApp->ask.files->getItems();
    const double line = S(20);
    int chosen = (MApp->ask.chosen >= 0) ? MApp->ask.chosen : MApp->ask.files->find(AText);
    MListRect = ARect;
    MContentHeight = line * items.size();
    if ((MApp->ask.files->getFolder() != MFolder) || ((chosen < 0) && (AText != MText))) MScroll = 0.0;
    if ((chosen != MChosen) && (chosen >= 0)) {             // so it can be seen
      if (line * chosen < MScroll) MScroll = line * chosen;
      if (line * (chosen + 1) > MScroll + ARect.h) MScroll = line * (chosen + 1) - ARect.h;
    }
    MScroll = fmax(fmin(MScroll,MContentHeight - ARect.h),0.0);
    MFolder = MApp->ask.files->getFolder();
    MText = AText;
    MChosen = chosen;
    fill(ARect,SMIE_ColorBack,S(3));
    MPainter->pushOverlappingClip(ARect);
    for (size_t i=0; i<items.size(); i++) {
      SAT_Rect row(ARect.x,ARect.y + line * i - MScroll,ARect.w - S(12),line);
      if ((row.y + line < ARect.y) || (row.y > ARect.y + ARect.h)) continue;
      const SMIE_FileList::Item& item = items[i];
      if ((int)i == chosen) fill(row,SMIE_ColorLine,S(3));
      else if (isHover(row) && isHover(ARect)) fill(row,SMIE_ColorHover,S(3));
      if (item.is_folder) drawFolder(row.x + S(8),row.y + S(5));
      drawText(SAT_Rect(row.x + S(26),row.y,row.w - S(32),line),item.title,SMIE_ColorText);
      SAT_Rect seen(row.x,fmax(row.y,ARect.y),row.w,fmin(row.y + line,ARect.y + ARect.h) - fmax(row.y,ARect.y));
      std::string text = MApp->ask.files->getText(item,AText);
      addArea(seen,[this,text]() { MApp->ask.text = text; MApp->ask.chosen = -1; MHeard = ""; });
    }
    if (!MApp->ask.files->canRead()) drawText(ARect,MApp->ask.files->isNew() ? "a new folder, if it can be made" : "there is no such folder, or it can't be read",SMIE_ColorDim,0);
    MPainter->popClip();
  }

  void drawFolder(double AX, double AY) {
    fill(SAT_Rect(AX,AY,S(6),S(4)),SMIE_ColorDim,S(1));
    fill(SAT_Rect(AX,AY + S(2),S(12),S(8)),SMIE_ColorDim,S(1));
  }

};

//----------------------------------------------------------------------
#endif
