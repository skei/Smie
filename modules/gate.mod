# lets the sound through only when it is loud enough. takes away noise in the pauses. drag in the picture: the line is
# the threshold, and the shape beside it is how it opens and closes. a double-click takes one of them back

module gate
group effects
uses dynamics
main threshold release
in signal left
in signal right = left
in signal listen_left = left                 # listens to this instead, when something is connected
in signal listen_right = listen_left or right
in param threshold = -40 min -80 max 0 unit dB
in param attack = 1 min 0.05 max 50 unit ms scale log
in param hold = 50 min 0 max 500 unit ms
in param release = 100 min 5 max 2000 unit ms scale log
in param closed = -80 min -80 max 0 unit dB               # how loud it is when it is closed. -80 is silence
out signal left_out
out signal right_out
meter open
size 360 170
include:
    /* the shape is to the right of this. it has room for the longest times, and the short ones are made larger */
    static float gate_split(float w, float h) { return w - ((h * 1.2f < w * 0.45f) ? h * 1.2f : w * 0.45f); }
    static void gate_corners(float* x, float w, float h, float attack, float hold, float release) {
      const float left = gate_split(w,h), size = w - left;
      x[0] = left + size * 0.08f;
      x[1] = x[0] + size * 0.28f * cbrtf(attack / 50.0f);
      x[2] = x[1] + size * 0.28f * cbrtf(hold / 500.0f);
      x[3] = x[2] + size * 0.28f * cbrtf(release / 2000.0f);
    }
    /* what is at this place: 1 threshold, 2 attack, 3 hold, 4 release, 5 closed */
    static int gate_at(float x, float y, float w, float h, float attack, float hold, float release, float closed) {
      const float top = dynamics_y(0,0,h,-80,6), bottom = dynamics_y(closed,0,h,-80,6) - 6.0f;
      float corner[4], best = 1e9f;
      int at = 5;
      if (x < gate_split(w,h)) return 1;
      gate_corners(corner,w,h,attack,hold,release);
      for (int i=1; i<4; i++) {
        const float away = hypotf(x - corner[i],y - ((i == 3) ? bottom : top));
        if (away < best) { best = away; at = i + 1; }        /* two at the same place: the first one, unless it is to the right */
        else if ((away == best) && (x > corner[i])) at = i + 1;
      }
      return ((y > bottom - 9.0f) && (best > 12.0f)) ? 5 : at;
    }
state:
    dynamics_past past;
    float open;
    float peak;
    float left_over; // samples of hold
    float fall;
    float up;
    float down;
init:
    s.fall = expf(-1.0f / (0.01f * sr));
block:
    s.up = 1.0f - expf(-3.0f / (attack * 0.001f * sr));
    s.down = 1.0f - expf(-3.0f / (release * 0.001f * sr));
sample:
      float x = fmaxf(fabsf(listen_left),fabsf(listen_right));
      s.peak = (x > s.peak) ? x : s.peak * s.fall;
      if (s.peak > powf(10.0f,threshold * 0.05f)) s.left_over = hold * 0.001f * sr + 1.0f;
      if (s.left_over > 0.0f) { s.left_over -= 1.0f; s.open += s.up * (1.0f - s.open); }
      else s.open -= s.down * s.open;
      const float least = (closed > -80.0f) ? powf(10.0f,closed * 0.05f) : 0.0f;
      const float volume = least + (1.0f - least) * s.open;
      left_out = left * volume;
      right_out = right * volume;
      dynamics_add(&s.past,x,left_out,right_out,0.0f,sr);
gfx:
    const float w = gfx_w, h = gfx_h;
    const float left = gate_split(w,h);
    const float line = dynamics_y(threshold,0,h,-80,6);
    const float top = dynamics_y(0,0,h,-80,6), bottom = dynamics_y(closed,0,h,-80,6) - 6.0f;      // there is room for the dots
    float corner[4];
    int at = 0;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = gate_at(mouse_x,mouse_y,w,h,attack,hold,release,closed);
    gate_corners(corner,w,h,attack,hold,release);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    dynamics_draw(gfx,&s.past,0,0,left,h,-80,6);
    dynamics_line(gfx,0,left,line,at == 1);
    dynamics_handle(gfx,left,line,at == 1);
    gfx_theme(gfx_dim,0.12f);
    gfx_rect(left,0,w - left,h);
    for (int i=0; i<2; i++) {                                 // filled as far as it is open, and then the line
      gfx_begin();
      gfx_move(left,bottom);
      gfx_to(corner[0],bottom);
      gfx_to(corner[1],top);
      gfx_to(corner[2],top);
      gfx_to(corner[3],bottom);
      gfx_to(w,bottom);
      gfx_theme(gfx_accent,i ? 1.0f : 0.1f + 0.4f * s.open);
      gfx_width((at == 5) ? 3.0f : 2.0f);
      if (i) gfx_stroke();
      else gfx_fill();
    }
    for (int i=1; i<4; i++) dynamics_handle(gfx,corner[i],(i == 3) ? bottom : top,at == i + 1);
    if (at == 1) dynamics_text(gfx,left - 10.0f,(line > 24.0f) ? line - 13.0f : line + 14.0f,w,threshold,1,"dB threshold");
    if (at == 2) dynamics_text(gfx,w - 4.0f,top + 20.0f,w,attack,(attack < 10.0f) ? 2 : 0,"ms attack");
    if (at == 3) dynamics_text(gfx,w - 4.0f,top + 20.0f,w,hold,0,"ms hold");
    if (at == 4) dynamics_text(gfx,w - 4.0f,top + 20.0f,w,release,0,"ms release");
    if (at == 5) dynamics_text(gfx,w - 4.0f,top + 20.0f,w,closed,1,"dB when closed");
mouse:
    /* keep[0] is what is dragged, and keep[1] is where it would be without any limits. the times are cube roots, as in the picture */
    const float much = mouse_shift ? 0.2f : 1.0f;
    const float db = -mouse_move_y * 86.0f / gfx_h * much;
    const float part = mouse_move_x / ((gfx_w - gate_split(gfx_w,gfx_h)) * 0.28f) * much;
    if (mouse_begin) {
      mouse_keep[0] = (float)gate_at(mouse_x,mouse_y,gfx_w,gfx_h,attack,hold,release,closed);
      if (mouse_keep[0] == 1.0f) mouse_keep[1] = threshold;
      if (mouse_keep[0] == 2.0f) mouse_keep[1] = cbrtf(attack / 50.0f);
      if (mouse_keep[0] == 3.0f) mouse_keep[1] = cbrtf(hold / 500.0f);
      if (mouse_keep[0] == 4.0f) mouse_keep[1] = cbrtf(release / 2000.0f);
      if (mouse_keep[0] == 5.0f) mouse_keep[1] = closed;
    }
    if (mouse_twice) {
      if (mouse_keep[0] == 1.0f) threshold = -40.0f;
      if (mouse_keep[0] == 2.0f) attack = 1.0f;
      if (mouse_keep[0] == 3.0f) hold = 50.0f;
      if (mouse_keep[0] == 4.0f) release = 100.0f;
      if (mouse_keep[0] == 5.0f) closed = -80.0f;
      mouse_keep[0] = 0.0f;
    }
    else if (mouse_down && !mouse_begin) {
      mouse_keep[1] += ((mouse_keep[0] == 1.0f) || (mouse_keep[0] == 5.0f)) ? db : part;
      const float time = powf(fmaxf(mouse_keep[1],0.0f),3.0f);
      if (mouse_keep[0] == 1.0f) threshold = mouse_keep[1];
      if (mouse_keep[0] == 2.0f) attack = time * 50.0f;
      if (mouse_keep[0] == 3.0f) hold = time * 500.0f;
      if (mouse_keep[0] == 4.0f) release = time * 2000.0f;
      if (mouse_keep[0] == 5.0f) closed = mouse_keep[1];
    }
