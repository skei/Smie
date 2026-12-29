# plays a sound file from the start each time gate opens. root is the key where it sounds as in the file

module sampler
group sources
main start loop
file sound
size 160 60
in signal gate = 1
in param freq = 261.6256 min 1 max 20000 unit Hz scale log
in param root = 60 min 0 max 127 face number show whole
in param start = 0 min 0 max 1                              # where it begins
in param loop = 0 min 0 max 1 face switch                   # goes back to loop_start, until the note is over
in param loop_start = 0.5 min 0 max 1
in param whole = 0 min 0 max 1 face switch                  # plays all of it, also when the key is let go. for drums
out signal left
out signal right
include:
// between the samples, with a curve through the four closest

static float sampler_read(const float* data, int length, double pos) {
  int i = (int)pos;
  float x = (float)(pos - i);
  float a = (i > 0) ? data[i - 1] : 0.0f;
  float b = data[i];
  float c = (i + 1 < length) ? data[i + 1] : 0.0f;
  float d = (i + 2 < length) ? data[i + 2] : 0.0f;
  return b + 0.5f * x * (c - a + x * (2.0f * a - 5.0f * b + 4.0f * c - d + x * (3.0f * (b - c) + d - a)));
}
state:
    double pos;
    int playing;
    int was_open;
sample:
      const int length = files.sound.length;
      int is_open = (gate > 0.5f);
      if (is_open && !s.was_open) {
        s.pos = (double)start * length;
        s.playing = 1;
      }
      s.was_open = is_open;
      if (s.playing && (s.pos >= 0.0) && (s.pos < length)) {
        double step = (double)files.sound.rate / sr * freq / (440.0 * pow(2.0,(root - 69.0f) / 12.0f));
        double begin = (double)loop_start * length;
        double fade = 0.01 * files.sound.rate;              // the end goes over in what is before the loop, so it doesn't click
        if (fade > begin) fade = begin;
        if (fade > (length - begin) * 0.5) fade = (length - begin) * 0.5;
        int is_loop = (loop >= 0.5f) && (length - begin >= 32.0);
        left = sampler_read(files.sound.left,length,s.pos);
        right = sampler_read(files.sound.right,length,s.pos);
        if (is_loop && (fade > 0.0) && (s.pos > length - fade)) {
          double before = s.pos - (length - begin);
          float amount = (float)((s.pos - (length - fade)) / fade);
          left += amount * (sampler_read(files.sound.left,length,before) - left);
          right += amount * (sampler_read(files.sound.right,length,before) - right);
        }
        s.pos += step;
        if (is_loop && (s.pos >= length)) s.pos = begin + fmod(s.pos - length,length - begin);
        if (!is_loop && (whole >= 0.5f)) voice_busy = 1;
      }
      else s.playing = 0;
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
        double from = (double)i * length / gfx_w, step = (double)length / gfx_w / 32.0;
        float low = 0.0f, high = 0.0f;
        for (int j=0; j<32; j++) {
          int at = (int)(from + step * j);
          float x = files.sound.left[(at < length) ? at : length - 1];
          if (x < low) low = x;
          if (x > high) high = x;
        }
        gfx_line((float)i + 0.5f,gfx_h * (0.5f - 0.48f * high) - 0.5f,(float)i + 0.5f,gfx_h * (0.5f - 0.48f * low) + 0.5f);
      }
      gfx_theme(gfx_bright,1.0f);
      float x = gfx_w * (float)(s.pos / length);
      if (s.playing) gfx_line(x,0,x,gfx_h);
    }
