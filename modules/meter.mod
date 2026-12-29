# shows how loud something is, from -60 dB to 0 dB. it is red when it is too loud

module meter
group controls
in signal in
out signal out            # the same as in
meter level
state:
    float level;
    float peak;
    float fall;
init:
    s.fall = expf(-3.0f / sr);
block:
    s.level = (s.peak > 0.001f) ? 1.0f + log10f(s.peak) / 3.0f : 0.0f;
sample:
    s.peak *= s.fall;
    if (fabsf(in) > s.peak) s.peak = fabsf(in);
    out = in;
