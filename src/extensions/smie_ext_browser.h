#ifndef smie_ext_browser_included
#define smie_ext_browser_included
//----------------------------------------------------------------------

/*
  a list of things to find and use: search, groups that can be closed, and what each thing is for.
  click to use one, or drag it to where it should be. a group can be in another: "examples/effects" is effects, in examples

  under the list is more about the one the mouse was on last. what it is for is always there, and above that there can be a
  picture of it, that can be hidden. drag the line above it to make it higher. both parts scroll when there isn't room

  the panels "modules" and "files" are made from this. to make another one: override readItems()
*/

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include "app/smie_panel.h"

#define SMIE_BROWSER_SEARCH 9       // shorter lists have no search
#define SMIE_BROWSER_REST   0.12    // seconds. so the mouse can go over others on its way down to what is under the list

//----------------------------------------------------------------------

struct SMIE_BrowserItem {
  std::string                       title   = "";
  std::string                       group   = "";
  std::string                       text    = "";         // what it is
  std::string                       words   = "";         // more to search for
  std::string                       file    = "";         // can be edited, if there is a text editor
  std::string                       own     = "";         // the file, if it is yours and can be deleted
  std::string                       place   = "";         // modules or graphs, if it can be moved to another folder in there
  bool                              is_open = false;      // it is the one we are in
  std::function<void()>             use     = nullptr;
  std::function<void(float,float)>  drop    = nullptr;    // in the graph
  std::string                       module  = "";         // what is dropped, if it is a module or a container
  bool                              is_container = false;
  std::string                       graph   = "";         // like examples/effects/echo, if it is one
};

typedef std::vector<SMIE_BrowserItem> SMIE_BrowserItems;

//----------------------------------------------------------------------

class SMIE_BrowserPanel
: public SMIE_Panel {

private:

  struct Group {
    std::string         path        = "";     // old/drums
    std::string         name        = "";     // drums
    int                 level       = 0;      // how many it is in
    int                 count       = 0;      // of all that is in it, also in the groups in it
    std::vector<int>    groups      = {};
    std::vector<int>    items       = {};
  };

  SMIE_BrowserItems     MItems      = {};     // everything
  std::vector<Group>    MGroups     = {};     // the first has no name, and holds the others
  std::set<std::string> MClosed     = {};     // groups
  std::string           MSearch     = "";
  std::string           MLastSearch = "";
  int                   MChosen     = 0;      // the one enter uses, when searching
  bool                  MShowChosen = false;  // scroll to it
  bool                  MWantSearch = false;
  bool                  MIsOld      = true;   // read everything again
  uint32_t              MRevision   = 0;
  SMIE_BrowserItem      MPressed    = {};
  bool                  MIsPressed  = false;
  SAT_Point             MStart      = {0,0};
  std::string           MRightClick = "";     // the files under the mouse, see SMIE_BrowserItem
  std::string           MRightOwn   = "";
  std::string           MRightPlace = "";
  bool                  MRightGroup = false;  // the name of a group is under the mouse
  SAT_Rect              MList       = {};

  // under the list

  enum { PICTURE, TEXT, NUM_PARTS };

  struct Part {                                 // scrolls by itself
    SAT_Rect            rect        = {};
    double              height      = 0.0;      // of all that is in it
    double              scroll      = 0.0;
  };

  Part                  MParts[NUM_PARTS];
  int                   MPartDrag   = -1;       // the one with the scroll bar that is being dragged
  std::string           MAbout      = "";       // the item it is about, see getKey
  std::string           MAboutNext  = "";       // the mouse is on this one, but hasn't been there for long
  double                MAboutTime  = 0.0;      // since then
  SAT_Rect              MSplitter   = {};
  bool                  MSplitDrag  = false;
  double                MSplitGrab  = 0.0;
  bool                  MOnPicture  = false;    // the mouse is on a picture that can be clicked

public:

  SMIE_BrowserPanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

  virtual void readItems(SMIE_BrowserItems* AItems) = 0;

  // the ones that are open, if all are closed from the start. nullptr = all are open from the start

  virtual std::set<std::string>* getOpened() { return nullptr; }

  // the ones that are closed, if they are open from the start

  virtual std::set<std::string>* getClosed() { return &MClosed; }

  virtual bool getGroupColor(const std::string& AGroup, SAT_Color* AColor) { return false; }

  // a picture of what the item is, and anything else that can be hidden. AWidth and AHeight is how much room there is, and it
  // scrolls if it gets higher. the first one is always called just before the second, with the same item

  virtual bool hasPictures() { return false; }
  virtual double getPictureHeight(const SMIE_BrowserItem& AItem, double AWidth, double AHeight) { return 0.0; }
  virtual void drawPicture(const SMIE_BrowserItem& AItem, SAT_Rect ARect) {}

  // what a click on it does. nullptr = nothing. AHint: about that, for the line at the bottom of the window

  virtual std::function<void()> getPictureClick(const SMIE_BrowserItem& AItem, std::string* AHint) { return nullptr; }

  // when there is nothing to show yet, and when the mouse is over the arrow that hides it

  virtual const char* getPictureAdvice() { return ""; }
  virtual const char* getPictureTitle() { return "the picture"; }

  void startSearch() { MWantSearch = true; }

  // files can have changed. they are only read when the list is drawn

  void timer() override { MIsOld = true; }

  // can it be deleted? if you have a folder of your own, only what is there. else yours are together with those that
  // come with smie, and can't be told apart

  bool isYours(const std::string& AFolder, const std::string& AFile) const {
    return MDocument->getFolders().findPlace(AFolder,AFile,true) == 0;
  }

//------------------------------
public:
//------------------------------

  SAT_Rect getScrollTrack() override { return MList; }

  bool isMoving() override { return !MAboutNext.empty(); }

  int32_t getCursorShape() override {
    return (MSplitDrag || isHover(MSplitter)) ? SAT_CURSOR_ARROW_UP_DOWN : MOnPicture ? SAT_CURSOR_FINGER : SAT_CURSOR_DEFAULT;
  }

  void mouseWheel(double ASteps) override {
    for (Part& part : MParts) if (isHover(part.rect)) { part.scroll -= ASteps * S(30); return; }      // kept inside when it is drawn
    if (!isHover(MList) && (MMouse.y > MList.y)) return;
    SMIE_Panel::mouseWheel(ASteps);
  }

  void draw() override {
    if (MIsOld || (MRevision != MDocument->revision)) {
      MItems.clear();
      readItems(&MItems);
      makeGroups();
      MIsOld = false;
      MRevision = MDocument->revision;
    }
    SAT_Rect rect = getRect();
    bool has_search = (MItems.size() >= SMIE_BROWSER_SEARCH);
    if (MWantSearch && has_search) openSearch();
    MWantSearch = false;
    std::string search = isSearching() ? MApp->typing.edit.getText() : MSearch;
    if (!has_search) search = "";
    bool is_chosen = (search != MLastSearch) || MShowChosen;      // with the keyboard
    if (search != MLastSearch) { MChosen = 0; MScroll = 0.0; }
    MLastSearch = search;
    std::vector<const SMIE_BrowserItem*> found = findItems(search);
    if (MChosen >= (int)found.size()) MChosen = (int)found.size() - 1;
    if (MChosen < 0) MChosen = 0;

    double above = has_search ? S(33) : S(6);
    double below = fmax(fmin(S(MApp->about_height[showsPictures()]),rect.h - above - S(84)),S(34));
    SAT_Rect list = SAT_Rect(rect.x,rect.y + above,rect.w,fmax(rect.h - above - below,0.0));
    MList = list;
    const SMIE_BrowserItem* hovered = nullptr;
    if (MShowChosen) {
      double y = MChosen * S(21);
      if (y < MScroll) MScroll = y;
      if (y + S(21) > MScroll + list.h) MScroll = y + S(21) - list.h;
      MShowChosen = false;
    }
    double top = beginScroll() + above;
    double y = top;
    MRightClick = "";
    MRightOwn = "";
    MRightPlace = "";
    MRightGroup = false;
    MPainter->pushOverlappingClip(list);
    if (search.empty()) drawTree(MGroups[0],list,&y,&hovered);
    else for (size_t i=0; i<found.size(); i++) drawItem(*found[i],SAT_Rect(rect.x + S(4),y + i * S(21),rect.w - S(8),S(21)),list,0,true,(int)i == MChosen,&hovered);
    if (!search.empty()) y += found.size() * S(21);
    if (found.empty()) drawText(SAT_Rect(rect.x + S(10),y,rect.w - S(20),S(21)),"nothing is called that",SMIE_ColorDim);
    MPainter->popClip();
    MContentHeight = above + (y - top) + below;

    // these are on top of the list, and can be clicked first

    if (has_search) drawSearch(SAT_Rect(rect.x,rect.y,rect.w,above));
    const SMIE_BrowserItem* chosen = (is_chosen && !search.empty() && !found.empty()) ? found[MChosen] : nullptr;
    drawAbout(SAT_Rect(rect.x,rect.y + rect.h - below,rect.w,below),findAbout(hovered,chosen));
  }

//------------------------------
private: // drawing
//------------------------------

  // the items are in groups, that are in the order they come first

  void makeGroups() {
    MGroups.clear();
    MGroups.push_back({});
    std::map<std::string,int> known;
    for (size_t i=0; i<MItems.size(); i++) {
      int now = 0;
      std::istringstream parts(MItems[i].group);
      for (std::string name; std::getline(parts,name,'/'); ) {
        std::string path = (now ? MGroups[now].path + "/" : "") + name;
        std::map<std::string,int>::const_iterator it = known.find(path);
        if (it == known.end()) {
          int made = MGroups.size();
          known[path] = made;
          MGroups[now].groups.push_back(made);
          Group group;
          group.path = path;
          group.name = name;
          group.level = now ? MGroups[now].level + 1 : 0;
          MGroups.push_back(group);
          now = made;
        }
        else now = it->second;
        MGroups[now].count++;
      }
      MGroups[now].items.push_back((int)i);
    }
  }

  //----------

  // groups first, as in other lists of files

  void drawTree(const Group& AGroup, SAT_Rect AList, double* AY, const SMIE_BrowserItem** AHovered) {
    SAT_Rect rect = getRect();
    for (int index : AGroup.groups) {
      const Group& group = MGroups[index];
      drawGroup(SAT_Rect(rect.x + group.level * S(12),*AY,rect.w - group.level * S(12),S(21)),group,AList);
      *AY += S(21);
      if (!isClosed(group.path)) drawTree(group,AList,AY,AHovered);
    }
    for (int index : AGroup.items) {
      drawItem(MItems[index],SAT_Rect(rect.x + S(4),*AY,rect.w - S(8),S(21)),AList,AGroup.level,false,false,AHovered);
      *AY += S(21);
    }
  }

  //----------

  void drawItem(const SMIE_BrowserItem& AItem, SAT_Rect ALine, SAT_Rect AList, int ALevel, bool AIsFound, bool AIsChosen, const SMIE_BrowserItem** AHovered) {
    if ((ALine.y + ALine.h < AList.y) || (ALine.y > AList.y + AList.h)) return;
    bool hover = isHover(ALine) && isHover(AList);
    double left = ALine.x + ALevel * S(12);
    if (hover) { *AHovered = &AItem; MRightClick = AItem.file; MRightOwn = AItem.own; MRightPlace = AItem.place; }
    if (hover || AIsChosen) fill(ALine,hover ? SMIE_ColorHover : SMIE_ColorButton,S(3));
    if (AItem.is_open) fill(SAT_Rect(left + S(10),ALine.y + S(7),S(3),ALine.h - S(14)),SMIE_ColorSignal,S(1));
    SAT_Color color = SMIE_ColorDim;
    if (getGroupColor(AItem.group,&color) && !AIsFound) fill(SAT_Rect(left + S(8),ALine.y,S(1.5),ALine.h),color);
    drawText(SAT_Rect(left + S(18),ALine.y,ALine.x + ALine.w - S(6) - left - S(18),ALine.h),AItem.title,SMIE_ColorText);
    if (AIsFound) {
      double after = left + S(26) + textWidth(AItem.title,S(12));
      drawText(SAT_Rect(after,ALine.y,fmax(ALine.x + ALine.w - S(6) - after,0.0),ALine.h),AItem.group,color,1,S(11));
    }
    SMIE_BrowserItem copy = AItem;
    addArea(ALine,[this,copy]() { MPressed = copy; MIsPressed = true; MStart = MMouse; });
  }

  //----------

  void drawGroup(SAT_Rect ARect, const Group& AGroup, SAT_Rect AList) {
    const std::string& path = AGroup.path;
    if ((ARect.y + ARect.h < AList.y) || (ARect.y > AList.y + AList.h)) return;
    bool closed = isClosed(path);
    bool hover = isHover(ARect) && isHover(AList);
    if (hover) MRightGroup = true;
    SAT_Color color = SMIE_ColorDim;
    getGroupColor(path,&color);
    if (hover) color = SMIE_ColorText;
    double x = ARect.x + S(12);
    double y = ARect.y + ARect.h * 0.5;
    double r = S(3);
    MPainter->setDrawColor(color);
    MPainter->setLineWidth(S(1.5));
    if (closed) { MPainter->drawLine(x - r * 0.5,y - r,x + r * 0.5,y); MPainter->drawLine(x + r * 0.5,y,x - r * 0.5,y + r); }
    else        { MPainter->drawLine(x - r,y - r * 0.5,x,y + r * 0.5); MPainter->drawLine(x,y + r * 0.5,x + r,y - r * 0.5); }
    drawText(SAT_Rect(ARect.x + S(22),ARect.y,ARect.w - S(28),ARect.h),AGroup.name,color,-1,S(closed && getOpened() ? 12 : 11));
    if (closed) drawText(SAT_Rect(ARect.x + ARect.w - S(44),ARect.y,S(30),ARect.h),std::to_string(AGroup.count),SMIE_ColorDim,1,S(11));
    addArea(ARect,[this,path]() { setClosed(path,!isClosed(path)); });
  }

  //----------

  bool isClosed(const std::string& AName) {
    std::set<std::string>* opened = getOpened();
    return opened ? !opened->count(AName) : getClosed()->count(AName);
  }

  void setClosed(const std::string& AName, bool AClosed) {
    std::set<std::string>* opened = getOpened();
    std::set<std::string>* names = opened ? opened : getClosed();
    if (AClosed == (opened == nullptr)) names->insert(AName);
    else names->erase(AName);
    MApp->saveLayout();
  }

  // in the menu

  void setAllClosed(bool AClosed) {
    std::set<std::string>* opened = getOpened();
    std::set<std::string>* names = opened ? opened : getClosed();
    names->clear();
    if (AClosed == (opened == nullptr)) for (size_t i=1; i<MGroups.size(); i++) names->insert(MGroups[i].path);
    MApp->saveLayout();
    MScroll = 0.0;
  }

  //----------

  void drawSearch(SAT_Rect ARect) {
    fill(ARect,SMIE_ColorPanel);
    addArea(ARect,[]() {});
    SAT_Rect field = SAT_Rect(ARect.x + S(8),ARect.y + S(6),ARect.w - S(16),S(21));
    if (isSearching()) { drawTyping(field); return; }
    fill(field,SMIE_ColorBack,S(3));
    if (isHover(field)) frame(field,SMIE_ColorLine,S(1),S(3));
    drawText(SAT_Rect(field.x + S(6),field.y,field.w - S(28),field.h),MSearch.empty() ? "Search" : MSearch,MSearch.empty() ? SMIE_ColorDim : SMIE_ColorText);
    addArea(field,[this]() { openSearch(); });
    if (MSearch.empty()) return;
    SAT_Rect clear = SAT_Rect(field.x + field.w - S(21),field.y,S(21),field.h);
    drawText(clear,"x",isHover(clear) ? SMIE_ColorText : SMIE_ColorDim,0);
    addArea(clear,[this]() { MSearch = ""; });
  }

  //----------

//------------------------------
private: // under the list
//------------------------------

  static std::string getKey(const SMIE_BrowserItem& AItem) { return AItem.group + "/" + AItem.title; }

  int showsPictures() { return hasPictures() && !MApp->about_closed; }

  //----------

  // the one the mouse was on last, or that was chosen with the keyboard. it stays there when the mouse goes somewhere else

  const SMIE_BrowserItem* findAbout(const SMIE_BrowserItem* AHovered, const SMIE_BrowserItem* AChosen) {
    std::string before = MAbout;
    std::string next = (AHovered && !MIsPressed && !MSplitDrag && (MPartDrag < 0)) ? getKey(*AHovered) : "";
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (next == MAbout) next = "";
    if (next != MAboutNext) MAboutTime = now;
    MAboutNext = next;
    if (!next.empty() && (MAbout.empty() || (now - MAboutTime >= SMIE_BROWSER_REST))) { MAbout = next; MAboutNext = ""; }
    if (AChosen) { MAbout = getKey(*AChosen); MAboutNext = ""; }
    if (MAbout != before) for (Part& part : MParts) part.scroll = 0.0;
    for (const SMIE_BrowserItem& item : MItems) if (getKey(item) == MAbout) return &item;
    return nullptr;
  }

  //----------

  // the text has the room it needs, but never more than half of it when there is a picture

  void drawAbout(SAT_Rect ARect, const SMIE_BrowserItem* AItem) {
    fill(ARect,SMIE_ColorPanel);
    bool on_line = MSplitDrag || isHover(MSplitter);
    fill(SAT_Rect(ARect.x + S(8),ARect.y,ARect.w - S(16),S(1)),on_line ? SMIE_ColorDim : SMIE_ColorButton);
    addArea(ARect,[]() {});
    for (Part& part : MParts) { part.rect = SAT_Rect(0,0,0,0); part.height = 0.0; }
    MOnPicture = false;
    double bar = S(12);                                   // room for the scroll bar
    double left = S(hasPictures() ? 21 : 10);
    double top = ARect.y + S(3);
    double room = ARect.y + ARect.h - top;
    double split = 0.0;
    if (AItem) {
      SMIE_Strings lines = wrapText(AItem->text,ARect.w - (showsPictures() ? S(10) : left) - bar);
      double text_height = lines.size() * S(16) + S(6);
      if (showsPictures()) {
        SAT_Rect inner = SAT_Rect(ARect.x + left,top,ARect.w - left - bar,0);
        double most = fmax(room - text_height - S(1),room * 0.5);
        inner.h = getPictureHeight(*AItem,inner.w,most - S(4));
        if (inner.h > 0.0) split = fmin(inner.h + S(4),most);
        beginPart(PICTURE,SAT_Rect(ARect.x,top,ARect.w,split),inner.h + S(4));
        inner.y = top + S(2) - MParts[PICTURE].scroll;
        if (split > 0.0) addPictureClick(*AItem,SAT_Rect(inner.x,inner.y,inner.w,inner.h));
        if (split > 0.0) drawPicture(*AItem,inner);
        endPart(PICTURE);
        if (split > 0.0) fill(SAT_Rect(ARect.x + S(8),top + split,ARect.w - S(16),S(1)),SMIE_ColorButton);
      }
      beginPart(TEXT,SAT_Rect(ARect.x,top + split + S(1),ARect.w,room - split - S(1)),text_height);
      double y = MParts[TEXT].rect.y + S(2) - MParts[TEXT].scroll;
      double x = ARect.x + ((split > 0.0) ? S(10) : left);
      for (const std::string& line : lines) {
        drawText(SAT_Rect(x,y,ARect.x + ARect.w - bar - x + S(4),S(16)),line,SMIE_ColorDim,-1,S(11));
        y += S(16);
      }
      endPart(TEXT);
    }
    else if (hasPictures()) drawText(SAT_Rect(ARect.x + left,top + S(3),ARect.w - left - S(6),S(16)),getPictureAdvice(),SMIE_ColorLine,-1,S(11));
    if (hasPictures()) drawChevron(SAT_Rect(ARect.x + S(3),top + S(2),S(17),S(17)));
    MSplitter = SAT_Rect(ARect.x,ARect.y - S(3),ARect.w,S(6));
    addArea(MSplitter,[this,ARect]() { MSplitDrag = true; MSplitGrab = MMouse.y - ARect.y; });
  }

  //----------

  // the hint is set before the picture is drawn, so what is in it can have others

  void addPictureClick(const SMIE_BrowserItem& AItem, SAT_Rect ARect) {
    std::string text;
    std::function<void()> click = getPictureClick(AItem,&text);
    bool hover = isHoverBelow(ARect);
    if (hover && !text.empty()) MApp->hint = text;
    if (!click) return;
    MOnPicture = hover;
    addArea(ARect,[this,click,ARect]() { if (isHoverBelow(ARect)) click(); });
  }

  //----------

  void drawChevron(SAT_Rect ARect) {
    bool closed = MApp->about_closed;
    bool hover = isHover(ARect);
    double x = ARect.x + ARect.w * 0.5, y = ARect.y + ARect.h * 0.5, r = S(4);
    if (hover) fill(ARect,SMIE_ColorHover,S(3));
    MPainter->setDrawColor(hover ? SMIE_ColorText : SMIE_ColorDim);
    MPainter->setLineWidth(S(1.5));
    if (closed) { MPainter->drawLine(x - r * 0.5,y - r,x + r * 0.5,y); MPainter->drawLine(x + r * 0.5,y,x - r * 0.5,y + r); }
    else        { MPainter->drawLine(x - r,y - r * 0.5,x,y + r * 0.5); MPainter->drawLine(x,y + r * 0.5,x + r,y - r * 0.5); }
    hint(ARect,std::string(closed ? "Show " : "Hide ") + getPictureTitle());
    addArea(ARect,[this]() { MApp->about_closed = !MApp->about_closed; MApp->saveLayout(); });
  }

  //----------

  static SMIE_Strings splitWords(const std::string& AText) {
    SMIE_Strings words;
    std::istringstream stream(AText);
    for (std::string word; stream >> word; ) words.push_back(word);
    return words;
  }

  SMIE_Strings wrapText(const std::string& AText, double AWidth) {
    SMIE_Strings lines;
    std::string line;
    for (const std::string& word : splitWords(AText)) {
      std::string longer = line.empty() ? word : line + " " + word;
      if (!line.empty() && (textWidth(longer,S(11)) > AWidth)) { lines.push_back(line); longer = word; }
      line = longer;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
  }

  //----------

  void beginPart(int APart, SAT_Rect ARect, double AHeight) {
    Part& part = MParts[APart];
    part.rect = ARect;
    part.height = AHeight;
    part.scroll = fmax(fmin(part.scroll,AHeight - ARect.h),0.0);
    MPainter->pushOverlappingClip(ARect);
  }

  void endPart(int APart) {
    MPainter->popClip();
    SAT_Rect thumb;
    if (!getPartThumb(MParts[APart],&thumb)) return;
    SAT_Rect track = MParts[APart].rect;
    track = SAT_Rect(track.x + track.w - S(11),track.y,S(11),track.h);
    fill(thumb,((MPartDrag == APart) || isHover(track)) ? SMIE_ColorDim : SMIE_ColorLine,S(3));
    addArea(track,[this,APart]() { MPartDrag = APart; movePart(0.0); });
  }

  bool getPartThumb(const Part& APart, SAT_Rect* AThumb) const {
    if ((APart.height <= APart.rect.h + 1.0) || (APart.rect.h < S(16))) return false;
    double height = fmax(APart.rect.h * APart.rect.h / APart.height,S(12));
    *AThumb = SAT_Rect(APart.rect.x + APart.rect.w - S(8),APart.rect.y + (APart.rect.h - height) * APart.scroll / (APart.height - APart.rect.h),S(6),height);
    return true;
  }

  // ADelta: how far the mouse has moved. beside the thumb, it jumps to the mouse first

  void movePart(double ADelta) {
    Part& part = MParts[MPartDrag];
    SAT_Rect thumb;
    if (!getPartThumb(part,&thumb)) return;
    double speed = (part.height - part.rect.h) / (part.rect.h - thumb.h);
    if ((ADelta == 0.0) && ((MMouse.y < thumb.y) || (MMouse.y > thumb.y + thumb.h))) ADelta = MMouse.y - thumb.y - thumb.h * 0.5;
    part.scroll = fmax(fmin(part.scroll + ADelta * speed,part.height - part.rect.h),0.0);
  }

protected:

  // is the mouse on this, and can it be seen? for drawPicture

  bool isHoverBelow(SAT_Rect ARect) const { return isHover(ARect) && isHover(MParts[PICTURE].rect) && (MPartDrag < 0) && !MSplitDrag; }

//------------------------------
private: // searching
//------------------------------

  bool isSearching() const { return MApp->typing.name == getTypingName("search"); }

  //----------

  void openSearch() {
    startTyping(getTypingName("search"),MSearch,[this](const std::string& AText) {
      bool enter = MApp->typing_enter;
      MSearch = enter ? "" : AText;
      if (!enter || AText.empty()) return;
      std::vector<const SMIE_BrowserItem*> found = findItems(AText);
      if (MChosen >= (int)found.size()) return;
      std::function<void()> use = found[MChosen]->use;    // copied, because it may change the list
      use();
    });
    MApp->typing.move = [this](int ALines) { MChosen += ALines; MShowChosen = true; };
  }

  //----------

  static std::string toLower(std::string AText) {
    for (char& c : AText) if ((c >= 'A') && (c <= 'Z')) c += 'a' - 'A';
    return AText;
  }

  // all the words must be somewhere. the same name is first, then names that begin with them, then names, and then the rest

  std::vector<const SMIE_BrowserItem*> findItems(const std::string& ASearch) const {
    std::vector<const SMIE_BrowserItem*> result[4];
    std::istringstream stream(toLower(ASearch));
    SMIE_Strings words;
    for (std::string word; stream >> word; ) words.push_back(word);
    for (const SMIE_BrowserItem& item : MItems) {
      std::string title = toLower(item.title);
      std::string rest = toLower(item.group + " " + item.words + " " + item.text);
      int place = 0;
      for (const std::string& word : words) {
        size_t where = title.find(word);
        int here = (title == word) ? 0 : (where == 0) ? 1 : (where != std::string::npos) ? 2 : (rest.find(word) != std::string::npos) ? 3 : 4;
        place = std::max(place,here);
      }
      if (place < 4) result[place].push_back(&item);
    }
    for (int i=1; i<4; i++) result[0].insert(result[0].end(),result[i].begin(),result[i].end());
    return result[0];
  }

//------------------------------
private: // mouse
//------------------------------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (AButton != SAT_BUTTON_RIGHT) return;
    SMIE_MenuItems items;
    for (int i=0; MRightGroup && (i<2); i++) {
      SMIE_MenuItem item;
      item.title = i ? "Close all" : "Open all";
      item.about = i ? "only the names of the groups are shown" : "all that is in the groups is shown";
      item.run = [this,i]() { setAllClosed(i == 1); };
      items.push_back(item);
    }
    if (!MRightClick.empty() && MApp->open_text) {
      std::string file = MRightClick;
      SMIE_MenuItem item;
      item.title = "Edit " + std::filesystem::path(file).filename().string();
      item.about = "open the code of this module";
      item.run = [this,file]() { MApp->open_text(file,0); };
      items.push_back(item);
    }
    std::string setup = MRightClick.empty() ? "" : MDocument->findSetup(std::filesystem::path(MRightClick).stem().string());
    if (!setup.empty()) {
      SMIE_MenuItem item;
      item.title = "Open its setup";
      item.about = "a small graph with this module, the one in the manual";
      item.run = [this,setup]() { MDocument->open(setup); };
      items.push_back(item);
    }
    if (!MRightOwn.empty() && !MRightPlace.empty()) items.push_back(getMoveMenu(MRightOwn,MRightPlace));
    if (!MRightOwn.empty()) {
      std::string file = MRightOwn;
      SMIE_MenuItem sure;
      sure.title = "Yes, delete " + std::filesystem::path(file).filename().string();
      sure.about = (isUsed(file) ? "THIS GRAPH USES IT. " : "") + ("it is moved to " + SMIE_Folders::shorten(getDeleted()));
      sure.run = [this,file]() { deleteFile(file); };
      SMIE_MenuItem item;
      item.title = "Delete";
      item.more.push_back(sure);
      items.push_back(item);
    }
    if (!items.empty()) MApp->openPopup(MMouse.x,MMouse.y,items);
  }

  //----------

  // the folders there are, and a new one

  SMIE_MenuItem getMoveMenu(const std::string& AFile, const std::string& APlace) {
    const std::string root = MDocument->getFolders().get(APlace);
    std::error_code ec;
    const std::string now = std::filesystem::path(AFile).parent_path().lexically_relative(root).generic_string();
    std::set<std::string> folders = { "." };
    std::filesystem::recursive_directory_iterator it(root,ec);
    for (; !ec && (it != std::filesystem::recursive_directory_iterator()); it.increment(ec)) {
      std::error_code other;
      if (!it->is_directory(other)) continue;
      if (it->path().filename().string()[0] == '.') { it.disable_recursion_pending(); continue; }
      folders.insert(it->path().lexically_relative(root).generic_string());
    }
    SMIE_MenuItem menu;
    menu.title = "Move to";
    for (const std::string& folder : folders) {
      if (folder == now) continue;
      SMIE_MenuItem item;
      item.title = (folder == ".") ? "No folder" : folder;
      item.about = SMIE_Folders::shorten((folder == ".") ? root : root + "/" + folder);
      item.run = [this,AFile,root,folder]() { moveFile(AFile,root,folder); };
      menu.more.push_back(item);
    }
    SMIE_MenuItem fresh;
    fresh.title = "New folder";
    fresh.about = "a / makes a folder in a folder, like old/drums";
    fresh.line = !menu.more.empty();
    fresh.run = [this,AFile,root]() {
      SMIE_App::Ask ask;
      ask.title = "Move " + std::filesystem::path(AFile).filename().string() + " to a new folder, called";
      ask.about = [root](const std::string& AText) { return isFolderName(AText) ? SMIE_Folders::shorten(root + "/" + AText) : std::string("write a name, without a dot first. old/drums is a folder in a folder"); };
      ask.button = [](const std::string& AText) { return std::string(isFolderName(AText) ? "Move" : ""); };
      ask.done = [this,AFile,root](const std::string& AText) { if (isFolderName(AText)) moveFile(AFile,root,AText); };
      MApp->askText(ask);
    };
    menu.more.push_back(fresh);
    return menu;
  }

  static bool isFolderName(const std::string& AText) {
    if (AText.empty() || (AText[0] == '/') || (AText.back() == '/') || (AText[0] == '.')) return false;
    return (AText.find("/.") == std::string::npos) && (AText.find("//") == std::string::npos) && (AText.find('\\') == std::string::npos);
  }

  //----------

  // graphs find modules by the name, so nothing else has to know that it is moved

  void moveFile(const std::string& AFile, const std::string& ARoot, const std::string& AFolder) {
    std::error_code ec;
    std::filesystem::path path = AFile, target = (AFolder == ".") ? std::filesystem::path(ARoot) : std::filesystem::path(ARoot) / AFolder;
    const bool is_open = MDocument->isOpenFile(AFile);
    std::filesystem::create_directories(target,ec);
    target /= path.filename();
    if (std::filesystem::exists(target,ec)) { MDocument->fail(SMIE_Folders::shorten(target.string()) + " is already there"); return; }
    std::filesystem::rename(path,target,ec);
    if (ec) { MDocument->fail(AFile + ": can't move it. " + ec.message()); return; }
    if (is_open) MDocument->setMoved(target.string());
    if (MApp->text_moved) MApp->text_moved(std::filesystem::absolute(path,ec).lexically_normal().string(),target.lexically_normal().string());
    MDocument->say("moved to " + SMIE_Folders::shorten(target.string()));
    MDocument->checkModules();
    MIsOld = true;
  }

  //----------

  // is it a module that is in the graph now?

  bool isUsed(const std::string& AFile) const {
    for (const SMIE_Node& node : MDocument->graph.nodes) {
      const SMIE_Module* module = MDocument->findModule(node);
      if (module && (module->file == AFile)) return true;
    }
    return false;
  }

  //----------

  static std::string getDeleted() { return SMIE_App::getStateDirectory() + "/deleted"; }

  // nothing is really deleted, so a mistake can be corrected

  void deleteFile(const std::string& AFile) {
    if (SMIE_App::getStateDirectory().empty()) { MDocument->fail("there is no place to put deleted files"); return; }
    std::error_code ec;
    std::filesystem::path path = AFile;
    std::filesystem::create_directories(getDeleted(),ec);
    std::string target = getDeleted() + "/" + path.filename().string();
    for (int i=2; std::filesystem::exists(target,ec); i++) target = getDeleted() + "/" + path.stem().string() + "_" + std::to_string(i) + path.extension().string();
    std::filesystem::copy_file(path,target,ec);                 // it can be on another disk, so it isn't just renamed
    if (!ec) std::filesystem::remove(path,ec);
    if (ec) MDocument->fail(AFile + ": can't delete it. " + ec.message());
    else MDocument->say("moved to " + SMIE_Folders::shorten(target));
    MDocument->checkModules();
    MIsOld = true;
  }

  //----------

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    if (MPartDrag >= 0) { movePart(ADeltaY); return; }
    if (MSplitDrag) {
      SAT_Rect rect = getRect();
      double most = rect.y + rect.h - MList.y - S(84);      // the same as in draw()
      double height = rect.y + rect.h - (MMouse.y - MSplitGrab);
      MApp->about_height[showsPictures()] = fmax(fmin(height,most),S(34)) / MApp->scale;
      return;
    }
    if (!MIsPressed || !MPressed.drop || !MApp->drag.title.empty()) return;
    if ((fabs(MMouse.x - MStart.x) < S(6)) && (fabs(MMouse.y - MStart.y) < S(6))) return;
    MApp->drag.title = MPressed.title;
    MApp->drag.drop = MPressed.drop;
    MApp->drag.module = MPressed.module;
    MApp->drag.is_container = MPressed.is_container;
  }

  //----------

  // if it was dragged, the shell gives it to the panel under the mouse

  void mouseRelease(uint32_t AButton) override {
    MPartDrag = -1;
    if (MSplitDrag) { MSplitDrag = false; MApp->saveLayout(); return; }
    if (!MIsPressed || (AButton != SAT_BUTTON_LEFT)) return;
    MIsPressed = false;
    std::function<void()> use = MPressed.use;
    if (MApp->drag.title.empty() && isHover(getRect())) use();
  }

};

//----------------------------------------------------------------------
#endif
