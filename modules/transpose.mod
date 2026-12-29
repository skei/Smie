# a frequency, up or down. use one for each oscillator to detune them

module transpose
group midi
in param freq = 440 min 1 max 20000 unit Hz scale log
in param semitones = 0 min -48 max 48
in param cents = 0 min -100 max 100
out param out
block:
    out = freq * powf(2.0f,(semitones + cents * 0.01f) / 12.0f);
