# like convolution, but the room can change all the time: larger, smaller, backwards, or on the way to another room.
# any sound can be the room. with a long file, turn start, and it goes through it. what comes out is 0.03 s behind

module convolution_move
group effects
main size to_other mix
uses fft convolve
file room
file other
size 160 60
tail (mix > 0.0f) ? length + 0.1f : 0.0f
in signal left
in signal right = left
in param size = 1 min 0.1 max 10 scale log                  # twice as large is also an octave lower
in param start = 0                                          # where in the file it begins
in param length = 2 min 0.01 max 4 unit s scale log
in param fade = 0.3                                         # how fast it gets quiet on the way to the end
in param to_other = 0                                       # 0 = the first file, 1 = the other
in param backwards = 0 min 0 max 1 face switch
in param mix = 0.4 smooth 0.02
out signal left_out
out signal right_out
state:
    convolve c;
    float size, start, length, fade, other, backwards;      // what it is on the way to
    float loud_in, loud_out, less;
sample:
    if (((size != s.size) || (start != s.start) || (length != s.length) || (fade != s.fade) || (to_other != s.other) || (backwards != s.backwards))
        && (s.c.pos % 32 == 0) && !convolve_is_changing(&s.c)) {                             // when the last change is done
      s.size = size; s.start = start; s.length = length; s.fade = fade; s.other = to_other; s.backwards = backwards;
      convolve_change(&s.c,length,sr);
    }
    if (convolve_next(&s.c,left,right,sr) == convolve_fill) {
      float all = fminf(s.length * sr,(float)(convolve_most * convolve_size));
      for (int which=0; which<2; which++) {
        const float* l = which ? files.other.left : files.room.left;
        const float* r = which ? files.other.right : files.room.right;
        const int count = which ? files.other.length : files.room.length;
        const float place = fmaxf(0.0f,fminf(1.0f,s.other)), level = which ? place : 1.0f - place;
        if ((count == 0) || (level <= 0.0f)) continue;
        const double step = (double)(which ? files.other.rate : files.room.rate) / sr / fmaxf(s.size,0.01f);
        const int smooth = (step > 1.5) ? ((step < 32.0) ? (int)(step + 0.5) : 32) : 1;      // the mean of some, when it is much faster
        float quiet = level / (float)smooth * expf(-6.9f * s.fade * (float)(s.c.part * convolve_size) / all), next = expf(-6.9f * s.fade / all);
        for (int i=0; i<convolve_size; i++, quiet*=next) {
          float x = (float)(s.c.part * convolve_size + i);
          if (x >= all) break;
          float gain = quiet * fminf(1.0f,(all - x) / (0.1f * all + 1.0f));
          double at = (double)fmaxf(s.start,0.0f) * count + step * ((s.backwards >= 0.5f) ? fmaxf(all - 1.0f - x,0.0f) : x);
          for (int k=0; k<smooth; k++) {
            int a = (int)at + k;
            float part = (float)(at - (int)at);
            if ((at >= count) || (a + 1 >= count)) break;
            s.c.re[i] += gain * (l[a] + part * (l[a + 1] - l[a]));
            s.c.im[i] += gain * (r[a] + part * (r[a + 1] - r[a]));
          }
        }
      }
    }
    // a tone that the room has too gives very much of it, like a chord in a bell. so it is never much louder than what came in
    const float in = left * left + right * right, out = s.c.left * s.c.left + s.c.right * s.c.right;
    s.loud_in += (in - s.loud_in) / (((in > s.loud_in) ? 0.05f : 0.2f + fmaxf(length,0.0f)) * sr);
    s.loud_out += (out - s.loud_out) / (((out > s.loud_out) ? 0.05f : 0.2f + fmaxf(length,0.0f)) * sr);
    const float most = 2.0f * s.loud_in, less = (s.loud_out > most) ? 1.0f - sqrtf(most / (s.loud_out + 1e-12f)) : 0.0f;
    s.less += (less - s.less) / (0.005f * sr);
    left_out = left + mix * ((1.0f - s.less) * s.c.left - left);
    right_out = right + mix * ((1.0f - s.less) * s.c.right - right);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if (files.room.length + files.other.length == 0) {
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,11,0,"no sound");
    }
    else if (s.c.count > 0) {                               // the room as it is now, 60 dB from top to bottom
      float most = 1e-12f;
      for (int i=0; i<s.c.count; i++) most = fmaxf(most,s.c.power[i]);
      gfx_theme(gfx_accent,0.9f);
      gfx_width(1.0f);
      for (int i=0; i<(int)gfx_w; i++) {
        float part = 1.0f + log10f(s.c.power[(int)((float)i * s.c.count / gfx_w)] / most + 1e-12f) / 6.0f;
        if (part > 0.0f) gfx_line((float)i + 0.5f,gfx_h,(float)i + 0.5f,gfx_h * (1.0f - 0.95f * part));
      }
    }
