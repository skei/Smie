# a pipe with a reed somewhere along it. breath is how hard you blow, 0 to 1: use an envelope. in the middle it is hollow.
# nearer an end it jumps to higher tones. move it while it plays.
# after the Synthesis ToolKit

module saxophone
group physical
main place stiff
uses pipe
tail 0.3
in signal breath
in signal in                                                # goes into the pipe too
in param freq = 220 min 20 max 4000 unit Hz scale log
in param place = 0.42 min 0.1 max 0.9                         # where the reed is, from one end to the other
in param stiff = 0.3                                        # the reed
in param noise = 0.2                                        # air
in param bright = 3500 min 500 max 20000 unit Hz scale log
out signal out
state:
    pipe_line first, second;                                // one on each side of the reed
    float length, want, at;
    float pole, low;
    float dc;
    float slope, hard;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
block:
    s.slope = 0.2f + 0.3f * stiff;
    s.hard = powf(0.29f / s.slope,0.8f);                    // a stiff reed needs less to begin
    float hz = fminf(freq,0.1f * sr);
    s.pole = pipe_pole(bright,sr);
    s.want = sr / hz - pipe_wait(s.pole,hz,sr);
sample:
    pipe_glide(&s.length,s.want,sr);
    pipe_glide(&s.at,place,sr);
    float push = s.hard * (0.6f + 0.2f * fminf(breath,1.5f)) * fminf(fmaxf(breath,0.0f) * 2.5f,1.0f) * (1.0f + noise * pipe_noise(&s.seed));
    float back = -0.95f * pipe_low(&s.low,pipe_read(&s.first,s.length * (1.0f - s.at)),s.pole);
    float x = back - pipe_read(&s.second,s.length * s.at);
    float differ = push - x;
    pipe_write(&s.second,back);
    pipe_write(&s.first,push - differ * fminf(fmaxf(0.7f + s.slope * differ,-1.0f),1.0f) - back + in);
    out = 0.6f * pipe_no_dc(&s.dc,x,sr) / s.hard;
