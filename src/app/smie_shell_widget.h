#ifndef smie_shell_widget_included
#define smie_shell_widget_included
//----------------------------------------------------------------------

/*
  the window: menu, toolbar, panels, and a line for messages. the only widget in smie.

  panels can be moved: drag a tab to the middle of another panel to stack them, or to one
  of the edges to put it beside. drag between the panels to change their size

  a tab that is dropped outside gets a window of its own. there is one SMIE_Shell in each window. the one
  in the main window makes the others, and does everything that should only be done once. each window
  has its own thread, but only one of them can do something at a time (SMIE_Document::mutex)
*/

#include "gui/sat_window.h"
#include "gui/widget/sat_visual_widget.h"
#include "app/smie_app_knobs.h"
#include "app/smie_dialog.h"
#include "app/smie_frame.h"
#include "app/smie_panel.h"
#include "app/smie_x_clipboard.h"
#include "front/smie_opengl.h"

//----------------------------------------------------------------------

class SMIE_Shell
: public SAT_VisualWidget
, public SMIE_Drawing {

private:

  enum Action { NOTHING, PANEL, DIVIDER, TAB };

  struct TabArea {
    SAT_Rect    rect;
    std::string panel;
    SAT_Rect    close = {};       // the x, if it is shown
  };

  struct MenuPart {
    const SMIE_MenuItems*   items   = nullptr;
    SAT_Rect                rect    = {};
    std::vector<SAT_Rect>   lines   = {};
    double                  scroll  = 0.0;
  };

  struct Window {                 // one of the others
    SMIE_FloatPtr place;
    SMIE_Frame*   frame   = nullptr;
    SAT_Window*   window  = nullptr;
  };

  SMIE_FloatPtr         MFloat        = nullptr;  // nullptr in the main window
  SMIE_Layout*          MLayout       = nullptr;
  xcb_window_t          MWindow       = 0;
  int                   MMonoFont     = -2;       // not looked for yet, every window has its own fonts
  std::vector<Window>   MWindows      = {};       // only used by the main window
  double                MSaveDelay    = 0.0;      // seconds, until the place of the windows is saved
  std::string           MOtherHint    = "";
  SMIE_Keyboard*        MKeyboard     = nullptr;
  SMIE_KnobUpdater      MKnobs    = {};           // the ones on midi keyboards
  SMIE_Dialog           MDialog;                  // when smie asks for something
  std::unique_ptr<SMIE_Outline> MOutline = nullptr; // while a tab is dragged outside
  std::unique_ptr<SMIE_XClipboard> MClipboard = nullptr;
  std::vector<TabArea>  MTabAreas     = {};
  std::vector<MenuPart> MMenuParts    = {};       // the open menu, and the ones beside it
  uint32_t              MOpened       = 0;        // see SMIE_App::num_windows
  std::vector<size_t>   MMenuPath     = {};       // which lines have the menu beside them open
  std::vector<TabArea>  MMenuAreas    = {};       // the titles in the menu bar
  std::string           MOpenMenu     = "";       // or empty
  Action                MAction       = NOTHING;
  SMIE_Panel*           MHoverPanel   = nullptr;
  SMIE_Panel*           MActivePanel  = nullptr;  // gets the mouse until the button is released
  uint32_t              MActiveButton = 0;
  SMIE_LayoutNode*      MSplit        = nullptr;  // the divider being dragged
  size_t                MSplitIndex   = 0;
  std::string           MTab          = "";       // the tab that was clicked
  bool                  MIsDragging   = false;    // the tab has moved enough
  SAT_Point             MClick        = {-1,-1};
  bool                  MSamePlace    = false;    // as the previous click
  int32_t               MCursorShape  = SAT_CURSOR_DEFAULT;
  uint32_t              MNumMessages  = 0;
  double                MMessageAge   = 0.0;      // seconds
  std::string           MOldHint      = "";       // was there when the last message came. the message is more important

  // timer

  double                MSeconds      = 0.0;
  uint32_t              MRevision     = 0;
  uint32_t              MSignsRevision = 0;
  uint32_t              MNumBroken    = 0;
  uint32_t              MNumNotes     = 0;
  uint32_t              MNumInputs    = 0;
  float                 MSongTempo    = 0.0f;
  bool                  MSongPlays    = false;
  SAT_Rect              MTempoRect    = SAT_Rect(0,0,0,0);
  std::vector<uint32_t> MKeysDown     = {};       // the ones a panel has used

public:

  SMIE_Shell(SMIE_App* AApp, SAT_Window* AWindow, SMIE_FloatPtr AFloat=nullptr)
  : SAT_VisualWidget(SAT_Rect(0,0,0,0))
  , MDialog(AApp) {
    MApp = AApp;
    MDocument = &AApp->document;
    MFloat = AFloat;
    MLayout = AFloat ? &AFloat->layout : &AApp->layout;
    MWindow = AWindow->getXcbWindow();
    MKeyboard = new SMIE_Keyboard(AWindow);
    if (!MFloat) MClipboard.reset(new SMIE_XClipboard());
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MApp->shells.push_back(this);
    if (!MFloat) {
      MApp->endTyping(false);                     // left from the last time the window was open
      MApp->popup = {};
      MApp->drag = {};
      MApp->drag_tab = "";
      MApp->other_hint = "";
      MApp->clipboard = MClipboard.get();
      MApp->shell = this;
    }
    setHint("");
    Options.wantHoverEvents = true;
    Options.autoCursor = false;
    Layout.flags = SAT_WIDGET_LAYOUT_ANCHOR_TOP_LEFT | SAT_WIDGET_LAYOUT_STRETCH_ALL;
  }

  virtual ~SMIE_Shell() {
    closeWindows();
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MApp->shells.erase(std::remove(MApp->shells.begin(),MApp->shells.end(),this),MApp->shells.end());
    if (MApp->popup.shell == this) MApp->popup = {};
    if (MApp->over.shell == this) MApp->over = {};
    if (MApp->ask.shell == this) { MApp->ask = {}; MDocument->listen(""); }
    if (MApp->shell == this) MApp->shell = MApp->shells.empty() ? nullptr : MApp->shells[0];
    if (isDragging()) cancelDrag();
    for (uint32_t key : MKeysDown) for (const auto& info : MApp->panels) info.panel->keyRelease(key);
    if (!MFloat) MApp->clipboard = &MApp->own_clipboard;
    MOutline.reset();                             // it uses the connection of the keyboard
    delete MKeyboard;
  }

//------------------------------
private: // drawing
//------------------------------

  void setMouse(double AXpos, double AYpos) {
    MMouse = SAT_Point(AXpos,AYpos);
    MApp->mouse_x = AXpos;
    MApp->mouse_y = AYpos;
  }

  //----------

  void draw() {
    if (MMonoFont == -2) loadFont();
    MApp->mono_font = MMonoFont;
    SAT_Rect rect = getRect();
    fill(rect,SMIE_ColorBar);
    MMenuAreas.clear();
    MTabAreas.clear();
    MApp->hint = "";
    SAT_Point mouse = MMouse;
    if (!MApp->popup.items.empty() || MApp->isAsking()) MMouse = SAT_Point(-1,-1);      // what is under a menu, isn't under the mouse
    if (!MFloat && MApp->show_menu)         drawMenuBar(takeTop(&rect,24));
    if (!MFloat && !MApp->toolbar.empty())  drawToolbar(takeTop(&rect,34));
    SAT_Rect status = SAT_Rect(rect.x,rect.y + rect.h - S(22),rect.w,S(22));
    if (hasStatus()) rect.h -= S(22);
    double gap = S(1);
    rect.y += gap;
    rect.h -= gap * 2.0;
    MLayout->arrange({ rect.x, rect.y, rect.w, (rect.h > 0.0) ? rect.h : 0.0 },MApp->scale);
    for (SMIE_LayoutNode* tabs : MLayout->getTabs()) drawTabs(tabs);
    if (hasPopup()) {
      layoutPopup();
      MApp->hint = "";
      size_t part, line;
      if (findMenuLine(mouse.x,mouse.y,&part,&line)) {
        const SMIE_MenuItem& item = (*MMenuParts[part].items)[line];
        if (!item.about.empty()) MApp->hint = item.title + ": " + item.about;
      }
    }
    if (!MFloat && MApp->hint.empty()) MApp->hint = MApp->other_hint;
    if (MFloat && (mouse.x >= 0.0)) MApp->other_hint = MApp->hint;    // the main window shows it
    MOtherHint = MApp->other_hint;
    if (!MApp->drag_tab.empty() && !MApp->over.shell) MApp->hint = "Let go, and it gets a window of its own";
    if (hasStatus()) drawStatus(status);
    if (MApp->over.shell == this) {
      if (!MApp->drag_tab.empty()) drawDropPlace();
      if (!MApp->drag.title.empty()) drawDragged(MApp->drag.title);
    }
    MMouse = mouse;
    if (hasDialog()) drawDialog();
    drawPopup();
  }

  //----------

  bool hasDialog() const { return MApp->isAsking() && (MApp->ask.shell == this); }

  SAT_Rect getDialogRect() {
    SAT_Rect rect = getRect();
    double width = fmin(S(420),rect.w - S(20));
    double height = fmin(MDialog.getHeight(),fmax(rect.h - S(10),S(140)));
    return SAT_Rect(round((rect.w - width) * 0.5),round(fmax((rect.h - height) * 0.35,0.0)),width,height);
  }

  // nothing else can be clicked until it is gone

  void drawDialog() {
    fill(getRect(),SAT_Color(0.0,0.0,0.0,0.35));
    MAreas.clear();
    MMenuAreas.clear();
    MTabAreas.clear();
    MDialog.paint(MPainter,getDialogRect());
  }

  //----------

  bool hasStatus() const { return MApp->show_status && !MFloat; }

  bool hasPopup() const { return !MApp->popup.items.empty() && (MApp->popup.shell == this); }

  //----------

  // the last message, or something about what is under the mouse

  void drawStatus(SAT_Rect ARect) {
    fill(ARect,SMIE_ColorPanel);
    std::string name = MApp->hint.substr(0,MApp->hint.find(':'));     // the rest of it can change
    if (MNumMessages != MDocument->num_messages) {
      MOldHint = name;
      MMessageAge = 0.0;
    }
    else if (name != MOldHint) MOldHint = "";
    MNumMessages = MDocument->num_messages;
    SAT_Rect text = SAT_Rect(ARect.x + S(10),ARect.y,ARect.w - S(20),ARect.h);
    if (!MApp->hint.empty() && MOldHint.empty()) { drawText(text,MApp->hint,SMIE_ColorText); return; }
    if (isMessageOld()) return;
    drawText(text,MDocument->message,MDocument->is_error ? SMIE_ColorError : SMIE_ColorDim);
    std::function<void()> place = MDocument->is_error ? MApp->findPlace(MDocument->message) : nullptr;
    if (place) addArea(ARect,place);
  }

  // messages go away after a while. mistakes in a module or a graph stay, and everything is in the log

  bool isMessageOld() {
    if (MDocument->message.empty() || MDocument->isExporting()) return false;
    if (!MDocument->is_error) return MMessageAge > 8.0;
    SMIE_Problem problem;
    return (MMessageAge > 20.0) && !problem.parse(MDocument->message);
  }

  //----------

  SAT_Rect takeTop(SAT_Rect* ARect, double AHeight) {
    SAT_Rect result = SAT_Rect(ARect->x,ARect->y,ARect->w,S(AHeight));
    ARect->y += result.h;
    ARect->h -= result.h;
    fill(result,SMIE_ColorPanel);
    return result;
  }

  //----------

  void drawMenuBar(SAT_Rect ARect) {
    double x = ARect.x + S(4);
    for (const std::string& menu : MApp->getMenus()) {
      SAT_Rect rect = SAT_Rect(x,ARect.y,textWidth(menu,S(12)) + S(16),ARect.h);
      if (isHover(rect) || (menu == MOpenMenu)) fill(rect,SMIE_ColorButton);
      drawText(rect,menu,SMIE_ColorText,0);
      MMenuAreas.push_back({ rect, menu });
      x += rect.w;
    }
  }

  //----------

  void drawToolbar(SAT_Rect ARect) {
    double x = ARect.x + S(8);
    for (const std::string& item : MApp->toolbar) {
      const SMIE_Action* action = MApp->actions.find(item);
      if (!action) { x += S(10); continue; }
      double width = textWidth(action->title,S(12)) + S(20);
      std::string id = action->id;
      SAT_Rect rect = SAT_Rect(x,ARect.y + S(6),width,S(22));
      drawButton(rect,action->title,[this,id]() { MApp->actions.run(id); },action->checked && action->checked(),0,MApp->actions.isEnabled(*action));
      std::string shortcut = MApp->actions.getShortcut(id);
      std::string about = SMIE_Actions::getAbout(*action);
      hint(rect,action->title + ": " + about + (shortcut.empty() ? "" : about.empty() ? shortcut : " (" + shortcut + ")"));
      x += width + S(5);
    }

    // the song, when there is no daw. the wheel changes the tempo too

    MTempoRect = SAT_Rect(0,0,0,0);
    if (MApp->own_host && MApp->has_sound) {
      x += S(10);
      SAT_Rect play = SAT_Rect(x,ARect.y + S(6),S(46),S(22));
      bool is_playing = MApp->own_host->is_playing;
      drawButton(play,is_playing ? "Stop" : "Play",[this]() { MApp->actions.run("song.play"); },is_playing,0);
      std::string shortcut = MApp->actions.getShortcut("song.play");
      hint(play,std::string(is_playing ? "Stop" : "Play") + ": " + SMIE_GetActionHelp("song.play") + (shortcut.empty() ? "" : " (" + shortcut + ")"));
      MTempoRect = SAT_Rect(x + S(51),play.y,S(78),S(22));
      char tempo[32];
      snprintf(tempo,sizeof(tempo),"%.5g bpm",MApp->own_host->getTempo());
      drawButton(MTempoRect,tempo,[this]() { MApp->actions.run("song.tempo"); });
      hint(MTempoRect,(MApp->own_host->getTempo() != MApp->own_host->tempo) ? "Tempo: from another program in JACK" : "Tempo: click to write it, or use the wheel");
      x = MTempoRect.x + MTempoRect.w + S(5);
    }

    // the sound going out. the right end is 0 dB

    SAT_Rect meter = SAT_Rect(ARect.x + ARect.w - S(108),ARect.y + S(13),S(100),S(8));
    if (meter.x < x) return;
    if (!MApp->has_sound) {
      if (MApp->getFocus()) drawText(SAT_Rect(x + S(12),ARect.y,ARect.x + ARect.w - x - S(24),ARect.h),MApp->getFocus()->getTitle(),SMIE_ColorDim,0,S(14));
      return;
    }
    fill(meter,SMIE_ColorBack,S(2));
    double amount = (MApp->peak > 0.0) ? 1.0 + (20.0 * log10(MApp->peak)) / 60.0 : 0.0;
    if (amount > 1.0) amount = 1.0;
    SAT_Rect name = SAT_Rect(x + S(12),ARect.y,meter.x - S(12) - (x + S(12)),ARect.h);
    if (amount > 0.0) {
      meter.w *= amount;
      fill(meter,(MApp->peak > 1.0) ? SMIE_ColorError : SMIE_ColorParam,S(2));
    }
    std::string track = MDocument->signs.getTrack();
    if (name.w > 0) drawText(name,MDocument->graph.info.name + (MDocument->isModified() ? " *" : "") + (track.empty() ? "" : "   on " + track),SMIE_ColorDim,0,S(14));
  }

  //----------

  // a place without panels, so the ones around it keep their size

  void drawEmpty(SMIE_LayoutNode* ATabs, SAT_Rect ARect) {
    fill(ARect,SMIE_ColorBar);
    drawText(ARect,"drag a tab here, or open one from the View menu",SMIE_ColorDim,0);
    if (!ATabs->is_kept) return;
    SAT_Rect close = SAT_Rect(ARect.x + ARect.w - S(20),ARect.y + S(4),S(14),S(14));
    drawCross(close);
    hint(close,"take away this empty place, and let the others have it");
    addArea(close,[this,ATabs]() { MLayout->removeEmpty(ATabs); MApp->saveLayout(); });
  }

  //----------

  void drawTabs(SMIE_LayoutNode* ATabs) {
    SAT_Rect rect = SAT_Rect(ATabs->box.x,ATabs->box.y,ATabs->box.w,ATabs->box.h);
    fill(rect,SMIE_ColorPanel);
    if (ATabs->panels.empty()) { drawEmpty(ATabs,rect); return; }
    if (MApp->show_tabs || (ATabs->panels.size() > 1)) {
      SAT_Rect row = SAT_Rect(rect.x,rect.y,rect.w,S(22));
      rect.y += row.h;
      rect.h -= row.h;
      fill(row,SMIE_ColorBar);
      MPainter->pushOverlappingClip(row);
      double x = row.x;
      double most = row.w / ATabs->panels.size();   // so all of them can be seen
      for (size_t i=0; i<ATabs->panels.size(); i++) {
        std::string title = MApp->getPanelTitle(ATabs->panels[i]);
        double width = textWidth(title,S(12)) + S(32);
        if (width > most) width = most;
        SAT_Rect tab = SAT_Rect(x,row.y,width,row.h);
        bool active = (i == ATabs->active);
        if (active || isHover(tab)) fill(tab,active ? SMIE_ColorPanel : SMIE_ColorButton);
        drawText(SAT_Rect(tab.x + S(4),tab.y,tab.w - S(8),tab.h),title,active ? SMIE_ColorText : SMIE_ColorDim,0);
        SAT_Rect close = {};
        if (isHover(tab) && (MAction == NOTHING) && (tab.w > S(40)) && MApp->popup.items.empty()) {
          close = SAT_Rect(tab.x + tab.w - S(17),tab.y + S(4),S(14),S(14));
          drawCross(close);
        }
        if (active && MApp->findPanel(ATabs->panels[i])->wantsKeys() && (MApp->getFocus() == MApp->findPanel(ATabs->panels[i]))) {
          fill(SAT_Rect(tab.x,tab.y,tab.w,S(2)),SMIE_ColorSignal);      // the keys go here
        }
        MTabAreas.push_back({ tab, ATabs->panels[i], close });
        x += width;
      }
      MPainter->popClip();
    }
    SMIE_Panel* panel = MApp->findPanel(ATabs->panels[ATabs->active]);
    if (panel && (rect.w > 1.0) && (rect.h > 1.0)) panel->paint(MPainter,rect);
  }

  //----------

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

  void drawDropPlace() {
    SMIE_DockSide side = SMIE_DOCK_TAB;
    int index = -1;
    SMIE_LayoutNode* target = findDropPlace(MApp->over.x,MApp->over.y,&side,&index);
    if (target && (index >= 0)) {                   // between two tabs
      double x = target->box.x;
      for (const TabArea& area : MTabAreas) if (MLayout->findPanel(area.panel) == target) { if (index-- == 0) break; x = area.rect.x + area.rect.w; }
      fill(SAT_Rect(fmax(x - S(1.5),target->box.x),target->box.y,S(3),S(22)),SMIE_ColorParam);
    }
    else if (target) {
      SAT_Rect rect = SAT_Rect(target->box.x,target->box.y,target->box.w,target->box.h);
      double part = (target->type == SMIE_LayoutNode::TABS) ? 0.5 : 0.1;
      if ((side == SMIE_DOCK_LEFT) || (side == SMIE_DOCK_RIGHT)) rect.w *= part;
      if ((side == SMIE_DOCK_TOP) || (side == SMIE_DOCK_BOTTOM)) rect.h *= part;
      if (side == SMIE_DOCK_RIGHT)  rect.x = target->box.x + target->box.w - rect.w;
      if (side == SMIE_DOCK_BOTTOM) rect.y = target->box.y + target->box.h - rect.h;
      SAT_Color color = SMIE_ColorParam;
      color.a = 0.25;
      fill(rect,color);
      frame(rect,SMIE_ColorParam,S(2));
    }
    drawDragged(MApp->getPanelTitle(MApp->drag_tab));
  }

  //----------

  void drawDragged(const std::string& ATitle) {
    SAT_Rect label = SAT_Rect(MApp->over.x + S(12),MApp->over.y + S(6),textWidth(ATitle,S(12)) + S(20),S(22));
    fill(label,SMIE_ColorHover,S(3));
    drawText(label,ATitle,SMIE_ColorText,0);
  }

  //----------

  // finds the place for the menu, and for the ones that are open beside it

  void layoutPopup() {
    std::vector<double> scroll;
    for (const MenuPart& part : MMenuParts) scroll.push_back(part.scroll);
    MMenuParts.clear();
    layoutMenu(MApp->popup.items,MApp->popup.x,MApp->popup.y,scroll.empty() ? 0.0 : scroll[0]);
    for (size_t i=0; i<MMenuPath.size(); i++) {
      const SMIE_MenuItems& items = *MMenuParts[i].items;
      if ((MMenuPath[i] >= items.size()) || items[MMenuPath[i]].more.empty()) { MMenuPath.resize(i); break; }
      SAT_Rect from = MMenuParts[i].rect;
      double y = MMenuParts[i].lines[MMenuPath[i]].y - S(4);
      layoutMenu(items[MMenuPath[i]].more,from.x + from.w - S(3),y,(i + 1 < scroll.size()) ? scroll[i + 1] : 0.0);
      MenuPart* part = &MMenuParts.back();
      if (part->rect.x >= from.x + from.w - S(3)) continue;
      double move = fmax(from.x - part->rect.w + S(3),0.0) - part->rect.x;        // no room at the right
      part->rect.x += move;
      for (SAT_Rect& line : part->lines) line.x += move;
    }
  }

  //----------

  void layoutMenu(const SMIE_MenuItems& AItems, double AXpos, double AYpos, double AScroll) {
    MenuPart part;
    part.items = &AItems;
    double width = S(120);
    double height = S(8);
    for (const SMIE_MenuItem& item : AItems) {
      double w = textWidth(item.title,S(12)) + S(44);
      if (!item.shortcut.empty()) w += textWidth(item.shortcut,S(11)) + S(24);
      if (w > width) width = w;
      height += S(item.line ? 30 : 23);
    }
    SAT_Rect window = getRect();
    if (hasStatus()) window.h -= S(22);             // the help is there
    SAT_Rect rect = SAT_Rect(AXpos,AYpos,width,height);
    if (rect.x + rect.w > window.w) rect.x = window.w - rect.w;
    if (rect.y + rect.h > window.h) rect.y = window.h - rect.h;
    if (rect.x < 0.0) rect.x = 0.0;
    if (rect.y < 0.0) {                             // too long: the wheel scrolls
      part.scroll = fmin(fmax(AScroll,rect.y),0.0);
      rect.y = part.scroll;
    }
    part.rect = rect;
    double y = rect.y + S(4);
    for (const SMIE_MenuItem& item : AItems) {
      if (item.line) y += S(7);
      part.lines.push_back(SAT_Rect(rect.x + S(3),y,rect.w - S(6),S(23)));
      y += S(23);
    }
    MMenuParts.push_back(part);
  }

  //----------

  void drawPopup() {
    if (!hasPopup()) { MMenuParts.clear(); MMenuPath.clear(); return; }
    layoutPopup();
    size_t mouse_part = 0, mouse_line = 0;
    bool found = findMenuLine(MMouse.x,MMouse.y,&mouse_part,&mouse_line);
    for (size_t p=0; p<MMenuParts.size(); p++) {
      const MenuPart& part = MMenuParts[p];
      fill(part.rect,SMIE_ColorNode,S(4));
      frame(part.rect,SMIE_ColorLine,S(1),S(4));
      for (size_t i=0; i<part.items->size(); i++) {
        const SMIE_MenuItem& item = (*part.items)[i];
        SAT_Rect line = part.lines[i];
        if (item.line) fill(SAT_Rect(part.rect.x + S(8),line.y - S(4),part.rect.w - S(16),S(1)),SMIE_ColorLine);
        bool usable = item.enabled && (item.run || !item.more.empty());
        bool open = (p < MMenuPath.size()) && (MMenuPath[p] == i);
        if (usable && (open || (found && (mouse_part == p) && (mouse_line == i)))) fill(line,SMIE_ColorHover,S(3));
        if (item.checked) {
          MPainter->setFillColor(SMIE_ColorSignal);
          MPainter->fillCircle(line.x + S(10),line.y + line.h * 0.5,S(3));
        }
        drawText(SAT_Rect(line.x + S(20),line.y,line.w - S(24),line.h),item.title,usable ? SMIE_ColorText : SMIE_ColorDim);
        drawText(SAT_Rect(line.x + S(20),line.y,line.w - S(30),line.h),item.shortcut,SMIE_ColorDim,1,S(11));
        if (item.more.empty()) continue;
        double x = line.x + line.w - S(10);
        double y = line.y + line.h * 0.5;
        MPainter->setDrawColor(SMIE_ColorDim);
        MPainter->setLineWidth(S(1.5));
        MPainter->drawLine(x - S(2),y - S(4),x + S(2),y);
        MPainter->drawLine(x + S(2),y,x - S(2),y + S(4));
      }
    }
  }

  //----------

  // the last ones are on top

  bool findMenuLine(double AXpos, double AYpos, size_t* APart, size_t* ALine) {
    for (size_t p=MMenuParts.size(); p-- > 0; ) {
      if (!MMenuParts[p].rect.contains(AXpos,AYpos)) continue;
      *APart = p;
      for (size_t i=0; i<MMenuParts[p].lines.size(); i++) {
        if (MMenuParts[p].lines[i].contains(AXpos,AYpos)) { *ALine = i; return true; }
      }
      return false;
    }
    return false;
  }

  //----------

  // opens the menu beside the line under the mouse, and closes the others. not when the mouse is on its way
  // to the one that is open, then it often crosses other lines

  void moveInPopup(double ADeltaX, double ADeltaY) {
    size_t part, line;
    if (!hasPopup() || !findMenuLine(MMouse.x,MMouse.y,&part,&line)) return;
    if (part < MMenuPath.size()) {
      if (MMenuPath[part] == line) return;
      bool is_right = (part + 1 < MMenuParts.size()) && (MMenuParts[part + 1].rect.x > MMenuParts[part].rect.x);
      if ((is_right ? ADeltaX : -ADeltaX) > fabs(ADeltaY) * 0.3) return;
    }
    MMenuPath.resize(part);
    const SMIE_MenuItem& item = (*MMenuParts[part].items)[line];
    if (item.enabled && !item.more.empty()) MMenuPath.push_back(line);
  }

  void scrollPopup(double ASteps) {
    size_t part = 0, line = 0;
    if (!hasPopup() || MMenuParts.empty()) return;
    findMenuLine(MMouse.x,MMouse.y,&part,&line);
    MMenuParts[part].scroll += ASteps * S(23);
    MMenuPath.resize(std::min(part,MMenuPath.size()));
  }

  //----------

  // the toolkit has no font where all letters have the same width

  void loadFont() {
    MMonoFont = -1;
    const char* files[] = {
      "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
      "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
      "/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono.ttf",
      "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
      "/usr/share/fonts/truetype/ubuntu/UbuntuMono-R.ttf",
      "/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf",
      "/usr/share/fonts/liberation-mono/LiberationMono-Regular.ttf"
    };
    std::error_code ec;
    for (const char* file : files) {
      if (!std::filesystem::exists(file,ec)) continue;
      MMonoFont = MPainter->loadFont("smie_mono",file);
      if (MMonoFont >= 0) return;
    }
  }

//------------------------------
private: // tabs
//------------------------------

  // AIndex: before which tab, or -1 if the mouse isn't on the tabs

  SMIE_LayoutNode* findDropPlace(double AXpos, double AYpos, SMIE_DockSide* ASide, int* AIndex) {
    *AIndex = -1;
    SMIE_LayoutNode* root = MLayout->getRoot();
    if (root->type != SMIE_LayoutNode::TABS) {      // near the edges of the window, or on the toolbar or the line at the bottom: the whole side
      double right = root->box.x + root->box.w, bottom = root->box.y + root->box.h;
      bool is_edge = true;
      if (AYpos < root->box.y)               *ASide = SMIE_DOCK_TOP;
      else if (AYpos >= bottom - S(8))       *ASide = SMIE_DOCK_BOTTOM;
      else if (AXpos < root->box.x + S(8))   *ASide = SMIE_DOCK_LEFT;
      else if (AXpos >= right - S(8))        *ASide = SMIE_DOCK_RIGHT;
      else is_edge = false;
      if (is_edge) return root;
    }
    SMIE_LayoutNode* target = MLayout->findTabsAt(AXpos,AYpos);
    if (!target) return nullptr;
    *ASide = SMIE_DOCK_TAB;
    if (target->panels.empty()) return target;
    if (AYpos < target->box.y + S(22)) {
      for (const TabArea& area : MTabAreas) {
        if (MLayout->findPanel(area.panel) != target) continue;
        if (*AIndex < 0) *AIndex = 0;
        if (AXpos > area.rect.x + area.rect.w * 0.5) *AIndex += 1;
      }
      return target;
    }
    double left   = (AXpos - target->box.x) / target->box.w;
    double top    = (AYpos - target->box.y) / target->box.h;
    double right  = 1.0 - left;
    double bottom = 1.0 - top;
    double nearest = fmin(fmin(left,right),fmin(top,bottom));
    if (nearest > 0.25) return target;
    if (nearest == left)       *ASide = SMIE_DOCK_LEFT;
    else if (nearest == right) *ASide = SMIE_DOCK_RIGHT;
    else if (nearest == top)   *ASide = SMIE_DOCK_TOP;
    else                       *ASide = SMIE_DOCK_BOTTOM;
    return target;
  }

  //----------

  void clickTab(const std::string& APanel, uint32_t AButton, bool AClose) {
    if (AClose || (AButton == SAT_BUTTON_MIDDLE)) { MApp->closePanel(APanel); return; }
    MLayout->showPanel(APanel);
    MApp->focus = MApp->findPanel(APanel);
    if (AButton == SAT_BUTTON_LEFT) {
      MAction = TAB;
      MTab = APanel;
      MIsDragging = false;
    }
    if (AButton == SAT_BUTTON_RIGHT) {
      SMIE_MenuItem close;
      close.title = "Close";
      close.about = "the View menu opens it again, where it was";
      close.run = [this,APanel]() { MApp->closePanel(APanel); };
      SMIE_MenuItem window;
      window.title = MFloat ? "Back to the main window" : "Own window";
      window.about = MFloat ? "where it was before. closing the window does this too" : "you can also drag the tab out of the window";
      window.run = [this,APanel]() { if (MFloat) MApp->attachPanel(APanel); else MApp->detachPanel(APanel); };
      MApp->openPopup(MMouse.x,MMouse.y,{ window, close });
    }
  }

  //----------

  void openMenu(const TabArea& AArea) {
    MOpenMenu = AArea.panel;
    MMenuParts.clear();
    MMenuPath.clear();
    MApp->openPopup(AArea.rect.x,AArea.rect.y + AArea.rect.h,MApp->makeMenu(AArea.panel));
  }

  void closePopup() {
    MOpenMenu = "";
    MMenuParts.clear();
    MMenuPath.clear();
    MApp->popup = {};
  }

  // returns true if the click was used

  bool clickPopup() {
    if (MApp->popup.items.empty()) return false;
    if (!hasPopup()) { closePopup(); return true; }           // it is in another window
    size_t part, line;
    if (findMenuLine(MMouse.x,MMouse.y,&part,&line)) {
      SMIE_MenuItem item = (*MMenuParts[part].items)[line];
      if (item.enabled && !item.more.empty()) {
        MMenuPath.resize(std::min(part,MMenuPath.size()));
        MMenuPath.push_back(line);
      }
      else if (item.enabled && item.run) {
        closePopup();
        item.run();
      }
      return true;
    }
    closePopup();
    return true;
  }

  //----------

  SMIE_Panel* findPanelAt(double AXpos, double AYpos) {
    if (MApp->isAsking()) return (hasDialog() && getDialogRect().contains(AXpos,AYpos)) ? &MDialog : nullptr;
    SMIE_LayoutNode* tabs = MLayout->findTabsAt(AXpos,AYpos);
    if (!tabs || tabs->panels.empty()) return nullptr;
    if ((MApp->show_tabs || (tabs->panels.size() > 1)) && (AYpos < tabs->box.y + S(22))) return nullptr;
    return MApp->findPanel(tabs->panels[tabs->active]);
  }

  //----------

  void updateHover() {
    SMIE_Panel* panel = MApp->popup.items.empty() ? findPanelAt(MMouse.x,MMouse.y) : nullptr;
    if (MHoverPanel && (panel != MHoverPanel)) MHoverPanel->leave();
    MHoverPanel = panel;
    int32_t cursor = panel ? panel->getCursorShape() : SAT_CURSOR_DEFAULT;
    SMIE_LayoutNode* split;
    size_t index;
    if (MApp->popup.items.empty() && !MApp->isAsking() && MLayout->findDivider(MMouse.x,MMouse.y,&split,&index)) {
      cursor = (split->type == SMIE_LayoutNode::SPLIT_H) ? SAT_CURSOR_ARROW_LEFT_RIGHT : SAT_CURSOR_ARROW_UP_DOWN;
    }
    showCursor(cursor);
  }

  //----------

  void showCursor(int32_t ACursor) {
    if (ACursor != MCursorShape) do_Widget_set_cursor(this,ACursor);
    MCursorShape = ACursor;
  }

//------------------------------
public: // from the window. all of these are called from the gui thread
//------------------------------

  void on_Widget_open(SAT_WidgetOwner* AOwner) override {
    SAT_VisualWidget::on_Widget_open(AOwner);
    MOpened = ++MApp->num_windows;
    do_Widget_want_timer(this,true);
  }

  void on_Widget_close(SAT_WidgetOwner* AOwner) override {
    closeWindows();
    do_Widget_want_timer(this,false);
    SAT_VisualWidget::on_Widget_close(AOwner);
  }

  //----------

  // things that have to be done regularly

  void on_Widget_timer(double ADelta) override {
    if (!MFloat) updateWindows(ADelta);
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MSeconds += ADelta;
    if (MFloat) {
      if (MSeconds >= 1.0) { MSeconds = 0.0; releaseKeys(); }
      if (hasChanged()) do_Widget_redraw(this);
      return;
    }
    MDocument->engine.collect();
    MKnobs.update(MApp);
    if (!MApp->isAsking()) MDocument->listen("");
    MClipboard->update();
    bool was_old = isMessageOld();
    MMessageAge += ADelta;
    bool gone = (isMessageOld() != was_old);
    if (MSeconds >= 1.0) {
      MSeconds = 0.0;
      MDocument->checkModules();
      for (const auto& info : MApp->panels) info.panel->timer();
      if (MApp->picture_files.timer()) MApp->num_inputs++;                // everything is drawn again
      releaseKeys();
    }
    uint32_t broken = MDocument->engine.getNumBroken();
    if (broken != MNumBroken) {
      MNumBroken = broken;
      MDocument->fail("a module made infinite or invalid sound. it was stopped and started again");
    }
    double peak = fmax(MDocument->engine.getPeak(),MApp->peak * 0.9);
    if (peak < 0.001) peak = 0.0;
    if (peak != MApp->peak) gone = true;
    MApp->peak = peak;
    if (hasChanged() || gone) do_Widget_redraw(this);
  }

  //----------

  void on_Widget_paint(SAT_PaintContext* AContext) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MPainter = AContext->painter;
    MApp->window = MOpened;
    SMIE_ClearStencil();
    MAreas.clear();
    SMIE_UseTheme(MDocument->getTheme(MApp->theme));
    MPainter->pushOverlappingClip(getRect());
    draw();
    MPainter->popClip();
    MPainter = nullptr;
  }

  //----------

  void on_Widget_mouse_click(int32_t AXpos, int32_t AYpos, uint32_t AButton, uint32_t AState, uint32_t ATime) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    setMouse(AXpos,AYpos);
    use();
    if ((AButton == SAT_BUTTON_SCROLL_UP) || (AButton == SAT_BUTTON_SCROLL_DOWN)) {
      double steps = (AButton == SAT_BUTTON_SCROLL_UP) ? 1.0 : -1.0;
      SMIE_Panel* panel = findPanelAt(AXpos,AYpos);
      if (!MApp->popup.items.empty()) scrollPopup(steps);
      else if (MApp->own_host && isHover(MTempoRect)) MApp->setTempo(roundf(MApp->own_host->tempo + steps));
      else if (panel) panel->mouseWheel(steps);
      do_Widget_redraw(this);
      return;
    }
    MKeyboard->grabFocus();
    do_Widget_key_capture(this);
    MSamePlace = (fabs(MMouse.x - MClick.x) < S(4)) && (fabs(MMouse.y - MClick.y) < S(4));
    MClick = MMouse;
    click(AButton,AState);
    updateHover();
    do_Widget_redraw(this);
  }

  //----------

  // the toolkit doesn't look at where the clicks were

  void on_Widget_mouse_dblclick(int32_t AXpos, int32_t AYpos, uint32_t AButton, uint32_t AState, uint32_t ATime) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    if ((AButton == SAT_BUTTON_LEFT) && MSamePlace && (MAction == PANEL)) MActivePanel->doubleClick();
    do_Widget_redraw(this);
  }

  //----------

  void on_Widget_mouse_release(int32_t AXpos, int32_t AYpos, uint32_t AButton, uint32_t AState, uint32_t ATime) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    setMouse(AXpos,AYpos);
    if ((MAction == NOTHING) || (AButton != MActiveButton)) return;
    use();
    if (MOutline) MOutline->hide();
    if (isDragging()) findOver();
    SMIE_App::Over over = MApp->over;
    MApp->over = {};
    Action action = MAction;
    MAction = NOTHING;
    if (action == PANEL) MActivePanel->release(AXpos,AYpos,AButton);
    if (!MApp->drag.title.empty()) {
      SMIE_Panel* panel = over.shell ? over.shell->findPanelAt(over.x,over.y) : nullptr;
      if (panel) panel->dropAt(over.x,over.y);
      MApp->drag = {};
    }
    if (action == TAB) dropTab(over);
    if (action != PANEL) MApp->saveLayout();
    updateHover();
    do_Widget_redraw(this);
  }

  //----------

  void on_Widget_mouse_move(int32_t AXpos, int32_t AYpos, uint32_t AState, uint32_t ATime) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    double dx = AXpos - MMouse.x;
    double dy = AYpos - MMouse.y;
    setMouse(AXpos,AYpos);
    if (MAction == PANEL) MActivePanel->move(AXpos,AYpos,AState);
    else if (MAction == TAB) {
      if ((fabs(MMouse.x - MClick.x) > S(6)) || (fabs(MMouse.y - MClick.y) > S(6))) MIsDragging = true;
    }
    else if (MAction == DIVIDER) {
      std::vector<SMIE_LayoutNode*> splits = MLayout->getSplits();      // it can have been changed from another window
      if ((std::find(splits.begin(),splits.end(),MSplit) == splits.end()) || (MSplitIndex + 1 >= MSplit->children.size())) { MAction = NOTHING; return; }
      SMIE_Box a = MSplit->children[MSplitIndex]->box;
      bool is_h = (MSplit->type == SMIE_LayoutNode::SPLIT_H);
      double delta = is_h ? AXpos - (a.x + a.w) : AYpos - (a.y + a.h);
      if (((is_h ? dx : dy) != 0.0)) MLayout->moveDivider(MSplit,MSplitIndex,delta);
    }
    else {
      updateHover();
      if (MHoverPanel) MHoverPanel->move(AXpos,AYpos,AState);
      moveInPopup(dx,dy);
      if (!MOpenMenu.empty()) {
        for (const TabArea& area : MMenuAreas) if (isHover(area.rect) && (area.panel != MOpenMenu)) { openMenu(area); break; }
      }
    }
    if (MAction != NOTHING) {
      MApp->drag_tab = ((MAction == TAB) && MIsDragging) ? MTab : "";
      if (isDragging()) { findOver(); showDragging(); }
      MApp->num_inputs++;
    }
    do_Widget_redraw(this);
  }

  //----------

  void on_Widget_leave(SAT_Widget* ATo, int32_t AXpos, int32_t AYpos, uint32_t ATime) override {
    SAT_VisualWidget::on_Widget_leave(ATo,AXpos,AYpos,ATime);
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    if (MAction != NOTHING) return;
    MMouse = SAT_Point(-1,-1);
    if (MHoverPanel) MHoverPanel->leave();
    MHoverPanel = nullptr;
    if (MFloat) MApp->other_hint = "";
    do_Widget_redraw(this);
  }

  //----------

  void on_Widget_key_press(uint32_t AKey, uint32_t AChar, uint32_t AState, uint32_t ATime) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    SMIE_Key key = MKeyboard->translate(AKey,AState);
    use();
    chooseFocus();
    if (!MApp->popup.items.empty()) { if (key.name == "Escape") closePopup(); }
    else if (isDragging() && (key.name == "Escape")) { cancelDrag(); updateHover(); }
    else if (!MApp->typing.name.empty()) type(key);
    else if (MLayout->findPanel(MApp->getFocusId()) && MApp->getFocus()->keyPress(key)) {
      if (std::find(MKeysDown.begin(),MKeysDown.end(),AKey) == MKeysDown.end()) MKeysDown.push_back(AKey);
    }
    else if (MAction == NOTHING) MApp->actions.run(MApp->actions.findShortcut(key.getShortcut()));
    do_Widget_redraw(this);
  }

  //----------

  // a key that repeats is also 'released' each time, but then it is still down

  void on_Widget_key_release(uint32_t AKey, uint32_t AChar, uint32_t AState, uint32_t ATime) override {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    releaseKeys();
  }

//------------------------------
private:
//------------------------------

  // also called now and then, because another window can get the message

  void releaseKeys() {
    for (size_t i=MKeysDown.size(); i-- > 0; ) {
      uint32_t key = MKeysDown[i];
      if (MKeyboard->isDown(key)) continue;
      MKeysDown.erase(MKeysDown.begin() + i);
      for (const auto& info : MApp->panels) info.panel->keyRelease(key);
      do_Widget_redraw(this);
    }
  }

  //----------

  void type(const SMIE_Key& AKey) {
    if (AKey.name == "Enter") MApp->endTyping(true,true);
    else if (AKey.name == "Escape") MApp->endTyping(false);
    else if (MApp->typing.move && ((AKey.name == "Up") || (AKey.name == "Down"))) MApp->typing.move((AKey.name == "Up") ? -1 : 1);
    else if (MApp->typing.edit.keyPress(AKey.name,AKey.ctrl,AKey.shift,MApp->clipboard)) return;
    else if (!AKey.text.empty()) MApp->typing.edit.insert(AKey.text);
  }

  //----------

  void click(uint32_t AButton, uint32_t AState) {
    std::string open = MOpenMenu;
    if (clickPopup()) {
      for (const TabArea& area : MMenuAreas) if (isHover(area.rect) && (area.panel != open)) openMenu(area);
      return;
    }
    if (MAction != NOTHING) return;                 // another button is already down
    MActiveButton = AButton;
    for (const TabArea& area : MMenuAreas) if (isHover(area.rect)) { MApp->endTyping(true); openMenu(area); return; }
    if (AButton == SAT_BUTTON_LEFT) {
      std::function<void()> button = findClick();
      if (button) { MApp->endTyping(true); button(); return; }
      if (!MApp->isAsking() && MLayout->findDivider(MMouse.x,MMouse.y,&MSplit,&MSplitIndex)) { MAction = DIVIDER; return; }
    }
    for (const TabArea& area : MTabAreas) {
      if (!isHover(area.rect)) continue;
      std::string panel = area.panel;
      bool close = isHover(area.close) && (AButton == SAT_BUTTON_LEFT);
      MApp->endTyping(true);
      clickTab(panel,AButton,close);
      return;
    }
    SMIE_Panel* panel = findPanelAt(MMouse.x,MMouse.y);
    if (!panel) { MApp->endTyping(true); return; }
    MAction = PANEL;
    MActivePanel = panel;
    MApp->focus = panel;
    MActivePanel->click(MMouse.x,MMouse.y,AButton,AState);
  }

  //----------

  // the panel can have been closed from another window in the meantime

  // the mouse holds a new window here

  static SAT_Point getDetachedPlace(const SMIE_App::Over& AOver) { return SAT_Point(AOver.screen_x - 40.0,AOver.screen_y - 10.0); }

  void dropTab(const SMIE_App::Over& AOver) {
    bool was_dragging = MIsDragging && MApp->findLayout(MTab);
    MIsDragging = false;
    MApp->drag_tab = "";
    if (!was_dragging) return;
    if (!AOver.shell) { MApp->detachPanel(MTab,getDetachedPlace(AOver).x,getDetachedPlace(AOver).y); return; }
    SMIE_DockSide side = SMIE_DOCK_TAB;
    int index = -1;
    SMIE_LayoutNode* target = AOver.shell->findDropPlace(AOver.x,AOver.y,&side,&index);
    if (target) MApp->movePanel(MTab,AOver.shell->MLayout,target,side,index);
  }

  //----------

  bool isDragging() const { return ((MAction == TAB) && MIsDragging) || ((MAction == PANEL) && !MApp->drag.title.empty()); }

  // the cursor is also seen outside of the window. so is the outline, when it will be a window of its own

  void showDragging() {
    showCursor(SAT_CURSOR_MOVE);
    if (MApp->drag_tab.empty() || MApp->over.shell) { if (MOutline) MOutline->hide(); return; }
    if (!MOutline) MOutline.reset(new SMIE_Outline());
    double w = 0.0, h = 0.0;
    MApp->getDetachedSize(MApp->drag_tab,&w,&h);
    SAT_Point place = getDetachedPlace(MApp->over);
    SAT_Color color = SMIE_ColorParam;
    uint32_t pixel = ((uint32_t)(color.r * 255.0) << 16) | ((uint32_t)(color.g * 255.0) << 8) | (uint32_t)(color.b * 255.0);
    MOutline->show(MKeyboard->getConnection(),MWindow,place.x,place.y,w,h,pixel);
  }

  void cancelDrag() {
    if (MOutline) MOutline->hide();
    if (MAction == PANEL) MActivePanel->release(-1,-1,MActiveButton);
    MApp->drag = {};
    MApp->drag_tab = "";
    MApp->over = {};
    MIsDragging = false;
    MAction = NOTHING;
  }

  //----------

  // which window the mouse is over. this one gets all the messages until the button is released

  void findOver() {
    std::vector<xcb_window_t> windows;
    for (SMIE_Shell* shell : MApp->shells) windows.push_back(shell->MWindow);
    double point[2] = {0}, screen[2] = {0};
    int found = SMIE_Frame::findUnderMouse(MKeyboard->getConnection(),MWindow,windows.data(),windows.size(),point,screen);
    MApp->over.shell    = (found >= 0) ? MApp->shells[found] : nullptr;
    MApp->over.x        = point[0];
    MApp->over.y        = point[1];
    MApp->over.screen_x = screen[0];
    MApp->over.screen_y = screen[1];
  }

//------------------------------
private: // several windows
//------------------------------

  // the mouse or the keyboard did something here. it may change what is in the other windows too

  void use() {
    MApp->shell = this;
    MApp->num_inputs++;
  }

  //----------

  // the keys go to a panel in the window that gets them

  void chooseFocus() {
    if (MLayout->findPanel(MApp->getFocusId())) return;
    for (const auto& info : MApp->panels) {
      if (!info.panel->wantsKeys() || !MLayout->findPanel(info.id) || !MApp->isPanelVisible(info.id)) continue;
      MApp->focus = info.panel.get();
      return;
    }
  }

  //----------

  // must this window be drawn again?

  bool hasChanged() {
    uint32_t notes = MDocument->engine.getNumNotes();
    bool result = (notes != MNumNotes) || (MRevision != MDocument->revision) || (MSignsRevision != MDocument->signs.getRevision()) || (MNumInputs != MApp->num_inputs);
    if (!MFloat && (MOtherHint != MApp->other_hint)) result = true;
    if (!MFloat && MApp->own_host) {
      if ((MSongTempo != MApp->own_host->getTempo()) || (MSongPlays != MApp->own_host->is_playing)) result = true;
      MSongTempo = MApp->own_host->getTempo();
      MSongPlays = MApp->own_host->is_playing;
    }
    for (const auto& info : MApp->panels) if (MLayout->findPanel(info.id) && MApp->isPanelVisible(info.id) && info.panel->isMoving()) result = true;
    MNumNotes  = notes;
    MRevision  = MDocument->revision;
    MSignsRevision = MDocument->signs.getRevision();
    MNumInputs = MApp->num_inputs;
    return result;
  }

  //----------

  // makes the windows that MApp->floats says there should be, and removes the others. a window waits for its thread
  // when it is removed, and that thread may wait for the document. so the document can't be locked then

  void updateWindows(double ADelta) {
    std::vector<SMIE_FloatPtr> floats;
    {
      std::lock_guard<std::mutex> lock(MDocument->mutex);
      floats = MApp->floats;
    }
    for (size_t i=MWindows.size(); i-- > 0; ) {
      if (std::find(floats.begin(),floats.end(),MWindows[i].place) != floats.end()) continue;
      Window window = MWindows[i];
      MWindows.erase(MWindows.begin() + i);
      closeWindow(window);
    }
    for (const SMIE_FloatPtr& place : floats) {
      bool found = false;
      for (const Window& window : MWindows) if (window.place == place) found = true;
      if (!found) MWindows.push_back(openWindow(place));
    }
    for (Window& window : MWindows) updateWindow(window);
    if (MSaveDelay <= 0.0) return;
    MSaveDelay -= ADelta;
    if (MSaveDelay > 0.0) return;
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MApp->saveLayout();
  }

  //----------

  Window openWindow(const SMIE_FloatPtr& APlace) {
    Window result;
    result.place = APlace;
    result.frame = new SMIE_Frame(APlace->x,APlace->y,APlace->w,APlace->h,MWindow);
    if (!result.frame->getWindow()) return result;
    result.window = new SAT_Window((uint32_t)result.frame->w,(uint32_t)result.frame->h,nullptr,result.frame->getWindow());
    SAT_RootWidget* root = new SAT_RootWidget(result.window);
    result.window->setRootWidget(root);
    root->setFillBackground(false);
    root->setDrawBorder(false);
    SMIE_Shell* shell = new SMIE_Shell(MApp,result.window,APlace);
    root->appendChild(shell);
    root->do_Widget_key_capture(shell);
    result.window->show();
    result.frame->show();
    return result;
  }

  void closeWindow(Window& AWindow) {
    delete AWindow.window;
    delete AWindow.frame;
  }

  void closeWindows() {
    std::vector<Window> windows;
    windows.swap(MWindows);
    for (Window& window : windows) closeWindow(window);
  }

  //----------

  void updateWindow(Window& AWindow) {
    if (!AWindow.window) return;
    bool changed = AWindow.frame->update(AWindow.window->getXcbWindow());
    if (changed) AWindow.window->setSize((uint32_t)AWindow.frame->w,(uint32_t)AWindow.frame->h);
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    SMIE_Float* place = AWindow.place.get();
    if (AWindow.frame->is_closed) {                     // it is removed the next time
      MApp->attachAll(AWindow.place);
      MApp->num_inputs++;
      return;
    }
    std::string title;
    for (SMIE_LayoutNode* tabs : place->layout.getTabs()) {
      if (!tabs->panels.empty()) title += (title.empty() ? "" : ", ") + MApp->getPanelTitle(tabs->panels[tabs->active]);
    }
    AWindow.frame->setTitle(title + " - " + MApp->name);
    if (place->move) AWindow.frame->move(place->x,place->y);
    if (place->raise) AWindow.frame->raise();
    place->move = false;
    place->raise = false;
    if (!changed) return;
    place->x = AWindow.frame->x;
    place->y = AWindow.frame->y;
    place->w = AWindow.frame->w;
    place->h = AWindow.frame->h;
    MSaveDelay = 1.0;
  }

};

//----------------------------------------------------------------------
#endif
