# a bottle that you blow across. breath is how hard, 0 to 1: use an envelope. a little is mostly air, and then it begins to sing.
# after the Synthesis ToolKit

module bottle
group physical
uses pipe
tail 0.5
in signal breath
in signal in                                                # goes into the bottle too
in param freq = 220 min 20 max 4000 unit Hz scale log       # a large bottle is low, and so is an empty one
in param noise = 0.3                                        # air
in param glass = 0.7                                        # how clean the tone is. 0 is a paper bag
out signal out
state:
    float y1, y2, x1, x2;                                   // the air in the neck goes in and out, like a weight on a spring
    float a1, a2, b;
    float dc, low;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
block:
    float hz = fminf(freq,0.2f * sr);
    float r = expf(-3.14159265f * hz * (0.09f - 0.075f * glass) / sr);
    s.a1 = 2.0f * r * cosf(6.2831853f * hz / sr);
    s.a2 = -r * r;
    s.b = 0.5f - 0.5f * r * r;
sample:
    float push = 1.15f * breath;
    float differ = push - s.y1;
    float jet = fminf(fmaxf(differ * (differ * differ - 1.0f),-1.0f),1.0f);
    float air = 3.0f * noise * breath * pipe_low(&s.low,pipe_noise(&s.seed),0.6f);
    float x = push + air * (1.0f + fminf(fabsf(differ),2.0f)) - jet * differ + in;
    float y = s.b * (x - s.x2) + s.a1 * s.y1 + s.a2 * s.y2;
    s.x2 = s.x1;
    s.x1 = x;
    s.y2 = s.y1;
    s.y1 = fminf(fmaxf(y,-8.0f),8.0f);
    out = 0.5f * pipe_no_dc(&s.dc,s.y1,sr) + 0.06f * air;
