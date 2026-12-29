/* a small library, for trying 'link' in modules */

#ifndef smietest_included
#define smietest_included

typedef struct smietest smietest;

smietest* smietest_open(float gain);                  /* writes "open" in the file $SMIETEST_LOG */
float     smietest_play(smietest* self, float x);     /* x * gain, one sample later */
void      smietest_close(smietest* self);             /* writes "close" */

#endif
