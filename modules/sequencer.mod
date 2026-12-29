# a step sequencer to draw in, in time with the song. drag in the large part for the notes, and click below it for on and off.
# double-click on a note for the lowest. it is also an example of a module with a mouse: and lists of values

module sequencer
group tempo
main root steps
values note 16 = 0 min 0 max 24                                # semitones above root
values on 16 = 1 min 0 max 1
in param root = 48 min 0 max 96 face number show whole         # the lowest note. 60 is the c in the middle
in param steps = 16 min 1 max 16 face number show whole
in param beats = 0.25 min 0.03125 max 4 face number            # how long each step is. 1 is a quarter note
in param length = 0.5 min 0.05 max 1                           # how much of the step the gate is open. at 1 it isn't closed between the notes
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out signal freq
out signal gate
out signal pitch                                               # semitones above root
out signal phase                                               # from 0 to 1 during each step
size 320 150
state:
    int step;        // the one that plays, or -1
    float pitch;     // of the last one that was on
sample:
      const double place = song_beat / beats;
      const double whole = floor(place);
      const int count = (int)(steps + 0.5f);
      const int plays = (free > 0.5f) || song_playing;
      int step = (int)fmod(whole,(double)count);
      if (step < 0) step += count;
      phase = (float)(place - whole);
      if (plays && (on[step] > 0.5f)) s.pitch = note[step];
      s.step = plays ? step : -1;
      gate = (plays && (on[step] > 0.5f) && ((phase < length) || (length > 0.999f))) ? 1.0f : 0.0f;
      pitch = s.pitch;
      freq = 440.0f * exp2f((floorf(root + 0.5f) + s.pitch - 69.0f) / 12.0f);
gfx:
    const float high = gfx_h - 20.0f;                          // the notes. on and off are below
    const float w = gfx_w / 16.0f;
    const float row = high / 25.0f;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    for (int i=0; i<16; i++) {
      const float x = w * (float)i;
      const float y = high - row * (note[i] + 1.0f);
      const float alpha = ((float)i < steps - 0.5f) ? 1.0f : 0.25f;
      if (i % 4 == 0) { gfx_theme(gfx_dim,0.15f); gfx_rect(x,0,w,gfx_h); }
      if (i == s.step) { gfx_theme(gfx_dim,0.35f); gfx_rect(x,0,w,gfx_h); }
      if (on[i] > 0.5f) { gfx_theme(gfx_accent,0.25f * alpha); gfx_rect(x + 1.0f,y,w - 2.0f,high - y); }
      gfx_theme((on[i] > 0.5f) ? gfx_accent : gfx_dim,alpha);
      gfx_rect(x + 1.0f,y,w - 2.0f,row);
      gfx_theme((on[i] > 0.5f) ? gfx_second : gfx_dim,((on[i] > 0.5f) ? 1.0f : 0.4f) * alpha);
      gfx_rect(x + 2.0f,high + 5.0f,w - 4.0f,12);
    }
    if (mouse_over || mouse_down) {                            // which one is it?
      const int i = (int)(fminf(fmaxf(mouse_x / w,0.0f),15.0f));
      gfx_theme(gfx_bright,0.6f);
      gfx_width(1);
      gfx_frame(w * (float)i + 0.5f,0.5f,w - 1.0f,gfx_h - 1.0f);
      gfx_theme(gfx_bright,1.0f);
      gfx_number((i < 8) ? gfx_w - 6.0f : 6.0f,14,11,(i < 8) ? 1 : -1,note[i],0);
    }
mouse:
    const float high = gfx_h - 20.0f;
    const float w = gfx_w / 16.0f;
    const int now = (int)(fminf(fmaxf(mouse_x / w,0.0f),15.0f));
    int from = (int)(fminf(fmaxf((mouse_x - mouse_move_x) / w,0.0f),15.0f));     // a fast mouse jumps over some of them
    if (mouse_begin) mouse_keep[0] = (on[now] > 0.5f) ? 0.0f : 1.0f;
    if (mouse_down && (mouse_begin || (mouse_move_x != 0.0f) || (mouse_move_y != 0.0f))) {
      for (;;) {
        if (mouse_start_y > high) on[from] = mouse_keep[0];
        else {                                                                   // on the line from where it was
          const float part = (from == now) ? 1.0f : (w * ((float)from + 0.5f) - (mouse_x - mouse_move_x)) / mouse_move_x;
          const float y = mouse_y - mouse_move_y * (1.0f - fminf(fmaxf(part,0.0f),1.0f));
          note[from] = floorf(fminf(fmaxf((high - y) / high,0.0f),0.999f) * 25.0f);
        }
        if (from == now) break;
        from += (from < now) ? 1 : -1;
      }
    }
    if (mouse_twice && (mouse_start_y <= high)) note[now] = 0.0f;
