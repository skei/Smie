# a whistle with a pea in it, like the ones judges have. breath is how hard you blow, 0 to 1: use an envelope. with little air the pea lies still.
# after the Synthesis ToolKit

module whistle
group physical
uses pipe
main pea noise
in signal breath
in param freq = 2400 min 50 max 10000 unit Hz scale log
in param pea = 0.5                                          # how much it is heard. 0: there is no pea
in param weight = 0.5                                       # of the pea. a light one goes around faster
in param noise = 0.25                                       # air
in param bend = 0.25                                        # how much the tone goes down with less air
out signal out
out signal place                                            # of the pea, 0 to 1. 1 is in front of the hole
state:
    float phase, angle, speed;
    float near, low;
    float gust, gust_speed, gust_level;                     // the air isn't even
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
    s.gust_speed = 250.0f / sr;
    s.gust_level = 0.5f * sqrtf(2.0f / s.gust_speed);       // as strong at all sample rates
sample:
    float blow = fminf(fmaxf(breath,0.0f),1.5f);
    float air = pipe_noise(&s.seed);
    s.gust += (air * s.gust_level - s.gust) * s.gust_speed;
    float push = blow * blow * (4500.0f - 1500.0f * weight) * (1.0f + s.gust);      // the pea is pushed around in a circle, but it is heavy, and rolls back
    s.speed += (push - 28.0f * s.speed - (900.0f + 900.0f * weight) * sinf(s.angle)) / sr;
    s.angle += s.speed / sr;
    if (s.angle > 3.1415927f) s.angle -= 6.2831853f;
    if (s.angle < -3.1415927f) s.angle += 6.2831853f;
    float turn = 0.5f - 0.5f * cosf(s.angle);               // it lies still at the bottom, and the hole is at the top
    s.near += (turn * turn * turn - s.near) * fminf(1500.0f / sr,1.0f);
    place = s.near;
    float loud = 1.0f - pea * (0.7f - 1.2f * s.near);
    float hz = freq * fmaxf(1.0f + bend * (fminf(blow,1.0f) - 1.0f) + 0.12f * pea * (0.3f - s.near),0.0f);
    s.phase += fminf(hz,0.45f * sr) / sr;
    s.phase -= floorf(s.phase);
    s.low += (air - s.low) * fminf(6.2831853f * 1.5f * hz / sr,1.0f);
    out = 0.4f * blow * blow * loud * loud * (sinf(6.2831853f * s.phase) + noise * s.low);
