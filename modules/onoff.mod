# 1 when it is on, 0 when it is off

module onoff
group controls
in param on = 0 face switch
out param out
block:
    out = (on > 0.5f) ? 1.0f : 0.0f;
