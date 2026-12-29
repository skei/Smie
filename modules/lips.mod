# the lips on a trumpet. they swing at their own frequency, and open for the air. breath is from an envelope, 0 to 1,
# back is what comes back from the pipe, and out goes into the pipe. after the Synthesis ToolKit

module lips
group physical
in signal breath
in signal back
in param freq = 220 min 20 max 5000 unit Hz scale log
in param loose = 1 min 0.1 max 4                            # how far they move
out signal out
state:
    float a1, a2, gain;
    float y1, y2;
block:
    float hz = fminf(freq,0.3f * sr);
    float w = 6.2831853f * hz / sr;
    float radius = expf(-0.05f * w);
    s.a1 = 2.0f * radius * cosf(w);
    s.a2 = radius * radius;
    s.gain = 40.0f * loose * (1.0f - radius) * sinf(w);      // the same at all tones
sample:
    float push = 0.3f * breath;
    float y = s.gain * (push - back) + s.a1 * s.y1 - s.a2 * s.y2;
    s.y2 = s.y1;
    s.y1 = y;
    float open = fminf(y * y,1.0f);
    out = open * push + (1.0f - open) * back;
