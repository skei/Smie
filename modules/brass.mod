# a trumpet or a trombone. breath is how hard you blow, 0 to 1: use an envelope. lips makes the lips tighter or looser than the tone,
# and then it jumps to another one. after the Synthesis ToolKit

module brass
group physical
uses pipe
tail 0.3
in signal breath
in signal in                                                # goes into the pipe too
in param freq = 220 min 30 max 2000 unit Hz scale log
in param lips = 0 min -24 max 24 unit st
in param slide = 0 min -12 max 12 unit st                   # a longer or shorter pipe, without moving the lips
in param loose = 1 min 0.1 max 4                            # how far the lips move
out signal out
state:
    pipe_line line;
    float length, want;
    float a1, a2, gain;
    float y1, y2;
    float dc;
block:
    float hz = fminf(freq,0.2f * sr) * 0.9576f;             // the lips and the pipe agree on a tone that is a little higher than both
    s.want = 2.0f * sr / (hz * powf(2.0f,slide / 12.0f));   // twice as long as the tone, so it is the second tone of the pipe
    float w = 6.2831853f * fminf(hz * powf(2.0f,lips / 12.0f),0.3f * sr) / sr;
    float radius = expf(-0.05f * w);
    s.a1 = 2.0f * radius * cosf(w);
    s.a2 = radius * radius;
    s.gain = 40.0f * loose * (1.0f - radius) * sinf(w);         // the same at all tones
sample:
    pipe_glide(&s.length,s.want,sr);
    float push = 0.3f * breath;
    float back = 0.85f * pipe_read(&s.line,s.length) + in;
    float y = s.gain * (push - back) + s.a1 * s.y1 - s.a2 * s.y2;
    s.y2 = s.y1;
    s.y1 = y;
    float open = fminf(y * y,1.0f);
    out = pipe_no_dc(&s.dc,open * push + (1.0f - open) * back,sr);
    pipe_write(&s.line,out);
    out *= 3.0f;
