# the same as knob, but looks like a slider

module slider
group controls
in param value = 0.5 face slider
in param low = 0 min -20000 max 20000 face none       # what comes out to the left
in param high = 1 min -20000 max 20000 face none      # and to the right
out param out
block:
    out = low + value * (high - low);
