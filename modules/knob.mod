# a knob in the graph. connect it to params in other modules, as many as you want

module knob
group controls
in param value = 0.5
in param low = 0 min -20000 max 20000 face none       # what comes out when the knob is all the way down
in param high = 1 min -20000 max 20000 face none      # and all the way up
out param out
block:
    out = low + value * (high - low);

