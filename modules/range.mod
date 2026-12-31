# a slider with two ends, to choose from where to where: which frequencies, how far something moves, or which steps. drag an end, or the middle to
# move both. a double-click makes it as wide as it can be. low and high are the two numbers, and out is a place between them: connect
# something that goes from 0 to 1 to in, like an xy_pad or an lfo

module range
group controls
uses gfx widgets
picture back                                                   # your own pictures, if you like: behind it, and the two ends
picture dot
main from to
in signal in                                                   # 0 is low, and 1 is high
in param from = 0.25 min 0 max 1                               # where the bar begins and ends, from 0 to 1
in param to = 0.75 min 0 max 1
in param lowest = 20 min -20000 max 20000 face number          # what the left side is
in param highest = 20000 min -20000 max 20000 face number      # and the right side
in param kind = 1 min 0 max 2 show straight/frequency/whole    # frequency: each octave is as wide as the others. whole: only whole numbers
out signal out
out param low
out param high
out param middle                                               # halfway between them. for frequency it is in the middle of the bar too
size 220 44
include:
    static float range_value(float place, float lowest, float highest, float kind) {
      if ((kind > 0.5f) && (kind < 1.5f) && (lowest > 0.0f) && (highest > 0.0f)) return lowest * powf(highest / lowest,place);
      const float value = lowest + place * (highest - lowest);
      return (kind > 1.5f) ? roundf(value) : value;
    }
    static void range_text(char* text, int size, float value, float kind) {
      if ((kind > 0.5f) && (kind < 1.5f)) { if (value < 1000.0f) snprintf(text,(size_t)size,"%.0f Hz",value); else snprintf(text,(size_t)size,"%.2f kHz",value * 0.001f); }
      else snprintf(text,(size_t)size,(kind > 1.5f) ? "%.0f" : (fabsf(value) < 10.0f) ? "%.2f" : "%.1f",value);
    }
state:
    float last;                                                // for the picture
block:
    const float a = fminf(from,to), b = fmaxf(from,to);
    low = range_value(a,lowest,highest,kind);
    high = range_value(b,lowest,highest,kind);
    middle = range_value(0.5f * (a + b),lowest,highest,(kind > 1.5f) ? 0.0f : kind);
sample:
    s.last = widget_limit(in);
    out = range_value(fminf(from,to) + s.last * fabsf(to - from),lowest,highest,kind);
gfx:
    const float a = fminf(from,to), b = fmaxf(from,to), wide = gfx_w - 8.0f;
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? widget_range_at(a,b,mouse_x,4,wide) : 0;
    char text[32];
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    const int has_back = widget_back(gfx,back,4,4,wide,gfx_h - 24.0f), has_dot = (gfx_picture_w(dot) > 0.0f);
    if (!has_back && !has_dot) widget_range_draw(gfx,a,b,hot,4,4,wide,gfx_h - 24.0f);
    else {
      if (!has_back) { gfx_theme(gfx_dim,0.25f); gfx_box(4,4,wide,gfx_h - 24.0f,3); }
      gfx_theme(gfx_accent,(hot == 3) ? 0.45f : 0.28f);
      gfx_rect(4.0f + wide * a,4,wide * (b - a),gfx_h - 24.0f);
      for (int i=0; i<2; i++) {
        const float at = 4.0f + wide * (i ? b : a);
        if (widget_dot(gfx,dot,at,4.0f + (gfx_h - 24.0f) * 0.5f,gfx_h - 24.0f,hot == i + 1)) continue;
        gfx_theme((hot == i + 1) ? gfx_bright : gfx_accent,1.0f);
        gfx_rect(at - 1.5f,4,3,gfx_h - 24.0f);
      }
    }
    if (s.last > 0.0f) {
      gfx_theme(gfx_second,1.0f);
      gfx_rect(4.0f + wide * (a + s.last * (b - a)) - 1.0f,4,2,gfx_h - 24.0f);
    }
    gfx_theme(gfx_bright,(hot == 1) ? 1.0f : 0.7f);
    range_text(text,32,range_value(a,lowest,highest,kind),kind);
    gfx_text(5,gfx_h - 6.0f,11,-1,text);
    gfx_theme(gfx_bright,(hot == 2) ? 1.0f : 0.7f);
    range_text(text,32,range_value(b,lowest,highest,kind),kind);
    gfx_text(gfx_w - 5.0f,gfx_h - 6.0f,11,1,text);
mouse:
    float a = fminf(from,to), b = fmaxf(from,to);
    if (widget_range_mouse(&a,&b,mouse_keep,mouse_x,mouse_move_x,mouse_begin,mouse_down,mouse_twice,mouse_shift,4,gfx_w - 8.0f)) { from = a; to = b; }
