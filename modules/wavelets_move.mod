# sends octaves where others should be, and plays pieces of them again or backwards, by chance. each octave has its own chance, so the high tones can stutter
# while the low ones go on

module wavelets_move
group spectrum
main move again back
in wavelets in
in param move = 0 min -4 max 4 show whole                  # so many octaves up or down
in param again = 0.2                                       # the chance that an octave plays its last piece again
in param back = 0                                          # the chance that a piece is backwards
in param times = 8 min 1 max 64 face number show whole     # how many small pieces the same choice lasts. each is about 5 ms
out wavelets out
state:
    wavelets_own made;
    float past[wavelets_levels + 1][64][wavelets_most / 2];
    int what[wavelets_levels + 1], back_now[wavelets_levels + 1];
    int number, length;                                       // in this choice, and how many there are in it
    uint32_t random;
include:
    static float wavelets_move_random(uint32_t* seed) { *seed = *seed * 1664525u + 1013904223u; return (float)(*seed >> 8) / 16777216.0f; }
init:
    s.random = 1u;
    s.length = 1;
sample:
    if (in) {
      if (s.number >= s.length) {
        s.number = 0;
        s.length = (int)(times + 0.5f);
        for (int i=0; i<=in->levels; i++) {
          s.what[i] = wavelets_move_random(&s.random) < again;
          s.back_now[i] = wavelets_move_random(&s.random) < back;
        }
      }
      wavelets_copy(&s.made,in);
      for (int i=0; i<=in->levels; i++) {                      // the same place in the last choice, or what is new
        float* kept = s.past[i][s.number];
        if (!s.what[i]) memcpy(kept,in->list[i],sizeof(float) * (size_t)in->count[i]);
      }
      const int up = (int)lroundf(move);
      for (int i=0; i<=in->levels; i++) {
        const int from = i - up, count = in->count[i];
        float* list = s.made.list[i];
        if ((from < 0) || (from > in->levels)) { memset(list,0,sizeof(float) * (size_t)count); continue; }
        const int source = in->count[from];
        const float* x = s.past[from][s.number];
        for (int k=0; k<count; k++) {
          float y = 0.0f;
          if (source >= count) y = x[k * (source / count)] * sqrtf((float)(source / count));
          else if (k % (count / source) == 0) y = x[k / (count / source)];
          list[k] = y;
        }
        if (s.back_now[from]) for (int k=0; k<count/2; k++) {
          const float y = list[k];
          list[k] = list[count - 1 - k];
          list[count - 1 - k] = y;
        }
      }
      s.number++;
      out = &s.made.piece;
    }
