# the reed of a clarinet, a thin piece of wood that lets air into the pipe. the pressure in the pipe moves it. breath is from an envelope, 0 to 1,
# back is what comes back from the pipe, and out goes into the pipe. after the Synthesis ToolKit

module reed
group physical
in signal breath
in signal back
in param stiff = 0.5
in param open = 0.7 min 0 max 1
out signal out
sample:
    float push = 0.85f * breath;
    float differ = back - push;
    out = push + differ * fminf(fmaxf(open - (0.44f - 0.26f * stiff) * differ,-1.0f),1.0f);
