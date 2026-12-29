# a wheel or a knob on the keyboard, a midi controller. 1 is the modulation wheel.
# it works in effects too

module control
group midi
takes controller number
in param number = 1 min 0 max 127 face number show whole   # which one. 2 is breath, 11 expression, 64 the pedal
in param start = 0 min 0 max 1                  # what it is until it is moved
out param out                                   # 0 to 1
meter value
state:
    float value;
    int started;
block:
    float now = midi_controls[(int)(number + 0.5f)];
    if (now < 0.0f) now = start;
    if (!s.started) s.value = now;
    s.started = 1;
    s.value += (1.0f - expf(-(float)frames / (0.01f * sr))) * (now - s.value);    // only 128 steps, so smooth them
    out = s.value;
