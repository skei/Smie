# plays a sound file very, very slowly, until it is only a cloud with the same color. after the idea in paulstretch, by Paul Nasca.
# stretch is how many times longer it is. window is how long each piece is: short keeps the rhythm, long makes it soft

module paulstretch
group sources
main stretch window
file sound
uses fft clouds
size 160 60
tail window
in signal gate = 1
in signal move                                              # added to the place in the file, 0 to 1, for an lfo or an envelope
in param stretch = 20 min 1 max 10000 scale log
in param window = 0.3 min 0.02 max 0.7 unit s scale log
in param freq = 261.6256 min 1 max 20000 unit Hz scale log
in param root = 60 min 0 max 127 face number show whole
in param start = 0 min 0 max 1                              # where it begins
in param loop = 1 min 0 max 1 face switch                   # from the start again when it is over
in param wide = 0.5
out signal left
out signal right
state:
    clouds c;
    double pos;                                             // in the file
    double from, step;
    int was_open, is_playing;
sample:
    const int length = files.sound.length;
    int is_open = (gate > 0.5f);
    if (is_open && !s.was_open) {
      clouds_start(&s.c);
      s.pos = (double)start * length;
      s.is_playing = (length > 0);
    }
    s.was_open = is_open;
    if (s.is_playing) {
      s.c.wide = wide;
      int what = clouds_next(&s.c,window,sr);
      if (what == clouds_begin) {
        s.step = (double)files.sound.rate / sr * freq / (440.0 * pow(2.0,(root - 69.0f) / 12.0f));
        s.from = s.pos + (double)move * length;
        s.pos += 0.5 * s.c.size * files.sound.rate / sr / fmaxf(stretch,0.01f);
        if (s.pos >= length) {
          if (loop >= 0.5f) s.pos = (start < 0.999f) ? (double)start * length + fmod(s.pos - length,(1.0 - (double)start) * length) : 0.0;
          else if (s.from >= length) s.is_playing = 0;
        }
      }
      if (what == clouds_fill) {
        for (int i=s.c.from; i<s.c.until; i++) {
          double at = s.from + s.step * i;
          if ((loop >= 0.5f) && ((at < 0.0) || (at >= length))) { at = fmod(at,length); if (at < 0.0) at += length; }
          int a = (int)at;
          float x = (float)(at - a), l = 0.0f, r = 0.0f;
          if ((at >= 0.0) && (a < length)) {
            int b = (a + 1 < length) ? a + 1 : (loop >= 0.5f) ? 0 : a;
            l = files.sound.left[a] + x * (files.sound.left[b] - files.sound.left[a]);
            r = files.sound.right[a] + x * (files.sound.right[b] - files.sound.right[a]);
          }
          s.c.re[i] = l;
          s.c.im[i] = r;
        }
      }
      left = clouds_left(&s.c);
      right = clouds_right(&s.c);
    }
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    const int length = files.sound.length;
    if (length == 0) {
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,11,0,"no sound");
    }
    else {
      gfx_theme(gfx_accent,0.9f);
      gfx_width(1.0f);
      for (int i=0; i<(int)gfx_w; i++) {                    // not all the samples, but enough to see what it is
        float high = 0.0f;
        for (int j=0; j<32; j++) high = fmaxf(high,fabsf(files.sound.left[(int)(((double)i + j / 32.0) * length / gfx_w) % length]));
        gfx_line((float)i + 0.5f,gfx_h * (0.5f - 0.48f * high) - 0.5f,(float)i + 0.5f,gfx_h * (0.5f + 0.48f * high) + 0.5f);
      }
      gfx_theme(gfx_bright,1.0f);
      float x = gfx_w * (float)(s.pos / length);
      if (s.is_playing) gfx_line(x,0,x,gfx_h);
    }
