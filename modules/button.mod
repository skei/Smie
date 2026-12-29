# 1 while it is held down, then 0. connect it to a gate

module button
group controls
in param down = 0 face button
out param out
block:
    out = (down > 0.5f) ? 1.0f : 0.0f;
