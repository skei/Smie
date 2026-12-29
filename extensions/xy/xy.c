/* a square that turns two knobs at the same time, and plays a note while the right button is held.
   click a name to choose the next knob */

#include <stdlib.h>
#include "smie_api.h"

#define EDGE 26.0f      /* room for the names */
#define NOTE 48

typedef struct xy {
  const smie_host* host;
  int   knob[2];        /* which knobs: to the right, and up */
  float seen[2];        /* where they were when it was drawn */
  int   held;           /* the left button turns, and started inside the square */
  int   plays;
} xy;

/* where a knob is, or -1 */

static float get_position(xy* me, int which) {
  smie_knob knob;
  return me->host->get_knob(me->host,me->knob[which],&knob) ? knob.position : -1.0f;
}

/* -------- */

static void draw(void* self, const smie_canvas* c, float w, float h) {
  xy* me = (xy*)self;
  float width = w - 2.0f * EDGE;
  float height = h - 2.0f * EDGE;
  float x, y;
  int i;
  for (i=0; i<2; i++) {
    smie_knob knob;
    int found = me->host->get_knob(me->host,me->knob[i],&knob);
    me->seen[i] = found ? knob.position : -1.0f;
    c->theme(c->user,found ? smie_bright : smie_dim,1.0f);
    if (i == 0) c->text(c->user,w * 0.5f,h - 8.0f,12,0,found ? knob.title : "no knob. click to choose another");
    else        c->text(c->user,w * 0.5f,17.0f,12,0,found ? knob.title : "no knob. click to choose another");
  }
  if ((width < 10.0f) || (height < 10.0f)) return;
  c->theme(c->user,smie_back,1.0f);
  smie_rect(c,EDGE,EDGE,width,height);
  c->theme(c->user,smie_dim,0.3f);
  c->width(c->user,1);
  for (i=1; i<4; i++) {
    smie_line(c,EDGE + width * i / 4.0f,EDGE,EDGE + width * i / 4.0f,EDGE + height);
    smie_line(c,EDGE,EDGE + height * i / 4.0f,EDGE + width,EDGE + height * i / 4.0f);
  }
  if ((me->seen[0] < 0.0f) && (me->seen[1] < 0.0f)) return;
  x = EDGE + width * ((me->seen[0] < 0.0f) ? 0.5f : me->seen[0]);
  y = EDGE + height * (1.0f - ((me->seen[1] < 0.0f) ? 0.5f : me->seen[1]));
  c->theme(c->user,smie_second,0.5f);
  smie_line(c,EDGE,y,EDGE + width,y);
  smie_line(c,x,EDGE,x,EDGE + height);
  c->theme(c->user,smie_accent,1.0f);
  smie_disc(c,x,y,7);
}

/* -------- */

static void turn(xy* me, const smie_mouse* m) {
  float width = m->w - 2.0f * EDGE;
  float height = m->h - 2.0f * EDGE;
  if ((width < 10.0f) || (height < 10.0f)) return;
  me->host->set_knob(me->host,me->knob[0],(m->x - EDGE) / width);
  me->host->set_knob(me->host,me->knob[1],1.0f - (m->y - EDGE) / height);
}

static void next_knob(xy* me, int which) {
  int count = me->host->get_num_knobs(me->host);
  me->knob[which] = (count > 0) ? (me->knob[which] + 1) % count : which;
}

static void mouse(void* self, const smie_mouse* m) {
  xy* me = (xy*)self;
  if ((m->what == smie_mouse_down) && (m->button == 1)) {
    if (m->y > m->h - EDGE) next_knob(me,0);
    else if (m->y < EDGE) next_knob(me,1);
    else { me->held = 1; turn(me,m); }
  }
  if ((m->what == smie_mouse_down) && (m->button == 3)) { me->plays = 1; me->host->note_on(me->host,NOTE,0.8f); }
  if ((m->what == smie_mouse_move) && me->held) turn(me,m);
  if (m->what == smie_mouse_up) {
    if (me->held) me->host->end_edit(me->host);
    if (me->plays) me->host->note_off(me->host,NOTE);
    me->held = 0;
    me->plays = 0;
  }
}

/* has something else turned them? */

static int moving(void* self) {
  xy* me = (xy*)self;
  return (get_position(me,0) != me->seen[0]) || (get_position(me,1) != me->seen[1]);
}

/* -------- */

static void* start(const smie_host* host) {
  xy* me = (xy*)calloc(1,sizeof(xy));
  smie_panel panel = { "xy", "XY", me, draw, mouse, NULL, moving };
  if (!me) return NULL;
  me->host = host;
  me->knob[1] = 1;
  host->add_panel(host,&panel);
  return me;
}

SMIE_EXTENSION("XY",start,free)
