# two values on wires become one: a mix that goes from a to b, the sum, one times the other, or the highest of them. two paths can melt into each other, and
# bars can be a mask for what is in other bars. b gets as many numbers as a

module values_mix
group values
uses gfx
in values a
in values b
in param mix = 0.5 min 0 max 1                              # 0 is a, and 1 is b. for the other ways, how much of b
in param how = 0 min 0 max 3 show mix/add/multiply/highest
out values out
size 200 110
state:
    float first[4096], other[4096], made[4096], room[2 * 4096];
    int rows, size, other_rows, other_size, seen_a, seen_b;
    values_maker maker;
    values_look look;
sample:
    if (values_is_new(a,&s.seen_a)) values_copy(a,s.first,4096,&s.rows,&s.size);
    if (values_is_new(b,&s.seen_b)) values_copy(b,s.other,4096,&s.other_rows,&s.other_size);
    out = values_end(&s.maker,s.room,sr);
    values_see(&s.look,out);
block:
    const int rows = s.rows ? s.rows : s.other_rows, size = s.rows ? s.size : s.other_size, kind = (int)(how + 0.5f);
    if (rows > 0) {
      for (int row=0; row<rows; row++) {
        float* to = s.made + row * size;
        if (s.other_rows) values_fit(s.other + (row * s.other_rows / rows) * s.other_size,s.other_size,to,size);
        else for (int i=0; i<size; i++) to[i] = 0.0f;
        for (int i=0; i<size; i++) {
          const float x = s.rows ? s.first[row * size + i] : 0.0f, y = to[i];
          to[i] = (kind == 0) ? x + mix * (y - x) : (kind == 1) ? x + mix * y : (kind == 2) ? x * (1.0f - mix + mix * y) : fmaxf(x,mix * y);
        }
      }
      values_give(&s.maker,s.room,s.made,rows,size);
    }
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
