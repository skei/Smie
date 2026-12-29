/*
  runs the echo example, straight from the generated c code.
  writes the raw output to a file, so different compilers can be compared
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "smie_echo.h"

#define NUM 48000

static float in0[NUM], in1[NUM], out0[NUM], out1[NUM], x0[NUM], x1[NUM];

static int fail(const char* text) {
  printf("FAILED: %s\n",text);
  return 1;
}

int main(int argc, char** argv) {
  const float* in[2] = { in0, in1 };
  float* out[2] = { out0, out1 };
  smie_echo* self = (smie_echo*)malloc(smie_echo_size());
  FILE* file;
  int i, first = -1;
  in0[0] = 1.0f;
  smie_echo_init(self,48000.0f);
  smie_echo_process(self,in,out,NUM);

  /* one click in: the same click out, and the first echo after 0.25 seconds */

  if (out0[0] != 1.0f) return fail("the dry sound is missing");
  for (i=1; i<NUM; i++) if (fabsf(out0[i]) > 1e-4f) { first = i; break; }
  if (first != 12000) { printf("first echo at %i\n",first); return fail("the echo is not at 0.25 seconds"); }
  for (i=0; i<NUM; i++) if (out1[i] != 0.0f) return fail("sound in the wrong channel");

  /* small blocks, and the same buffer for input and output, must not change anything */

  smie_echo_reset(self);
  memcpy(x0,in0,sizeof(x0));
  memcpy(x1,in1,sizeof(x1));
  for (i=0; i<NUM; ) {
    const float* in2[2];
    float* out2[2];
    int n = 1 + (i % 97);
    if (n > NUM - i) n = NUM - i;
    in2[0] = out2[0] = x0 + i;
    in2[1] = out2[1] = x1 + i;
    smie_echo_process(self,in2,out2,n);
    i += n;
  }
  if (memcmp(x0,out0,sizeof(x0)) != 0) return fail("small blocks in the same buffer sound different");

  /* knobs are kept inside min and max */

  smie_echo_set_value(self,2,99.0f);
  if (smie_echo_get_value(self,2) != smie_echo_get_knob(2)->max_value) return fail("knob outside of max");
  smie_echo_set_value(self,-1,0.0f);
  smie_echo_set_value(self,1000,0.0f);

  if (argc > 1) {
    file = fopen(argv[1],"wb");
    if (!file) return fail("can't write");
    fwrite(out0,sizeof(out0),1,file);
    fclose(file);
  }
  free(self);
  return 0;
}
