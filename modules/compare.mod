# 1 when a is larger than b, else 0. makes a gate of anything

module compare
group math
in signal a
in signal b
out signal out
sample:
    out = (a > b) ? 1.0f : 0.0f;
