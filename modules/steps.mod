# eight values, one after the other. a new one each time the clock goes up. lfo with shape 3 can be the clock

module steps
group modulation
main length depth
in signal clock
in signal reset           # begins again when it goes up
in param length = 8 min 1 max 8 face number show whole
in param step1 = 0 min -1 max 1
in param step2 = 0 min -1 max 1
in param step3 = 0 min -1 max 1
in param step4 = 0 min -1 max 1
in param step5 = 0 min -1 max 1
in param step6 = 0 min -1 max 1
in param step7 = 0 min -1 max 1
in param step8 = 0 min -1 max 1
in param depth = 1 min 0 max 5000
out signal out            # the value, times depth
out signal exact          # the same, but it jumps at once. for semitones in note_out
state:
    int step;        // 0 is before the first
    int clock_up;
    int reset_up;
    float smooth;    // 1 ms, so it doesn't click
    float speed;
init:
    s.speed = 1.0f - expf(-1.0f / (0.001f * sr));
sample:
      const float steps[8] = { step1, step2, step3, step4, step5, step6, step7, step8 };
      int count = (int)(length + 0.5f);
      if ((reset > 0.5f) && !s.reset_up) s.step = 0;
      s.reset_up = (reset > 0.5f);
      if ((clock > 0.5f) && !s.clock_up) s.step = (s.step >= count) ? 1 : s.step + 1;
      s.clock_up = (clock > 0.5f);
      const float value = steps[(s.step > 0) ? s.step - 1 : 0];
      s.smooth += s.speed * (value - s.smooth);
      out = s.smooth * depth;
      exact = value * depth;
