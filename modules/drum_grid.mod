# eight rows with sixteen steps to click in, for drums. each row has its own gate. drag to fill in more at a time.
# it is in time with the song, and the lowest row is gate1

module drum_grid
group tempo
uses gfx widgets
main steps swing
values hit 128 = 0 min 0 max 1                                 # 16 for each row
in param steps = 16 min 1 max 16 face number show whole
in param beats = 0.25 min 0.03125 max 4 face number            # how long each step is. 1 is a quarter note
in param swing = 0 min 0 max 0.6                               # every second step comes later
in param length = 0.5 min 0.05 max 0.95                        # how much of the step the gate is open
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out signal gate1                                               # the lowest row
out signal gate2
out signal gate3
out signal gate4
out signal gate5
out signal gate6
out signal gate7
out signal gate8
size 320 168
state:
    int step;        // the one that plays, or -1
sample:
      const double pair = song_beat / (2.0 * beats);
      const double pairs = floor(pair);
      const float middle = 0.5f + 0.25f * swing;
      const float p = (float)(pair - pairs);
      const int second = (p >= middle);
      const float phase = second ? (p - middle) / (1.0f - middle) : p / middle;
      const double count = floor(steps + 0.5);
      int step = (int)fmod(pairs * 2.0 + (double)second,count);
      if (step < 0) step += (int)count;
      s.step = ((free > 0.5f) || song_playing) ? step : -1;
      const float open = ((s.step >= 0) && (phase < length)) ? 1.0f : 0.0f;
      gate1 = open * hit[step];
      gate2 = open * hit[step + 16];
      gate3 = open * hit[step + 32];
      gate4 = open * hit[step + 48];
      gate5 = open * hit[step + 64];
      gate6 = open * hit[step + 80];
      gate7 = open * hit[step + 96];
      gate8 = open * hit[step + 112];
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    widget_cells_draw(gfx,hit,16,8,16,(int)(steps + 0.5f),s.step,0,0,gfx_w,gfx_h);
mouse:
    widget_cells_mouse(hit,16,8,16,2,mouse,0,0,gfx_w,gfx_h);
