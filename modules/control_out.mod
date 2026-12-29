# moves a midi controller on something else. 1 is the modulation wheel. it is sent once at the start,
# and then only when it changes

module control_out
group midi
in param value = 0 min 0 max 1
in param number = 1 min 0 max 127 face number show whole
in param channel = 1 min 1 max 16 face number show whole
state:
    int last;             // what was sent, + 1
block:
    int now = (int)(value * 127.0f + 0.5f);
    if (now + 1 != s.last) midi_send(0xb0 + (int)(channel - 0.5f),(int)(number + 0.5f),now);
    s.last = now + 1;
