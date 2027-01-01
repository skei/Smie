# makes the sound wide and moving, as if there were several of it

module chorus
group effects
tail 0.03
in signal left
in signal right = left
in param rate = 0.4 min 0.02 max 8 unit Hz scale log
in param depth = 0.4
in param mix = 0.5
out signal left_out
out signal right_out
include:
static float chorus_read(const float* buffer, uint32_t pos, float samples) {
  uint32_t whole = (uint32_t)samples;
  float part = samples - (float)whole;
  float a = buffer[(pos - whole) & 8191u];
  float b = buffer[(pos - whole - 1u) & 8191u];
  return a + part * (b - a);
}
state:
    float buffer[2][8192];
    float phase;
    float depth;     // these follow the knobs in about 20 ms
    float mix;
    float speed;
    int started;
    uint32_t pos;
init:
    s.phase = copy_start;
    s.speed = 1.0f - expf(-1.0f / (0.02f * sr));
block:
    if (!s.started) { s.depth = depth; s.mix = mix; s.started = 1; }
sample:
      float ms = ((sr < 192000.0f) ? sr : 192000.0f) * 0.001f;
      float wet[2] = { 0.0f, 0.0f };
      s.depth += s.speed * (depth - s.depth);
      s.mix += s.speed * (mix - s.mix);
      s.buffer[0][s.pos & 8191u] = left;
      s.buffer[1][s.pos & 8191u] = right;
      for (int i=0; i<6; i++) {
        float t = s.phase + (float)i / 6.0f;                // every other one goes to the right
        if (t >= 1.0f) t -= 1.0f;
        t = 0.5f + 0.5f * sinf(6.2831853f * t);
        wet[i & 1] += chorus_read(s.buffer[i & 1],s.pos,ms * (7.0f + 1.7f * (float)i + 8.0f * s.depth * t));
      }
      s.pos += 1u;
      s.phase += rate / sr;
      if (s.phase >= 1.0f) s.phase -= 1.0f;
      left_out = left + s.mix * (0.6f * wet[0] - left);
      right_out = right + s.mix * (0.6f * wet[1] - right);
