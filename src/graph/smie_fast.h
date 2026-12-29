#ifndef smie_fast_included
#define smie_fast_included
//----------------------------------------------------------------------

/*
  for containers that run 2, 4 or 8 times as fast ("oversampling").
  this is c code that ends up in the generated code. PATCH is replaced with the name of the plugin

  each step doubles or halves the number of samples, with a filter that is two chains of allpasses.
  the numbers are for an elliptic halfband filter, calculated with the formulas from
  valenzuela and constantinides, "digital signal processing schemes for efficient interpolation and decimation" (1983).
  the first step is flat to 20 kHz at 44100 Hz, and takes away 84 dB. the others have more room, and take away 76 and 74 dB.
  everything that comes through is a few samples late, and high tones a bit more than low ones
*/

//----------------------------------------------------------------------

static const char* SMIE_FAST_SOURCE = R"(/* filters for what runs faster. up makes more samples, and down makes one of them again */

typedef struct { float z[3][16]; } PATCH_fast;

static const int PATCH_fast_count[3] = { 8, 4, 3 };
static const float PATCH_fast_numbers[3][8] = {
  { 0.054447738f, 0.196117841f, 0.376618279f, 0.551633967f, 0.697629535f, 0.810311897f, 0.896304503f, 0.966678623f },
  { 0.070765949f, 0.257853079f, 0.513167575f, 0.817317354f, 0.0f, 0.0f, 0.0f, 0.0f },
  { 0.084301153f, 0.323250006f, 0.715771190f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }
};

/* one of the two chains. which: 0 or 1 */

static float PATCH_fast_chain(float* z, int level, int which, float x) {
  int i;
  for (i=which; i<PATCH_fast_count[level]; i+=2) {
    float y = PATCH_fast_numbers[level][i] * (x - z[i*2+1]) + z[i*2];
    z[i*2] = x;
    z[i*2+1] = y;
    x = y;
  }
  return x;
}

static void PATCH_fast_up(PATCH_fast* self, float value, float* result, int times) {
  int level, count, i;
  result[0] = value;
  for (level=0, count=1; count<times; level++, count*=2) {
    float old[4];
    for (i=0; i<count; i++) old[i] = result[i];
    for (i=0; i<count; i++) {
      result[i*2]   = PATCH_fast_chain(self->z[level],level,0,old[i]);
      result[i*2+1] = PATCH_fast_chain(self->z[level],level,1,old[i]);
    }
  }
}

static float PATCH_fast_down(PATCH_fast* self, float* values, int times) {
  int level, count, i;
  for (level=((times == 8) ? 2 : (times == 4) ? 1 : 0), count=times/2; level>=0; level--, count/=2) {
    for (i=0; i<count; i++) {
      float a = PATCH_fast_chain(self->z[level],level,0,values[i*2+1]);
      float b = PATCH_fast_chain(self->z[level],level,1,values[i*2]);
      values[i] = 0.5f * (a + b);
    }
  }
  return values[0];
}

)";

//----------------------------------------------------------------------
#endif
