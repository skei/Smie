# a picture of your own on a wire: a .png or .jpg. it can slide, turn and come closer while it plays, by itself or with an lfo. drag in it to move it, and use the
# wheel to come closer. shift and drag turns it. a double-click puts it back

module picture_file
group pictures
uses image gfx
file image picture
main slide_x slide_y spin zoom
in param x = 0 min -1 max 1 smooth 0.05                     # moves it
in param y = 0 min -1 max 1 smooth 0.05
in param turn = 0 min 0 max 1                               # 1 is all the way around
in param zoom = 1 min 0.25 max 8 scale log                  # larger, around the middle
in param slide_x = 0 min -2 max 2 unit Hz                   # moves by itself, this many times across in a second
in param slide_y = 0 min -2 max 2 unit Hz
in param spin = 0 min -2 max 2 unit Hz                      # turns by itself
in signal move_x                                            # added to the place, for an lfo
in signal move_y
in signal move_turn
in signal move_zoom                                         # 1 is twice as large, and -1 is half
out picture out
size 170 170
tables:
    float image[image_colors][image_all];
prepare:
    image_load(files.image,tables.image);
state:
    moving_maker maker;
    double slid_x, slid_y, turned;
    float x, y, c, d;
sample:
    s.slid_x += (double)(slide_x / sr);
    s.slid_y += (double)(slide_y / sr);
    s.turned += (double)(spin / sr);
    s.slid_x -= floor(s.slid_x);
    s.slid_y -= floor(s.slid_y);
    s.turned -= floor(s.turned);
    const moving_work work = moving_begin(&s.maker,sr,30.0f);
    if (work.is_new) {
      const float a = 6.2831853f * (turn + (float)s.turned + fminf(fmaxf(move_turn,-1000.0f),1000.0f)), big = zoom * exp2f(fminf(fmaxf(move_zoom,-6.0f),6.0f));
      s.x = 0.5f - x - (float)s.slid_x - fminf(fmaxf(move_x,-1000.0f),1000.0f);
      s.y = 0.5f - y - (float)s.slid_y - fminf(fmaxf(move_y,-1000.0f),1000.0f);
      s.c = cosf(a) / big;
      s.d = sinf(a) / big;
    }
    for (int i=work.first; i<work.last; i++) {
      const float a = moving_x(i) - 0.5f, b = moving_y(i) - 0.5f, px = s.x + a * s.c + b * s.d, py = s.y + b * s.c - a * s.d;
      moving_set(&s.maker,i,image_read(tables.image[image_red],px,py),image_read(tables.image[image_green],px,py),image_read(tables.image[image_blue],px,py));
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
mouse:
    if (mouse_down && mouse_shift) { turn += mouse_move_x / gfx_w; turn -= floorf(turn); }
    else if (mouse_down) {
      x += mouse_move_x / gfx_w / zoom; x -= 2.0f * floorf(0.5f * (x + 1.0f));
      y += mouse_move_y / gfx_h / zoom; y -= 2.0f * floorf(0.5f * (y + 1.0f));
    }
    if (mouse_wheel != 0.0f) zoom = fminf(fmaxf(zoom * exp2f(0.25f * mouse_wheel),0.25f),8.0f);
    if (mouse_twice) { x = y = turn = 0.0f; zoom = 1.0f; }
