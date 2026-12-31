# two numbers in and one out: how far to the right, how far in, and how high the ground is there. pull the points up and down to shape it. connect the
# x and y of an xy_pad to several of these, and one finger moves everything at once, each in its own way. a double-click beside the points begins again

module surface
group math
uses gfx surface surface_look
main low high points start
values height 64 = 0 min 0 max 1                               # 8 in each row
values made 1 = 0 min 0 max 8                                  # how many there were in each direction when they were pulled. 0 is as it begins
in signal x                                                    # 0 is at the left, and 1 at the right
in signal y                                                    # 0 is at the front, and 1 at the back
in param low = 0 min -20000 max 20000 face number              # what the bottom is
in param high = 1 min -20000 max 20000 face number             # and the top
in param points = 4 min 2 max 8 face number show whole         # in each direction. the shape stays when it changes
in param start = 0 min 0 max 7 show hill/slope/corner/saddle/stairs/waves/flat/random      # how it looks before you have pulled in it
in param soft = 1 min 0 max 1 show off/on                      # one soft surface, or straight between the points
in param glide = 5 min 0 max 2000 unit ms                      # makes it follow slowly
out signal out
size 240 170
state:
    float grid[64];
    float now;
    float x, y;                                                // for the picture
    int started;
block:
    surface_make(height,made[0],start,points,s.grid);
sample:
    s.x = surface_limit(x);
    s.y = surface_limit(y);
    const float to = surface_read(s.grid,points,soft > 0.5f,s.x,s.y);
    if (!s.started) { s.now = to; s.started = 1; }
    s.now += ((glide > 0.02f) ? 1.0f - expf(-1000.0f / (glide * sr)) : 1.0f) * (to - s.now);
    out = low + (high - low) * s.now;
gfx:
    float grid[64];
    surface_make(height,made[0],start,points,grid);
    const int hot = mouse_down ? (int)mouse_keep[0] - 1 : mouse_over ? surface_at(grid,points,mouse_x,mouse_y,gfx_w,gfx_h) : -1;
    surface_draw(gfx,grid,points,soft > 0.5f,hot,s.x,s.y,gfx_w,gfx_h);
    char text[32];
    const float shown = (hot >= 0) ? low + (high - low) * grid[hot] : low + (high - low) * s.now;
    snprintf(text,sizeof(text),(fabsf(shown) < 10.0f) ? "%.3f" : "%.1f",shown);
    gfx_theme((hot >= 0) ? gfx_bright : gfx_second,1.0f);
    gfx_text(gfx_w - 6.0f,13,11,1,text);
mouse:
    float grid[64], n = made[0];
    surface_make(height,made[0],start,points,grid);
    if (mouse_twice && (surface_at(grid,points,mouse_x,mouse_y,gfx_w,gfx_h) < 0)) { made[0] = 0.0f; mouse_keep[0] = 0.0f; }
    else if (surface_mouse(height,&n,grid,points,mouse_keep,mouse_x,mouse_y,mouse_move_y,mouse_begin,mouse_down,mouse_shift,gfx_w,gfx_h)) made[0] = n;
