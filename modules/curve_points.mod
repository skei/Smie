# a curve that you draw: what comes in is how far to the right, from 0 to 1, and the height of the curve there comes out. click in an empty place for
# a new point, and drag it. drag the line between two points up and down to bend it. a double-click takes a point away, or makes a line straight.
# after an lfo or a phasor it is a new shape, after an envelope or a knob it changes how it feels, and between a sound and its own level it is a compressor

module curve_points
group math
uses gfx widgets
picture back                                                   # your own picture behind it, if you like
main low high line
values point_x 16 = 0 min 0 max 1
values point_y 16 = 0 min 0 max 1
values bend 16 = 0 min -1 max 1                                # of the line after each point
values points 1 = 0 min 0 max 16                               # 0 is a straight line
in signal in
in param low = 0 min -20000 max 20000 face number              # what the bottom is
in param high = 1 min -20000 max 20000 face number             # and the top
in param line = 0 min 0 max 1 show bent/soft                   # lines that you can bend, or one soft curve through all of the points
out signal out
out values curve like bars                                     # all of the curve, 0 to 1, as 64 numbers
size 240 160
state:
    float last;
    float list[64], room[2 * 64];
    values_maker maker;
init:
    s.last = -1.0f;
block:
    for (int i=0; i<64; i++) s.list[i] = widget_curve(point_x,point_y,bend,points[0],line > 0.5f,(float)i / 63.0f);
    values_give(&s.maker,s.room,s.list,1,64);
sample:
    s.last = widget_limit(in);
    out = low + (high - low) * widget_curve(point_x,point_y,bend,points[0],line > 0.5f,s.last);
    curve = values_end(&s.maker,s.room,sr);
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 12.0f;
    const int is_soft = (line > 0.5f);
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? widget_curve_at(point_x,point_y,bend,points[0],is_soft,mouse_x,mouse_y,6,6,w,h) : 0;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if (!widget_back(gfx,back,6,6,w,h)) widget_grid(gfx,6,6,w,h,8,4);
    widget_curve_draw(gfx,point_x,point_y,bend,points[0],is_soft,s.last,hot,6,6,w,h);
    if ((hot > 0) && (hot < 100)) {
      const widget_points p = widget_curve_get(point_x,point_y,bend,points[0]);
      const float value = low + (high - low) * p.y[hot - 1];
      char text[48];
      snprintf(text,sizeof(text),(fabsf(value) < 10.0f) ? "%.2f, %.3f" : "%.2f, %.1f",p.x[hot - 1],value);
      widget_text(gfx,6.0f + w * p.x[hot - 1] + 10.0f,6.0f + h * (1.0f - p.y[hot - 1]) - 12.0f,gfx_w,text);
    }
mouse:
    float count = points[0];
    if (widget_curve_mouse(point_x,point_y,bend,&count,line > 0.5f,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_twice,mouse_shift,6,6,gfx_w - 12.0f,gfx_h - 12.0f)) points[0] = count;
