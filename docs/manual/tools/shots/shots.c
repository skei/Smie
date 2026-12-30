/* an extension for making the pictures in the manual: opens the graphs in a list, one after the other, and says when each
   one is ready to be photographed. see make_pictures.py */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "smie_api.h"

typedef struct shots {
  const smie_host* host;
  char dir[512];
  char graph[512];        /* the one that is open. it is written in "ready", so nobody takes a picture of the wrong one */
  int  wait;              /* times moving() has been called since the last step */
  int  is_open;
  int  keys[8];
  int  num_keys;
} shots;

static void draw(void* self, const smie_canvas* c, float w, float h) { (void)self; (void)c; (void)w; (void)h; }

static char* load(const char* path) {
  FILE* f = fopen(path,"rb");
  char* text;
  long size;
  if (!f) return NULL;
  fseek(f,0,SEEK_END); size = ftell(f); rewind(f);
  text = (char*)calloc(1,(size_t)size + 1);
  if (fread(text,1,(size_t)size,f) != (size_t)size) { }
  fclose(f);
  return text;
}

static int moving(void* self) {
  shots* me = (shots*)self;
  const smie_host* host = me->host;
  char path[600];
  FILE* f;
  int i;
  me->wait++;
  if (!me->is_open) {                                   /* is there a new one? "next" has the path, the keys, and how long to wait */
    char keys[128];
    int frames = 30;
    char* text;
    char* key;
    snprintf(path,sizeof(path),"%s/next",me->dir);
    if (!(f = fopen(path,"r"))) return 0;
    if (fscanf(f,"%511s %127s %i",me->graph,keys,&frames) != 3) { fclose(f); return 0; }
    fclose(f);
    remove(path);
    for (i=0; i<me->num_keys; i++) host->note_off(host,me->keys[i]);
    me->num_keys = 0;
    text = load(me->graph);
    if (!text || !host->set_graph(host,text)) fprintf(stderr,"shots: can't open %s\n",me->graph);
    free(text);
    host->set_selected(host,"");
    host->run_action(host,"view.show_all");
    for (key=strtok(keys,","); key && (me->num_keys < 8); key=strtok(NULL,",")) if (atoi(key) > 0) me->keys[me->num_keys++] = atoi(key);
    me->wait = -frames;
    me->is_open = 1;
  }
  if (me->wait == -10) for (i=0; i<me->num_keys; i++) host->note_on(host,me->keys[i],0.8f);
  if (me->wait == 0) {
    snprintf(path,sizeof(path),"%s/ready",me->dir);
    if ((f = fopen(path,"w"))) { fprintf(f,"%s\n",me->graph); fclose(f); }
    me->is_open = 0;
  }
  return 0;
}

static void* start(const smie_host* host) {
  shots* me = (shots*)calloc(1,sizeof(shots));
  smie_panel panel = { "shots", "Shots", me, draw, NULL, NULL, moving };
  if (!me) return NULL;
  me->host = host;
  snprintf(me->dir,sizeof(me->dir),"%s",getenv("SMIE_SHOTS") ? getenv("SMIE_SHOTS") : "/tmp");
  host->add_panel(host,&panel);
  return me;
}

static void stop(void* self) { free(self); }

SMIE_EXTENSION("Shots",start,stop)
