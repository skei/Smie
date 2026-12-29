// link: smietest
#include <smietest.h>

static inline float smie_library_play(smietest* self, float x) { return self ? smietest_play(self,x) : 0.0f; }
