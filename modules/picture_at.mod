# how light a picture is in one place, as a number for each sample. x and y can move as fast as a sound, so two sines make the picture into a sound, and an lfo
# makes it a slow, strange lfo. drag the dot to where it begins

module picture_at
group pictures
uses gfx
in picture in
in param x = 0.5                                            # the place, from the left
in param y = 0.5                                            # and from the top
in param size = 0.25 min 0 max 1 smooth 0.02                # how far move_x and move_y go, when they are 1
in signal move_x                                            # outside of the edge it comes in again on the other side
in signal move_y
out signal light                                            # 0 to 1
out signal red
out signal green
out signal blue
size 170 170
state:
    moving_look look;
    float x, y, light;
sample:
    const float px = x + size * fminf(fmaxf(move_x,-1000.0f),1000.0f), py = y + size * fminf(fmaxf(move_y,-1000.0f),1000.0f);
    moving_see(&s.look,in);
    light = moving_smooth(in,moving_light,px,py);
    red   = moving_read(in,moving_red,px,py);
    green = moving_read(in,moving_green,px,py);
    blue  = moving_read(in,moving_blue,px,py);
    s.x = px;
    s.y = py;
    s.light = light;
gfx:
    moving_show(gfx,&s.look,0,0,gfx_w,gfx_h);
    const float px = moving_part(s.x) * gfx_w, py = moving_part(s.y) * gfx_h;
    gfx_color(0,0,0,0.6f);
    gfx_disc(px,py,6);
    gfx_theme(gfx_bright,1.0f);
    gfx_width(1.5f);
    gfx_circle(px,py,6);
    gfx_disc(px,py,5.0f * s.light);
mouse:
    if (mouse_down) { x = fminf(fmaxf(mouse_x / gfx_w,0.0f),1.0f); y = fminf(fmaxf(mouse_y / gfx_h,0.0f),1.0f); }
    if (mouse_twice) x = y = 0.5f;
