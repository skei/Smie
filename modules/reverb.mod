# a room, from small to very large. put it after voices, so there is only one

module reverb
group effects
tail (mix > 0.0f) ? time : 0.0f
in signal left
in signal right = left
in param size = 0.6 min 0.1 max 1
in param time = 2.5 min 0.1 max 30 unit s scale log     # until it is 60 dB lower
in param damping = 0.4                                  # how fast the high part disappears
in param mix = 0.3
out signal left_out
out signal right_out
include:
/* four short delays make each click many, and eight long ones go round, each into all the others */
static const float reverb_short[4] = { 3.01f, 4.73f, 7.93f, 10.51f };                                       /* ms */
static const float reverb_long[8] = { 29.3f, 34.7f, 41.1f, 46.9f, 53.9f, 61.3f, 68.9f, 77.7f };             /* ms, with size = 1 */
static float reverb_read(const float* buffer, uint32_t mask, uint32_t pos, float samples) {
  uint32_t whole = (uint32_t)samples;
  float part = samples - (float)whole;
  float a = buffer[(pos - whole) & mask];
  float b = buffer[(pos - whole - 1u) & mask];
  return a + part * (b - a);
}
state:
    float first[2][4][2048];
    float buffer[8][16384];
    float low[8];
    float gain[8];
    float size;      // follows the knob slowly. the pitch moves while it does
    float mix;
    float damp;
    float speed;
    float slow;
    float phase;
    float ms;
    int started;
    uint32_t pos;
init:
    s.speed = 1.0f - expf(-1.0f / (0.02f * sr));
    s.slow = 1.0f - expf(-1.0f / (0.2f * sr));
    s.ms = ((sr < 192000.0f) ? sr : 192000.0f) * 0.001f;
block:
    if (!s.started) { s.size = size; s.mix = mix; s.started = 1; }
    for (int i=0; i<8; i++) s.gain[i] = 0.35355339f * powf(10.0f,-3.0f * (reverb_long[i] * size * 0.001f + 0.001f) / time);
    s.damp = expf(-6.2831853f * 16000.0f * powf(0.04f,damping) / sr);
sample:
      float x[2], y[8];
      float a, b;
      x[0] = left + 1e-15f;                                 // never quite 0, because very small numbers are slow
      x[1] = right + 1e-15f;
      s.size += s.slow * (size - s.size);
      s.mix += s.speed * (mix - s.mix);
      for (int c=0; c<2; c++) for (int i=0; i<4; i++) {
        float* buffer = s.first[c][i];
        float old = buffer[(s.pos - (uint32_t)(s.ms * reverb_short[i] + (float)(c * 23))) & 2047u];
        float now = x[c] + 0.65f * old;
        buffer[s.pos & 2047u] = now;
        x[c] = old - 0.65f * now;
      }
      s.phase += 0.7f / sr;                                 // two of them move a little, so it doesn't ring
      if (s.phase >= 1.0f) s.phase -= 1.0f;
      a = sinf(6.2831853f * s.phase) * s.ms * 0.12f;
      for (int i=0; i<8; i++) {
        float samples = s.ms * (reverb_long[i] * s.size + 0.5f);
        if (i == 1) samples += a;
        if (i == 6) samples -= a;
        y[i] = reverb_read(s.buffer[i],16383u,s.pos,samples);
        s.low[i] = y[i] + s.damp * (s.low[i] - y[i]);
        y[i] = s.low[i];
      }
      a = y[0] + y[2] - y[4] + y[6];
      b = y[1] - y[3] + y[5] + y[7];
      for (int i=0; i<8; i++) y[i] *= s.gain[i];
      for (int step=1; step<8; step*=2) {                   // all into all, with the same energy
        for (int i=0; i<8; i++) if (!(i & step)) {
          float p = y[i], q = y[i + step];
          y[i] = p + q;
          y[i + step] = p - q;
        }
      }
      for (int i=0; i<8; i++) s.buffer[i][s.pos & 16383u] = y[i] + x[i & 1];
      s.pos += 1u;
      left_out = left + s.mix * (0.5f * a - left);
      right_out = right + s.mix * (0.5f * b - right);
