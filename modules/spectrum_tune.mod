# moves each tone in the sound to the closest note that is on. click on the keys to choose them, the same in all octaves. a chord makes anything sing that
# chord, also a train or a crowd. with keys from played, it is what you hold on the keyboard instead, and the last chord stays when you let go.
# low sounds need a longer latency in to_spectrum, so it can tell the tones from each other

module spectrum_tune
group spectrum
uses gfx widgets spectral
main amount
values off 12 = 0 min 0 max 1                                  # c, c sharp, d...
in spectrum left
in spectrum right
in param amount = 1 min 0 max 1                                # how far to the note
in param keys = 0 min 0 max 1 show clicked/played
in param octave = 0 min 0 max 1 show any/same                  # with played: the notes in all octaves, or only the ones you hold
in param fine = 0 min -100 max 100 unit ct
out spectrum left_out
out spectrum right_out
size 280 110
state:
    fft_spectrum made[2];
    spectral_tones tones[2];
    float on[128];                                             // the notes it may be
    float below[128], above[128];                              // the closest ones, or -1
    float loud[12];                                            // for the picture
block:
    if (keys < 0.5f) for (int i=0; i<128; i++) s.on[i] = (off[i % 12] < 0.5f) ? 1.0f : 0.0f;
    else if (last_note_held > 0) {
      for (int i=0; i<128; i++) s.on[i] = 0.0f;
      for (int i=0; i<last_note_held; i++) {
        const int key = (int)last_note_keys[i];
        if (octave > 0.5f) s.on[key & 127] = 1.0f;
        else for (int j=key%12; j<128; j+=12) s.on[j] = 1.0f;
      }
    }
    float last = -1.0f;
    for (int i=0; i<128; i++) { if (s.on[i] > 0.5f) last = (float)i; s.below[i] = last; }
    last = -1.0f;
    for (int i=127; i>=0; i--) { if (s.on[i] > 0.5f) last = (float)i; s.above[i] = last; }
sample:
    const fft_spectrum* in[2] = { left, right };
    for (int j=0; j<2; j++) {
      if (!in[j]) continue;
      fft_spectrum* made = &s.made[j];
      int from = 0, until;
      float hz;
      if (j == 0 || !left) for (int i=0; i<12; i++) s.loud[i] *= 0.9f;
      spectral_begin(&s.tones[j],in[j],made);
      while (spectral_next(&s.tones[j],in[j],sr,&from,&until,&hz)) {
        float move = 0.0f;
        if (hz > 25.0f) {
          const float note = 69.0f + 12.0f * log2f(hz / 440.0f) - fine * 0.01f;
          const int key = (int)gfx_limit(floorf(note),0.0f,127.0f), next = (key < 127) ? key + 1 : 127;
          const float a = s.below[key], b = s.above[next];
          float want = note;
          if (a >= 0.0f && b >= 0.0f) want = (note - a < b - note) ? a : b;
          else if (a >= 0.0f) want = a;
          else if (b >= 0.0f) want = b;
          move = hz * (powf(2.0f,(want - note) * amount / 12.0f) - 1.0f);
          if (hz < 12000.0f) {
            float most = 0.0f;
            for (int i=from; i<until; i++) most = fmaxf(most,s.tones[j].size[i]);
            const float now = 1.0f + 20.0f * log10f(sqrtf(most) * 4.0f / (float)in[j]->size + 1e-9f) / 60.0f;
            const int which = ((int)floorf(want + 0.5f) + 1200) % 12;
            if (now > s.loud[which]) s.loud[which] = (now < 1.0f) ? now : 1.0f;
          }
        }
        spectral_move(&s.tones[j],in[j],made,sr,from,until,move);
        from = until;
      }
      if (j) right_out = made;
      else left_out = made;
    }
gfx:
    float list[12] = { 0 };
    const float w = gfx_w - 8.0f, h = gfx_h - 8.0f;
    for (int i=0; i<128; i++) if (s.on[i] > 0.5f) list[i % 12] = 1.0f;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    widget_keys_draw(gfx,list,1,keys < 0.5f,4,4,w,h);
    for (int i=0; i<12; i++) {
      float x, y;
      widget_keys_place(1,i,4,4,w,h,&x,&y);
      gfx_theme(gfx_bright,0.25f + 0.75f * s.loud[i]);
      if (s.loud[i] > 0.02f) gfx_disc(x,y,w / 7.0f * 0.17f * s.loud[i] + 1.0f);
    }
mouse:
    if (keys < 0.5f) widget_keys_mouse(off,1,mouse,4,4,gfx_w - 8.0f,gfx_h - 8.0f);
