/* the smallest extension: a panel that counts clicks, and something in a menu.
   copy this directory to begin with your own. all you can do is in src/api/smie_api.h */

#include <stdio.h>
#include <stdlib.h>
#include "smie_api.h"

typedef struct hello {
  const smie_host* host;
  int clicks;
} hello;

/* the panel */

static void draw(void* self, const smie_canvas* c, float w, float h) {
  hello* me = (hello*)self;
  char text[64];
  snprintf(text,sizeof(text),"clicked %i times",me->clicks);
  c->theme(c->user,smie_accent,1.0f);
  smie_disc(c,w * 0.5f,h * 0.4f,10.0f + me->clicks % 20);
  c->theme(c->user,smie_bright,1.0f);
  c->text(c->user,w * 0.5f,h * 0.4f + 50.0f,14,0,text);
}

static void mouse(void* self, const smie_mouse* mouse) {
  hello* me = (hello*)self;
  if (mouse->what == smie_mouse_down) me->clicks++;
}

/* the menu */

static void say_hello(void* self) {
  hello* me = (hello*)self;
  me->host->say(me->host,"hello from an extension");
}

/* starting and stopping */

static void* start(const smie_host* host) {
  hello* me = (hello*)calloc(1,sizeof(hello));
  smie_panel panel = { "hello", "Hello", me, draw, mouse, NULL, NULL };
  smie_action action = { "hello.say", "Say hello", "Hello", "Ctrl+Shift+H", me, say_hello, NULL, NULL };
  if (!me) return NULL;
  me->host = host;
  host->add_panel(host,&panel);
  host->add_action(host,&action);
  return me;
}

static void stop(void* self) {
  free(self);
}

SMIE_EXTENSION("Hello",start,stop)
