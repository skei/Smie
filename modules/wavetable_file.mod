# a wavetable from a sound file, where each wave is 2048 samples, as most synths use. a shorter file is one wave.
# other sounds work too: they are cut in pieces of that length. at most 64 waves, spread evenly, if there are more

module wavetable_file
group sources
uses fft wavetable
file waves
size 120 60
in param freq = 110 min 20 max 10000 unit Hz scale log
in param position = 0 min 0 max 1 smooth 0.01
in signal fm                                                # added to the frequency, in Hz
in signal move                                              # added to the position, for an lfo or envelope
out signal out
tables:
    wavetable_wave waves[64];
    int count;
prepare:
    tables.count = wavetable_load(tables.waves,64,files.waves.left,files.waves.length);
state:
    float phase;
    float moved;            // for the picture
init:
    s.phase = copy_start;
sample:
      float step = (freq + fm) / sr;
      step = (step > -0.5f) ? ((step < 0.5f) ? step : 0.5f) : -0.5f;
      float place = position + move;
      s.moved = move;
      out = wavetable_play(tables.waves,tables.count,place,s.phase,step);
      s.phase += step;
      s.phase -= floorf(s.phase);
      if (s.phase >= 1.0f) s.phase = 0.0f;
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    const float place = position + s.moved;                 // also when no notes are played
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float phase = (float)i / 64.0f;
      float x = gfx_w * (0.04f + 0.92f * phase);
      float y = gfx_h * (0.5f - 0.4f * wavetable_play(tables.waves,tables.count,place,phase,0.004f));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
    gfx_theme(gfx_dim,0.5f);                                // where we are
    gfx_rect(gfx_w * 0.04f,gfx_h - 4.0f,gfx_w * 0.92f,2.0f);
    gfx_theme(gfx_accent,1.0f);
    gfx_rect(gfx_w * 0.04f + (gfx_w * 0.92f - 6.0f) * fminf(fmaxf(place,0.0f),1.0f),gfx_h - 4.0f,6.0f,2.0f);
mouse:
    // drag to another wave: to the right or up is further
    if (mouse_begin) mouse_keep[0] = position;
    if (mouse_down) position = fminf(fmaxf(mouse_keep[0] + (mouse_x - mouse_start_x - mouse_y + mouse_start_y) / gfx_w,0.0f),1.0f);
