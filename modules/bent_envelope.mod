# an envelope that you draw: drag the corners, and drag the lines between them to bend them. up slowly and then fast, or the other way around. it stays at the
# top for as long as hold says, and at the level of sustain while the key is down. a double-click takes one of them back

module bent_envelope
group modulation
uses gfx widgets
main attack release
tail release
in signal gate
in param attack = 0.01 min 0.0005 max 10 unit s scale log
in param hold = 0 min 0 max 10 unit s
in param decay = 0.4 min 0.001 max 10 unit s scale log
in param sustain = 0.5 min 0 max 1
in param release = 0.5 min 0.001 max 10 unit s scale log
in param bend_attack = 0 min -1 max 1                          # below 0 it begins fast, and above 0 slowly
in param bend_decay = -0.6 min -1 max 1
in param bend_release = -0.6 min -1 max 1
in param high = 1 min -20000 max 20000 face number             # what the top is
out signal out
meter value
size 260 110
state:
    float value;
    float from;                                                // how high it was when this part began
    float place;                                               // in the part
    int stage;                                                 // 0 = off, 1 = attack and hold, 2 = decay and sustain, 3 = release
sample:
    const int is_open = (gate > 0.5f);
    if (is_open && ((s.stage == 0) || (s.stage == 3))) { s.stage = 1; s.from = s.value; s.place = 0.0f; }
    if (!is_open && ((s.stage == 1) || (s.stage == 2))) { s.stage = 3; s.from = s.value; s.place = 0.0f; }
    if (s.stage == 1) {
      if (s.place < 1.0f) {
        s.place += 1.0f / (attack * sr);
        s.value = s.from + (1.0f - s.from) * widget_bend(widget_limit(s.place),bend_attack);
      }
      else s.place += 1.0f / (fmaxf(hold,1e-5f) * sr);
      if (s.place >= ((hold > 0.0005f) ? 2.0f : 1.0f)) { s.stage = 2; s.place = 0.0f; }
    }
    else if (s.stage == 2) {
      if (s.place < 1.0f) {
        s.place += 1.0f / (decay * sr);
        s.value = 1.0f - (1.0f - sustain) * widget_bend(widget_limit(s.place),bend_decay);
      }
      else s.value += (sustain - s.value) * fminf(100.0f / sr,1.0f);                    // the knob can be turned while a note is held
    }
    else if (s.stage == 3) {
      s.place += 1.0f / (release * sr);
      s.value = s.from * (1.0f - widget_bend(widget_limit(s.place),bend_release));
      if (s.place >= 1.0f) { s.value = 0.0f; s.stage = 0; }
    }
    out = s.value * high;
    if (s.stage != 0) voice_busy = 1;
gfx:
    const widget_envelope e = { attack, hold, decay, sustain, release, bend_attack, bend_decay, bend_release, 10.0f, 1 };
    widget_envelope_draw(gfx,&e,s.stage,s.value,0,0,gfx_w,gfx_h);
mouse:
    const widget_envelope usual = { 0.01f, 0.0f, 0.4f, 0.5f, 0.5f, 0, 0, 0, 10.0f, 1 };
    widget_envelope e = { attack, hold, decay, sustain, release, bend_attack, bend_decay, bend_release, 10.0f, 1 };
    if (widget_envelope_mouse(&e,&usual,mouse,0,0,gfx_w,gfx_h)) {
      attack = e.attack;
      hold = e.hold;
      decay = e.decay;
      sustain = e.sustain;
      release = e.release;
      bend_attack = e.bend_attack;
      bend_decay = e.bend_decay;
      bend_release = e.bend_release;
    }
