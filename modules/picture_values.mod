# the light in a picture as values: a landscape of heights, or with one row, a line across the picture. so a picture can be bars, or something for values_at
# to run around in

module picture_values
group values
uses gfx
in picture in
in param color = 0 min 0 max 3 show light/red/green/blue
in param rows = 32 min 1 max 64 face number show whole
in param size = 32 min 1 max 64 face number show whole      # how many numbers there are in each row
in param y = 0.5 min 0 max 1                                # where the line is, when there is one row. 0 is the top
out values out like land
size 170 170
state:
    float list[4096], room[2 * 4096];
    int seen, rows, size;
    float y;
    values_maker maker;
    values_look look;
sample:
    const int is_changed = (s.rows != (int)(rows + 0.5f)) || (s.size != (int)(size + 0.5f)) || (s.y != y);
    if (is_changed || (in && (in->count != s.seen))) {
      const int which[4] = { moving_light, moving_red, moving_green, moving_blue };
      s.rows = (int)(rows + 0.5f);
      s.size = (int)(size + 0.5f);
      s.y = y;
      s.seen = in ? in->count : 0;
      for (int row=0; row<s.rows; row++) for (int i=0; i<s.size; i++) {
        const float px = ((float)i + 0.5f) / (float)s.size, py = (s.rows > 1) ? ((float)row + 0.5f) / (float)s.rows : fminf(y,0.999f);
        s.list[row * s.size + i] = moving_point(in,px,py)[which[(int)(color + 0.5f)]];
      }
      values_give(&s.maker,s.room,s.list,s.rows,s.size);
    }
    out = values_end(&s.maker,s.room,sr);
    values_see(&s.look,out);
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
