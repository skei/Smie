# an envelope like in old synths: it begins fast and slows down on the way up too, so it feels quicker than the ordinary one.
# with loop on, it starts again and again while the key is down. the note goes on until it is finished

module contour
group modulation
uses gfx widgets
main attack release
tail release * 1.5f
in signal gate
in param attack = 0.01 min 0.001 max 10 unit s scale log
in param decay = 0.3 min 0.001 max 10 unit s scale log
in param sustain = 0.4 min 0 max 1
in param release = 0.3 min 0.001 max 10 unit s scale log
in param loop = 0 min 0 max 1 face switch                      # sustain is where it turns
out signal out
meter value
size 240 90 new                                                # graphs from before it had a picture show only the knobs
state:
    float value;
    float attack, decay, release;
    int stage;       // 0 = off, 1 = attack, 2 = decay and sustain, 3 = release
block:
    s.attack = 1.0f - expf(-1.4663f / (attack * sr));          // on the way to 1.3, so it is at 1 after this time
    s.decay = 1.0f - expf(-4.6f / (decay * sr));
    s.release = 1.0f - expf(-4.6f / (release * sr));
sample:
    if (gate > 0.5f) { if ((s.stage == 0) || (s.stage == 3)) s.stage = 1; }
    else if (s.stage != 0) s.stage = 3;
    if (s.stage == 1) {
      s.value += s.attack * (1.3f - s.value);
      if (s.value >= 1.0f) { s.value = 1.0f; s.stage = 2; }
    }
    else if (s.stage == 2) {
      s.value += s.decay * (sustain - s.value);
      if ((loop >= 0.5f) && (s.value <= sustain + 0.02f)) s.stage = 1;
    }
    else if (s.stage == 3) {
      s.value -= s.release * s.value;
      if (s.value < 0.0001f) { s.value = 0.0f; s.stage = 0; }
    }
    out = s.value;
    if (s.stage != 0) voice_busy = 1;
gfx:
    const widget_envelope e = { attack, -1, decay, sustain, release, -0.1833f, -0.575f, -0.575f, 10.0f, 0 };
    widget_envelope_draw(gfx,&e,s.stage,s.value,0,0,gfx_w,gfx_h);
mouse:
    const widget_envelope usual = { 0.01f, -1, 0.3f, 0.4f, 0.3f, 0, 0, 0, 10.0f, 0 };
    widget_envelope e = { attack, -1, decay, sustain, release, -0.1833f, -0.575f, -0.575f, 10.0f, 0 };
    if (widget_envelope_mouse(&e,&usual,mouse,0,0,gfx_w,gfx_h)) {
      attack = e.attack;
      decay = e.decay;
      sustain = e.sustain;
      release = e.release;
    }
