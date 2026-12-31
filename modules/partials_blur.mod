# how loud each partial is, wanders by itself. slowly it is a sound that is never the same, and fast it is breath and noise with a pitch, because each
# sine becomes a small band of noise

module partials_blur
group partials
icon d 4 18 1.3 d 8 13 1.3 d 11 19 1.3 d 13 8 1.3 d 17 15 1.3 d 20 6 1.3 d 20 20 1.3
uses gfx
main amount speed
in partials in
in param amount = 0.7 min 0 max 1                              # how much of it. an envelope that falls fast makes a breath at the beginning
in param speed = 3 min 0.05 max 300 unit Hz scale log          # below about 10 it moves, and above 50 it is noise
in param from = 20 min 20 max 20000 unit Hz scale log          # only the ones above this
in param until = 20000 min 20 max 20000 unit Hz scale log      # and below this
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float now[partials_most];                                  // about -2 to 2, and 0 in the middle
    int count;
    uint32_t seed;
sample:
    if (in) {
      if (!s.seed) s.seed = 99u + (uint32_t)note_key * 1009u;     // each key is another one
      partials_copy(&s.made,in);
      const float follow = 1.0f - partials_exp2(-9.0647f * fminf(speed,300.0f) * (float)in->frames / sr);
      const float size = 1.7320508f * sqrtf((2.0f - follow) / follow);                               // as much, however fast it is
      for (; s.count<in->count; s.count++) s.now[s.count] = 3.0f * partials_random(&s.seed) - 1.5f;
      for (int i=0; i<in->count; i++) {
        s.now[i] += follow * ((2.0f * partials_random(&s.seed) - 1.0f) * size - s.now[i]);
        if ((in->hz[i] >= from) && (in->hz[i] <= until)) s.made.level[i] *= 1.0f + amount * (s.now[i] - 1.0f);
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
