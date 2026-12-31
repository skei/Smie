#ifndef smie_front_areas_included
#define smie_front_areas_included
//----------------------------------------------------------------------

/*
  boxes on the front that have pages with tabs, or more in them than there is room for, so it scrolls.

  what is inside such a box knows its number, and which page it is on. it is where it would be if nothing was scrolled.
  this finds out what can be seen now, and where. which page is open is only remembered here, and not saved
*/

#include <math.h>
#include <chrono>
#include <map>
#include <vector>
#include "front/smie_front_item.h"

//----------------------------------------------------------------------

class SMIE_FrontAreas {

private:

  static constexpr double TABS  = 26.0;     // the height of the tabs, and of a title
  static constexpr double TITLE = 22.0;
  static constexpr double WIDE  = 110.0;    // the most for one tab

  struct Area {
    int                   page    = 0;
    std::map<int,double>  scroll  = {};     // for each page
    double                shift   = 0.0;    // of what is inside, as it is drawn now
    double                most    = 0.0;    // how far it can go. 0 = there is room for all of it
    double                x = 0.0, y = 0.0, w = 0.0, h = 0.0;       // where the content can be seen, on the front
    bool                  is_seen = false;
  };

  std::map<int,Area>  MFrontAreas    = {};
  int                 MDragged  = 0;        // the area whose scroll bar is held, or 0
  double              MStart    = 0.0;
  double              MStartY   = 0.0;
  std::chrono::steady_clock::time_point MWheelTime = {};
  int                 MWheelArea = 0;

public:

  // all: everything on the front, and what holds something is before what is in it. returns what can be seen

  std::vector<SMIE_FrontItem> getSeen(const std::vector<SMIE_FrontItem>& AAll) {
    std::vector<SMIE_FrontItem> result;
    for (auto& area : MFrontAreas) area.second.is_seen = false;
    for (const SMIE_FrontItem& all : AAll) {
      SMIE_FrontItem item = all;
      if (item.area > 0) {
        std::map<int,Area>::const_iterator it = MFrontAreas.find(item.area);
        if ((it == MFrontAreas.end()) || !it->second.is_seen || (it->second.page != item.page)) continue;
        const Area& parent = it->second;
        item.shift = (float)parent.shift;
        item.y -= item.shift;
        item.is_clipped = true;
        item.clip_x = (float)parent.x;
        item.clip_y = (float)parent.y;
        item.clip_w = (float)parent.w;
        item.clip_h = (float)parent.h;
      }
      if (item.owns > 0) open(item,AAll);
      result.push_back(item);
    }
    return result;
  }

  //----------

  int getPage(int AArea) const {
    std::map<int,Area>::const_iterator it = MFrontAreas.find(AArea);
    return (it == MFrontAreas.end()) ? 0 : it->second.page;
  }

  void setPage(int AArea, int APage) { MFrontAreas[AArea].page = APage; }

  // scrolls down until AAmount more can be seen than there is room for

  void setScroll(int AArea, double AAmount) { Area* area = &MFrontAreas[AArea]; area->scroll[area->page] = AAmount; }

  double getShift(int AArea) const {
    std::map<int,Area>::const_iterator it = MFrontAreas.find(AArea);
    return (it == MFrontAreas.end()) ? 0.0 : it->second.shift;
  }

  static double getTop(const SMIE_FrontItem& AItem) { return !AItem.tabs.empty() ? TABS : AItem.text.empty() ? 3.0 : TITLE; }
  static double getTabHeight() { return TABS; }
  static double getTabWidth(const SMIE_FrontItem& AItem) { return fmin(WIDE,(AItem.w - 8.0) / (double)AItem.tabs.size()); }

  // the area whose content is under the mouse, the innermost one, or 0

  int findArea(const std::vector<SMIE_FrontItem>& ASeen, double AX, double AY) const {
    int result = 0;
    for (const SMIE_FrontItem& item : ASeen) {
      std::map<int,Area>::const_iterator it = (item.owns > 0) ? MFrontAreas.find(item.owns) : MFrontAreas.end();
      if ((it != MFrontAreas.end()) && isIn(it->second,AX,AY)) result = item.owns;
    }
    return result;
  }

  // which tab is at that place, of AItem. -1 = none

  static int findTab(const SMIE_FrontItem& AItem, double AX, double AY) {
    if (AItem.tabs.empty() || !AItem.isInClip(AX,AY) || (AY < AItem.y) || (AY >= AItem.y + TABS) || (AX < AItem.x + 4.0)) return -1;
    int tab = (int)((AX - AItem.x - 4.0) / getTabWidth(AItem));
    return (tab < (int)AItem.tabs.size()) ? tab : -1;
  }

  // the part of the scroll bar that moves. returns false if there is none

  bool getBar(const SMIE_FrontItem& AItem, double* AX, double* AY, double* AWidth, double* AHeight) const {
    std::map<int,Area>::const_iterator it = (AItem.owns > 0) ? MFrontAreas.find(AItem.owns) : MFrontAreas.end();
    if ((it == MFrontAreas.end()) || (it->second.most <= 0.0)) return false;
    const Area& area = it->second;
    double room = getRoom(AItem);
    double height = getBarHeight(AItem,area);
    *AX = AItem.x + AItem.w - 8.0;
    *AY = AItem.y + getTop(AItem) + (room - height) * getScroll(area) / area.most;
    *AWidth = 5.0;
    *AHeight = height;
    return true;
  }

//------------------------------
public: // mouse
//------------------------------

  // a tab or a scroll bar. returns the number in ASeen, or -1 if it was none of them

  int press(const std::vector<SMIE_FrontItem>& ASeen, double AX, double AY) {
    for (size_t i=ASeen.size(); i-- > 0; ) {
      const SMIE_FrontItem& item = ASeen[i];
      if (item.owns <= 0) continue;
      int tab = findTab(item,AX,AY);
      if (tab >= 0) { setPage(item.owns,tab); return (int)i; }
      double x, y, w, h;
      if (!getBar(item,&x,&y,&w,&h) || !item.isInClip(AX,AY)) continue;
      if ((AX < x - 2.0) || (AX > item.x + item.w) || (AY < item.y + getTop(item)) || (AY > item.y + item.h)) continue;
      Area* area = &MFrontAreas[item.owns];
      if ((AY < y) || (AY > y + h)) area->scroll[area->page] = limit((AY - h * 0.5 - item.y - getTop(item)) / fmax(getRoom(item) - h,1.0) * area->most,0.0,area->most);
      MDragged = item.owns;
      MStart = getScroll(*area);
      MStartY = AY;
      return (int)i;
    }
    return -1;
  }

  bool isDragging() const { return MDragged > 0; }

  void move(const std::vector<SMIE_FrontItem>& ASeen, double AY) {
    for (const SMIE_FrontItem& item : ASeen) {
      if ((item.owns != MDragged) || (MDragged <= 0)) continue;
      Area* area = &MFrontAreas[MDragged];
      area->scroll[area->page] = limit(MStart + (AY - MStartY) / fmax(getRoom(item) - getBarHeight(item,*area),1.0) * area->most,0.0,area->most);
    }
  }

  void release() { MDragged = 0; }

  // AIsFree: there is nothing there that wants the wheel itself. when it has begun to scroll it goes on, also when a knob comes under the mouse.
  // returns true if it was used

  bool turn(const std::vector<SMIE_FrontItem>& ASeen, double AX, double AY, double ASteps, bool AIsFree) {
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    for (const SMIE_FrontItem& item : ASeen) {
      if (findTab(item,AX,AY) < 0) continue;
      setPage(item.owns,(int)limit(getPage(item.owns) + ((ASteps > 0.0) ? -1.0 : 1.0),0.0,item.tabs.size() - 1.0));
      return true;
    }
    bool goes_on = (now - MWheelTime < std::chrono::milliseconds(600));
    if (!AIsFree && !goes_on) return false;
    for (size_t i=ASeen.size(); i-- > 0; ) {                          // the innermost one that can go that way
      const SMIE_FrontItem& item = ASeen[i];
      if (item.owns <= 0) continue;
      Area* area = &MFrontAreas[item.owns];
      if (!isIn(*area,AX,AY) || (area->most <= 0.0) || (goes_on && (MWheelArea != item.owns))) continue;
      double before = getScroll(*area);
      double after = limit(before - ASteps * 30.0,0.0,area->most);
      if ((after == before) && !goes_on) continue;
      area->scroll[area->page] = after;
      MWheelTime = now;
      MWheelArea = item.owns;
      return true;
    }
    return false;
  }

//------------------------------
private:
//------------------------------

  static double limit(double AValue, double AMin, double AMax) { return fmin(fmax(AValue,AMin),AMax); }
  static bool isIn(const Area& AArea, double AX, double AY) { return (AX >= AArea.x) && (AY >= AArea.y) && (AX < AArea.x + AArea.w) && (AY < AArea.y + AArea.h); }

  static double getScroll(const Area& AArea) {
    std::map<int,double>::const_iterator it = AArea.scroll.find(AArea.page);
    return (it == AArea.scroll.end()) ? 0.0 : limit(it->second,0.0,AArea.most);
  }

  static double getRoom(const SMIE_FrontItem& AItem) { return fmax(AItem.h - getTop(AItem) - 3.0,1.0); }
  static double getBarHeight(const SMIE_FrontItem& AItem, const Area& AArea) { double room = getRoom(AItem); return fmin(fmax(room * room / (room + AArea.most),16.0),room); }

  // AItem: as it is drawn now

  void open(const SMIE_FrontItem& AItem, const std::vector<SMIE_FrontItem>& AAll) {
    Area* area = &MFrontAreas[AItem.owns];
    area->page = (int)limit(area->page,0.0,fmax((double)AItem.tabs.size() - 1.0,0.0));
    double top = AItem.y + AItem.shift;                               // as it is saved
    double bottom = 0.0;
    for (const SMIE_FrontItem& item : AAll) if ((item.area == AItem.owns) && (item.page == area->page)) bottom = fmax(bottom,item.y + item.h);
    area->most = (bottom > top + AItem.h) ? bottom + 6.0 - (top + AItem.h) : 0.0;
    area->shift = AItem.shift + getScroll(*area);
    double left = AItem.x + 1.0, right = AItem.x + AItem.w - 1.0, upper = AItem.y + getTop(AItem), lower = AItem.y + AItem.h - 1.0;
    if (AItem.is_clipped) {
      left = fmax(left,AItem.clip_x);
      right = fmin(right,AItem.clip_x + AItem.clip_w);
      upper = fmax(upper,AItem.clip_y);
      lower = fmin(lower,AItem.clip_y + AItem.clip_h);
    }
    area->x = left;
    area->y = upper;
    area->w = fmax(right - left,0.0);
    area->h = fmax(lower - upper,0.0);
    area->is_seen = true;
  }

};

//----------------------------------------------------------------------
#endif
