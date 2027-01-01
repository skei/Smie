# the hair of a bow, on a string: it holds the string, until it slips. speed is from an envelope, 0 to 1. string is how fast the string moves
# there, from the pipes on both sides, and out goes to both of them. after the Synthesis ToolKit

module bow
group physical
uses pipe
in signal speed
in signal string
in param pressure = 0.75
in param rough = 0.1                                       # the hair isn't smooth. it helps the tone to begin
out signal out
state:
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
sample:
    float slip = 0.18f * speed * (1.0f + rough * pipe_noise(&s.seed)) - string;
    float hold = powf(fabsf((slip + 0.001f) * (5.0f - 4.0f * pressure)) + 0.75f,-4.0f);
    out = slip * fminf(fmaxf(hold,0.01f),0.98f) * fminf(fabsf(speed) * 20.0f,1.0f);      // lifted from the string when it is still
