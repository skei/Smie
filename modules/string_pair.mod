# two strings side by side, a little out of tune with each other, like a mandolin. each time the gate opens they are plucked. or put a sound in.
# place is where: near the end it is thin, and moving it sounds too. with buzz the string gets shorter when it swings one way, like on a sitar

module string_pair
group physical
main place ring buzz
uses pipe
tail ring
in signal gate
in signal in                                                # goes into the strings too
in param freq = 220 min 20 max 4000 unit Hz scale log
in param apart = 5 min 0 max 100                            # how far out of tune, in cents
in param place = 0.15 min 0.01 max 0.5                      # 0.5 is the middle
in param hard = 0.7                                         # a finger or a pick
in param ring = 4 min 0.05 max 40 unit s scale log          # until it is 60 dB softer
in param bright = 7000 min 500 max 20000 unit Hz scale log
in param buzz = 0
in param pluck = 1
out signal left
out signal right
state:
    pipe_line one, two;
    float length1, length2, want1, want2;
    float pole, low1, low2, keep;
    float last1, last2, at;
    float burst, soft, soft2, dc1, dc2;
    uint32_t seed;
    int was_open;
init:
    s.seed = 1u + copy_seed;
block:
    float hz = fminf(freq,0.2f * sr);
    float cents = powf(2.0f,apart / 2400.0f);
    float w = 6.2831853f * hz / sr;
    s.pole = pipe_pole(bright,sr);
    float wait = pipe_wait(s.pole,hz,sr);
    float less = (1.0f - s.pole) / sqrtf(1.0f - 2.0f * s.pole * cosf(w) + s.pole * s.pole);
    s.want1 = sr / (hz * cents) - wait;
    s.want2 = sr * cents / hz - wait;
    s.keep = fminf(powf(0.001f,1.0f / (hz * ring)) / less,0.99995f);     // the lowest tone rings as long as it should
sample:
    pipe_glide(&s.length1,s.want1,sr);
    pipe_glide(&s.length2,s.want2,sr);
    pipe_glide(&s.at,place,sr);
    if ((gate > 0.5f) && !s.was_open) s.burst = s.length1;
    s.was_open = (gate > 0.5f);
    float push = 0.0f;
    if (s.burst > 0.0f) { push = pluck * pipe_noise(&s.seed); s.burst -= 1.0f; }
    float finger = pipe_pole(300.0f * powf(60.0f,hard),sr);
    push = 0.7f * powf(1.0f - finger,-0.7f) * pipe_low(&s.soft2,pipe_low(&s.soft,push,finger),finger) + in;      // softer isn't quieter
    float a = s.length1 * (1.0f - 0.04f * buzz * fminf(fmaxf(s.last1,0.0f),1.0f));
    float b = s.length2 * (1.0f - 0.04f * buzz * fminf(fmaxf(s.last2,0.0f),1.0f));
    s.last1 = s.keep * pipe_low(&s.low1,pipe_read(&s.one,a),s.pole);
    s.last2 = s.keep * pipe_low(&s.low2,pipe_read(&s.two,b),s.pole);
    pipe_write(&s.one,s.last1 + push);
    pipe_write(&s.two,s.last2 + push);
    float x = s.last1 - pipe_read(&s.one,s.length1 * s.at);              // what is heard is missing the tones that don't move there
    float y = s.last2 - pipe_read(&s.two,s.length2 * s.at);
    x = pipe_no_dc(&s.dc1,x,sr);
    y = pipe_no_dc(&s.dc2,y,sr);
    left = 0.5f * x + 0.2f * y;
    right = 0.5f * y + 0.2f * x;
