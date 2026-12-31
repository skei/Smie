// surface_look: the picture of a surface, seen from the front and a little from above, and the points in it to pull up and down. write
// "uses gfx surface surface_look" in a module. grid is from surface_make, and w and h are how large the picture is
//
//   gfx:      surface_draw(gfx,grid,points,is_soft,hot,x,y,w,h);       hot: the point that the mouse is over or drags, or -1. x and y: where it is now
//             hot = mouse_down ? (int)mouse_keep[0] - 1 : mouse_over ? surface_at(grid,points,mouse_x,mouse_y,w,h) : -1;
//   mouse:    if (surface_mouse(height,&n,grid,points,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_shift,w,h)) made[0] = n;

static inline void surface_place(float x, float y, float z, float w, float h, float* sx, float* sy) {
  const float near = 1.0f - 0.32f * y, high = (h < w * 0.8f) ? h : w * 0.8f;
  *sx = w * 0.5f + (x - 0.5f) * (w - 28.0f) * near;
  *sy = h - 12.0f - (h - 24.0f - high * 0.42f * 0.68f) * 1.24f * y / (1.0f + 0.24f * y) - z * high * 0.42f * near;
}

static inline int surface_at(const float* grid, float points, float mx, float my, float w, float h) {
  const int n = (int)(points + 0.5f);
  int found = -1;
  float least = 14.0f * 14.0f;
  for (int j=0; j<n; j++) for (int i=0; i<n; i++) {
    float x, y;
    surface_place((float)i / (float)(n - 1),(float)j / (float)(n - 1),grid[j * 8 + i],w,h,&x,&y);
    const float far = (x - mx) * (x - mx) + (y - my) * (y - my);
    if (far < least) { least = far; found = j * 8 + i; }
  }
  return found;
}

static inline void surface_draw(const gfx_canvas* gfx, const float* grid, float points, int is_soft, int hot, float now_x, float now_y, float w, float h) {
  const int n = (int)(points + 0.5f), parts = (n <= 4) ? 5 : (n <= 6) ? 4 : 3, all = (n - 1) * parts;
  float x[4], y[4], z[4];
  gfx_theme(gfx_back,1.0f);
  gfx_rect(0,0,w,h);
  for (int j=all-1; j>=0; j--) for (int i=0; i<all; i++) {   // from the back to the front
    float sum = 0.0f;
    for (int k=0; k<4; k++) {
      const float px = (float)(i + ((k == 1) || (k == 2))) / (float)all, py = (float)(j + (k >= 2)) / (float)all;
      z[k] = surface_read(grid,points,is_soft,px,py);
      sum += z[k];
      surface_place(px,py,z[k],w,h,x + k,y + k);
    }
    const float up = sum * 0.25f, light = 0.42f + 0.22f * up + 0.5f * (z[0] - z[2]) * (float)all * 0.12f;      // light from the front
    gfx_hue(0.64f - 0.58f * up,0.62f,gfx_limit(light,0.12f,0.8f),1.0f);
    gfx_begin();
    for (int k=0; k<4; k++) if (k) gfx_to(x[k],y[k]); else gfx_move(x[k],y[k]);
    gfx_to(x[0],y[0]);
    gfx_fill();
    gfx_width(1.2f);                                         // the same color between them, so there are no cracks
    gfx_stroke();
  }
  for (int way=0; way<2; way++) for (int line=0; line<n; line++) {
    gfx_begin();
    for (int i=0; i<=all; i++) {
      const float a = (float)i / (float)all, b = (float)line / (float)(n - 1);
      surface_place(way ? b : a,way ? a : b,surface_read(grid,points,is_soft,way ? b : a,way ? a : b),w,h,x,y);
      if (i) gfx_to(x[0],y[0]); else gfx_move(x[0],y[0]);
    }
    gfx_theme(gfx_bright,0.28f);
    gfx_width(1);
    gfx_stroke();
  }
  for (int j=n-1; j>=0; j--) for (int i=0; i<n; i++) {
    const int is_hot = (hot == j * 8 + i);
    surface_place((float)i / (float)(n - 1),(float)j / (float)(n - 1),grid[j * 8 + i],w,h,x,y);
    gfx_theme(gfx_back,0.8f);
    gfx_disc(x[0],y[0],is_hot ? 7.0f : 4.0f);
    gfx_theme(gfx_bright,is_hot ? 1.0f : 0.75f);
    gfx_disc(x[0],y[0],is_hot ? 5.0f : 2.5f);
  }
  now_x = surface_limit(now_x);
  now_y = surface_limit(now_y);
  surface_place(now_x,now_y,surface_read(grid,points,is_soft,now_x,now_y),w,h,x,y);
  gfx_theme(gfx_second,0.8f);
  gfx_glow(x[0],y[0],20);
  gfx_theme(gfx_second,1.0f);
  gfx_disc(x[0],y[0],6);
  gfx_theme(gfx_bright,1.0f);
  gfx_disc(x[0],y[0],2.5f);
}

// keep[0]: 1 and up is a point, and keep[1] is where it would be without any limits. n: how many points there are in each direction, after it was pulled

static inline int surface_mouse(float* height, float* n, const float* grid, float points, float* keep, float mx, float my, float move_y, int begin, int down, int shift, float w, float h) {
  if (begin) {
    const int at = surface_at(grid,points,mx,my,w,h);
    keep[0] = (float)(at + 1);
    keep[1] = (at >= 0) ? grid[at] : 0.0f;
    return 0;
  }
  if (!down || (keep[0] < 1.0f) || (move_y == 0.0f)) return 0;
  const int at = (int)keep[0] - 1, count = (int)(points + 0.5f);
  const float high = ((h < w * 0.8f) ? h : w * 0.8f) * 0.42f * (1.0f - 0.32f * (float)(at / 8) / (float)(count - 1));
  keep[1] -= move_y / high * (shift ? 0.2f : 1.0f);
  if ((int)(*n + 0.5f) != count) for (int j=0; j<count; j++) for (int i=0; i<count; i++) height[j * 8 + i] = grid[j * 8 + i];      // the first time: all of them as they look now
  height[at] = surface_limit(keep[1]);
  *n = (float)count;
  return 1;
}
