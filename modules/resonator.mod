# rings when something hits it, like a bell or a drum. put a trigger or noise into several of them, with different tones

module resonator
group filters
tail ring
in signal in
in param freq = 440 min 20 max 12000 unit Hz scale log
in param ring = 1 min 0.01 max 20 unit s scale log          # until it is 60 dB softer
out signal out
state:
    float real;
    float imag;
sample:
      float f = (freq < 0.45f * sr) ? freq : 0.45f * sr;
      float keep = expf(-6.9078f / (ring * sr));
      float c = keep * cosf(6.2831853f * f / sr);
      float n = keep * sinf(6.2831853f * f / sr);
      float real = c * s.real - n * s.imag + in * (1.0f - keep) * 2.0f;
      s.imag = n * s.real + c * s.imag;
      s.real = real;
      out = s.imag;
