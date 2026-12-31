// drag: values that are dragged in a picture. with shift they go slower, and a double-click gives the usual value back.
// write "uses drag" in a module, and give the things in your picture a number, from 1 and up:
//
//   mouse:   drag_begin(mouse,1);                                       what is there. a function that finds it is good when there is more than one
//            drag_value(mouse,1,&cutoff,1000.0f,mouse_move_x * 10.0f);  number 1 is dragged: cutoff follows, and 1000 is the usual value
//            drag_other(mouse,1,&resonance,0.3f,-mouse_move_y * 0.01f); a second value for the same thing, when it goes both ways
//
//   gfx:     int hot = drag_hot(gfx,1);                                 the number that is dragged, or else what you say is under the mouse, or 0
//
// mouse is what you write there, it is known in mouse:. the last number is how much the value changes, for as far as the mouse has moved now.
// the value may go outside of its range while it is dragged, and then it waits there for the mouse to come back.
// both give back 1 when the value was changed. a value that isn't a straight line in the picture: drag a copy, and make the param from that:
//
//            float place = sqrtf(time);
//            if (drag_value(mouse,2,&place,sqrtf(0.1f),mouse_move_x / gfx_w)) time = place * place;
//
// it uses mouse_keep[0] to [3]: the number, the two values without any limits, and 1 after a double-click

static inline void drag_begin(gfx_mouse* mouse, int which) {
  if (!mouse->begin && !mouse->twice) return;
  mouse->keep[0] = (float)which;
  mouse->keep[3] = mouse->twice ? 1.0f : 0.0f;
}

static inline int drag_it(gfx_mouse* mouse, int which, float* value, float usual, float move, int place) {
  if ((which < 1) || ((int)mouse->keep[0] != which)) return 0;
  if (mouse->begin) mouse->keep[place] = *value;
  if (mouse->twice) { *value = usual; return 1; }
  if (!mouse->down || mouse->begin || (mouse->keep[3] > 0.5f)) return 0;
  mouse->keep[place] += move * (mouse->shift ? 0.2f : 1.0f);
  *value = mouse->keep[place];
  return 1;
}

static inline int drag_value(gfx_mouse* mouse, int which, float* value, float usual, float move) { return drag_it(mouse,which,value,usual,move,1); }
static inline int drag_other(gfx_mouse* mouse, int which, float* value, float usual, float move) { return drag_it(mouse,which,value,usual,move,2); }

static inline int drag_hot(const gfx_canvas* gfx, int which) {
  if (gfx->mouse_down) return (gfx->mouse_keep[3] > 0.5f) ? 0 : (int)gfx->mouse_keep[0];
  return gfx->mouse_over ? which : 0;
}
