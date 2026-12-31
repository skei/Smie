# makes a picture softer, or shows only its edges. a soft picture makes a soft sound in picture_land, and edges are thin lines, for picture_tones

module picture_blur
group pictures
uses gfx
in picture in
in param soft = 3 min 0 max 20 smooth 0.05                  # how far around it looks, in points. a picture is 128 wide
in param edges = 0 min 0 max 1                              # 0 is soft, and 1 is only the edges
in signal move                                              # added to soft
out picture out
size 170 120
state:
    moving_maker maker;
    float far;
    int around[12];
sample:
    const moving_work work = moving_with(&s.maker,in,sr);
    if (work.is_new) {
      s.far = fminf(fmaxf(soft + move,0.0f),40.0f);
      for (int j=0; j<12; j++) {                            // twelve places around, in a spiral
        const float a = 2.3999632f * (float)j, r = s.far * sqrtf(((float)j + 0.5f) / 12.0f);
        s.around[j] = (int)floorf(r * sinf(a) + 0.5f) * moving_size + (int)floorf(r * cosf(a) + 0.5f);
      }
    }
    if (in) for (int i=work.first; i<work.last; i++) {
      const float* here = in->now[i];
      float sum[3] = { here[0], here[1], here[2] };
      for (int j=0; j<12; j++) {
        const float* there = in->now[(i + s.around[j]) & (moving_all - 1)];
        for (int k=0; k<3; k++) sum[k] += there[k];
      }
      for (int k=0; k<3; k++) {
        sum[k] /= 13.0f;
        sum[k] += edges * (3.0f * fabsf(here[k] - sum[k]) - sum[k]);
      }
      moving_set(&s.maker,i,sum[0],sum[1],sum[2]);
    }
    else for (int i=work.first; i<work.last; i++) moving_set(&s.maker,i,0,0,0);
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
