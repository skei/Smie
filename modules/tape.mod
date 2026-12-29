# like an old tape recorder: it wobbles, gets darker, and is pressed together when it is loud. a little makes things warm,
# and a lot sounds like something you found in the attic

module tape
group effects
main wow drive
latency 0.005
in signal left
in signal right = left
in param wow = 0.3 smooth 0.05                                 # slow wobbling
in param flutter = 0.2 smooth 0.05                             # fast wobbling
in param drive = 1.5 min 1 max 10 scale log smooth 0.01        # how loud it is recorded
in param wear = 0.3 smooth 0.05                                # takes away the high part
in param hiss = 0 smooth 0.01                                  # noise
out signal left_out
out signal right_out
state:
    float buffer[2][4096];
    uint32_t pos;
    float phase[4];
    float dark[2][2];
    uint32_t random;
init:
    s.random = 22222u;
sample:
      const float rate[4] = { 0.53f, 0.87f, 6.3f, 9.1f };
      const float sound[2] = { left, right };
      const float cut = 1.0f - expf(-6.2831853f * 18000.0f * powf(0.11f,wear) / sr);
      const float level = powf(drive,-0.6f);
      float wave[4], late, part, out[2];
      uint32_t whole;
      for (int i=0; i<4; i++) {
        s.phase[i] += rate[i] / sr;
        if (s.phase[i] >= 1.0f) s.phase[i] -= 1.0f;
        wave[i] = sinf(6.2831853f * s.phase[i]);
      }
      late = (0.005f + 0.0042f * wow * (0.6f * wave[0] + 0.4f * wave[1]) + 0.0004f * flutter * (0.6f * wave[2] + 0.4f * wave[3])) * sr;
      whole = (uint32_t)late;
      part = late - (float)whole;
      for (int c=0; c<2; c++) {
        float a, b, x;
        s.buffer[c][s.pos & 4095u] = tanhf(sound[c] * drive) * level;
        a = s.buffer[c][(s.pos - whole) & 4095u];
        b = s.buffer[c][(s.pos - whole - 1u) & 4095u];
        s.random = s.random * 1664525u + 1013904223u;
        x = a + part * (b - a) + hiss * 0.03f * ((float)(s.random >> 8) / 8388608.0f - 1.0f);
        s.dark[c][0] += cut * (x - s.dark[c][0]);
        s.dark[c][1] += cut * (s.dark[c][0] - s.dark[c][1]);
        out[c] = s.dark[c][1];
      }
      s.pos++;
      left_out = out[0];
      right_out = out[1];
