# bass, middle and treble: makes parts of the sound louder or softer

module eq
group filters
main low mid high
in signal in
in param low = 0 min -18 max 18 unit dB
in param low_freq = 150 min 30 max 1000 unit Hz scale log         # below this
in param mid = 0 min -18 max 18 unit dB
in param mid_freq = 1000 min 100 max 8000 unit Hz scale log       # around this
in param mid_width = 1.5 min 0.2 max 6 scale log                  # in octaves
in param high = 0 min -18 max 18 unit dB
in param high_freq = 5000 min 1000 max 16000 unit Hz scale log    # above this
out signal out
include:
/* three state variable filters after each other. a is the square root of how much louder */
static void eq_step(float* z, float in, float g, float k, float* band, float* low) {
  float a1 = 1.0f / (1.0f + g * (g + k));
  float v3 = in - z[1];
  float v1 = a1 * (z[0] + g * v3);
  float v2 = z[1] + g * v1;
  z[0] = 2.0f * v1 - z[0];
  z[1] = 2.0f * v2 - z[1];
  *band = v1;
  *low = v2;
}
static float eq_tan(float f, float sr) { return tanf(3.14159265f * ((f < 0.45f * sr) ? f : 0.45f * sr) / sr); }
state:
    float z[6];
    float want[7];   // from the knobs, and what follows them in about 5 ms, so they don't click
    float now[7];
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.005f * sr));
block:
    s.want[0] = powf(10.0f,low * 0.025f);
    s.want[1] = eq_tan(low_freq,sr);
    s.want[2] = powf(10.0f,mid * 0.025f);
    s.want[3] = eq_tan(mid_freq,sr);
    s.want[4] = 2.0f * sinhf(0.34657359f * mid_width);
    s.want[5] = powf(10.0f,high * 0.025f);
    s.want[6] = eq_tan(high_freq,sr);
    if (!s.started) { memcpy(s.now,s.want,sizeof(s.now)); s.started = 1; }
sample:
      float band, bottom, x, a, k;
      for (int i=0; i<7; i++) s.now[i] += s.speed * (s.want[i] - s.now[i]);
      a = s.now[0];
      k = 1.41421356f;
      eq_step(&s.z[0],in,s.now[1] / sqrtf(a),k,&band,&bottom);
      x = in + k * (a - 1.0f) * band + (a * a - 1.0f) * bottom;
      a = s.now[2];
      k = s.now[4] / a;
      eq_step(&s.z[2],x,s.now[3],k,&band,&bottom);
      x = x + k * (a * a - 1.0f) * band;
      a = s.now[5];
      k = 1.41421356f;
      eq_step(&s.z[4],x,s.now[6] * sqrtf(a),k,&band,&bottom);
      out = a * a * x + k * (1.0f - a) * a * band + (1.0f - a * a) * bottom;
