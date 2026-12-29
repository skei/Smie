# the simplest filter there is, 6 dB per octave. low and high are the same as in, when they are added together

module one_pole
group building blocks
in signal in
in param cutoff = 1000 min 1 max 20000 unit Hz scale log
out signal low
out signal high
state:
    float z;
    float a;
block:
    s.a = 1.0f - expf(-6.2831853f * cutoff / sr);
sample:
      s.z += s.a * (in - s.z);
      low = s.z;
      high = in - s.z;
