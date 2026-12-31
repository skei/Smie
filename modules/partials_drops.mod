# partials light up by chance and fade away again, like rain on something that rings

module partials_drops
group partials
icon m 6 3 6 8 m 12 9 12 14 m 18 4 18 9 m 9 17 9 21 m 16 16 16 20
uses gfx
main often fall floor
in partials in
in param often = 12 min 0.1 max 500 scale log                  # drops in a second
in param fall = 0.6 min 0.01 max 20 unit s scale log           # how long each of them is heard
in param floor = 0 min 0 max 1                                 # how loud they are between the drops
in param reach = 1 min 0.02 max 1                              # how many of the partials get drops, from the lowest up. 1 is all of them
in param low = 0.5 min 0 max 1                                 # more of them on the low ones
in param even = 0.5 min 0 max 1                                # 0 leaves the high ones as soft as they are, and 1 makes all drops as loud
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float loud[partials_most];
    uint32_t seed;
sample:
    if (in) {
      if (!s.seed) s.seed = 4711u + (uint32_t)note_key * 977u;     // each key is another one
      partials_copy(&s.made,in);
      const float seconds = (float)in->frames / sr, keep = partials_exp2(-9.965784f * seconds / fall);
      for (int i=0; i<in->count; i++) s.loud[i] *= keep;
      float left = often * seconds;                            // most often only a part of one
      while (left > 0.0f) {
        const float chance = partials_random(&s.seed), where = partials_random(&s.seed), hard = partials_random(&s.seed);
        if ((chance < left) && (in->count > 0)) {
          const int i = (int)(partials_exp2(partials_log2(where + 1e-6f) * (1.0f + 3.0f * low)) * reach * (float)in->count);
          if (i < in->count) s.loud[i] = fmaxf(s.loud[i],0.3f + 0.7f * hard);
        }
        left -= 1.0f;
      }
      float most = 0.0f;
      for (int i=0; i<in->count; i++) most = fmaxf(most,fabsf(in->level[i]));
      const float lift = most * even;
      for (int i=0; i<in->count; i++) {
        const float level = in->level[i], drop = level * (1.0f - even) + ((level < 0.0f) ? -lift : (level > 0.0f) ? lift : 0.0f);
        s.made.level[i] = level * floor + (drop - level * floor) * s.loud[i];
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
