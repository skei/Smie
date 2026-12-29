# keeps the value that comes in, until the clock goes up again. noise into it gives random steps

module hold
group modulation
in signal in
in signal clock
out signal out
state:
    float value;
    int is_up;
sample:
    if ((clock > 0.5f) && !s.is_up) s.value = in;
    s.is_up = (clock > 0.5f);
    out = s.value;
