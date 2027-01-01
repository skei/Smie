# plays a sound file from any place in it, 0 to 1, while the place is moved: drag in the picture, or connect an lfo, an xy_pad or a phasor to place. as a
# cloud it keeps its pitch, also when it stands still. as a tape the pitch is how fast you move, like a record under your hand

module scrub
group sources
uses gfx widgets
main place kind size spray
file sound
size 300 90
in signal gate = 1                                             # it is silent when this is 0
in param place = 0.2 min 0 max 1
in signal move                                                 # added to the place
in param freq = 261.6256 min 1 max 20000 unit Hz scale log
in param root = 60 min 0 max 127 face number show whole        # the key where it sounds as in the file
in param kind = 0 min 0 max 1 show cloud/tape
in param size = 90 min 10 max 500 unit ms scale log            # how long each piece of the cloud is
in param spray = 0.01 min 0 max 0.5                            # spreads the pieces around the place
in param slow = 40 min 1 max 1000 unit ms scale log            # how heavy the tape is
out signal left
out signal right
include:
    static float scrub_read(const float* data, int length, double pos) {
      const int i = (int)floor(pos);
      const float x = (float)(pos - (double)i);
      if ((i < 1) || (i + 2 >= length)) return 0.0f;
      const float a = data[i - 1], b = data[i], c = data[i + 1], d = data[i + 2];
      return b + 0.5f * x * (c - a + x * (2.0f * a - 5.0f * b + 4.0f * c - d + x * (3.0f * (b - c) + d - a)));
    }
state:
    double at[4];                  // the pieces: where each one is
    float age[4];                  // 0 to 1
    double tape[2];                // two filters after each other
    float speed;
    float open;
    float now;
    uint32_t seed;
    int started;
init:
    s.seed = 99u + copy_seed;
sample:
    const int length = files.sound.length;
    const float to = widget_limit(place + move);
    s.now = to;
    left = right = 0.0f;
    if (length > 8) {
      const double target = (double)to * (double)length;
      if (!s.started) {
        s.started = 1;
        s.tape[0] = s.tape[1] = target;
        for (int i=0; i<4; i++) { s.age[i] = 0.25f * (float)i; s.at[i] = target; }
      }
      s.open += (1.0f - expf(-1.0f / (0.003f * sr))) * (((gate > 0.0f) ? gate : 0.0f) - s.open);
      const double rate = (double)files.sound.rate / sr;
      if (kind < 0.5f) {
        const double step = rate * freq / (440.0 * pow(2.0,(root - 69.0f) / 12.0f));
        const float older = 1.0f / fmaxf(size * 0.001f * sr,16.0f);
        for (int i=0; i<4; i++) {
          s.age[i] += older;
          if (s.age[i] >= 1.0f) {
            s.age[i] -= 1.0f;
            s.seed = s.seed * 1664525u + 1013904223u;
            const double wide = (double)spray * ((double)(s.seed >> 8) / 8388608.0 - 1.0) * (double)length;
            const double half = 0.5 * step / (double)older;                    // the middle of the piece is at the place
            s.at[i] = fmin(fmax(target + wide,half),(double)length - half) - half;
          }
          const float window = 0.5f - 0.5f * cosf(6.2831853f * s.age[i]);
          left += 0.5f * window * scrub_read(files.sound.left,length,s.at[i]);
          right += 0.5f * window * scrub_read(files.sound.right,length,s.at[i]);
          s.at[i] += step;
        }
      }
      else {
        const double much = 1.0 - exp(-1.0 / (double)(0.0005f * slow * sr)), before = s.tape[1];
        s.tape[0] += much * (target - s.tape[0]);
        s.tape[1] += much * (s.tape[0] - s.tape[1]);
        const float fast = (float)(fabs(s.tape[1] - before) / rate);           // 1 is as in the file. nearly still is silent
        s.speed += 0.002f * (fminf(fast * 10.0f,1.0f) - s.speed);
        left = s.speed * scrub_read(files.sound.left,length,s.tape[1]);
        right = s.speed * scrub_read(files.sound.right,length,s.tape[1]);
        s.now = (float)(s.tape[1] / (double)length);
      }
      left *= s.open;
      right *= s.open;
    }
gfx:
    const int length = files.sound.length;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if (length == 0) {
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,11,0,"no sound");
    }
    else {
      gfx_theme(gfx_accent,0.9f);
      gfx_width(1.0f);
      for (int i=0; i<(int)gfx_w; i++) {
        const double from = (double)i * length / gfx_w, step = (double)length / gfx_w / 32.0;
        float low = 0.0f, high = 0.0f;
        for (int j=0; j<32; j++) {
          const int at = (int)(from + step * j);
          const float x = files.sound.left[(at < length) ? at : length - 1];
          low = fminf(low,x);
          high = fmaxf(high,x);
        }
        gfx_line((float)i + 0.5f,gfx_h * (0.5f - 0.48f * high) - 0.5f,(float)i + 0.5f,gfx_h * (0.5f - 0.48f * low) + 0.5f);
      }
      if ((kind < 0.5f) && (spray > 0.0f)) {
        gfx_theme(gfx_second,0.25f);
        gfx_rect(gfx_w * widget_limit(s.now - spray),0,gfx_w * (widget_limit(s.now + spray) - widget_limit(s.now - spray)),gfx_h);
      }
      gfx_theme((mouse_down || mouse_over) ? gfx_bright : gfx_second,1.0f);
      gfx_width(2);
      gfx_line(gfx_w * s.now,0,gfx_w * s.now,gfx_h);
    }
mouse:
    if (mouse_down) place = widget_pad_x(mouse_x,0,gfx_w);
