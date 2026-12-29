# splits the sound in low, middle and high, to do something different with each. added together again, they are as loud as before
# (linkwitz-riley, 24 dB per octave)

module bands
group filters
in signal in
in param split1 = 250 min 30 max 5000 unit Hz scale log      # between low and middle
in param split2 = 2500 min 100 max 16000 unit Hz scale log   # between middle and high
out signal low
out signal middle
out signal high
include:
/* one filter with 12 dB per octave. gives low, high, and all of it with the same delay as the two together */
typedef struct { float ic1, ic2; } bands_filter;
static float bands_run(bands_filter* f, float g, float in, float* high, float* all) {
  const float k = 1.41421356f;
  float a1 = 1.0f / (1.0f + g * (g + k));
  float v1 = a1 * (f->ic1 + g * (in - f->ic2));
  float v2 = f->ic2 + g * v1;
  f->ic1 = 2.0f * v1 - f->ic1;
  f->ic2 = 2.0f * v2 - f->ic2;
  *high = in - k * v1 - v2;
  *all = in - 2.0f * k * v1;
  return v2;
}
state:
    bands_filter first, low, high;       // the lowest split
    bands_filter second, low2, high2;    // the other one
    bands_filter delay;                  // so low is as late as the others
    float g1, g2;
    float want1, want2;
    float speed;
    int started;
init:
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
block:
    s.want1 = tanf(3.14159265f * fminf(split1,0.45f * sr) / sr);
    s.want2 = tanf(3.14159265f * fminf(fmaxf(split1,split2),0.45f * sr) / sr);
    if (!s.started) { s.g1 = s.want1; s.g2 = s.want2; s.started = 1; }
sample:
      float l, h, rest, unused;
      s.g1 += s.speed * (s.want1 - s.g1);
      s.g2 += s.speed * (s.want2 - s.g2);
      l = bands_run(&s.first,s.g1,in,&h,&unused);
      l = bands_run(&s.low,s.g1,l,&unused,&unused);
      bands_run(&s.high,s.g1,h,&rest,&unused);
      bands_run(&s.delay,s.g2,l,&unused,&low);
      l = bands_run(&s.second,s.g2,rest,&h,&unused);
      middle = bands_run(&s.low2,s.g2,l,&unused,&unused);
      bands_run(&s.high2,s.g2,h,&high,&unused);
