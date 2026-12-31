#ifndef smie_api_included
#define smie_api_included
/*----------------------------------------------------------------------

  how to make an extension for smie: something that adds panels and menus to the program.
  this is the only file you need. it is plain c, and works in c++ too.

  an extension is a directory with .c or .cpp files. smie compiles them when they have changed, and
  loads the extension if its name is in the config:

    extensions = files edit graph hello

  it must have this at the end of one of the files:

    static void* start(const smie_host* host) { ... add actions and panels ... return whatever; }
    static void stop(void* self) { ... }
    SMIE_EXTENSION("Hello",start,stop)

  - there can be several windows with smie at the same time. each of them calls start, and gives you its own
    host. so keep your variables in a struct, and not as globals
  - everything is called from the windows, one thing at a time, and never from the sound. each window has its own thread,
    so the calls don't always come from the same one
  - text you get from smie is only there until you call the same function again. so copy what you keep.
    text you give to smie is copied at once
  - an extension can do everything the program can do. it isn't kept in a cage

  extensions/hello/hello.c is the smallest example

----------------------------------------------------------------------*/

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* changes when something is added to the end of smie_host. an extension that was made for an older one still works */

#define SMIE_API_VERSION 3

typedef struct smie_host smie_host;

/*----------------------------------------------------------------------
  drawing. (0,0) is the upper left corner of the panel. the same functions as gfx: in a module, see docs/modules.md
----------------------------------------------------------------------*/

enum { smie_back, smie_dim, smie_bright, smie_accent, smie_second };    /* for theme */

typedef struct smie_canvas {
  void* user;
  void (*color)(void* user, float r, float g, float b, float a);
  void (*theme)(void* user, int which, float alpha);
  void (*width)(void* user, float width);                             /* of lines */
  void (*begin)(void* user);                                          /* a new shape */
  void (*move)(void* user, float x, float y);
  void (*to)(void* user, float x, float y);                           /* a line to here */
  void (*stroke)(void* user);
  void (*fill)(void* user);
  void (*text)(void* user, float x, float y, float size, int align, const char* text);  /* align: -1 = x is the left side, 0 = the middle, 1 = the right */

  /* ---- from version 3 ---- */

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
  void (*pixels)(void* user, const unsigned int* pixels, int across, int down, const float* place, int smooth);  /* red + green * 256 + blue * 65536 + alpha * 16777216 */
} smie_canvas;

/*----------------------------------------------------------------------
  actions: something in a menu, that also can have a shortcut and be on the toolbar
----------------------------------------------------------------------*/

typedef struct smie_action {
  const char* id;                       /* like "hello.say". must be different from all others */
  const char* title;
  const char* menu;                     /* "File", or a new one. NULL = not in a menu */
  const char* shortcut;                 /* "Ctrl+Shift+H", or NULL */
  void*       self;                     /* yours. the functions get it back */
  void        (*run)(void* self);
  int         (*enabled)(void* self);   /* NULL = always */
  int         (*checked)(void* self);   /* 1 = draw a mark beside it. NULL = never */
} smie_action;

/*----------------------------------------------------------------------
  panels
----------------------------------------------------------------------*/

enum { smie_mouse_down, smie_mouse_double, smie_mouse_move, smie_mouse_up, smie_mouse_wheel };

typedef struct smie_mouse {
  int   what;                           /* smie_mouse_down, and so on */
  float x, y;
  float w, h;                           /* the size of the panel */
  int   button;                         /* 1 left, 2 middle, 3 right. when it moves: the one that is held, or 0 */
  float steps;                          /* of the wheel. up is more than 0 */
  int   shift, ctrl, alt;
} smie_mouse;

typedef struct smie_key {
  const char* name;                     /* "A", "F5", "Left", "Enter" */
  const char* text;                     /* what it writes, in utf-8, or "" */
  int         shift, ctrl, alt;
} smie_key;

typedef struct smie_panel {
  const char* id;                       /* one word. it is used in configs, and the menu gets view.<id> */
  const char* title;                    /* on the tab */
  void*       self;                     /* yours. the functions get it back */
  void        (*draw)(void* self, const smie_canvas* canvas, float w, float h);
  void        (*mouse)(void* self, const smie_mouse* mouse);    /* NULL = not interested. it is drawn again afterwards */
  int         (*key)(void* self, const smie_key* key);          /* return 0 if you don't use it, and it can be a shortcut. NULL = no keys */
  int         (*moving)(void* self);                            /* about 30 times a second: return 1 if it must be drawn again. NULL = never */
} smie_panel;

/*----------------------------------------------------------------------
  the program
----------------------------------------------------------------------*/

typedef struct smie_knob {
  char  title[64];
  char  unit[16];
  float position;                       /* 0 to 1 */
  float value;                          /* min_value to max_value */
  float min_value;
  float max_value;
  int   is_log;                         /* 1 = the same distance is the same ratio */
} smie_knob;

struct smie_host {
  int   version;                        /* the SMIE_API_VERSION smie was made with */
  void* data;                           /* belongs to smie */

  /* adding. only while start runs. return 0 if there is one with that id already.
     if start returns NULL, nothing is added */

  int   (*add_action)(const smie_host* host, const smie_action* action);
  int   (*add_panel)(const smie_host* host, const smie_panel* panel);

  /* a line in Messages, and at the bottom of the window */

  void  (*say)(const smie_host* host, const char* text);
  void  (*fail)(const smie_host* host, const char* text);

  /* actions from everybody, like "file.save". returns 0 if it isn't there, or can't be used now */

  int   (*run_action)(const smie_host* host, const char* id);
  void  (*show_panel)(const smie_host* host, const char* id);

  /* where smie is. use get_folder to find graphs/, modules/, units/ and export/, because settings.cfg can put them in other places */

  const char* (*get_home)(const smie_host* host);

  /* the graph, as in a .graph file (docs/modules.md). set_graph is one step for undo. returns 0 if there is something wrong with it */

  const char* (*get_graph)(const smie_host* host);
  int         (*set_graph)(const smie_host* host, const char* text);

  /* the names of the selected modules, with a space between them */

  const char* (*get_selected)(const smie_host* host);
  void        (*set_selected)(const smie_host* host, const char* names);

  /* the c code for the graph, or NULL if there is a mistake in it. get_code_name is what the functions begin with */

  const char* (*get_code)(const smie_host* host);
  const char* (*get_code_header)(const smie_host* host);
  const char* (*get_code_name)(const smie_host* host);

  /* the knobs of the plugin. heard at once. position is 0 to 1. call end_edit when the mouse is
     released, then all that was turned until then is one step for undo */

  int   (*get_num_knobs)(const smie_host* host);
  int   (*get_knob)(const smie_host* host, int index, smie_knob* knob);           /* returns 0 if there is no such knob */
  void  (*set_knob)(const smie_host* host, int index, float position);
  void  (*end_edit)(const smie_host* host);

  /* play. velocity is 0 to 1. every note_on must have a note_off */

  void  (*note_on)(const smie_host* host, int key, float velocity);
  void  (*note_off)(const smie_host* host, int key);

  /* changes when the graph does. compare it with the last one, to know if you have to look again */

  unsigned int (*get_revision)(const smie_host* host);

  /* ---- from version 2 ---- */

  /* where the user wants "modules", "units", "containers", "graphs" or "export" to be saved. it is made if it isn't
     there. NULL if there is no folder with that name */

  const char* (*get_folder)(const smie_host* host, const char* name);
};

/*----------------------------------------------------------------------
  the extension
----------------------------------------------------------------------*/

typedef struct smie_extension {
  int         version;                          /* SMIE_API_VERSION when it was compiled */
  const char* title;
  void*       (*start)(const smie_host* host);  /* return your data, or NULL if it can't start */
  void        (*stop)(void* self);              /* with what start returned. nothing is called after this. can be NULL */
} smie_extension;

#ifdef __cplusplus
}
  #define SMIE_EXPORT extern "C" __attribute__((visibility("default")))
#else
  #define SMIE_EXPORT __attribute__((visibility("default")))
#endif

#define SMIE_EXTENSION(title,start,stop) \
  SMIE_EXPORT const smie_extension* smie_get_extension(void); \
  SMIE_EXPORT const smie_extension* smie_get_extension(void) { \
    static const smie_extension extension = { SMIE_API_VERSION, title, start, stop }; \
    return &extension; \
  }

/*----------------------------------------------------------------------
  the most common shapes
----------------------------------------------------------------------*/

static inline void smie_line(const smie_canvas* c, float x1, float y1, float x2, float y2) {
  c->begin(c->user);
  c->move(c->user,x1,y1);
  c->to(c->user,x2,y2);
  c->stroke(c->user);
}

static inline void smie_corners(const smie_canvas* c, float x, float y, float w, float h) {
  c->begin(c->user);
  c->move(c->user,x,y);
  c->to(c->user,x + w,y);
  c->to(c->user,x + w,y + h);
  c->to(c->user,x,y + h);
  c->to(c->user,x,y);
}

static inline void smie_rect(const smie_canvas* c, float x, float y, float w, float h)  { smie_corners(c,x,y,w,h); c->fill(c->user); }
static inline void smie_frame(const smie_canvas* c, float x, float y, float w, float h) { smie_corners(c,x,y,w,h); c->stroke(c->user); }

static inline void smie_disc(const smie_canvas* c, float x, float y, float radius) {
  int i;
  c->begin(c->user);
  c->move(c->user,x + radius,y);
  for (i=1; i<=32; i++) c->to(c->user,x + radius * cosf(i * 0.19634954f),y + radius * sinf(i * 0.19634954f));
  c->fill(c->user);
}

/*----------------------------------------------------------------------*/
#endif
