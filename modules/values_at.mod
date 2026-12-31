# one number out of values on a wire: bars, a curve, a path or a landscape. x is the place from the left to the right, and can move as fast as a sound. so a
# phasor plays a wave that you draw, an lfo reads a path slowly, and the volume of a sound can look something up

module values_at
group values
uses gfx
in values in
in param x = 0 min 0 max 1                                  # the place, from the left
in param y = 0 min 0 max 1                                  # and which row, when there are many, like in a landscape
in param way = 0 min 0 max 2 show line/steps/around         # soft between the numbers, or not. around: after the last comes the first again
in signal move_x                                            # added to x and y
in signal move_y
out signal out
out signal second                                           # at the same place in the second row. for a path, out is x and this is y
size 200 110
state:
    values_look look;
    float x;
sample:
    const float px = x + fminf(fmaxf(move_x,-1000.0f),1000.0f), py = y + fminf(fmaxf(move_y,-1000.0f),1000.0f);
    const int rows = in ? in->rows : 0;
    const float place = ((way > 1.5f) ? values_part(py) * (float)rows : values_limit(py) * (float)(rows - 1));
    int row = (rows > 2) ? (int)place : 0;
    if ((rows > 2) && (way > 0.5f) && (way < 1.5f)) row = (int)(place + 0.5f);
    float found[2];
    for (int i=0; i<2; i++) {
      const int at = (rows > 0) ? (row + i) % rows : 0;
      found[i] = (way < 0.5f) ? values_read(in,at,px) : (way < 1.5f) ? values_step(in,at,px) : values_wave(in,at,px);
    }
    second = (rows > 1) ? found[1] : 0.0f;
    out = ((rows > 2) && ((way < 0.5f) || (way > 1.5f))) ? found[0] + (found[1] - found[0]) * (place - (float)row) : found[0];
    values_see(&s.look,in);
    s.x = (way > 1.5f) ? values_part(px) : values_limit(px);
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
    if (s.look.rows != 2) { gfx_theme(gfx_bright,0.8f); gfx_rect(s.x * (gfx_w - 2.0f),0,2,gfx_h); }
