# without the minus: -0.5 and 0.5 are both 0.5

module absolute
group math
in signal in
out signal out
sample:
    out = fabsf(in);
