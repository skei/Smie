# changes values on a wire: turn moves all of them to the side, and what falls out comes in again on the other side. they can be mirrored, bent, and made
# larger or smaller. an lfo into turn makes a wave or a path move

module values_turn
group values
uses gfx
main turn gain
in values in
in param turn = 0 min -1 max 1                              # 1 is all the way around
in param turn_rows = 0 min -1 max 1                         # the same up and down, when there are many rows, like in a landscape
in param mirror = 0 min 0 max 1 show off/on                 # the last one is first
in param bend = 0 min -1 max 1                              # up: small numbers are larger. down: smaller
in param gain = 1 min -4 max 4
in param add = 0 min -1 max 1
out values out
size 200 110
state:
    float list[4096], made[4096], room[2 * 4096];
    int rows, size, seen;
    values_maker maker;
    values_look look;
sample:
    if (values_is_new(in,&s.seen)) values_copy(in,s.list,4096,&s.rows,&s.size);
    out = values_end(&s.maker,s.room,sr);
    values_see(&s.look,out);
block:
    if (s.rows > 0) {
      const values_table from = { s.list, s.list, 1.0f, s.rows, s.size, 0 };
      const float power = exp2f(-2.0f * bend), down = turn_rows * (float)s.rows;
      const int whole = (int)floorf(down);
      const float part = (s.rows > 2) ? down - (float)whole : 0.0f;
      for (int row=0; row<s.rows; row++) {
        const int first = (s.rows > 2) ? (((row - whole) % s.rows) + s.rows) % s.rows : row, second = (first + s.rows - 1) % s.rows;
        for (int i=0; i<s.size; i++) {
          const float place = (float)((mirror > 0.5f) ? s.size - 1 - i : i) / (float)s.size - turn;
          float x = values_wave(&from,first,place);
          if (part > 0.0f) x += (values_wave(&from,second,place) - x) * part;
          if (bend != 0.0f) x = (x < 0.0f) ? -powf(-x,power) : powf(x,power);
          s.made[row * s.size + i] = x * gain + add;
        }
      }
      values_give(&s.maker,s.room,s.made,s.rows,s.size);
    }
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
