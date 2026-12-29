# what the finger does while the key is down, for keyboards that can tell: press harder for louder and brighter, and slide up or down
# for brighter or darker. put it last in the voice. on all other keyboards the sound goes through as it is

module touch
group midi
main press slide
in signal left
in signal right = left
in param press = 6 min 0 max 24 unit dB            # how much louder, with all the pressure. half as much brighter too
in param slide = 12 min 0 max 24 unit dB           # how much brighter, when the finger goes from the middle to the top
in signal more = 0                                 # more pressure, from something else. 0 to 1
out signal left_out
out signal right_out
out signal pressure                                # 0 to 1, softer than from notes
out signal moved                                   # -1 to 1, how far the finger has moved up or down since the key was hit
meter pressure
state:
    float pressure;
    float moved;
    float from;                 // where the finger was at first
    float low[2];
    float want;                 // of moved
    int   has_from;
    float slow, cut;
init:
    s.slow = 1.0f - expf(-1.0f / (0.015f * sr));
    s.cut = 1.0f - expf(-6.2831853f * fminf(1200.0f / sr,0.4f));
block:
    if (!s.has_from && (note_timbre > 0.0f)) { s.from = note_timbre; s.has_from = 1; }      // other keyboards never say anything
    s.want = s.has_from ? fminf(fmaxf(2.0f * (note_timbre - s.from),-1.0f),1.0f) : 0.0f;
sample:
    s.pressure += s.slow * (fminf(note_pressure + more,1.0f) - s.pressure);
    s.moved += s.slow * (s.want - s.moved);
    pressure = s.pressure;
    moved = s.moved;
    s.low[0] += s.cut * (left - s.low[0]);
    s.low[1] += s.cut * (right - s.low[1]);
    left_out = left;
    right_out = right;
    if ((s.pressure > 0.00001f) || (fabsf(s.moved) > 0.00001f)) {
      const float loud = expf(0.11512925f * press * s.pressure);
      const float bright = expf(0.11512925f * (slide * s.moved + 0.5f * press * s.pressure));       // only what is above 1200 Hz
      left_out = loud * (s.low[0] + bright * (left - s.low[0]));
      right_out = loud * (s.low[1] + bright * (right - s.low[1]));
    }
