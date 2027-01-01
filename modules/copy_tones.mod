# gives each copy its own overtone, in a container that has several of what is inside. for bells, and for many filters that ring

module copy_tones
group modulation
in param freq = 110 min 1 max 20000 unit Hz scale log
in param spacing = 1 min 0 max 4             # 1 = all the overtones, 2 = every other one
in param stretch = 1 min 0.5 max 2           # more than 1: they get further and further apart, like metal
in param fall = 0.5 min 0 max 2              # how much softer the high ones are. 0 = not at all
out param out
out param level                              # for the volume of each
block:
    float tone = 1.0f + (float)copy_number * spacing;
    out = fminf(freq * powf(tone,stretch),20000.0f);
    level = powf(tone,-fall);
