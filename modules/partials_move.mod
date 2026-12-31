# moves partials up or down: as notes, so it is the same tone somewhere else, or as many hz for all of them, so it becomes a bell. stretch pulls them away
# from the lowest one, or pushes them together. with partials_add, the one that is moved is a second tone

module partials_move
group partials
icon m 5 20 5 12 m 9 20 9 15 m 13 20 13 17 m 19 20 19 5 m 15.5 9 19 5 22.5 9
uses gfx
main semitones hz stretch
in partials in
in param semitones = 0 min -48 max 48
in signal move                                                 # added to semitones
in param hz = 0 min -2000 max 2000 unit Hz                     # the same number of Hz for all of them
in param stretch = 1 min 0 max 2                               # 0 puts all of them on the same place, 1 is as it is, and 2 is twice as many octaves apart
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
sample:
    if (in) {
      partials_copy(&s.made,in);
      const float up = (semitones + move) / 12.0f, low = partials_log2(in->freq), times = partials_exp2(up);
      for (int i=0; i<in->count; i++) {
        const float x = (stretch == 1.0f) ? in->hz[i] * times : partials_exp2(low + up + (partials_log2(in->hz[i]) - low) * stretch);
        s.made.hz[i] = fabsf(x + hz);                          // below 0 it turns, and comes up again
      }
      s.made.list.freq = in->freq * times;
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
