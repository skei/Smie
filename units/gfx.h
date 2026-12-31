// gfx: more to draw with. write "uses gfx" in a module, and use these in gfx: together with gfx_line, gfx_rect and the others.
//
//   shapes:     gfx_box(x,y,w,h,radius)                  a box with round corners
//               gfx_box_frame(x,y,w,h,radius)            only the edge
//               gfx_oval(x,y,w,h)                        inside of the box x,y,w,h
//               gfx_pie(x,y,radius,from,until)           a piece of a disc. angles as in gfx_arc
//               gfx_ring(x,y,outside,inside)             a disc with a hole
//               gfx_polygon(x,y,radius,sides,angle)      3 is a triangle. angle turns it
//               gfx_star(x,y,outside,inside,points,angle)
//               gfx_triangle(x1,y1,x2,y2,x3,y3)
//               gfx_arrow(x1,y1,x2,y2,size)              a line with a point at x2,y2
//               gfx_dashes(x1,y1,x2,y2,dash,space)
//               gfx_cable(x1,y1,x2,y2,hang)              hangs down between two places
//               gfx_grid(x,y,w,h,across,down)            the lines between so many squares
//
//   numbers:    gfx_wave(list,count,x,y,w,h,low,high)    a line through a list of floats. low is at the bottom, and high at the top
//               gfx_wave_fill(list,count,x,y,w,h,low,high)  filled, from 0 or the nearest edge
//               gfx_bars(list,count,x,y,w,h,low,high)    a bar for each
//               gfx_ring_wave(list,count,first,x,y,radius,much)   around a circle. first: where the oldest is, in a list that goes round
//               gfx_scroll(list,count,first,x,y,w,h,low,high)     as gfx_wave, for a list that goes round
//
//   light:      gfx_glow(x,y,radius)                     a soft light, in the last color
//               gfx_shadow(x,y,w,h,radius,soft)          behind a box. draw it before the box
//               gfx_shine(x,y,w,h,radius)                makes a box look round
//               gfx_line_glow(x1,y1,x2,y2,size)          a line that shines
//
//   colors:     gfx_hue(hue,strong,light,alpha)          hue: 0 = red, 0.33 = green, 0.67 = blue, 1 = red again
//               gfx_hex(0xff8000,alpha)
//               gfx_heat(amount,alpha)                   0 = black, then blue, red, yellow, 1 = white
//               gfx_hue_pixel(hue,strong,light), gfx_heat_pixel(amount)     the same, for gfx_pixels
//
//   things:     gfx_knob(x,y,radius,amount)              amount is 0 to 1
//               gfx_slider(x,y,w,h,amount)               the long way, so it can be up or across
//               gfx_meter(x,y,w,h,amount,parts)          lamps. green, yellow and red
//               gfx_lamp(x,y,radius,amount)              in the last color
//               gfx_button(x,y,w,h,"text",is_on)
//               gfx_label(x,y,w,h,"text")                in the middle of the box, and as large as there is room for
//               gfx_keys(x,y,w,h,first,octaves,list)     a keyboard. list: 128 floats, how much each key is lit, or 0
//
//   depth:      gfx_view view = gfx_look(x,y,size,turn,tip);      the middle on the screen, how large 1 is, and how it is turned. tip above 0: seen from above
//               gfx_line_3d(&view,x1,y1,z1,x2,y2,z2)     a line in the room. y is up
//               gfx_point_3d(&view,x,y,z)                gives a gfx_place, with x, y and size (1 in the middle, less far away)
//
//   math:       gfx_mix(a,b,amount), gfx_limit(x,low,high), gfx_ease(x), gfx_map(x,low,high,to_low,to_high),
//               gfx_random(number)                       0 to 1. the same each time for the same number
//               gfx_noise(x)                             0 to 1. smooth, and never the same again. for things that drift
//               gfx_inside(mouse_x,mouse_y,x,y,w,h)      1 if it is inside. can be used in mouse: too
//
// they are ordinary functions, and "gfx" in a module is what they draw on. to make your own, in a unit or in include:, let the
// first argument be called gfx, and then gfx_line and the others work there too:
//
//   static inline void two_lines(const gfx_canvas* gfx, float x) { gfx_line(x,0,x,10); gfx_line(x + 5,0,x + 5,10); }
//   and in gfx:    two_lines(gfx,20.0f);

//---------- math

static inline float gfx_mix(float a, float b, float amount) { return a + (b - a) * amount; }
static inline float gfx_limit(float x, float low, float high) { return (x > low) ? ((x < high) ? x : high) : low; }
static inline float gfx_ease(float x) { x = gfx_limit(x,0.0f,1.0f); return x * x * (3.0f - 2.0f * x); }
static inline int   gfx_inside(float px, float py, float x, float y, float w, float h) { return (px >= x) && (py >= y) && (px < x + w) && (py < y + h); }

static inline float gfx_map(float x, float low, float high, float to_low, float to_high) {
  return (high == low) ? to_low : to_low + (x - low) / (high - low) * (to_high - to_low);
}

static inline float gfx_random(int number) {
  unsigned int n = (unsigned int)number * 0x9e3779b1u;
  n = (n ^ (n >> 15)) * 0x85ebca77u;
  n = (n ^ (n >> 13)) * 0xc2b2ae3du;
  return (float)((n ^ (n >> 16)) >> 8) / 16777216.0f;
}

static inline float gfx_noise(float x) {
  float whole = floorf(x);
  int i = (int)gfx_limit(whole,-1e9f,1e9f);
  return gfx_mix(gfx_random(i),gfx_random(i + 1),gfx_ease(x - whole));
}

// where a number is between low and high, as 0 to 1. something that isn't a number is 0

static inline float gfx_part(float x, float low, float high) { return (high == low) ? 0.0f : gfx_limit((x - low) / (high - low),0.0f,1.0f); }

//---------- shapes

#define gfx_box(x,y,w,h,radius)                       gfx_draw_box(gfx,x,y,w,h,radius,0)
#define gfx_box_frame(x,y,w,h,radius)                 gfx_draw_box(gfx,x,y,w,h,radius,1)
#define gfx_oval(x,y,w,h)                             gfx_draw_oval(gfx,x,y,w,h)
#define gfx_pie(x,y,radius,from,until)                gfx_draw_pie(gfx,x,y,radius,from,until)
#define gfx_ring(x,y,outside,inside)                  gfx_draw_ring(gfx,x,y,outside,inside)
#define gfx_polygon(x,y,radius,sides,angle)           gfx_draw_star(gfx,x,y,radius,radius,sides,angle)
#define gfx_star(x,y,outside,inside,points,angle)     gfx_draw_star(gfx,x,y,outside,inside,(points) * 2,angle)
#define gfx_triangle(x1,y1,x2,y2,x3,y3)               gfx_draw_triangle(gfx,x1,y1,x2,y2,x3,y3)
#define gfx_arrow(x1,y1,x2,y2,size)                   gfx_draw_arrow(gfx,x1,y1,x2,y2,size)
#define gfx_dashes(x1,y1,x2,y2,dash,space)            gfx_draw_dashes(gfx,x1,y1,x2,y2,dash,space)
#define gfx_cable(x1,y1,x2,y2,hang)                   gfx_draw_cable(gfx,x1,y1,x2,y2,hang)
#define gfx_grid(x,y,w,h,across,down)                 gfx_draw_grid(gfx,x,y,w,h,across,down)

// the shape of a box with round corners. it isn't filled yet

static inline void gfx_box_shape(const gfx_canvas* gfx, float x, float y, float w, float h, float radius) {
  float r = gfx_limit(radius,0.0f,((w < h) ? w : h) * 0.5f);
  float c = r * 0.4477f;            // so far from the corner a curve is pulled, to be a quarter of a circle
  gfx_begin();
  gfx_move(x + r,y);
  gfx_to(x + w - r,y);
  gfx_curve(x + w - c,y,x + w,y + c,x + w,y + r);
  gfx_to(x + w,y + h - r);
  gfx_curve(x + w,y + h - c,x + w - c,y + h,x + w - r,y + h);
  gfx_to(x + r,y + h);
  gfx_curve(x + c,y + h,x,y + h - c,x,y + h - r);
  gfx_to(x,y + r);
  gfx_curve(x,y + c,x + c,y,x + r,y);
  gfx_close();
}

static inline void gfx_draw_box(const gfx_canvas* gfx, float x, float y, float w, float h, float radius, int is_frame) {
  if (!(w > 0.0f) || !(h > 0.0f)) return;
  gfx_box_shape(gfx,x,y,w,h,radius);
  if (is_frame) gfx_stroke();
  else gfx_fill();
}

static inline void gfx_draw_oval(const gfx_canvas* gfx, float x, float y, float w, float h) {
  float cx = x + w * 0.5f, cy = y + h * 0.5f, a = w * 0.2761f, b = h * 0.2761f;
  gfx_begin();
  gfx_move(cx,y);
  gfx_curve(cx + a,y,x + w,cy - b,x + w,cy);
  gfx_curve(x + w,cy + b,cx + a,y + h,cx,y + h);
  gfx_curve(cx - a,y + h,x,cy + b,x,cy);
  gfx_curve(x,cy - b,cx - a,y,cx,y);
  gfx_fill();
}

// a part of a circle, as points in a shape that is already begun

static inline void gfx_around(const gfx_canvas* gfx, float x, float y, float radius, float from, float until) {
  int steps = 6 + (int)gfx_limit(fabsf(until - from) * sqrtf(fabsf(radius)) * 2.5f,0.0f,200.0f);
  for (int i=0; i<=steps; i++) {
    float angle = gfx_mix(from,until,(float)i / (float)steps);
    gfx_to(x + cosf(angle) * radius,y + sinf(angle) * radius);
  }
}

static inline void gfx_draw_pie(const gfx_canvas* gfx, float x, float y, float radius, float from, float until) {
  gfx_begin();
  gfx_move(x,y);
  gfx_around(gfx,x,y,radius,from,until);
  gfx_close();
  gfx_fill();
}

static inline void gfx_draw_ring(const gfx_canvas* gfx, float x, float y, float outside, float inside) {
  gfx_begin();
  gfx_move(x + outside,y);
  gfx_around(gfx,x,y,outside,0.0f,6.2831853f);
  gfx_close();
  gfx_move(x + inside,y);
  gfx_around(gfx,x,y,inside,0.0f,6.2831853f);
  gfx_close();
  gfx_hole();
  gfx_fill();
}

// every second corner is at the other radius

static inline void gfx_draw_star(const gfx_canvas* gfx, float x, float y, float outside, float inside, int corners, float angle) {
  if (corners < 3) return;
  if (corners > 500) corners = 500;
  gfx_begin();
  for (int i=0; i<corners; i++) {
    float a = angle - 1.5707963f + 6.2831853f * (float)i / (float)corners;
    float r = (i & 1) ? inside : outside;
    gfx_to(x + cosf(a) * r,y + sinf(a) * r);
  }
  gfx_close();
  gfx_fill();
}

static inline void gfx_draw_triangle(const gfx_canvas* gfx, float x1, float y1, float x2, float y2, float x3, float y3) {
  gfx_begin();
  gfx_move(x1,y1);
  gfx_to(x2,y2);
  gfx_to(x3,y3);
  gfx_close();
  gfx_fill();
}

static inline void gfx_draw_arrow(const gfx_canvas* gfx, float x1, float y1, float x2, float y2, float size) {
  float length = hypotf(x2 - x1,y2 - y1);
  if (!(length > 0.0f)) return;
  float dx = (x2 - x1) / length * size, dy = (y2 - y1) / length * size;
  if (length > size) gfx_line(x1,y1,x2 - dx * 0.9f,y2 - dy * 0.9f);
  gfx_draw_triangle(gfx,x2,y2,x2 - dx - dy * 0.5f,y2 - dy + dx * 0.5f,x2 - dx + dy * 0.5f,y2 - dy - dx * 0.5f);
}

static inline void gfx_draw_dashes(const gfx_canvas* gfx, float x1, float y1, float x2, float y2, float dash, float space) {
  float length = hypotf(x2 - x1,y2 - y1), step = dash + space;
  if (!(length > 0.0f) || !(dash > 0.0f) || !(space >= 0.0f)) return;
  if (length / step > 1000.0f) { gfx_line(x1,y1,x2,y2); return; }
  gfx_begin();
  for (float at=0.0f; at<length; at+=step) {
    float a = at / length, b = gfx_limit((at + dash) / length,0.0f,1.0f);
    gfx_move(gfx_mix(x1,x2,a),gfx_mix(y1,y2,a));
    gfx_to(gfx_mix(x1,x2,b),gfx_mix(y1,y2,b));
  }
  gfx_stroke();
}

static inline void gfx_draw_cable(const gfx_canvas* gfx, float x1, float y1, float x2, float y2, float hang) {
  gfx_begin();
  gfx_move(x1,y1);
  gfx_curve(gfx_mix(x1,x2,0.2f),y1 + hang * 1.33f,gfx_mix(x1,x2,0.8f),y2 + hang * 1.33f,x2,y2);
  gfx_stroke();
}

static inline void gfx_draw_grid(const gfx_canvas* gfx, float x, float y, float w, float h, int across, int down) {
  if ((across > 1000) || (down > 1000)) return;
  gfx_begin();
  for (int i=1; i<across; i++) { gfx_move(x + w * (float)i / (float)across,y); gfx_to(x + w * (float)i / (float)across,y + h); }
  for (int i=1; i<down; i++) { gfx_move(x,y + h * (float)i / (float)down); gfx_to(x + w,y + h * (float)i / (float)down); }
  gfx_stroke();
}

//---------- lists of numbers

#define gfx_wave(list,count,x,y,w,h,low,high)               gfx_draw_wave(gfx,list,count,0,x,y,w,h,low,high,0)
#define gfx_wave_fill(list,count,x,y,w,h,low,high)          gfx_draw_wave(gfx,list,count,0,x,y,w,h,low,high,1)
#define gfx_scroll(list,count,first,x,y,w,h,low,high)       gfx_draw_wave(gfx,list,count,first,x,y,w,h,low,high,0)
#define gfx_bars(list,count,x,y,w,h,low,high)               gfx_draw_bars(gfx,list,count,x,y,w,h,low,high)
#define gfx_ring_wave(list,count,first,x,y,radius,much)     gfx_draw_ring_wave(gfx,list,count,first,x,y,radius,much)

static inline void gfx_draw_wave(const gfx_canvas* gfx, const float* list, int count, int first, float x, float y, float w, float h, float low, float high, int is_filled) {
  if (count < 2) return;
  first = (first % count + count) % count;
  float zero = y + h * (1.0f - gfx_part(0.0f,low,high));
  gfx_begin();
  if (is_filled) gfx_move(x,zero);
  int points = (count > 2000) ? 2000 : count;               // more than that can't be seen
  for (int i=0; i<points; i++) {
    int at = (int)((float)i * (float)(count - 1) / (float)(points - 1) + 0.5f);
    gfx_to(x + w * (float)i / (float)(points - 1),y + h * (1.0f - gfx_part(list[(at + first) % count],low,high)));
  }
  if (is_filled) gfx_to(x + w,zero);
  if (is_filled) gfx_close();
  if (is_filled) gfx_fill();
  else gfx_stroke();
}

static inline void gfx_draw_bars(const gfx_canvas* gfx, const float* list, int count, float x, float y, float w, float h, float low, float high) {
  if (count < 1) return;
  if (count > 2000) count = 2000;
  float zero = 1.0f - gfx_part(0.0f,low,high), step = w / (float)count, space = (step > 4.0f) ? 1.0f : 0.0f;
  for (int i=0; i<count; i++) {
    float top = 1.0f - gfx_part(list[i],low,high);
    float a = (top < zero) ? top : zero, b = (top < zero) ? zero : top;
    if (b > a) gfx_rect(x + step * (float)i + space * 0.5f,y + h * a,step - space,h * (b - a));
  }
}

static inline void gfx_draw_ring_wave(const gfx_canvas* gfx, const float* list, int count, int first, float x, float y, float radius, float much) {
  if (count < 3) return;
  first = (first % count + count) % count;
  gfx_begin();
  for (int i=0; i<count; i++) {
    float angle = 6.2831853f * (float)i / (float)count - 1.5707963f;
    float value = list[(i + first) % count];
    float fade = gfx_limit((float)(count - i) / ((float)count * 0.1f),0.0f,1.0f);     // the end meets the beginning
    value = gfx_mix(list[first],value,fade);
    float r = radius + (isfinite(value) ? gfx_limit(value,-10.0f,10.0f) : 0.0f) * much;
    gfx_to(x + cosf(angle) * r,y + sinf(angle) * r);
  }
  gfx_close();
  gfx_stroke();
}

//---------- colors

#define gfx_hue(hue,strong,light,alpha)   gfx_set_hue(gfx,hue,strong,light,alpha)
#define gfx_heat(amount,alpha)            gfx_set_heat(gfx,amount,alpha)
#define gfx_hex(number,alpha)             gfx_color((float)(((number) >> 16) & 255) / 255.0f,(float)(((number) >> 8) & 255) / 255.0f,(float)((number) & 255) / 255.0f,alpha)

// which: 0 = red, 1 = green, 2 = blue

static inline float gfx_hue_part(float hue, float strong, float light, int which) {
  float at = (hue - floorf(hue)) * 6.0f + ((which == 0) ? 0.0f : (which == 1) ? 4.0f : 2.0f);
  if (at >= 6.0f) at -= 6.0f;
  return light * (1.0f - strong * (1.0f - gfx_limit(fabsf(at - 3.0f) - 1.0f,0.0f,1.0f)));
}

static inline float gfx_heat_part(float amount, int which) {
  static const float table[6][3] = { { 0.0f, 0.0f, 0.0f }, { 0.1f, 0.05f, 0.45f }, { 0.6f, 0.05f, 0.5f }, { 0.95f, 0.3f, 0.15f }, { 1.0f, 0.8f, 0.2f }, { 1.0f, 1.0f, 1.0f } };
  float at = gfx_limit(amount,0.0f,1.0f) * 5.0f;
  int i = (at >= 4.0f) ? 4 : (int)at;
  return gfx_mix(table[i][which],table[i + 1][which],at - (float)i);
}

static inline void gfx_set_hue(const gfx_canvas* gfx, float hue, float strong, float light, float alpha) {
  gfx_color(gfx_hue_part(hue,strong,light,0),gfx_hue_part(hue,strong,light,1),gfx_hue_part(hue,strong,light,2),alpha);
}

static inline void gfx_set_heat(const gfx_canvas* gfx, float amount, float alpha) {
  gfx_color(gfx_heat_part(amount,0),gfx_heat_part(amount,1),gfx_heat_part(amount,2),alpha);
}

static inline unsigned int gfx_hue_pixel(float hue, float strong, float light) {
  return gfx_pixel(gfx_hue_part(hue,strong,light,0),gfx_hue_part(hue,strong,light,1),gfx_hue_part(hue,strong,light,2),1.0f);
}

static inline unsigned int gfx_heat_pixel(float amount) {
  return gfx_pixel(gfx_heat_part(amount,0),gfx_heat_part(amount,1),gfx_heat_part(amount,2),1.0f);
}

//---------- light. these use other colors than the last one, and it isn't the same afterwards. in a gfx_push and gfx_pop it is

#define gfx_glow(x,y,radius)                 gfx_draw_glow(gfx,x,y,radius)
#define gfx_shadow(x,y,w,h,radius,soft)      gfx_draw_shadow(gfx,x,y,w,h,radius,soft)
#define gfx_shine(x,y,w,h,radius)            gfx_draw_shine(gfx,x,y,w,h,radius)
#define gfx_line_glow(x1,y1,x2,y2,size)      gfx_draw_line_glow(gfx,x1,y1,x2,y2,size)

static inline void gfx_draw_glow(const gfx_canvas* gfx, float x, float y, float radius) {
  gfx_push();
  gfx_add(1);
  gfx_color(0,0,0,0);
  gfx_fade_round(x,y,radius * 0.1f,radius);
  gfx_disc(x,y,radius);
  gfx_pop();
}

static inline void gfx_draw_shadow(const gfx_canvas* gfx, float x, float y, float w, float h, float radius, float soft) {
  gfx_push();
  gfx_color(0,0,0,0.5f);
  gfx_color(0,0,0,0);
  gfx_fade_box(x,y + soft * 0.3f,w,h,radius,soft);
  gfx_rect(x - soft,y - soft,w + soft * 2.0f,h + soft * 2.5f);
  gfx_pop();
}

static inline void gfx_draw_shine(const gfx_canvas* gfx, float x, float y, float w, float h, float radius) {
  gfx_push();
  gfx_color(1,1,1,0.15f);
  gfx_color(0,0,0,0.25f);
  gfx_fade(x,y,x,y + h);
  gfx_box(x,y,w,h,radius);
  gfx_pop();
}

static inline void gfx_draw_line_glow(const gfx_canvas* gfx, float x1, float y1, float x2, float y2, float size) {
  gfx_push();
  gfx_ends(1);
  gfx_add(1);
  gfx_alpha(0.15f);
  for (int i=0; i<4; i++) { gfx_width(size * (float)(i + 1) * 0.5f); gfx_line(x1,y1,x2,y2); }
  gfx_pop();
  gfx_line(x1,y1,x2,y2);
}

//---------- things

#define gfx_knob(x,y,radius,amount)                gfx_draw_knob(gfx,x,y,radius,amount)
#define gfx_slider(x,y,w,h,amount)                 gfx_draw_slider(gfx,x,y,w,h,amount)
#define gfx_meter(x,y,w,h,amount,parts)            gfx_draw_meter(gfx,x,y,w,h,amount,parts)
#define gfx_lamp(x,y,radius,amount)                gfx_draw_lamp(gfx,x,y,radius,amount)
#define gfx_button(x,y,w,h,string,is_on)           gfx_draw_button(gfx,x,y,w,h,string,is_on)
#define gfx_label(x,y,w,h,string)                  gfx_draw_label(gfx,x,y,w,h,string)
#define gfx_keys(x,y,w,h,first,octaves,list)       gfx_draw_keys(gfx,x,y,w,h,first,octaves,list)

static inline void gfx_draw_knob(const gfx_canvas* gfx, float x, float y, float radius, float amount) {
  float from = 2.3561945f, until = from + 4.712389f * gfx_limit(amount,0.0f,1.0f);      // 0 is down to the left
  gfx_push();
  gfx_ends(1);
  gfx_width(radius * 0.14f);
  gfx_theme(gfx_dim,0.25f);
  gfx_arc(x,y,radius * 0.9f,from,from + 4.712389f);
  gfx_theme(gfx_accent,1.0f);
  gfx_arc(x,y,radius * 0.9f,from,until);
  gfx_color(0,0,0,0.4f);
  gfx_color(0,0,0,0);
  gfx_fade_round(x,y + radius * 0.1f,radius * 0.6f,radius * 0.85f);
  gfx_disc(x,y + radius * 0.1f,radius * 0.85f);
  gfx_color(0.36f,0.38f,0.43f,1);
  gfx_color(0.17f,0.18f,0.21f,1);
  gfx_fade(x,y - radius * 0.7f,x,y + radius * 0.7f);
  gfx_disc(x,y,radius * 0.7f);
  gfx_theme(gfx_bright,1.0f);
  gfx_width(radius * 0.1f);
  gfx_line(x + cosf(until) * radius * 0.3f,y + sinf(until) * radius * 0.3f,x + cosf(until) * radius * 0.55f,y + sinf(until) * radius * 0.55f);
  gfx_pop();
}

static inline void gfx_draw_slider(const gfx_canvas* gfx, float x, float y, float w, float h, float amount) {
  int is_up = (h > w);
  float thick = is_up ? w : h, length = is_up ? h : w;
  float at = thick * 0.5f + (length - thick) * gfx_limit(is_up ? 1.0f - amount : amount,0.0f,1.0f);
  float cx = is_up ? x + w * 0.5f : x + at, cy = is_up ? y + at : y + h * 0.5f;
  gfx_push();
  gfx_ends(1);
  gfx_width(thick * 0.25f);
  gfx_theme(gfx_dim,0.25f);
  if (is_up) gfx_line(cx,y + thick * 0.5f,cx,y + h - thick * 0.5f);
  else gfx_line(x + thick * 0.5f,cy,x + w - thick * 0.5f,cy);
  gfx_theme(gfx_accent,1.0f);
  if (is_up) gfx_line(cx,cy,cx,y + h - thick * 0.5f);
  else gfx_line(x + thick * 0.5f,cy,cx,cy);
  gfx_theme(gfx_bright,1.0f);
  gfx_disc(cx,cy,thick * 0.4f);
  gfx_pop();
}

static inline void gfx_draw_meter(const gfx_canvas* gfx, float x, float y, float w, float h, float amount, int parts) {
  int is_up = (h > w);
  if (parts < 1) return;
  if (parts > 200) parts = 200;
  float step = (is_up ? h : w) / (float)parts, space = (step > 3.0f) ? 1.0f : 0.0f;
  gfx_push();
  for (int i=0; i<parts; i++) {
    float at = ((float)i + 0.5f) / (float)parts;
    float lit = (amount > at) ? 1.0f : 0.15f;
    if (at > 0.9f) gfx_color(0.95f,0.25f,0.2f,lit);
    else if (at > 0.7f) gfx_color(0.95f,0.8f,0.25f,lit);
    else gfx_color(0.3f,0.85f,0.4f,lit);
    if (is_up) gfx_rect(x,y + h - step * (float)(i + 1) + space * 0.5f,w,step - space);
    else gfx_rect(x + step * (float)i + space * 0.5f,y,step - space,h);
  }
  gfx_pop();
}

static inline void gfx_draw_lamp(const gfx_canvas* gfx, float x, float y, float radius, float amount) {
  amount = gfx_limit(amount,0.0f,1.0f);
  gfx_push();
  gfx_alpha(0.2f + 0.8f * amount);
  gfx_disc(x,y,radius);
  gfx_alpha(amount * 0.6f);
  gfx_glow(x,y,radius * 3.0f);
  gfx_pop();
}

static inline void gfx_draw_label(const gfx_canvas* gfx, float x, float y, float w, float h, const char* string) {
  float size = h * 0.8f, width = gfx_text_width(size,string);
  if (width > w) size *= w / width;
  if (size >= 1.0f) gfx_text(x + w * 0.5f,y + h * 0.5f + size * 0.35f,size,0,string);
}

static inline void gfx_draw_button(const gfx_canvas* gfx, float x, float y, float w, float h, const char* string, int is_on) {
  gfx_push();
  gfx_theme(is_on ? gfx_accent : gfx_dim,is_on ? 1.0f : 0.3f);
  gfx_box(x,y,w,h,h * 0.2f);
  gfx_shine(x,y,w,h,h * 0.2f);
  gfx_theme(is_on ? gfx_back : gfx_bright,1.0f);
  gfx_draw_label(gfx,x + h * 0.2f,y + h * 0.15f,w - h * 0.4f,h * 0.7f,string);
  gfx_pop();
}

static inline void gfx_draw_keys(const gfx_canvas* gfx, float x, float y, float w, float h, int first, int octaves, const float* list) {
  static const int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
  static const int black[5] = { 1, 3, 6, 8, 10 };
  static const float place[5] = { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };         // how many white keys there are to the left
  if ((octaves < 1) || (octaves > 11)) return;
  float step = w / (float)(octaves * 7);
  gfx_push();
  for (int part=0; part<2; part++) {
    for (int i=0; i<octaves*(part ? 5 : 7); i++) {
      int octave = part ? i / 5 : i / 7;
      int key = first + octave * 12 + (part ? black[i % 5] : white[i % 7]);
      float left = part ? x + step * ((float)(octave * 7) + place[i % 5] - 0.32f) : x + step * (float)i;
      float width = part ? step * 0.64f : step - ((step > 3.0f) ? 1.0f : 0.0f), height = part ? h * 0.62f : h;
      if (part) gfx_color(0.1f,0.1f,0.12f,1);
      else gfx_color(0.88f,0.88f,0.86f,1);
      gfx_box(left,y,width,height,step * 0.1f);
      float lit = (list && (key >= 0) && (key < 128)) ? gfx_limit(list[key],0.0f,1.0f) : 0.0f;
      if (!(lit > 0.0f)) continue;
      gfx_theme(gfx_accent,lit);
      gfx_box(left,y,width,height,step * 0.1f);
    }
  }
  gfx_pop();
}

//---------- depth

typedef struct { float x, y, size; } gfx_place;
typedef struct { float x, y, size, turn_sin, turn_cos, tip_sin, tip_cos; } gfx_view;

#define gfx_line_3d(view,x1,y1,z1,x2,y2,z2) gfx_draw_line_3d(gfx,view,x1,y1,z1,x2,y2,z2)

static inline gfx_view gfx_look(float x, float y, float size, float turn, float tip) {
  gfx_view view = { x, y, size, sinf(turn), cosf(turn), sinf(tip), cosf(tip) };
  return view;
}

// it is seen from 4 away. what is behind us, or too close, has the size 0

static inline gfx_place gfx_point_3d(const gfx_view* view, float x, float y, float z) {
  float a = x * view->turn_cos + z * view->turn_sin;
  float b = z * view->turn_cos - x * view->turn_sin;
  float c = y * view->tip_cos + b * view->tip_sin;
  float away = 4.0f + b * view->tip_cos - y * view->tip_sin;
  gfx_place place = { view->x, view->y, 0.0f };
  if (!(away > 0.1f)) return place;
  place.size = 4.0f / away;
  place.x += a * place.size * view->size;
  place.y -= c * place.size * view->size;
  return place;
}

static inline void gfx_draw_line_3d(const gfx_canvas* gfx, const gfx_view* view, float x1, float y1, float z1, float x2, float y2, float z2) {
  gfx_place a = gfx_point_3d(view,x1,y1,z1), b = gfx_point_3d(view,x2,y2,z2);
  if ((a.size > 0.0f) && (b.size > 0.0f)) gfx_line(a.x,a.y,b.x,b.y);
}
