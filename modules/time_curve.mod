# draw where in the last beats the sound is played from. to the right is the time in the song, and the top is now. further down is longer ago, and the
# bottom is as long ago as the whole picture is wide. so a line that goes down slowly is slow motion, one that goes up is fast, a jump down plays something
# again, and one that goes down steeply is backwards. click for a new point, drag it, and a double-click takes it away. the line between two points can
# be bent, like a tape that stops. the points are on sixteenths, unless you hold shift. there are eight patterns: drag a number to another to copy it

module time_curve
group effects
uses gfx widgets
main pattern beats mix
values point_x 128 = 0 min 0 max 1                             # 16 for each pattern
values point_y 128 = 1 min 0 max 1
values bend 128 = 0 min -1 max 1
values points 8 = 2 min 0 max 16
in signal left
in signal right = left
in param beats = 4 min 1 max 16 face number show whole         # how long the picture is
in param pattern = 1 min 1 max 8 face number show whole
in param mix = 1 min 0 max 1 smooth 0.01
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out signal left_out
out signal right_out
out signal back                                                # how long ago, 0 to 1. to move something else with it
size 420 220
include:
    enum { time_curve_size = 1048576 };
    static float time_curve_read(const float* list, double at) {
      const double whole = floor(at);
      const uint32_t i = (uint32_t)(int64_t)whole, m = time_curve_size - 1u;
      const float x = (float)(at - whole);
      const float a = list[(i - 1u) & m], b = list[i & m], c = list[(i + 1u) & m], d = list[(i + 2u) & m];
      return b + 0.5f * x * (c - a + x * (2.0f * a - 5.0f * b + 4.0f * c - d + x * (3.0f * (b - c) + d - a)));
    }
state:
    float sound[2][time_curve_size];                           // 21 s at 48 kHz
    int64_t pos;
    double last;                                               // the place that was played
    float played[2], jump[2];
    float fall;
    float now;
init:
    s.pos = time_curve_size;
    s.now = -1.0f;
    s.fall = expf(-1.0f / (0.0015f * sr));
sample:
    const int first = 16 * (((int)(pattern + 0.5f) - 1) & 7);
    double length = floor(beats + 0.5) * 60.0 / fmaxf(song_tempo,10.0f) * sr;
    while (length > (double)(time_curve_size - 16)) length *= 0.5;        // no room for all of it, when the song is very slow
    double place = song_beat / floor(beats + 0.5);
    place -= floor(place);
    const int goes = (free > 0.5f) || song_playing;
    back = goes ? 1.0f - widget_curve(point_x + first,point_y + first,bend + first,points[first / 16],0,(float)place) : 0.0f;
    s.now = goes ? (float)place : -1.0f;
    s.sound[0][s.pos & (time_curve_size - 1)] = left;
    s.sound[1][s.pos & (time_curve_size - 1)] = right;
    const float in[2] = { left, right };
    const double at = (double)s.pos - (double)back * length;
    const int is_jump = fabs(at - s.last) > 64.0;
    float out[2];
    for (int i=0; i<2; i++) {
      const float raw = (at > (double)s.pos - 2.0) ? s.sound[i][(int64_t)floor(at + 0.5) & (time_curve_size - 1)] : time_curve_read(s.sound[i],at);
      if (is_jump) s.jump[i] = s.played[i] - raw;
      else s.jump[i] *= s.fall;
      s.played[i] = raw + s.jump[i];
      out[i] = in[i] + mix * (s.played[i] - in[i]);
    }
    s.last = at;
    s.pos++;
    left_out = out[0];
    right_out = out[1];
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 34.0f;
    const int which = ((int)(pattern + 0.5f) - 1) & 7, first = 16 * which;
    const int is_curve = (mouse_keep[0] < 200.0f);
    const int hot = mouse_down ? (is_curve ? (int)mouse_keep[0] : 0) : (mouse_over && (mouse_y < h + 12.0f)) ? widget_curve_at(point_x + first,point_y + first,bend + first,points[which],0,mouse_x,mouse_y,6,6,w,h) : 0;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    widget_grid(gfx,6,6,w,h,16,8);
    widget_curve_draw(gfx,point_x + first,point_y + first,bend + first,points[which],0,s.now,hot,6,6,w,h);
    widget_numbers(gfx,8,which,mouse_over || (mouse_down && !is_curve),mouse_x,mouse_y,6,gfx_h - 20.0f,fminf(w,240.0f),16);
    if (mouse_down && !is_curve && (w > 330.0f)) { gfx_theme(gfx_bright,0.7f); gfx_text(254,gfx_h - 8.0f,11,-1,"drag to copy"); }
mouse:
    /* keep: 200 and up is a number below the picture */
    const float w = gfx_w - 12.0f, h = gfx_h - 34.0f;
    const int which = ((int)(pattern + 0.5f) - 1) & 7, first = 16 * which;
    const int at = widget_number_at(8,mouse_x,mouse_y,6,gfx_h - 20.0f,fminf(w,240.0f),16);
    if (mouse_begin && (mouse_y > h + 12.0f)) mouse_keep[0] = 200.0f + (float)(at + 1);
    if (mouse_keep[0] >= 200.0f) {
      const int held = (int)mouse_keep[0] - 201;
      if (mouse_end && (at >= 0) && (held >= 0)) {
        if (at != held) {
          for (int i=0; i<16; i++) { point_x[at * 16 + i] = point_x[held * 16 + i]; point_y[at * 16 + i] = point_y[held * 16 + i]; bend[at * 16 + i] = bend[held * 16 + i]; }
          points[at] = points[held];
        }
        pattern = (float)(at + 1);
      }
    }
    else {
      float count = points[which];
      if (widget_curve_mouse(point_x + first,point_y + first,bend + first,&count,0,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_twice,!mouse_shift,6,6,w,h)) points[which] = count;
    }
