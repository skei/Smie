#ifndef smie_front_item_included
#define smie_front_item_included
//----------------------------------------------------------------------

// one thing on the front of a plugin. both smie and the exported plugins use this

#include <string>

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
};

//----------------------------------------------------------------------
#endif
