#ifndef smie_front_item_included
#define smie_front_item_included
//----------------------------------------------------------------------

// one thing on the front of a plugin. both smie and the exported plugins use this

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <string>
#include <vector>

enum SMIE_FrontKind {
  SMIE_FRONT_BOX  = 0,    // a frame around other things. they are drawn in this order
  SMIE_FRONT_VIEW = 1,    // the picture from a module with a gfx: section
  SMIE_FRONT_KNOB = 2,
  SMIE_FRONT_TEXT = 3,
  SMIE_FRONT_PRESETS = 4, // < the name >, with a list
  SMIE_FRONT_PICTURE = 5  // from a file. they are drawn first, behind everything
};

struct SMIE_FrontItem {
  int         kind  = SMIE_FRONT_BOX;
  float       x     = 0.0f;
  float       y     = 0.0f;
  float       w     = 0.0f;
  float       h     = 0.0f;
  int         index = 0;      // which knob, view, box or text
  int         knob  = -1;     // the knob it turns, or -1
  std::string text  = "";     // VIEW: the name of the module
  std::string face  = "";     // KNOB: knob, slider, number, switch or button. VIEW: mouse, if the module has mouse:
  float       size  = 14.0f;  // TEXT
  int         theme = 0;      // which colors: 0 = the same as the front, 1 = the first of the themes that boxes have
  int         picture = -1;   // PICTURE, KNOB: which file, or -1
  int         frames = 0;     // KNOB: how many there are in the picture. 0 = the shape says it
  bool        bare  = false;  // KNOB: only the picture, without the title and the value
  int         area  = 0;      // the box with pages it is in, or 0. see smie_front_areas.h
  int         page  = 0;
  int         owns  = 0;      // BOX: its own number, if things can be in it
  std::vector<std::string> tabs = {};   // BOX: the names of the pages. none = there is one, and it scrolls

  // only while it is shown: how far it is scrolled, and where it can be seen

  float       shift = 0.0f;
  bool        is_clipped = false;
  float       clip_x = 0.0f, clip_y = 0.0f, clip_w = 0.0f, clip_h = 0.0f;

  bool isInClip(double AX, double AY) const { return !is_clipped || ((AX >= clip_x) && (AY >= clip_y) && (AX < clip_x + clip_w) && (AY < clip_y + clip_h)); }
};

//----------------------------------------------------------------------

/*
  things that can come in any order, as one number, as text, and as blocks that can be dragged. also in the exported plugins.

  "drive>filter>echo" are the names, and the number says which order that is. there are 1 * 2 * 3 * ... of them, and 0 is the order
  they have in the text. the number says, for each of them, how many of the ones before it that it has passed.
  so the numbers are the same when one more comes last
*/

#define SMIE_MAX_ORDER 8

//----------------------------------------------------------------------

inline bool SMIE_IsOrder(const char* ANames) { return strchr(ANames,'>') && !strchr(ANames,'/'); }

inline int SMIE_CountOrders(int ACount) {
  int result = 1;
  for (int i=2; i<=ACount; i++) result *= i;
  return result;
}

// how many names there are

inline int SMIE_CountOrderNames(const char* ANames) {
  int result = 1;
  for (const char* c = ANames; *c; c++) if (*c == '>') result++;
  return (result < SMIE_MAX_ORDER) ? result : SMIE_MAX_ORDER;
}

// AList gets which one is in each place

inline void SMIE_GetOrder(int ANumber, int ACount, int* AList) {
  if (ANumber < 0) ANumber = 0;
  for (int i=0; i<ACount; i++) {
    const int place = i - ANumber % (i + 1);
    ANumber /= (i + 1);
    for (int j=i; j>place; j--) AList[j] = AList[j - 1];
    AList[place] = i;
  }
}

inline int SMIE_GetOrderNumber(const int* AList, int ACount) {
  int result = 0, size = 1;
  for (int i=1; i<ACount; i++) {
    int place = 0, passed = 0;
    while (AList[place] != i) place++;
    for (int j=place+1; j<ACount; j++) if (AList[j] < i) passed++;
    size *= i;
    result += passed * size;
  }
  return result;
}

// moves the one in a place to another place, and the ones between them make room

inline void SMIE_MoveInOrder(int* AList, int AFrom, int ATo) {
  const int which = AList[AFrom];
  for (int i=AFrom; i<ATo; i++) AList[i] = AList[i + 1];
  for (int i=AFrom; i>ATo; i--) AList[i] = AList[i - 1];
  AList[ATo] = which;
}

//----------

// one of the names. returns how long it is

inline int SMIE_GetOrderName(const char* ANames, int AWhich, const char** AName) {
  for (; (AWhich > 0) && strchr(ANames,'>'); AWhich--) ANames = strchr(ANames,'>') + 1;
  *AName = ANames;
  return (int)strcspn(ANames,">");
}

// "filter > drive > echo"

inline void SMIE_ShowOrder(const char* ANames, int ANumber, char* AText, size_t ASize) {
  int list[SMIE_MAX_ORDER];
  const int count = SMIE_CountOrderNames(ANames);
  size_t used = 0;
  AText[0] = 0;
  SMIE_GetOrder(ANumber,count,list);
  for (int i=0; (i<count) && (used < ASize); i++) {
    const char* name;
    const int length = SMIE_GetOrderName(ANames,list[i],&name);
    used += snprintf(AText + used,ASize - used,"%s%.*s",i ? " > " : "",length,name);
  }
}

// the other way. a name can be shorter, and the ones that aren't there come last. false if it is something else

inline bool SMIE_ReadOrder(const char* ANames, const char* AText, int* ANumber) {
  int list[SMIE_MAX_ORDER], found = 0;
  bool used[SMIE_MAX_ORDER] = {};
  const int count = SMIE_CountOrderNames(ANames);
  while (true) {
    while (*AText == ' ') AText++;
    int length = (int)strcspn(AText,">"), which = -1;
    const char* next = AText + length;
    while ((length > 0) && (AText[length - 1] == ' ')) length--;
    for (int pass=0; (pass < 2) && (which < 0) && (length > 0); pass++) {          // first the whole name
      for (int i=0; (i < count) && (which < 0); i++) {
        const char* name;
        const int size = SMIE_GetOrderName(ANames,i,&name);
        if (!used[i] && ((pass == 1) || (size == length)) && (size >= length) && (strncasecmp(name,AText,length) == 0)) which = i;
      }
    }
    if (which < 0) return false;
    used[which] = true;
    list[found++] = which;
    if (*next != '>') break;
    AText = next + 1;
  }
  for (int i=0; i<count; i++) if (!used[i]) list[found++] = i;
  *ANumber = SMIE_GetOrderNumber(list,count);
  return true;
}

//----------------------------------------------------------------------

// where the blocks are: beside each other, or below when there is more room that way. any unit will do

struct SMIE_OrderBlocks {

  double  x       = 0.0;
  double  y       = 0.0;
  double  w       = 0.0;
  double  h       = 0.0;
  double  gap     = 0.0;          // between them, where the arrows are
  int     count   = 1;

  bool isWide() const { return w >= h; }
  double getLength() const { return ((isWide() ? w : h) - gap * (count - 1)) / count; }
  double getStep() const { return getLength() + gap; }

  // AAt: 0 for the first place, and it can be between two of them

  void getBlock(double AAt, double* AX, double* AY, double* AWidth, double* AHeight) const {
    *AX = x + (isWide() ? AAt * getStep() : 0.0);
    *AY = y + (isWide() ? 0.0 : AAt * getStep());
    *AWidth = isWide() ? getLength() : w;
    *AHeight = isWide() ? h : getLength();
  }

  // the place where the mouse is, as in getBlock. a whole number is where a block begins

  double getPlace(double AX, double AY) const { return (isWide() ? AX - x : AY - y) / getStep(); }

  // the block there

  int find(double AX, double AY) const {
    const int place = (int)floor(getPlace(AX,AY));
    return (place < 0) ? 0 : (place >= count) ? count - 1 : place;
  }

};

// one that is being dragged

struct SMIE_OrderDrag {

  int     which   = -1;           // the one it is, and not the place. -1 = nothing
  double  held    = 0.0;          // where on it the mouse is
  double  at      = 0.0;          // where it is now, as in getBlock

  void press(const SMIE_OrderBlocks& ABlocks, const int* AList, double AX, double AY) {
    const int place = ABlocks.find(AX,AY);
    which = AList[place];
    at = place;
    held = ABlocks.getPlace(AX,AY) - place;
  }

  // returns true if AList is another one now

  bool move(const SMIE_OrderBlocks& ABlocks, int* AList, double AX, double AY) {
    at = fmin(fmax(ABlocks.getPlace(AX,AY) - held,0.0),ABlocks.count - 1.0);
    const int to = (int)floor(at + 0.5);
    for (int i=0; i<ABlocks.count; i++) {
      if (AList[i] != which) continue;
      if (i == to) return false;
      SMIE_MoveInOrder(AList,i,to);
      return true;
    }
    return false;
  }

};

//----------------------------------------------------------------------
#endif
