#ifndef smie_canvas_included
#define smie_canvas_included
//----------------------------------------------------------------------

/*
  what a module with a gfx: section draws on.

  the generated code has the same struct, called <prefix>_canvas. it is plain c, so whoever uses the
  code can make a canvas from anything that can draw lines and text. the order must be the same here,
  and in src/graph/smie_gfx.h
*/

struct SMIE_Canvas {
  void* user;
  void (*color)(void* user, float r, float g, float b, float a);
  void (*theme)(void* user, int which, float alpha);                              // see SMIE_ThemeColor
  void (*width)(void* user, float width);                                         // of lines
  void (*begin)(void* user);                                                      // a new shape
  void (*move)(void* user, float x, float y);
  void (*to)(void* user, float x, float y);                                       // a line to here
  void (*stroke)(void* user);
  void (*fill)(void* user);
  void (*text)(void* user, float x, float y, float size, int align, const char* text);  // align: -1 = x is the left side, 0 = the middle, 1 = the right
  float mouse_x;                                                                  // where the mouse is in the picture
  float mouse_y;
  int   mouse_over;                                                               // 1 = it is over the picture
  int   mouse_down;                                                               // 1 = the button was pressed there, and is still held
  float time;     /* in seconds. for things that move by themselves */
  void (*curve)(void* user, float x1, float y1, float x2, float y2, float x, float y);  /* a curve to x,y. it is pulled towards the two others */
  void (*close)(void* user);                            /* a line back to where it began */
  void (*hole)(void* user);                             /* the last part of the shape is a hole in the rest */
  void (*ends)(void* user, int round);                  /* 1 = lines have round ends and corners */
  void (*push)(void* user);                             /* remember the colors and all of the settings below */
  void (*pop)(void* user);                              /* and go back to them */
  void (*shift)(void* user, float x, float y);          /* what comes after is moved, turned (in radians), or has another size */
  void (*turn)(void* user, float angle);
  void (*scale)(void* user, float x, float y);
  void (*clip)(void* user, float x, float y, float w, float h);   /* only draw inside of this */
  void (*alpha)(void* user, float alpha);               /* everything is so see-through. 1 = not at all */
  void (*blend)(void* user, int add);                   /* 1 = add the light to what is there */
  void (*gradient)(void* user, int kind, const float* numbers);   /* from the last color but one to the last one, until there is a new color.
    kind 0: from x,y to x,y. 1: round, from the middle x,y and out, between two radiuses. 2: a box x,y,w,h with corners that have a radius, and a soft edge */
  float (*text_width)(void* user, float size, const char* text);
  void (*picture)(void* user, int which, const float* part, const float* place, int colored);  /* part and place: x,y,w,h. part is in pixels, and w = 0 is all of it. colored: in the last color */
  void (*picture_size)(void* user, int which, float* w, float* h);    /* in pixels. 0 if there is none */
  void (*pixels)(void* user, const unsigned int* pixels, int across, int down, const float* place, int smooth);  /* red + green * 256 + blue * 65536 + alpha * 16777216 */
  float mouse_keep[8];                                  /* the same as in SMIE_Mouse, while the button is held, or 0 */
};

// what a module with a mouse: section gets. the generated code has the same struct too, called <prefix>_mouse

struct SMIE_Mouse {
  void* user;
  void (*set_param)(void* user, const char* name, int knob, float value);         // name: "node.pin". knob: which one controls it, or -1
  void (*set_value)(void* user, const char* name, int list, int index, float value);    // name: "node.list"
  float x, y;
  float start_x, start_y;                                                         // where the button was pressed
  float move_x, move_y;                                                           // since last time
  float wheel;
  int   down, begin, end, twice, shift, ctrl;
  float keep[8];                                                                  // the module's own, until the button is released
};

// fills it in. each function is one thing that happens, and after it the module is told

struct SMIE_PictureMouse : SMIE_Mouse {
  SMIE_PictureMouse() : SMIE_Mouse() {}

  void press(float AX, float AY, bool AShift, bool ACtrl) {
    *(SMIE_Mouse*)this = {};
    x = start_x = AX;
    y = start_y = AY;
    down = begin = 1;
    shift = AShift;
    ctrl = ACtrl;
  }

  void moveTo(float AX, float AY, bool AShift, bool ACtrl) {
    next();
    move_x = AX - x;
    move_y = AY - y;
    x = AX;
    y = AY;
    shift = AShift;
    ctrl = ACtrl;
  }

  void clickAgain() { next(); twice = 1; }
  void release()    { next(); down = 0; end = 1; }

  void turn(float AX, float AY, float ASteps, bool AShift, bool ACtrl) {
    press(AX,AY,AShift,ACtrl);
    down = begin = 0;
    wheel = ASteps;
  }

private:

  void next() { begin = end = twice = 0; move_x = move_y = wheel = 0.0f; }
};

enum SMIE_ThemeColor {
  SMIE_THEME_BACK   = 0,
  SMIE_THEME_DIM    = 1,
  SMIE_THEME_BRIGHT = 2,
  SMIE_THEME_ACCENT = 3,
  SMIE_THEME_SECOND = 4,
  SMIE_THEME_TRACK  = 5     // the color of the track in the host. accent, if nobody knows it
};

//----------------------------------------------------------------------
#endif
