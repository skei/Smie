#ifndef smie_gfx_included
#define smie_gfx_included
//----------------------------------------------------------------------

/*
  the c code for drawing. it is only written when a module in the graph has a gfx: section.
  PATCH is replaced by the name of the plugin

  gfx: is run by the window, 30 times a second or so, while the sound is playing in another thread.
  it can look at everything in the module, but not change it: everything it gets is const
*/

//----------------------------------------------------------------------

static const char* const SMIE_MOUSE_HEADER = R"(/* clicks in the pictures. call PATCH_mouse_view from the window when the button is pressed, when the mouse moves while it is held,
   and when it is released. it changes nothing by itself: it calls set_param and set_value, and what they do is up to you */

typedef struct PATCH_mouse {
  void* user;     /* yours */
  void (*set_param)(void* user, const char* name, int knob, float value);   /* knob: the number for PATCH_set_value, or -1 if it isn't one */
  void (*set_value)(void* user, const char* name, int list, int index, float value);   /* the same as PATCH_set_list needs */
  float x, y;
  float start_x, start_y;   /* where the button was pressed */
  float move_x, move_y;     /* since last time */
  float wheel;
  int down, begin, end, twice, shift, ctrl;   /* held, just pressed, just released, double-click, and two keys */
  float keep[8];  /* for the module, until the button is released. 0 when it is pressed */
} PATCH_mouse;

void PATCH_mouse_view(const PATCH* self, int index, PATCH_mouse* mouse, float gfx_w, float gfx_h);

)";

static const char* const SMIE_LIST_HEADER = R"(/* lists of values. they aren't knobs, so the one who uses this must save them with the knobs. PATCH_init sets them to what they were in the graph */

typedef struct PATCH_list {
  const char* name;
  int count;
  float min_value;
  float max_value;
} PATCH_list;

const PATCH_list* PATCH_get_list(int list);
const float* PATCH_get_list_values(const PATCH* self, int list);
void PATCH_set_list(PATCH* self, int list, int index, float value);

)";

//----------------------------------------------------------------------

static const char* const SMIE_GFX_HEADER = R"(/* pictures. call PATCH_draw_view from the window, it can be another thread than the sound.
   fill in the functions of a canvas, with whatever you draw with. (0,0) is the upper left corner */

typedef struct PATCH_canvas {
  void* user;     /* yours. the functions get it back */
  void (*color)(void* user, float r, float g, float b, float a);
  void (*theme)(void* user, int which, float alpha);    /* 0 = background, 1 = dim, 2 = bright, 3 and 4 = colors */
  void (*width)(void* user, float width);               /* of lines */
  void (*begin)(void* user);                            /* a new shape */
  void (*move)(void* user, float x, float y);
  void (*to)(void* user, float x, float y);             /* a line to here */
  void (*stroke)(void* user);
  void (*fill)(void* user);
  void (*text)(void* user, float x, float y, float size, int align, const char* text);  /* align: -1 = x is the left side, 0 = the middle, 1 = the right */
  float mouse_x;  /* where the mouse is in the picture */
  float mouse_y;
  int mouse_over; /* 1 = it is over the picture */
  int mouse_down; /* 1 = the button was pressed there, and is still held */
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
  float mouse_keep[8];                                  /* the same as in PATCH_mouse, while the button is held, or 0 */
} PATCH_canvas;

typedef struct PATCH_view {
  const char* name;
  float width;    /* the size it was made for. it can be drawn in any size */
  float height;
} PATCH_view;

const PATCH_view* PATCH_get_view(int index);  /* 0 if there is no such view */
void PATCH_draw_view(const PATCH* self, int index, const PATCH_canvas* gfx, float gfx_w, float gfx_h);

)";

//----------------------------------------------------------------------

// what the gfx: code can use. only the ones that are used are written

struct SMIE_GfxFunction {
  const char* name;
  const char* needs;    // another one, that must be written first, or empty
  const char* code;
};

static const SMIE_GfxFunction SMIE_GFX_FUNCTIONS[] = {
  { "gfx_theme",  "", "enum { gfx_back, gfx_dim, gfx_bright, gfx_accent, gfx_second, gfx_track };\n#define gfx_theme(which,alpha) gfx->theme(gfx->user,which,alpha)\n\n" },
  { "gfx_color",  "", "#define gfx_color(r,g,b,a) gfx->color(gfx->user,r,g,b,a)\n\n" },
  { "gfx_width",  "", "#define gfx_width(size) gfx->width(gfx->user,size)\n\n" },
  { "gfx_begin",  "", "#define gfx_begin() gfx->begin(gfx->user)\n\n" },
  { "gfx_move",   "", "#define gfx_move(x,y) gfx->move(gfx->user,x,y)\n\n" },
  { "gfx_to",     "", "#define gfx_to(x,y) gfx->to(gfx->user,x,y)\n\n" },
  { "gfx_stroke", "", "#define gfx_stroke() gfx->stroke(gfx->user)\n\n" },
  { "gfx_fill",   "", "#define gfx_fill() gfx->fill(gfx->user)\n\n" },
  { "gfx_text",   "", "#define gfx_text(x,y,size,align,string) gfx->text(gfx->user,x,y,size,align,string)\n\n" },
  { "gfx_line",   "", R"(#define gfx_line(x1,y1,x2,y2) PATCH_gfx_line(gfx,x1,y1,x2,y2)
static inline void PATCH_gfx_line(const PATCH_canvas* gfx, float x1, float y1, float x2, float y2) {
  gfx->begin(gfx->user);
  gfx->move(gfx->user,x1,y1);
  gfx->to(gfx->user,x2,y2);
  gfx->stroke(gfx->user);
}

)" },
  { "gfx_corners", "", R"(static inline void PATCH_gfx_corners(const PATCH_canvas* gfx, float x, float y, float w, float h) {
  gfx->begin(gfx->user);
  gfx->move(gfx->user,x,y);
  gfx->to(gfx->user,x + w,y);
  gfx->to(gfx->user,x + w,y + h);
  gfx->to(gfx->user,x,y + h);
  gfx->to(gfx->user,x,y);
}

)" },
  { "gfx_rect",   "gfx_corners", "#define gfx_rect(x,y,w,h) (PATCH_gfx_corners(gfx,x,y,w,h), gfx->fill(gfx->user))\n\n" },
  { "gfx_frame",  "gfx_corners", "#define gfx_frame(x,y,w,h) (PATCH_gfx_corners(gfx,x,y,w,h), gfx->stroke(gfx->user))\n\n" },
  { "gfx_round",  "", R"(/* angles are in radians. 0 is to the right, and then down */
static inline void PATCH_gfx_round(const PATCH_canvas* gfx, float x, float y, float radius, float from, float until) {
  int i;
  int steps = 4 + (int)(fabsf(until - from) * sqrtf(fabsf(radius)) * 1.5f);
  if (steps > 200) steps = 200;
  gfx->begin(gfx->user);
  for (i=0; i<=steps; i++) {
    float angle = from + (until - from) * (float)i / (float)steps;
    if (i == 0) gfx->move(gfx->user,x + cosf(angle) * radius,y + sinf(angle) * radius);
    else gfx->to(gfx->user,x + cosf(angle) * radius,y + sinf(angle) * radius);
  }
}

)" },
  { "gfx_arc",    "gfx_round", "#define gfx_arc(x,y,radius,from,until) (PATCH_gfx_round(gfx,x,y,radius,from,until), gfx->stroke(gfx->user))\n\n" },
  { "gfx_circle", "gfx_round", "#define gfx_circle(x,y,radius) (PATCH_gfx_round(gfx,x,y,radius,0.0f,6.2831853f), gfx->stroke(gfx->user))\n\n" },
  { "gfx_disc",   "gfx_round", "#define gfx_disc(x,y,radius) (PATCH_gfx_round(gfx,x,y,radius,0.0f,6.2831853f), gfx->fill(gfx->user))\n\n" },
  { "gfx_number", "", R"(#define gfx_number(x,y,size,align,value,decimals) PATCH_gfx_number(gfx,x,y,size,align,value,decimals)
static inline void PATCH_gfx_number(const PATCH_canvas* gfx, float x, float y, float size, int align, float value, int decimals) {
  char text[64];
  snprintf(text,sizeof(text),"%.*f",(decimals < 0) ? 0 : (decimals > 9) ? 9 : decimals,(double)value);
  gfx->text(gfx->user,x,y,size,align,text);
}

)" },
  { "gfx_time",   "", "#define gfx_time (gfx->time)\n\n" },
  { "gfx_curve",  "", "#define gfx_curve(x1,y1,x2,y2,x,y) gfx->curve(gfx->user,x1,y1,x2,y2,x,y)\n\n" },
  { "gfx_close",  "", "#define gfx_close() gfx->close(gfx->user)\n\n" },
  { "gfx_hole",   "", "#define gfx_hole() gfx->hole(gfx->user)\n\n" },
  { "gfx_ends",   "", "#define gfx_ends(round) gfx->ends(gfx->user,round)\n\n" },
  { "gfx_push",   "", "#define gfx_push() gfx->push(gfx->user)\n\n" },
  { "gfx_pop",    "", "#define gfx_pop() gfx->pop(gfx->user)\n\n" },
  { "gfx_shift",  "", "#define gfx_shift(x,y) gfx->shift(gfx->user,x,y)\n\n" },
  { "gfx_turn",   "", "#define gfx_turn(angle) gfx->turn(gfx->user,angle)\n\n" },
  { "gfx_scale",  "", "#define gfx_scale(x,y) gfx->scale(gfx->user,x,y)\n\n" },
  { "gfx_clip",   "", "#define gfx_clip(x,y,w,h) gfx->clip(gfx->user,x,y,w,h)\n\n" },
  { "gfx_alpha",  "", "#define gfx_alpha(amount) gfx->alpha(gfx->user,amount)\n\n" },
  { "gfx_add",    "", "#define gfx_add(on) gfx->blend(gfx->user,on)\n\n" },
  { "gfx_fade",   "", R"(#define gfx_fade(x1,y1,x2,y2) PATCH_gfx_gradient(gfx,0,x1,y1,x2,y2,0.0f,0.0f)
#define gfx_fade_round(x,y,from,until) PATCH_gfx_gradient(gfx,1,x,y,from,until,0.0f,0.0f)
#define gfx_fade_box(x,y,w,h,radius,soft) PATCH_gfx_gradient(gfx,2,x,y,w,h,radius,soft)
static inline void PATCH_gfx_gradient(const PATCH_canvas* gfx, int kind, float a, float b, float c, float d, float e, float f) {
  const float numbers[6] = { a, b, c, d, e, f };
  gfx->gradient(gfx->user,kind,numbers);
}

)" },
  { "gfx_text_width", "", "#define gfx_text_width(size,string) gfx->text_width(gfx->user,size,string)\n\n" },
  { "gfx_picture", "", R"(#define gfx_picture(which,x,y,w,h) PATCH_gfx_picture(gfx,which,0.0f,0.0f,0.0f,0.0f,x,y,w,h,0)
#define gfx_picture_part(which,part_x,part_y,part_w,part_h,x,y,w,h) PATCH_gfx_picture(gfx,which,part_x,part_y,part_w,part_h,x,y,w,h,0)
#define gfx_picture_colored(which,x,y,w,h) PATCH_gfx_picture(gfx,which,0.0f,0.0f,0.0f,0.0f,x,y,w,h,1)
#define gfx_picture_frame(which,frame,frames,x,y,w,h) PATCH_gfx_picture_frame(gfx,which,frame,frames,x,y,w,h)
#define gfx_picture_w(which) PATCH_gfx_picture_size(gfx,which,0)
#define gfx_picture_h(which) PATCH_gfx_picture_size(gfx,which,1)
static inline void PATCH_gfx_picture(const PATCH_canvas* gfx, int which, float part_x, float part_y, float part_w, float part_h, float x, float y, float w, float h, int colored) {
  const float part[4] = { part_x, part_y, part_w, part_h };
  const float place[4] = { x, y, w, h };
  gfx->picture(gfx->user,which,part,place,colored);
}
static inline float PATCH_gfx_picture_size(const PATCH_canvas* gfx, int which, int down) {
  float w = 0.0f, h = 0.0f;
  gfx->picture_size(gfx->user,which,&w,&h);
  return down ? h : w;
}
/* the frames are below each other, or beside each other if the picture is wider than it is high */
static inline void PATCH_gfx_picture_frame(const PATCH_canvas* gfx, int which, int frame, int frames, float x, float y, float w, float h) {
  float all_w = 0.0f, all_h = 0.0f;
  gfx->picture_size(gfx->user,which,&all_w,&all_h);
  if ((all_w < 1.0f) || (frames < 1)) return;
  frame = (frame < 0) ? 0 : (frame >= frames) ? frames - 1 : frame;
  if (all_h >= all_w) PATCH_gfx_picture(gfx,which,0.0f,all_h / (float)frames * (float)frame,all_w,all_h / (float)frames,x,y,w,h,0);
  else PATCH_gfx_picture(gfx,which,all_w / (float)frames * (float)frame,0.0f,all_w / (float)frames,all_h,x,y,w,h,0);
}

)" },
  { "gfx_pixels", "", R"(#define gfx_pixels(list,across,down,x,y,w,h,smooth) PATCH_gfx_pixels(gfx,list,across,down,x,y,w,h,smooth)
static inline void PATCH_gfx_pixels(const PATCH_canvas* gfx, const unsigned int* list, int across, int down, float x, float y, float w, float h, int smooth) {
  const float place[4] = { x, y, w, h };
  gfx->pixels(gfx->user,list,across,down,place,smooth);
}

)" },
  { "gfx_pixel",  "", R"(/* one pixel for gfx_pixels. from 0 to 1 */
static inline unsigned int gfx_pixel(float r, float g, float b, float a) {
  const float parts[4] = { r, g, b, a };
  unsigned int result = 0;
  int i;
  for (i=0; i<4; i++) result |= (unsigned int)((parts[i] > 0.0f) ? ((parts[i] < 1.0f) ? parts[i] * 255.0f + 0.5f : 255.0f) : 0.0f) << (i * 8);
  return result;
}

)" }
};

// the names that belong to another one in the list

static inline const char* SMIE_GetGfxFamily(const std::string& AName) {
  if ((AName == "gfx_fade_round") || (AName == "gfx_fade_box")) return "gfx_fade";
  if (AName.compare(0,12,"gfx_picture_") == 0) return "gfx_picture";
  return "";
}

//----------------------------------------------------------------------
#endif
