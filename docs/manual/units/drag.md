The part of a picture that is always the same: a value follows the mouse, Shift makes it slower, and a double-click gives the usual value back. When it is dragged further than it can go, it waits there until the mouse is back. `compressor`, `limiter`, `gate`, `level_gate` and the filters use it.

Each thing in the picture gets a number, from 1 and up. `drag_begin` says which one the mouse took hold of, `drag_value` moves it, and `drag_hot` tells the drawing which one to light up. This one has two lines:

```
module two_lines
group effects
uses drag
in signal in
in param top = 0.6 min 0.05 max 1
in param bottom = 0.6 min 0.05 max 1
out signal out
size 160 120
include:
    static int two_lines_at(float y, float h) { return (y < h * 0.5f) ? 1 : 2; }
sample:
    out = fmaxf(fminf(in,top),-bottom);
gfx:
    const float middle = gfx_h * 0.5f;
    const int hot = drag_hot(gfx,two_lines_at(gfx->mouse_y,gfx_h));
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_accent,(hot == 1) ? 1.0f : 0.6f);
    gfx_rect(0,middle * (1.0f - top),gfx_w,2);
    gfx_theme(gfx_accent,(hot == 2) ? 1.0f : 0.6f);
    gfx_rect(0,middle * (1.0f + bottom) - 2.0f,gfx_w,2);
mouse:
    drag_begin(mouse,two_lines_at(mouse_y,gfx_h));
    drag_value(mouse,1,&top,0.6f,-mouse_move_y * 2.0f / gfx_h);
    drag_value(mouse,2,&bottom,0.6f,mouse_move_y * 2.0f / gfx_h);
```
