# a pipe with a reed. breath is how hard you blow, 0 to 1: use an envelope. below about 0.5 there is no tone.
# after the Synthesis ToolKit

module clarinet
group physical
uses pipe
tail 0.3
in signal breath
in signal in                                                # goes into the pipe too
in param freq = 220 min 20 max 4000 unit Hz scale log
in param stiff = 0.5                                        # the reed
in param noise = 0.2                                        # air
in param bright = 9000 min 500 max 20000 unit Hz scale log
out signal out
state:
    pipe_line line;
    float length, want;
    float pole, low;
    float dc;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
block:
    float hz = fminf(freq,0.2f * sr);
    s.pole = pipe_pole(bright,sr);
    s.want = 0.5f * sr / hz - pipe_wait(s.pole,hz,sr);
sample:
    pipe_glide(&s.length,s.want,sr);
    float push = 0.85f * breath * (1.0f + noise * pipe_noise(&s.seed));
    float differ = -0.95f * pipe_low(&s.low,pipe_read(&s.line,s.length),s.pole) + in - push;
    float x = push + differ * fminf(fmaxf(0.7f - (0.44f - 0.26f * stiff) * differ,-1.0f),1.0f);
    pipe_write(&s.line,x);
    out = pipe_no_dc(&s.dc,x,sr);
