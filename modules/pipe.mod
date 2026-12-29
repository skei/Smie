# a pipe, or a string: what goes in comes out at the other end, a little later. put it in a loop with reed, jet, lips or bow,
# and it is an instrument. part is how much of a period it is: 0.5 for a pipe with a reed

module pipe
group physical
uses pipe
tail 0.5
in signal in
in param freq = 220 min 20 max 10000 unit Hz scale log
in param part = 1 min 0.02 max 2
in param bounce = 0.95 min -1 max 1                         # how much is left when it comes out. below 0 it is turned upside down
in param bright = 6000 min 200 max 20000 unit Hz scale log  # what is higher than this gets lost on the way
out signal out
state:
    pipe_line line;
    float length;
    float want;
    float pole;
    float low;
block:
    float hz = fminf(freq,0.3f * sr);                       // from another module it can be anything
    s.pole = pipe_pole(bright,sr);
    s.want = part * sr / hz - pipe_wait(s.pole,hz,sr);
early:
    pipe_glide(&s.length,s.want,sr);
    out = bounce * pipe_low(&s.low,pipe_read(&s.line,s.length),s.pole);
sample:
    pipe_write(&s.line,in);
