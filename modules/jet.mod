# the air from the mouth, that goes in and out of the hole in a flute. it bends the sound like x*x*x - x, and is also good for destroying things.
# after the Synthesis ToolKit

module jet
group physical
in signal in
in param push = 1 min 0 max 4
out signal out
sample:
    float x = in * push;
    out = fminf(fmaxf(x * (x * x - 1.0f),-1.0f),1.0f);
