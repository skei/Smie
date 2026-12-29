# waves from a sound file, played by a phase, so phase_bend, phase_shift and sync work with them. the same files as in wavetable_file:
# each wave is 2048 samples, and a shorter file is one wave

module shape_file
group phase
uses fft wavetable
file waves
size 120 60
in signal phase
in param position = 0 min 0 max 1 smooth 0.01              # from the first wave to the last
in signal move                                              # added to the position, for an lfo or envelope
out signal out
tables:
    wavetable_wave waves[64];
    int count;
prepare:
    tables.count = wavetable_load(tables.waves,64,files.waves.left,files.waves.length);
state:
    float last;
    float step;
    float place;            // for the picture
sample:
      float step = phase - s.last;                          // it finds out by itself how fast the phase goes, so it can be bent
      float slowest;
      step = fabsf(step - floorf(step + 0.5f));
      slowest = (step < s.step) ? step : s.step;            // a jump is only one step
      s.last = phase;
      s.step = step;
      s.place = position + move;
      out = wavetable_play(tables.waves,tables.count,s.place,phase - floorf(phase),slowest);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float phase = (float)i / 64.0f;
      float x = gfx_w * (0.04f + 0.92f * phase);
      float y = gfx_h * (0.5f - 0.4f * wavetable_play(tables.waves,tables.count,s.place,phase,0.004f));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
