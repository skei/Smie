# waves that roll through partials, and turn them up and down on the way. a few wide ones are like a phaser, and many small ones make it glitter.
# with speed 0 they stand still, and then place moves them

module partials_wave
group partials
icon b 2 12 5 2 9 2 12 12 b 12 12 15 22 19 22 22 12 m 4 20 4 14 m 20 4 20 10
uses gfx
main depth apart speed
in partials in
in param depth = 0.8 min 0 max 1                               # how far down they go
in param apart = 1 min 0.05 max 8                              # from one wave to the next: so many octaves, or 8 times as many partials
in param by = 0 min 0 max 1 show octaves/partials              # octaves are as wide all the way up, as the ear hears it. partials are close together at the top
in param speed = 0.2 min -20 max 20 unit Hz                    # how many go by in a second. below 0 they go down
in signal place                                                # moves them too. 1 is from one wave to the next
in param sharp = 0 min 0 max 1                                 # only a few of them are let through at a time
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float at;
sample:
    if (in) {
      partials_copy(&s.made,in);
      s.at += speed * (float)in->frames / sr;
      s.at -= floorf(s.at);
      const float narrow = 1.0f + 30.0f * sharp * sharp, start = s.at + place, each = (by > 0.5f) ? 0.125f / apart : 1.0f / apart;
      const float low = partials_log2(in->freq);
      for (int i=0; i<in->count; i++) {
        float x = ((by > 0.5f) ? (float)i : partials_log2(in->hz[i]) - low) * each - start;
        x -= floorf(x);
        const float y = fabsf(2.0f * x - 1.0f), soft = y * y * (3.0f - 2.0f * y);      // 1 at the top of the wave, and 0 between them
        s.made.level[i] *= 1.0f - depth * (1.0f - soft / (soft + narrow * (1.0f - soft)));
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
