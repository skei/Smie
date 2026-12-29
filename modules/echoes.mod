# echoes to drag in, in time with the song. sideways is the time of all of them, and how high one is dragged is how loud
# it is: the first one, or the ones after it. they land on the sixteenths, unless you hold shift. up is left, and down is
# right. drag the line at the top down to take away the high tones, a little more for each echo

module echoes
group effects
uses dynamics
tail (again > 0.999f) ? 1e9f : beats * (1.0f + 3.0f / -log10f(again))        # until it is 60 dB softer, when a beat is a second
main beats loud again
in signal left
in signal right = left
in param beats = 0.75 min 0.0625 max 4 scale log                    # from one to the next. 1 is a quarter note
in param loud = 0.5 min 0 max 1                                     # the first one
in param again = 0.5 min 0 max 1                                    # how much is left for each one after it. 1 is forever
in param tone = 6000 min 200 max 20000 unit Hz scale log            # takes away what is higher, each time
in param sides = 1 min 0 max 1                                      # 1 is left, right, left. 0 is in the middle
in param dry = 1 min 0 max 1                                        # the sound itself
out signal left_out
out signal right_out
size 420 170
include:
    enum { echoes_most = 24 };
    static float echoes_long(float beats) { return (beats <= 0.5f) ? 2.0f : (beats <= 1.0f) ? 4.0f : (beats <= 2.0f) ? 8.0f : 16.0f; }    /* how many beats there is room for */
    static float echoes_loud(int i, float loud, float again) { return loud * powf(again,(float)i); }
    static float echoes_side(int i, float sides) { return (i % 2) ? -sides : sides; }          /* 1 = left */
    static float echoes_tone_y(float tone, float h) { return 6.0f + (h * 0.5f - 6.0f) * log10f(20000.0f / tone) / 2.0f; }
    /* what is at this place: 1 tone, 2 the first echo, 3 the second, 4 the third and so on */
    static int echoes_at(float x, float y, float w, float h, float beats, float tone) {
      const float step = w * beats / echoes_long(beats);
      int i = (int)floorf(x / step - 0.5f);
      if (fabsf(y - echoes_tone_y(tone,h)) < 6.0f) return 1;
      if (i < 0) i = 0;
      return i + 2;
    }
state:
    float buffer[2][1048576];      // 21 s at 48 kHz
    float low[2];
    float seconds[2];              // two places to listen, so nothing slides when the time is changed
    float blend;                   // from the first to the second
    float speed;
    float cut;                     // for the tone
    float now[4];                  // the knobs, softer
    float level[2];                // what goes into the echoes, for the picture
    uint32_t pos;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
block:
    s.cut = (tone < 19900.0f) ? 1.0f - expf(-6.2831853f * fminf(tone,0.45f * sr) / sr) : 1.0f;
sample:
    const float most = 1048000.0f / sr;
    const float seconds = fminf(beats * 60.0f / fmaxf(song_tempo,10.0f),most);
    if (!s.started) { s.seconds[0] = s.seconds[1] = seconds; s.now[0] = loud; s.now[1] = again; s.now[2] = sides; s.now[3] = dry; s.started = 1; }
    if ((s.blend == 0.0f) && (fabsf(seconds - s.seconds[0]) > 0.00001f)) { s.seconds[1] = seconds; s.blend = 1e-6f; }
    if (s.blend > 0.0f) {
      s.blend += 1.0f / (0.03f * sr);
      if (s.blend >= 1.0f) { s.seconds[0] = s.seconds[1]; s.blend = 0.0f; }
    }
    s.now[0] += s.speed * (loud - s.now[0]);
    s.now[1] += s.speed * (again - s.now[1]);
    s.now[2] += s.speed * (sides - s.now[2]);
    s.now[3] += s.speed * (dry - s.now[3]);
    float heard[2];
    for (int j=0; j<2; j++) {
      const float* buffer = s.buffer[j];
      const float a = fmaxf(s.seconds[0] * sr,1.0f), b = fmaxf(s.seconds[1] * sr,1.0f);
      const uint32_t whole_a = (uint32_t)a, whole_b = (uint32_t)b;
      const float part_a = a - (float)whole_a, part_b = b - (float)whole_b;
      const float from = buffer[(s.pos - whole_a) & 1048575u] * (1.0f - part_a) + buffer[(s.pos - whole_a - 1u) & 1048575u] * part_a;
      const float to = (s.blend > 0.0f) ? buffer[(s.pos - whole_b) & 1048575u] * (1.0f - part_b) + buffer[(s.pos - whole_b - 1u) & 1048575u] * part_b : from;
      heard[j] = from + s.blend * (to - from);
      s.low[j] += s.cut * (heard[j] - s.low[j]);
      heard[j] = s.low[j];
    }
    /* the sound goes into the left one, and then from side to side. in the middle it goes into both, and stays there */
    const float middle = 0.5f * (left + right), side = s.now[2];
    s.buffer[0][s.pos & 1048575u] = left + side * (middle - left) + s.now[1] * (heard[0] + side * (heard[1] - heard[0]));
    s.buffer[1][s.pos & 1048575u] = right * (1.0f - side) + s.now[1] * (heard[1] + side * (heard[0] - heard[1]));
    s.pos += 1u;
    left_out = left * s.now[3] + heard[0] * s.now[0];
    right_out = right * s.now[3] + heard[1] * s.now[0];
gfx:
    const float w = gfx_w, h = gfx_h, middle = h * 0.5f, high = h * 0.5f - 8.0f;
    const float room = (mouse_down && (mouse_keep[0] >= 2.0f)) ? mouse_keep[4] : echoes_long(beats), beat = w / room;       // it stays while it is dragged
    const float line = echoes_tone_y(tone,h);
    int at = 0;
    if (mouse_down) at = (int)mouse_keep[0];
    else if (mouse_over) at = echoes_at(mouse_x,mouse_y,w,h,beats,tone);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    gfx_width(1);
    for (int i=0; i<(int)(room * 4.0f); i++) {
      if ((i % 4) && (beat < 24.0f)) continue;
      gfx_theme(gfx_dim,(i % 16 == 0) ? 0.5f : (i % 4 == 0) ? 0.25f : 0.1f);
      gfx_line(beat * 0.25f * (float)i,0,beat * 0.25f * (float)i,h);
    }
    gfx_theme(gfx_dim,0.4f);
    gfx_line(0,middle,w,middle);
    const float wide = fmaxf(fminf(beat * beats * 0.35f,14.0f),2.0f);
    gfx_theme(gfx_dim,0.4f + 0.4f * dry);                     // the sound itself
    gfx_rect(0,middle - high * dry,wide * 0.5f,high * dry * 2.0f);
    for (int i=0; i<256; i++) {
      const float x = beat * beats * (float)(i + 1), level = echoes_loud(i,loud,again), side = echoes_side(i,sides);
      const int is_hot = (at == i + 2) || ((at > 3) && (i > 0));
      if ((x > w + wide) || (level < 0.003f)) break;
      const float up = high * level * ((side >= 0.0f) ? 1.0f : 1.0f + side), down = high * level * ((side <= 0.0f) ? 1.0f : 1.0f - side);
      const float dark = powf(fminf(log10f(tone / 200.0f) / 2.0f + 0.15f,1.0f),(float)(i + 1) * 0.6f);
      gfx_theme(gfx_accent,(0.25f + 0.75f * dark) * (is_hot ? 1.0f : 0.8f));
      gfx_rect(x - wide * 0.5f,middle - up,wide,up + down);
      if (i < 2) dynamics_handle(gfx,x,(side >= 0.0f) ? middle - up : middle + down,is_hot);
    }
    gfx_theme(gfx_second,(at == 1) ? 1.0f : 0.7f);
    gfx_width((at == 1) ? 2.0f : 1.2f);
    gfx_line(0,line,w,line);
    if (at == 1) dynamics_text(gfx,w - 4.0f,line + 14.0f,w,(tone < 1000.0f) ? tone : tone * 0.001f,(tone < 1000.0f) ? 0 : 1,(tone < 1000.0f) ? "Hz tone" : "kHz tone");
    if (at >= 2) {
      dynamics_text(gfx,w - 4.0f,h - 29.0f,w,beats * 4.0f,(fabsf(beats * 4.0f - roundf(beats * 4.0f)) < 0.01f) ? 0 : 2,"sixteenths");
      dynamics_text(gfx,w - 4.0f,h - 12.0f,w,((at == 2) ? loud : again) * 100.0f,0,(at == 2) ? "% the first" : "% each time");
    }
mouse:
    /* keep: what is dragged, how many beats, how loud, which way is louder, and how much room there was */
    const float much = mouse_shift ? 0.2f : 1.0f, high = gfx_h * 0.5f - 8.0f;
    if (mouse_begin) {
      mouse_keep[0] = (float)echoes_at(mouse_x,mouse_y,gfx_w,gfx_h,beats,tone);
      const int i = (int)mouse_keep[0] - 2;
      mouse_keep[1] = beats;
      mouse_keep[2] = (i < 0) ? log10f(tone) : echoes_loud(i,loud,again);
      mouse_keep[3] = (mouse_y < gfx_h * 0.5f) ? 1.0f : -1.0f;
      mouse_keep[4] = echoes_long(beats);
    }
    const int i = (int)mouse_keep[0] - 2;
    if (mouse_twice) {
      if (i == -1) tone = 6000.0f;
      if (i == 0) { beats = 0.75f; loud = 0.5f; }
      if (i > 0) again = 0.5f;
      mouse_keep[0] = 0.0f;
    }
    else if (mouse_down && !mouse_begin && (i == -1)) {
      mouse_keep[2] -= mouse_move_y / (high + 2.0f) * 2.0f * much;
      tone = powf(10.0f,fminf(mouse_keep[2],4.5f));
    }
    else if (mouse_down && !mouse_begin && (i >= 0)) {
      mouse_keep[1] += mouse_move_x / gfx_w * mouse_keep[4] / (float)(i + 1) * much;
      mouse_keep[2] -= mouse_move_y / high * mouse_keep[3] * much;
      beats = fmaxf(mouse_shift ? mouse_keep[1] : roundf(mouse_keep[1] * 4.0f) * 0.25f,mouse_shift ? 0.0625f : 0.25f);
      if (i == 0) loud = mouse_keep[2];
      else if (loud > 0.001f) again = powf(fminf(fmaxf(mouse_keep[2] / loud,0.0f),1.0f),1.0f / (float)i);
    }
