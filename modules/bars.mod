# a row of bars that you draw, and the sound goes through them in time with the song: an lfo in steps, a melody, or how loud each step is. drag across
# them to draw many at once, and shift gives the lowest. it can follow place instead of the song, and then the bars are a table to look things up in

module bars
group modulation
uses gfx widgets
main steps beats low high
values bar 32 = 0 min 0 max 1
values made 1 = 0 min 0 max 1                                  # 0: nobody has drawn yet, and it is as it begins
in param steps = 16 min 1 max 32 face number show whole
in param beats = 0.25 min 0.03125 max 16 face number           # how long each step is. 1 is a quarter note
in param low = 0 min -20000 max 20000 face number              # what the bottom is
in param high = 1 min -20000 max 20000 face number             # and the top
in param whole = 0 min 0 max 1 show off/on                     # only whole numbers, like semitones
in param glide = 5 min 0 max 2000 unit ms                      # how slowly it goes to the next one
in param soft = 0 min 0 max 1                                  # goes on a line to the next one, for this much of the step
in param follow = 0 min 0 max 1 show song/place
in param place = 0 min 0 max 1                                 # where it is, from the left to the right, when it doesn't follow the song
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out signal out
out signal gate                                                # opens at each step where the bar isn't at the bottom, and closes halfway
out signal step                                                # which one it is, 0 is the first
out values row like bars                                       # all of the bars that are used, 0 to 1, for overtones, values_at and others
size 320 130
include:
    static float bars_get(const float* bar, float made, int i) {
      static const float usual[8] = { 0.9f, 0.3f, 0.55f, 0.4f, 0.75f, 0.2f, 0.6f, 0.45f };
      return (made > 0.5f) ? bar[i] : usual[i & 7];
    }
state:
    float now;
    int step;                                                  // the one that plays, or -1
    int started;
    float list[32], room[2 * 32];
    values_maker maker;
block:
    for (int i=0; i<32; i++) s.list[i] = bars_get(bar,made[0],i);
    values_give(&s.maker,s.room,s.list,1,(int)(steps + 0.5f));
sample:
    const int count = (int)(steps + 0.5f), is_place = (follow > 0.5f), goes = is_place || (free > 0.5f) || song_playing;
    double at = is_place ? (double)widget_limit(place) * count : song_beat / beats;
    at -= floor(at / count) * count;
    if (is_place && (place >= 1.0f)) at = count - 0.001;       // the last one, and not the first again
    int i = (int)at;
    if (i > count - 1) i = count - 1;
    const float part = (float)(at - i), here = bars_get(bar,made[0],i), next = bars_get(bar,made[0],(i + 1) % count);
    const float line = (soft > 0.001f) ? widget_limit((part - 1.0f + soft) / soft) : 0.0f;
    float value = low + (here + line * (next - here)) * (high - low);
    if (whole > 0.5f) value = roundf(value);
    if (goes || !s.started) {
      if (!s.started || (glide < 0.02f)) s.now = value;
      s.started = 1;
      s.now += (value - s.now) * (1.0f - expf(-3000.0f / (fmaxf(glide,0.02f) * sr)));
    }
    s.step = goes ? i : -1;
    out = s.now;
    gate = (goes && (here > 0.004f) && (part < 0.5f)) ? 1.0f : 0.0f;
    step = (float)i;
    row = values_end(&s.maker,s.room,sr);
gfx:
    const int count = (int)(steps + 0.5f);
    float list[32];
    for (int i=0; i<32; i++) list[i] = bars_get(bar,made[0],i);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if ((low < 0.0f) && (high > 0.0f)) { gfx_theme(gfx_dim,0.4f); gfx_width(1); gfx_line(0,gfx_h * high / (high - low),gfx_w,gfx_h * high / (high - low)); }
    const float zero = ((low < 0.0f) && (high > 0.0f)) ? -low / (high - low) : 0.0f;
    for (int i=0; i<32; i++) list[i] -= zero;                 // so they go up and down from 0
    widget_bars_draw(gfx,list,count,0,-zero,1.0f - zero,count,s.step,0,0,gfx_w,gfx_h);
    if (mouse_over || mouse_down) {
      const int at = widget_bars_at(count,mouse_x,0,gfx_w);
      const float value = low + (list[at] + zero) * (high - low);
      char text[32];
      snprintf(text,sizeof(text),(whole > 0.5f) ? "%.0f" : (fabsf(high - low) < 20.0f) ? "%.2f" : "%.1f",(whole > 0.5f) ? roundf(value) : value);
      widget_text(gfx,(at < count / 2) ? gfx_w : 0,12,gfx_w,text);
    }
mouse:
    if (mouse_begin && (made[0] < 0.5f)) {
      for (int i=0; i<32; i++) bar[i] = bars_get(bar,0.0f,i);
      made[0] = 1.0f;
    }
    widget_bars_mouse(bar,(int)(steps + 0.5f),0,0,1,0,0,mouse,0,0,gfx_w,gfx_h);
