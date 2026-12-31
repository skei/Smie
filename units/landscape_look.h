// landscape_look: shows a landscape, seen from the front and a little from above. write "uses gfx landscape landscape_look" in a module.
//
//   landscape_draw(gfx,see,&something,w,h)            see is a function: float see(const void* something, float x, float y, float* rgb).
//                                                     it returns how high the ground is at x,y (0 to 1), -1 to 1, and puts the color in rgb
//   landscape_screen_y(y,height,h)                    where a place on the ground is, in the picture. the x is x * w
//   landscape_loop(...)                               the loop on the ground. see picture_land
//   landscape_loop_path(gfx,&s.path,...)              the same, with a path on a wire instead of the loop, if there is one. see landscape
//   landscape_mouse(&x,&y,&size,mouse_keep,mouse_x / gfx_w,mouse_y / gfx_h,mouse_move_x / gfx_w,mouse_move_y / gfx_h,mouse_wheel,mouse_shift,mouse_begin,mouse_down)
//                                                     in mouse: drag the loop, drag its edge, and the wheel

enum { landscape_wide = 240, landscape_high = 130 };

typedef float (*landscape_see)(const void* user, float x, float y, float* rgb);

static inline float landscape_screen_y(float y, float height, float h) { return h * (0.26f + 0.64f * y - 0.17f * height); }

static inline void landscape_draw(const gfx_canvas* gfx, landscape_see see, const void* user, float w, float h) {
  unsigned int pixels[landscape_wide * landscape_high];
  const float high = (float)landscape_high;
  for (int x=0; x<landscape_wide; x++) {                     // from the front to the back, and only what sticks up behind the rest
    const float at = ((float)x + 0.5f) / (float)landscape_wide;
    int top = landscape_high;
    float before = 0.0f;
    for (int i=0; (i<=110) && (top > 0); i++) {
      const float y = 1.06f - 1.06f * (float)i / 110.0f;
      float rgb[3];
      const float height = see(user,at,y,rgb);
      int up = (int)landscape_screen_y(y,height,high);
      if (up < 0) up = 0;
      const float slope = (i > 0) ? (height - before) * 3.0f : 0.0f;      // light comes from behind
      before = height;
      if (up >= top) continue;
      float light = (i > 0) ? (0.8f + 0.25f * height + slope) * (0.4f + 0.6f * y) : 0.3f;      // the first one is the edge, where the ground is cut
      light = (light < 0.05f) ? 0.05f : (light > 1.3f) ? 1.3f : light;
      const unsigned int pixel = gfx_pixel(fminf(rgb[0] * light,1.0f),fminf(rgb[1] * light,1.0f),fminf(rgb[2] * light,1.0f),1.0f);
      while (top > up) pixels[--top * landscape_wide + x] = pixel;
    }
    while (top > 0) pixels[--top * landscape_wide + x] = gfx_pixel(0,0,0,0);
  }
  gfx_pixels(pixels,landscape_wide,landscape_high,0,0,w,h,1);
}

// the loop on the ground, and a dot in the middle of it

static inline void landscape_loop_path(const gfx_canvas* gfx, const landscape_path* path, landscape_see see, const void* user, float mx, float my, float radius, float loops, float narrow, float turn, int is_hot, float w, float h) {
  const float c = cosf(6.2831853f * turn), d = sinf(6.2831853f * turn);
  float rgb[3];
  for (int pass=0; pass<2; pass++) {
    float before_x = 0.0f, before_y = 0.0f;
    gfx_begin();
    for (int i=0; i<=160; i++) {
      float dx, dy;
      landscape_place(path,(float)i / 160.0f,loops,narrow,c,d,&dx,&dy);
      const float px = landscape_part(mx + dx * radius), py = landscape_part(my + dy * radius);
      const float up = landscape_screen_y(py,see(user,px,py,rgb),h);
      if ((i == 0) || (fabsf(px - before_x) > 0.5f) || (fabsf(py - before_y) > 0.5f)) gfx_move(px * w,up); else gfx_to(px * w,up);
      before_x = px;
      before_y = py;
    }
    if (pass) gfx_theme(gfx_bright,1.0f); else gfx_theme(gfx_back,0.55f);
    gfx_width(pass ? (is_hot ? 2.5f : 2.0f) : 6.0f);
    gfx_stroke();
  }
  const float cx = landscape_part(mx), cy = landscape_part(my);
  gfx_theme(gfx_bright,is_hot ? 1.0f : 0.6f);
  gfx_disc(cx * w,landscape_screen_y(cy,see(user,cx,cy,rgb),h),3);
}

static inline void landscape_loop(const gfx_canvas* gfx, landscape_see see, const void* user, float mx, float my, float radius, float loops, float narrow, float turn, int is_hot, float w, float h) {
  landscape_loop_path(gfx,0,see,user,mx,my,radius,loops,narrow,turn,is_hot,w,h);
}

// keep[0]: 1 = the place, 2 = the size. the others are where they would be without any limits

static inline void landscape_mouse(float* x, float* y, float* size, float* keep, float at_x, float at_y, float move_x, float move_y, float wheel, int is_shift, int is_begin, int is_down) {
  const float slow = is_shift ? 0.2f : 1.0f;
  const float dx = at_x - *x, dy = (at_y - 0.26f) / 0.64f - *y, away = sqrtf(dx * dx + dy * dy), radius = 0.5f * *size * *size;
  if (wheel != 0.0f) *size += wheel * 0.02f * slow;
  if (is_begin) {
    keep[0] = ((radius > 0.04f) && (away > radius * 0.65f) && (away < radius + 0.08f)) ? 2.0f : 1.0f;
    keep[1] = *x;
    keep[2] = *y;
    keep[3] = radius;
    keep[4] = away;
  }
  else if (is_down && (keep[0] == 1.0f)) {
    *x = keep[1] += move_x * slow;
    *y = keep[2] += move_y / 0.64f * slow;
  }
  else if (is_down && (keep[0] == 2.0f)) {
    keep[3] += (away - keep[4]) * slow;
    keep[4] = away;
    *size = sqrtf(fmaxf(keep[3],0.0f) * 2.0f);
  }
}
