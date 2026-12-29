# makes a cloud of small pieces of the sound you just played. turn up spray, and it is spread out in time. freeze holds it.
# put it after voices, so there is only one

module grains
group effects
main time size density mix
tail (freeze >= 0.5f) ? 1e9f : time + spray + 0.5f
in signal left
in signal right = left
in param time = 0.1 min 0 max 1 unit s                         # how long ago the pieces are from
in param size = 80 min 10 max 300 unit ms scale log            # how long each piece is
in param density = 4 min 1 max 8                               # how many there are at the same time
in param pitch = 0 min -24 max 24 unit st                      # higher or lower
in param spray = 0.1 min 0 max 1 unit s                        # spread out in time
in param width = 0.7                                           # and from left to right
in param freeze = 0 min 0 max 1 face switch                    # keeps what is there now
in param mix = 0.5 smooth 0.01
out signal left_out
out signal right_out
state:
    float buffer[2][131072];
    uint32_t pos;
    float wait;                 // samples until the next one
    uint32_t random;
    double at[16];              // where each one is in the buffer
    float step[16];             // how fast it goes
    float age[16];              // 0 to 1
    float older[16];            // how much for each sample. 0 = not in use
    float gain[2][16];
    float level;
init:
    s.random = 12345u;
block:
    s.level = 1.0f / (0.7f * powf(density,0.7f));
    if (s.level > 1.0f) s.level = 1.0f;
sample:
      const float length = size * 0.001f * sr;
      float sum[2] = { 0.0f, 0.0f };
      if (freeze < 0.5f) {
        s.buffer[0][s.pos & 131071u] = left;
        s.buffer[1][s.pos & 131071u] = right;
        s.pos++;
      }
      s.wait -= 1.0f;
      if (s.wait <= 0.0f) {
        float r[3];
        int i = 0;
        for (int n=0; n<3; n++) {
          s.random = s.random * 1664525u + 1013904223u;
          r[n] = (float)(s.random >> 8) / 16777216.0f;
        }
        while ((i < 16) && (s.older[i] > 0.0f)) i++;
        if (i < 16) {
          const float step = powf(2.0f,pitch / 12.0f);
          const float place = 0.5f + (r[1] - 0.5f) * width;
          float back = (time + spray * r[0]) * sr + 2.0f;
          if (step > 1.0f) back += (step - 1.0f) * length;     // it must not run past what is written
          if (freeze >= 0.5f) back += length;
          if (back > 130000.0f - length) back = 130000.0f - length;
          s.at[i] = (double)(s.pos & 131071u) + 131072.0 - back;
          s.step[i] = step;
          s.age[i] = 0.0f;
          s.older[i] = 1.0f / length;
          s.gain[0][i] = sqrtf(2.0f * (1.0f - place));
          s.gain[1][i] = sqrtf(2.0f * place);
        }
        s.wait += length / density * (0.7f + 0.6f * r[2]);
        if (s.wait < 1.0f) s.wait = 1.0f;
      }
      for (int i=0; i<16; i++) {
        if (s.older[i] > 0.0f) {
          const uint32_t a = (uint32_t)s.at[i];
          const float part = (float)(s.at[i] - (double)a);
          const float u = 2.0f * s.age[i] - 1.0f;
          const float window = (1.0f - u * u) * (1.0f - u * u);
          for (int c=0; c<2; c++) {
            const float x = s.buffer[c][a & 131071u];
            const float y = s.buffer[c][(a + 1u) & 131071u];
            sum[c] += (x + part * (y - x)) * window * s.gain[c][i];
          }
          s.at[i] += s.step[i];
          s.age[i] += s.older[i];
          if (s.age[i] >= 1.0f) s.older[i] = 0.0f;
        }
      }
      left_out = left + mix * (sum[0] * s.level - left);
      right_out = right + mix * (sum[1] * s.level - right);
