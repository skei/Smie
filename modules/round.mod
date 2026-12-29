# to the nearest step. 1 gives whole numbers

module round
group math
in signal in
in param step = 1 min 0.001 max 1000 scale log
out signal out
sample:
    out = step * floorf(in / step + 0.5f);
