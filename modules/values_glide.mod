# makes values on a wire follow slowly: bars that rise and sink, or a path that melts into another. up and down can have different times

module values_glide
group values
uses gfx
in values in
in param up = 200 min 0 max 10000 unit ms                   # how long it takes to go up
in param down = 200 min 0 max 10000 unit ms                 # and down
out values out
size 200 110
state:
    float want[4096], list[4096], room[2 * 4096];
    int rows, size, new_rows, new_size, seen;
    values_maker maker;
    values_look look;
sample:
    if (values_is_new(in,&s.seen)) values_copy(in,s.want,4096,&s.new_rows,&s.new_size);
    out = values_end(&s.maker,s.room,sr);
    values_see(&s.look,out);
block:
    const int all = s.new_rows * s.new_size;
    if ((s.rows != s.new_rows) || (s.size != s.new_size)) {
      s.rows = s.new_rows;
      s.size = s.new_size;
      memcpy(s.list,s.want,sizeof(float) * (size_t)all);
    }
    if (all > 0) {
      const float rise = 1.0f - expf(-1000.0f * (float)frames / (fmaxf(up,0.01f) * 0.3f * sr)), fall = 1.0f - expf(-1000.0f * (float)frames / (fmaxf(down,0.01f) * 0.3f * sr));
      for (int i=0; i<all; i++) {
        const float far = s.want[i] - s.list[i];
        s.list[i] = (fabsf(far) < 1e-6f) ? s.want[i] : s.list[i] + far * ((far > 0.0f) ? rise : fall);
      }
      values_give(&s.maker,s.room,s.list,s.rows,s.size);
    }
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
