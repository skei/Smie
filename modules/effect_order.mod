# up to four effects after each other, in the order you like. drag a block to another place, like the tabs in an editor. eq before the compressor, or
# after? connect send1 to an effect, and what comes out of it to back1, and the same for the others. the blocks get their names from what is connected.
# the little dot turns an effect off, and so does a double-click. it gets silent for a moment when something moves, so it doesn't click

module effect_order
group mixing
uses gfx
values order 4 = 0 min 0 max 3                             # which one is in each place
values off 4 = 0 min 0 max 1
values made 1 = 0 min 0 max 1                              # 0: nobody has moved anything yet
in signal left
in signal right = left
in signal back1_left
in signal back1_right = back1_left
in signal back2_left
in signal back2_right = back2_left
in signal back3_left
in signal back3_right = back3_left
in signal back4_left
in signal back4_right = back4_left
out signal left_out
out signal right_out
out signal send1_left
out signal send1_right
out signal send2_left
out signal send2_right
out signal send3_left
out signal send3_right
out signal send4_left
out signal send4_right
size 360 54
include:
    /* the ones that are connected, in the order they have now. returns how many */
    static int effect_order_get(const float* order, float made, const int* wired, int* list) {
      int count = 0, seen[4] = { 0, 0, 0, 0 };
      for (int i=0; i<8; i++) {                            // the last four are for a list that isn't whole, so no one gets lost
        const int which = ((made > 0.5f) && (i < 4)) ? (int)(order[i] + 0.5f) & 3 : i & 3;
        if (seen[which]++ || !wired[which]) continue;
        list[count++] = which;
      }
      return count;
    }
    static int effect_order_on_dot(float x, float y, float left, float h) { return hypotf(x - left - 15.0f,y - h * 0.5f) < 9.0f; }
state:
    float through[4][2];     // what each of them gets, one sample later
    float send[4][2];        // the same, but silent when it is off
    float out[2];
    int   list[4];
    int   off[4];
    int   count;
    float fade;
    float down;
    float up;
    float place[4];          // for the picture: where the blocks are, on their way to where they should be
    float loud[4];           // and how loud it is after each of them
    float fall;
    int   started;
init:
    s.down = 1.0f / (0.006f * sr);
    s.up = 1.0f / (0.012f * sr);
    s.fall = expf(-1.0f / (0.12f * sr));
early:
    left_out = s.out[0];
    right_out = s.out[1];
    send1_left = s.send[0][0];
    send1_right = s.send[0][1];
    send2_left = s.send[1][0];
    send2_right = s.send[1][1];
    send3_left = s.send[2][0];
    send3_right = s.send[2][1];
    send4_left = s.send[3][0];
    send4_right = s.send[3][1];
sample:
    const int wired[4] = { wired_back1_left, wired_back2_left, wired_back3_left, wired_back4_left };
    const float back[4][2] = { { back1_left, back1_right }, { back2_left, back2_right }, { back3_left, back3_right }, { back4_left, back4_right } };
    float sound[2] = { left, right };
    int list[4] = { 0, 1, 2, 3 }, is_new = 0;
    const int count = effect_order_get(order,made[0],wired,list);
    if (count != s.count) is_new = 1;
    for (int i=0; i<count; i++) if ((list[i] != s.list[i]) || ((off[list[i]] > 0.5f) != s.off[list[i]])) is_new = 1;
    if (!s.started) { is_new = 1; for (int i=0; i<count; i++) s.place[list[i]] = (float)i; }
    if (is_new) s.fade -= s.down;
    else if (s.fade < 1.0f) s.fade = fminf(s.fade + s.up,1.0f);
    if (s.fade <= 0.0f) {                                  // it is silent everywhere now
      s.fade = s.started ? 0.0f : 1.0f;
      s.started = 1;
      s.count = count;
      memcpy(s.list,list,sizeof(list));
      for (int i=0; i<4; i++) s.off[i] = off[i] > 0.5f;
      memset(s.through,0,sizeof(s.through));
      memset(s.send,0,sizeof(s.send));
    }
    for (int i=0; i<s.count; i++) {
      const int which = s.list[i];
      for (int side=0; side<2; side++) {
        const float after = s.off[which] ? s.through[which][side] : back[which][side];
        s.through[which][side] = sound[side] * s.fade;
        s.send[which][side] = s.off[which] ? 0.0f : s.through[which][side];
        sound[side] = after;
      }
      s.loud[which] = fmaxf(s.loud[which] * s.fall,fmaxf(fabsf(sound[0]),fabsf(sound[1])));
      s.place[which] += 80.0f / sr * ((float)i - s.place[which]);
    }
    for (int side=0; side<2; side++) s.out[side] = sound[side] * s.fade;
gfx:
    const int wired[4] = { wired_back1_left, wired_back2_left, wired_back3_left, wired_back4_left };
    const char* names[4] = { at_send1_left, at_send2_left, at_send3_left, at_send4_left };
    const int held = mouse_down ? (int)mouse_keep[0] - 1 : -1;
    int list[4];
    const int count = effect_order_get(order,made[0],wired,list);
    const float wide = (gfx_w - 14.0f) / (float)((count > 0) ? count : 1), y = 6.0f, h = gfx_h - 12.0f;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if (count == 0) {
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,11,0,"connect send1 to an effect, and the effect to back1");
      return;
    }
    gfx_theme(gfx_dim,0.6f);                               // the way through all of them
    gfx_width(2);
    gfx_line(0,gfx_h * 0.5f,gfx_w,gfx_h * 0.5f);
    for (int pass=0; pass<2; pass++) for (int i=0; i<count; i++) {
      const int which = list[i], is_off = off[which] > 0.5f;
      if ((which == held) != pass) continue;               // the one that is dragged is on top
      const float x = (which == held) ? gfx_limit(mouse_x - mouse_keep[1],2.0f,gfx_w - wide + 2.0f) : 7.0f + wide * gfx_limit(s.place[which],0.0f,(float)(count - 1));
      const int is_over = mouse_over && !mouse_down && (mouse_x >= x) && (mouse_x < x + wide);
      const float loud = gfx_part(20.0f * log10f(s.loud[which] + 1e-6f),-48.0f,0.0f);
      char name[40];
      int length = 0;
      for (const char* from = names[which]; *from && (length < 38); from++) name[length++] = (*from == '_') ? ' ' : *from;
      if (length == 0) name[length++] = (char)('1' + which);
      name[length] = 0;
      while ((length > 1) && (gfx_text_width(12,name) > wide - 38.0f)) name[--length] = 0;
      gfx_theme(gfx_back,1.0f);
      gfx_box(x + 4.0f,y,wide - 8.0f,h,5);
      gfx_theme(is_off ? gfx_dim : gfx_accent,is_off ? 0.2f : ((which == held) || is_over) ? 0.6f : 0.4f);
      gfx_box(x + 4.0f,y,wide - 8.0f,h,5);
      gfx_theme(gfx_second,is_off ? 0.3f : 0.9f);          // how loud it is after this one
      gfx_rect(x + 9.0f,y + h - 5.0f,(wide - 18.0f) * loud,2);
      gfx_theme(gfx_bright,is_off ? 0.4f : 1.0f);
      gfx_text(x + 26.0f + (wide - 32.0f) * 0.5f,gfx_h * 0.5f + 4.0f,12,0,name);
      gfx_theme(is_off ? gfx_dim : gfx_bright,(is_over && effect_order_on_dot(mouse_x,mouse_y,x,gfx_h)) ? 1.0f : 0.8f);
      gfx_width(1.5f);
      if (is_off) gfx_ring(x + 15.0f,gfx_h * 0.5f,5.0f,3.5f);
      else gfx_disc(x + 15.0f,gfx_h * 0.5f,4.0f);
    }
mouse:
    const int wired[4] = { wired_back1_left, wired_back2_left, wired_back3_left, wired_back4_left };
    int list[4];
    const int count = effect_order_get(order,made[0],wired,list);
    if (count == 0) return;
    const float wide = (gfx_w - 14.0f) / (float)count;
    const int place = (int)gfx_limit(floorf((mouse_x - 7.0f) / wide),0.0f,(float)(count - 1));
    const float left = 7.0f + wide * (float)place;
    if (mouse_begin) {
      const int on_dot = effect_order_on_dot(mouse_x,mouse_y,left,gfx_h);
      if (on_dot) off[list[place]] = (off[list[place]] > 0.5f) ? 0.0f : 1.0f;
      mouse_keep[0] = on_dot ? 0.0f : (float)(list[place] + 1);
      mouse_keep[1] = mouse_x - left;
    }
    if (mouse_twice) {
      if (mouse_keep[0] > 0.5f) off[list[place]] = (off[list[place]] > 0.5f) ? 0.0f : 1.0f;
      mouse_keep[0] = 0.0f;
    }
    if (mouse_down && !mouse_begin && (mouse_keep[0] > 0.5f)) {       // when its middle is over another place, it goes there, and the others make room
      const int mine = (int)mouse_keep[0] - 1, to = (int)gfx_limit(floorf((mouse_x - mouse_keep[1] - 7.0f) / wide + 0.5f),0.0f,(float)(count - 1));
      int from = 0, all[4], total = 0;
      while ((from < count - 1) && (list[from] != mine)) from++;
      if (to != from) {
        for (; from < to; from++) list[from] = list[from + 1];
        for (; from > to; from--) list[from] = list[from - 1];
        list[to] = mine;
        for (int i=0; i<count; i++) all[total++] = list[i];
        for (int i=0; i<4; i++) if (!wired[i]) all[total++] = i;
        for (int i=0; i<4; i++) order[i] = (float)all[i];
        made[0] = 1.0f;
      }
    }
