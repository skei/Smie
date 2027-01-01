# a flute. breath is how hard you blow, 0 to 1: use an envelope. with another jet it jumps to other tones, like when you blow too hard.
# after the Synthesis ToolKit

module flute
group physical
uses pipe
tail 0.3
in signal breath
in signal in                                                # goes into the pipe too
in param freq = 440 min 20 max 4000 unit Hz scale log
in param jet = 0.32 min 0.05 max 0.6                        # how long the air uses from the mouth to the edge
in param noise = 0.15                                       # air
in param bright = 3000 min 500 max 15000 unit Hz scale log
out signal out
state:
    pipe_line line, air;
    float length, want;
    float pole, low;
    float dc, jet_dc;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
block:
    float hz = fminf(freq,0.2f * sr) * (2.0f / 3.0f);       // it is blown so hard that the third tone of the pipe is heard, so the pipe is longer
    s.pole = pipe_pole(bright,sr);
    s.want = sr / hz * (1.0104f + hz * 0.000009f) - pipe_wait(s.pole,hz,sr);
sample:
    pipe_glide(&s.length,s.want,sr);
    float push = 1.3f * breath * (1.0f + noise * pipe_noise(&s.seed));
    float back = -pipe_low(&s.low,pipe_read(&s.line,s.length),s.pole);
    float x = pipe_read(&s.air,s.length * jet);
    pipe_write(&s.air,push - 0.5f * back);
    x = fminf(fmaxf(x * (x * x - 1.0f),-1.0f),1.0f);
    x = pipe_no_dc(&s.jet_dc,x,sr) + 0.5f * back + in;
    pipe_write(&s.line,x);
    out = 0.5f * pipe_no_dc(&s.dc,x,sr);
