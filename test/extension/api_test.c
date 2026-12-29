/* uses everything in smie_api.h, and writes what happened to the file in SMIE_API_TEST */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "smie_api.h"

#define CHECK(x) check((x) != 0,#x)

static const smie_host* host;
static FILE* out;
static int stopped_self;
static int drawn, moved, clicked, wheeled, released, was_enabled;
static char keys[200];

static void check(int ok, const char* text) { if (!ok) fprintf(out,"FAILED: %s\n",text); }

static void draw_nonsense(const smie_canvas* c, float w, float h) {
  static const float bad[] = { NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 0, -1, 1e-30f };
  static const unsigned int pixels[4] = { 0xffffffffu, 0, 1, 2 };
  int i, j;
  c->pop(c->user);
  c->pop(c->user);
  c->close(c->user);
  c->hole(c->user);
  c->push(c->user);
  for (i=0; i<8; i++) {
    float a = bad[i], b = bad[(i + 3) & 7];
    const float numbers[6] = { a, b, a, b, a, b };
    const float place[4] = { 0, 0, w, h };
    c->push(c->user);
    c->shift(c->user,a,b);
    c->turn(c->user,a);
    c->scale(c->user,a,b);
    c->clip(c->user,a,b,b,a);
    c->alpha(c->user,a);
    c->blend(c->user,i);
    c->ends(c->user,i - 3);
    c->begin(c->user);
    c->curve(c->user,a,b,a,b,a,b);
    c->move(c->user,1,1);
    c->curve(c->user,a,b,a,b,a,b);
    c->to(c->user,b,a);
    c->close(c->user);
    c->hole(c->user);
    for (j=-1; j<5; j++) { c->gradient(c->user,j,numbers); c->fill(c->user); c->stroke(c->user); }
    c->pixels(c->user,pixels,2,2,numbers,i & 1);
    c->pixels(c->user,pixels,2,2,place,i & 1);
    c->pixels(c->user,NULL,2,2,place,1);
    c->pixels(c->user,pixels,-1,100000,place,1);
    check(c->text_width(c->user,a,"x") >= 0.0f,"the width of a text");
    c->pop(c->user);
  }
  check((c->text_width(c->user,20,"wide") > c->text_width(c->user,10,"wide")) && (c->text_width(c->user,10,NULL) == 0.0f),"the width of a text");
  c->pop(c->user);
}

static void draw(void* self, const smie_canvas* c, float w, float h) {
  (void)self;
  drawn++;
  c->theme(c->user,1000,2.0f);                      /* nonsense must not break anything */
  c->text(c->user,NAN,h,-5,99,NULL);
  draw_nonsense(c,w,h);
  c->color(c->user,1,0,0,1);
  smie_rect(c,-100,-100,w + 200,h + 200);           /* must not draw outside of the panel */
  for (int i=0; i<100; i++) { c->push(c->user); c->shift(c->user,1,1); c->turn(c->user,1); }    /* and the rest of smie looks the same */
}

static void mouse(void* self, const smie_mouse* m) {
  (void)self;
  if (m->what == smie_mouse_down)  clicked = (m->button == 3) && m->shift && (m->x > 0) && (m->x < m->w) && (m->y > 0) && (m->y < m->h);
  if (m->what == smie_mouse_move)  moved++;
  if (m->what == smie_mouse_up)    released = (m->button == 3);
  if (m->what == smie_mouse_wheel) wheeled += (int)m->steps;
}

static int key(void* self, const smie_key* k) {
  (void)self;
  if (strlen(keys) + strlen(k->text) + 1 < sizeof(keys)) strcat(keys,k->text);
  return !k->ctrl;
}

/* -------- */

static int enabled(void* self) { (void)self; was_enabled = 1; return 1; }
static int never(void* self) { (void)self; return 0; }

static void run(void* self) {
  smie_knob knob;
  smie_action late = { "test.late", "Late", NULL, NULL, NULL, run, NULL, NULL };
  char* graph;
  char* copy;
  char line[200];
  unsigned int revision = host->get_revision(host);
  float old;
  (void)self;
  CHECK(!host->add_action(host,&late));                         /* too late */
  CHECK(!host->run_action(host,"test.never"));
  CHECK(!host->run_action(host,"nothing"));
  CHECK(!host->run_action(host,NULL));
  host->show_panel(host,"nothing");

  /* the graph */

  graph = strdup(host->get_graph(host));
  CHECK(!strncmp(graph,"smie-graph",10));
  CHECK(!host->set_graph(host,"nonsense"));
  CHECK(!strcmp(graph,host->get_graph(host)));
  copy = (char*)malloc(strlen(graph) + 100);
  sprintf(copy,"%snode from_test gain 400 400\n",graph);
  CHECK(host->set_graph(host,copy));
  CHECK(strstr(host->get_graph(host),"node from_test gain") != NULL);
  CHECK(host->get_revision(host) != revision);
  host->set_selected(host,"from_test nothing from_test");
  CHECK(!strcmp(host->get_selected(host),"from_test"));
  CHECK(host->run_action(host,"edit.undo"));
  CHECK(!strcmp(graph,host->get_graph(host)));
  CHECK(!strcmp(host->get_selected(host),""));

  /* the code */

  CHECK(host->get_code(host) && host->get_code_header(host));
  sprintf(line,"%s_process(",host->get_code_name(host));
  CHECK(strstr(host->get_code(host),line) && strstr(host->get_code_header(host),line));

  /* the knobs: turning two of them back and forth is one undo step */

  CHECK(host->get_num_knobs(host) > 1);
  CHECK(!host->get_knob(host,-1,&knob) && !host->get_knob(host,1000,&knob));
  CHECK(host->get_knob(host,0,&knob) && knob.title[0] && (knob.max_value > knob.min_value));
  old = knob.position;
  host->set_knob(host,0,0.25f);
  host->set_knob(host,1,0.5f);
  host->set_knob(host,0,2.0f);
  host->set_knob(host,0,NAN);
  host->set_knob(host,-1,0.5f);
  host->set_knob(host,1000,0.5f);
  host->end_edit(host);
  CHECK(host->get_knob(host,0,&knob) && (knob.position == 1.0f) && (knob.value == knob.max_value));
  CHECK(host->run_action(host,"edit.undo"));
  CHECK(!strcmp(graph,host->get_graph(host)));
  CHECK(host->get_knob(host,0,&knob) && (fabsf(knob.position - old) < 0.001f));
  host->note_on(host,60,1.0f);
  host->note_off(host,60);
  host->note_on(host,1000,1.0f);
  free(graph);
  free(copy);

  /* what happened in the window before this */

  CHECK(drawn > 0);
  CHECK(was_enabled);
  CHECK(clicked);
  CHECK(released);
  CHECK(moved);
  CHECK(wheeled == -1);
  CHECK(!strncmp(keys,"aB",2));
  host->say(host,"the test is done");
  fprintf(out,"done\n");
  fflush(out);
}

/* -------- */

static void* start(const smie_host* h) {
  smie_panel panel = { "test_panel", "Test", NULL, draw, mouse, key, NULL };
  smie_action action = { "test.run", "Run", "Test", "Ctrl+Shift+T", NULL, run, enabled, NULL };
  smie_action no = { "test.never", "Never", "Test", NULL, NULL, run, never, never };
  host = h;
  out = fopen(getenv("SMIE_API_TEST"),"w");
  if (!out) return NULL;
  CHECK(host->version >= SMIE_API_VERSION);
  CHECK(host->add_panel(host,&panel));
  CHECK(!host->add_panel(host,&panel));             /* the same again */
  CHECK(host->add_action(host,&action));
  CHECK(!host->add_action(host,&action));
  CHECK(host->add_action(host,&no));
  panel.id = "graph";                               /* taken */
  CHECK(!host->add_panel(host,&panel));
  panel.id = "two words";
  CHECK(!host->add_panel(host,&panel));
  action.id = "edit.undo";
  CHECK(!host->add_action(host,&action));
  return &stopped_self;
}

static void stop(void* self) {
  CHECK(self == &stopped_self);
  fprintf(out,"stopped\n");
  fclose(out);
}

SMIE_EXTENSION("Test",start,stop)
