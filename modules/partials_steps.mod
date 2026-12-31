# plays the partials one after the other, in time with the song: an arpeggio inside the tone. partials_ring after it lets them ring on

module partials_steps
group partials
icon m 3 19 8 19 m 8 14 13 14 m 13 9 18 9 m 18 4 22 4
uses gfx
main beats many depth
in partials in
in param order = 0 min 0 max 5 show up/down/both/random/pairs/chords    # pairs is two with an octave between them, and chords is three
in param beats = 0.25 min 0.03125 max 4 face number            # how long each step is. 1 is a quarter note
in param many = 8 min 2 max 64 face number show whole          # how many of the lowest ones that take part
in param depth = 1 min 0 max 1                                 # how much softer the others are. 1 is silent
in param length = 0.8 min 0.05 max 1                           # how much of the step it is heard
in param soft = 20 min 0 max 500 unit ms                       # how slowly they come and go
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float loud[partials_most];
sample:
    if (in) {
      partials_copy(&s.made,in);
      const int all = (int)(many + 0.5f), how = (int)(order + 0.5f), goes = (free > 0.5f) || song_playing;
      const double at = song_beat / beats, whole = floor(at);
      const float part = (float)(at - whole);
      int first = -1, second = -1, third = -1;
      if (goes && (part < length)) {
        const int round = (how == 2) ? 2 * all - 2 : all;
        int i = (int)(whole - floor(whole / round) * round);
        if (how == 1) i = all - 1 - i;
        if ((how == 2) && (i >= all)) i = round - i;
        if (how == 3) i = (int)(partials_chance((uint32_t)(int64_t)whole + 1000u) * (float)all);
        first = i;
        if (how == 4) second = i * 2 + 1;
        if (how == 5) { second = i + 2; third = i + 4; }
      }
      const float follow = (soft < 0.5f) ? 1.0f : 1.0f - partials_exp2(-3321.928f * (float)in->frames / (soft * sr));
      for (int i=0; i<in->count; i++) {
        const float want = ((i == first) || (i == second) || (i == third)) ? 1.0f : 1.0f - depth;
        s.loud[i] += (want - s.loud[i]) * follow;
        s.made.level[i] *= s.loud[i];
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
