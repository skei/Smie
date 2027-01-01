# what moves what, and how much. connect lfos, envelopes and others to the top, and the knobs they should move to the bottom, and drag in the squares.
# a knob keeps its own value, and is moved from there: with 1 as far as it goes. drag below a column for a scale and an offset, for what isn't a knob,
# like mod in Hz on a filter. that is as fast as sound

module mod_matrix
group modulation
uses gfx widgets
icon matrix
main much
values amount 64 = 0 min -1 max 1                              # eight for each that comes in
values scale 8 = 1 min -20000 max 20000                        # one for each that goes out
values offset 8 = 0 min -20000 max 20000
in signal in1                                                  # -1 to 1, or 0 to 1
in signal in2
in signal in3
in signal in4
in signal in5
in signal in6
in signal in7
in signal in8
in param much = 1 min 0 max 2                                  # how much of all of it
in param fade = 10 min 1 max 5000 unit ms scale log            # how slowly the amounts change
out signal out1 moves
out signal out2 moves
out signal out3 moves
out signal out4 moves
out signal out5 moves
out signal out6 moves
out signal out7 moves
out signal out8 moves
size 260 220
include:
    // which of the eight are connected, one after the other
    static inline int mod_matrix_find(int* list, int a, int b, int c, int d, int e, int f, int g, int h) {
      const int wired[8] = { a, b, c, d, e, f, g, h };
      int count = 0;
      for (int i=0; i<8; i++) if (wired[i]) list[count++] = i;
      return count;
    }
    typedef struct { float x, y, w, h; } mod_matrix_place;
    // where the squares are. names to the left and at the top, and two lines of numbers below
    static inline mod_matrix_place mod_matrix_room(float gfx_w, float gfx_h) {
      const float left = fminf(74.0f,gfx_w * 0.3f), top = fminf(72.0f,gfx_h * 0.33f);
      const mod_matrix_place place = { left, top, gfx_w - left - 2.0f, fmaxf(gfx_h - top - 31.0f,8.0f) };
      return place;
    }
    static inline void mod_matrix_name(char* text, const char* node, const char* pin) {
      if (strcmp(pin,"out") == 0) snprintf(text,64,"%.60s",node); else snprintf(text,64,"%.30s.%.30s",node,pin);
    }
    static inline void mod_matrix_number(char* text, float value, int is_offset) {
      const float size = fabsf(value);
      snprintf(text,64,(size >= 99.5f) ? "%s%.0f" : (size >= 9.95f) ? "%s%.1f" : "%s%.2f",is_offset ? ((value < 0.0f) ? "" : "+") : "x",value);
    }
    // 0.01, 0.02, 0.05, 0.1 and so on. from a number like that, and back. the ones below 0 come after 0
    static inline float mod_matrix_step(float value) {
      const float size = fabsf(value);
      if (size < 0.005f) return 0.0f;
      const float whole = floorf(log10f(size) + 0.001f), rest = size / powf(10.0f,whole);
      const float step = 7.0f + 3.0f * whole + ((rest < 2.0f) ? rest - 1.0f : (rest < 5.0f) ? 1.0f + (rest - 2.0f) / 3.0f : 2.0f + (rest - 5.0f) / 5.0f);
      return (value < 0.0f) ? -step : step;
    }
    static inline float mod_matrix_from_step(float step) {
      static const float parts[3] = { 1.0f, 2.0f, 5.0f };
      const int i = (int)floorf(fabsf(step) + 0.5f) - 1;
      if (i < 0) return 0.0f;
      const float size = parts[i % 3] * powf(10.0f,(float)(i / 3 - 2));
      return (step < 0.0f) ? -size : size;
    }
state:
    float now[64], out[8];                                     // with the scale in it, and the offset
    int used[64];                                              // the squares where something happens
    int count, started;
    float speed;
    float loud[8], last[8];                                    // for the picture
block:
    int rows[8], columns[8];
    const int num_rows = mod_matrix_find(rows,wired_in1,wired_in2,wired_in3,wired_in4,wired_in5,wired_in6,wired_in7,wired_in8);
    const int num_columns = mod_matrix_find(columns,wired_out1,wired_out2,wired_out3,wired_out4,wired_out5,wired_out6,wired_out7,wired_out8);
    s.speed = 1.0f - expf(-3000.0f / (fade * sr));
    s.count = 0;
    for (int row=0; row<num_rows; row++) for (int column=0; column<num_columns; column++) {
      const int i = rows[row] * 8 + columns[column];
      const float to = much * amount[i] * scale[columns[column]];
      if (!s.started || ((to == 0.0f) && (fabsf(s.now[i]) < 1e-7f))) s.now[i] = to;
      if ((to != 0.0f) || (s.now[i] != 0.0f)) s.used[s.count++] = i;
    }
    for (int i=0; i<8; i++) if (!s.started || (fabsf(offset[i] - s.out[i]) < 1e-7f)) s.out[i] = offset[i];
    s.started = 1;
    for (int i=0; i<8; i++) s.loud[i] *= 1.0f - 256.0f / (sr + 256.0f);
sample:
    const float in[8] = { in1, in2, in3, in4, in5, in6, in7, in8 };
    float sum[8];
    for (int i=0; i<8; i++) {
      s.out[i] += s.speed * (offset[i] - s.out[i]);
      sum[i] = s.out[i];
      s.loud[i] = fmaxf(s.loud[i],fabsf(in[i]));
    }
    for (int i=0; i<s.count; i++) {
      const int at = s.used[i], column = at & 7;
      s.now[at] += s.speed * (much * amount[at] * scale[column] - s.now[at]);
      sum[column] += in[at >> 3] * s.now[at];
    }
    for (int i=0; i<8; i++) s.last[i] = sum[i];
    out1 = sum[0];
    out2 = sum[1];
    out3 = sum[2];
    out4 = sum[3];
    out5 = sum[4];
    out6 = sum[5];
    out7 = sum[6];
    out8 = sum[7];
gfx:
    const char* const from[8] = { at_in1, at_in2, at_in3, at_in4, at_in5, at_in6, at_in7, at_in8 };
    const char* const from_pin[8] = { pin_in1, pin_in2, pin_in3, pin_in4, pin_in5, pin_in6, pin_in7, pin_in8 };
    const char* const to[8] = { at_out1, at_out2, at_out3, at_out4, at_out5, at_out6, at_out7, at_out8 };
    const char* const to_pin[8] = { pin_out1, pin_out2, pin_out3, pin_out4, pin_out5, pin_out6, pin_out7, pin_out8 };
    int rows[8], columns[8];
    const int num_rows = mod_matrix_find(rows,wired_in1,wired_in2,wired_in3,wired_in4,wired_in5,wired_in6,wired_in7,wired_in8);
    const int num_columns = mod_matrix_find(columns,wired_out1,wired_out2,wired_out3,wired_out4,wired_out5,wired_out6,wired_out7,wired_out8);
    const mod_matrix_place place = mod_matrix_room(gfx_w,gfx_h);
    char text[64];
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if (!num_rows || !num_columns) {
      gfx_theme(gfx_bright,0.6f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f - 4.0f,11,0,num_rows ? "what should they move?" : "what should move something?");
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 12.0f,11,0,num_rows ? "connect knobs to the pins below" : "connect it to the pins at the top");
    }
    else {
      const float high = place.h / (float)num_rows, wide = place.w / (float)num_columns;
      for (int i=0; i<num_rows; i++) {
        gfx_push();
        gfx_clip(0,place.y + high * (float)i,place.x - 4.0f,high);
        gfx_theme(gfx_bright,0.45f + 0.55f * widget_limit(s.loud[rows[i]]));                     // brighter when something comes in
        mod_matrix_name(text,from[rows[i]],from_pin[rows[i]]);
        gfx_text(4,place.y + high * ((float)i + 0.5f) + 4.0f,11,-1,text);
        gfx_pop();
      }
      for (int i=0; i<num_columns; i++) {
        const int column = columns[i];
        const float left = place.x + wide * (float)i;
        gfx_push();
        gfx_clip(left,0,wide,place.y - 7.0f);
        const int two = (wide >= 26.0f);                         // room for two lines
        gfx_shift(left + wide * 0.5f + (two ? 10.0f : 4.0f),place.y - 9.0f);
        gfx_turn(-1.5707963f);
        gfx_theme(gfx_bright,0.9f);
        gfx_text(0,0,11,-1,to_pin[column]);
        gfx_theme(gfx_bright,0.5f);
        if (two) gfx_text(0,-12,10,-1,to[column]);
        gfx_pop();
        const float size = fabsf(scale[column]), now = (size > 0.0f) ? (s.last[column] - s.out[column]) / size : 0.0f, end = 0.5f * (wide - 4.0f) * ((now > 1.0f) ? 1.0f : (now < -1.0f) ? -1.0f : now);
        gfx_theme(gfx_bright,0.9f);
        gfx_rect(left + 0.5f * wide + fminf(end,0.0f) - 0.5f,place.y - 5.0f,fabsf(end) + 1.0f,2);   // where it is now, from the middle
        for (int line=0; line<2; line++) {
          const float value = line ? offset[column] : scale[column], y = place.y + place.h + 3.0f + 14.0f * (float)line;
          const int number = 101 + line * 8 + column;
          const int is_hot = mouse_down ? ((int)mouse_keep[0] == number) : (mouse_over && (mouse_x >= left) && (mouse_x < left + wide) && (mouse_y >= y) && (mouse_y < y + 13.0f));
          if (is_hot) { gfx_theme(gfx_dim,0.4f); gfx_rect(left + 1.0f,y,wide - 2.0f,13); }
          gfx_theme(gfx_bright,(is_hot || (value != (line ? 0.0f : 1.0f))) ? 1.0f : 0.4f);
          mod_matrix_number(text,value,line);
          gfx_push();
          gfx_clip(left,y,wide,13);
          gfx_text(left + wide * 0.5f,y + 10.0f,(wide < 30.0f) ? 9 : 10,0,text);
          gfx_pop();
        }
      }
      gfx_theme(gfx_bright,0.4f);
      gfx_text(4,place.y + place.h + 13.0f,10,-1,"scale");
      gfx_text(4,place.y + place.h + 27.0f,10,-1,"offset");
      widget_amounts_draw(gfx,amount,8,columns,num_columns,rows,num_rows,place.x,place.y,place.w,place.h);
    }
mouse:
    int rows[8], columns[8];
    const int num_rows = mod_matrix_find(rows,wired_in1,wired_in2,wired_in3,wired_in4,wired_in5,wired_in6,wired_in7,wired_in8);
    const int num_columns = mod_matrix_find(columns,wired_out1,wired_out2,wired_out3,wired_out4,wired_out5,wired_out6,wired_out7,wired_out8);
    const mod_matrix_place place = mod_matrix_room(gfx_w,gfx_h);
    if (num_rows && num_columns) {
      if (mouse_keep[0] < 100.0f) widget_amounts_mouse(amount,8,columns,num_columns,rows,num_rows,mouse,place.x,place.y,place.w,place.h);
      const int below = (int)floorf((mouse_y - place.y - place.h - 3.0f) / 14.0f), across = (int)floorf((mouse_x - place.x) / place.w * (float)num_columns);
      if ((mouse_begin || mouse_twice) && (mouse_keep[0] < 0.5f) && (below >= 0) && (below < 2) && (across >= 0) && (across < num_columns)) {      // 101: the first scale, 109: the first offset
        mouse_keep[0] = (float)(101 + below * 8 + columns[across]);
        mouse_keep[1] = below ? offset[columns[across]] : mod_matrix_step(scale[columns[across]]);
      }
      const int number = (int)mouse_keep[0] - 101, column = number & 7;
      if ((number >= 0) && mouse_twice) { if (number < 8) scale[column] = 1.0f; else offset[column] = 0.0f; mouse_keep[2] = 1.0f; }
      else if ((number >= 0) && mouse_down && !mouse_begin && (mouse_keep[2] < 0.5f)) {
        mouse_keep[1] -= mouse_move_y * ((number < 8) ? 0.1f : 0.01f * fmaxf(fabsf(scale[column]),0.01f)) * (mouse_shift ? 0.1f : 1.0f);
        if (number < 8) scale[column] = mod_matrix_from_step(mouse_keep[1]); else offset[column] = mouse_keep[1];
      }
    }
