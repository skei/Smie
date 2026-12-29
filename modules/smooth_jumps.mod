# less aliasing in a wave that jumps, also with sync, when no jump is like the last one. it measures how far the wave jumps, when wrap
# says that it does. it is two samples late, because it has to see what comes after the jump

module smooth_jumps
group building blocks
in signal in              # the wave
in signal wrap            # from the same phasor as the wave
out signal out
state:
    float x1;             // what came in before
    float x2;
    float x3;
    float w1;
    float w2;
    float more;           // for the next sample
sample:
      out = s.x2 + s.more;
      s.more = 0.0f;
      if (s.w1 > 0.0f) {
        /* the jump is between x2 and x1. a line through the samples on each side says where the wave was, right before and right after */
        float w = (s.w1 < 1.0f) ? s.w1 : 1.0f;
        float slope1 = s.x2 - s.x3;
        float slope2 = in - s.x1;
        float jump;
        if (s.w2 > 0.0f) slope1 = (wrap > 0.0f) ? 0.0f : slope2;         // there was another jump just before
        if (wrap > 0.0f) slope2 = slope1;                                // or just after
        jump = (s.x1 - slope2 * (1.0f - w)) - (s.x2 + slope1 * w);
        out += (1.0f - w) * (1.0f - w) * (0.5f * jump + (slope2 - slope1) * (1.0f - w) / 6.0f);       // the bend too, not only the jump
        s.more = w * w * (-0.5f * jump + (slope2 - slope1) * w / 6.0f);
      }
      s.x3 = s.x2;
      s.x2 = s.x1;
      s.x1 = in;
      s.w2 = s.w1;
      s.w1 = wrap;
