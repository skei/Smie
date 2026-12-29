# how fast the key was let go, for keyboards that can tell. connect gate to the gate from notes

module key_up
group midi
in param gate
out param speed           # 0 to 1. it is 0 while the key is down
block:
    speed = (gate > 0.5f) ? 0.0f : note_release;
