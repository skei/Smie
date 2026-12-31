#ifndef smie_front_item_included
#define smie_front_item_included
//----------------------------------------------------------------------

// one thing on the front of a plugin. both smie and the exported plugins use this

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
#endif
