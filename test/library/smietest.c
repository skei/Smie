#include <stdio.h>
#include <stdlib.h>
#include "smietest.h"

struct smietest {
  float gain;
  float before;
};

static void say(const char* text) {
  const char* path = getenv("SMIETEST_LOG");
  FILE* file = path ? fopen(path,"a") : NULL;
  if (!file) return;
  fprintf(file,"%s\n",text);
  fclose(file);
}

smietest* smietest_open(float gain) {
  smietest* self = calloc(1,sizeof(smietest));
  if (!self) return NULL;
  self->gain = gain;
  say("open");
  return self;
}

float smietest_play(smietest* self, float x) {
  float result = self->before;
  self->before = x * self->gain;
  return result;
}

void smietest_close(smietest* self) {
  if (!self) return;
  free(self);
  say("close");
}
