# opens a gate in time with the song, for steps, envelopes and triggers. it goes on when the song has stopped

module clock
group tempo
in param beats = 0.25 min 0.03125 max 16 face number        # how long each step is. 1 is a quarter note
in param length = 0.5 min 0.05 max 0.95                     # how much of the step the gate is open
in param swing = 0 min 0 max 0.6                            # every second step comes later
out signal gate
out signal phase          # from 0 to 1 during each step
out signal start          # opens for a moment at the start of every bar of 4 beats. goes to reset in steps
sample:
      double pair = song_beat / (2.0 * beats);
      float middle = 0.5f + 0.25f * swing;
      float p = (float)(pair - floor(pair));
      double bar = song_beat * 0.25;
      phase = (p < middle) ? p / middle : (p - middle) / (1.0f - middle);
      gate = (phase < length) ? 1.0f : 0.0f;
      start = ((bar - floor(bar)) * 4.0 < 0.03) ? 1.0f : 0.0f;
