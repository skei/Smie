# goes up when the gate opens, down to the sustain level, and to 0 when the gate closes.
# the note goes on until it is finished

module envelope
group modulation
uses gfx widgets
tail release
in signal gate
in param attack = 0.005 min 0.001 max 10 unit s scale log
in param decay = 0.3 min 0.001 max 10 unit s scale log
in param sustain = 0.5 min 0 max 1
in param release = 0.3 min 0.001 max 10 unit s scale log
out signal out
meter value
size 240 90 new                                                # graphs from before it had a picture show only the knobs
include:
/* how much to move each sample, to come within 0.1 % in this time */
static float envelope_speed(float seconds, float sr) { return 1.0f - expf(-6.9f / (seconds * sr)); }
state:
    float value;
    float attack;
    float decay;
    float release;
    int stage;       // 0 = off, 1 = attack, 2 = decay and sustain, 3 = release
block:
    s.attack = 1.0f / (attack * sr);
    s.decay = envelope_speed(decay,sr);
    s.release = envelope_speed(release,sr);
sample:
    if (gate > 0.5f) { if ((s.stage == 0) || (s.stage == 3)) s.stage = 1; }
    else if (s.stage != 0) s.stage = 3;
    if (s.stage == 1) {
      s.value += s.attack;
      if (s.value >= 1.0f) { s.value = 1.0f; s.stage = 2; }
    }
    else if (s.stage == 2) s.value += s.decay * (sustain - s.value);
    else if (s.stage == 3) {
      s.value -= s.release * s.value;
      if (s.value < 0.0001f) { s.value = 0.0f; s.stage = 0; }
    }
    out = s.value;
    if (s.stage != 0) voice_busy = 1;
gfx:
    const widget_envelope e = { attack, -1, decay, sustain, release, 0, -0.8625f, -0.8625f, 10.0f, 0 };
    widget_envelope_draw(gfx,&e,s.stage,s.value,0,0,gfx_w,gfx_h);
mouse:
    const widget_envelope usual = { 0.005f, -1, 0.3f, 0.5f, 0.3f, 0, 0, 0, 10.0f, 0 };
    widget_envelope e = { attack, -1, decay, sustain, release, 0, -0.8625f, -0.8625f, 10.0f, 0 };
    if (widget_envelope_mouse(&e,&usual,mouse,0,0,gfx_w,gfx_h)) {
      attack = e.attack;
      decay = e.decay;
      sustain = e.sustain;
      release = e.release;
    }
