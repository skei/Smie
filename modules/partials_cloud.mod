# makes several of each partial, a little out of tune with each other, like many who play the same. there is room for 512, so with many voices the highest
# ones may be left out

module partials_cloud
group partials
icon m 7 20 7 9 m 9 20 9 5 m 11 20 11 9 m 16 20 16 12 m 18 20 18 8 m 20 20 20 12
uses gfx
main voices apart
in partials in
in param voices = 3 min 1 max 9 face number show whole         # how many of each
in param apart = 12 min 0 max 200 unit ct                      # how far from the middle they are
in param grow = 1 min 0 max 2                                  # 1 is as far for all of them, below 1 is less for the high ones, and above 1 more
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
sample:
    if (in) {
      const int each = (int)(voices + 0.5f), count = (in->count * each > partials_most) ? partials_most / each : in->count;
      const float low = partials_log2(in->freq), softer = 1.0f / sqrtf((float)each);
      s.made.list = *in;
      s.made.list.count = count * each;
      for (int i=0; i<count; i++) {
        float far = apart / 1200.0f;
        if (grow != 1.0f) far *= partials_exp2((partials_log2(in->hz[i]) - low) * 0.5f * (grow - 1.0f));
        for (int j=0; j<each; j++) {                           // one in the middle, and the others on both sides
          const float x = (j == 0) ? 0.0f : ((j & 1) ? 1.0f : -1.0f) * ((float)((j + 1) / 2) - 0.6f * partials_chance((uint32_t)(i * 16 + j))) / (float)(each / 2);
          s.made.hz[i * each + j] = in->hz[i] * partials_exp2(x * far);
          s.made.level[i * each + j] = in->level[i] * softer;
        }
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
