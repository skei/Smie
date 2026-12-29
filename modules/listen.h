// listen: how much a sound changes, to find where something begins. write "uses fft listen" in a module.
//
//   state:   listen_sound ear;
//   init:    listen_start(&s.ear,sr);
//   sample:  if (listen_next(&s.ear,in,20.0f,20000.0f,sr)) {      about 180 times each second
//              s.ear.rise       how much louder it got since the last time, between these two frequencies. a steady
//                               sound gives 0, also when it is loud. a hit is seen when it is about 10 ms old
//              s.ear.level      how loud it is there. a sine from -1 to 1 gives 1
//            }

typedef struct {
  fft_sound sound;
  float last[fft_most / 2 + 1];
  float rise;
  float level;
} listen_sound;

static inline void listen_start(listen_sound* l, float sr) {
  memset(l,0,sizeof(*l));
  fft_start(&l->sound,0.024f,sr);
}

static inline int listen_next(listen_sound* l, float in, float low, float high, float sr) {
  if (!fft_put(&l->sound,in)) return 0;
  float hz = sr / (float)l->sound.size;
  float sum = 0.0f, power = 0.0f, all = 0.0f;
  int first = (int)(low / hz + 0.5f), last = (int)(high / hz + 0.5f);
  int half = l->sound.size / 2;
  if (first < 1) first = 1;
  if (first > half) first = half;
  if (last > half) last = half;
  if (last < first) last = first;
  for (int i=1; i<=half; i++) {
    float re = l->sound.re[i] * 4.0f / (float)l->sound.size;
    float im = l->sound.im[i] * 4.0f / (float)l->sound.size;
    float now = logf(1.0f + 100.0f * sqrtf(re * re + im * im));     // nearly as the ear hears it: soft things count too
    if ((i >= first) && (i <= last)) {
      power += re * re + im * im;
      float much = 1.0f / (float)(i + 8);                           // there are many more numbers high up than low down
      all += much;
      if (now > l->last[i]) sum += much * (now - l->last[i]);
    }
    l->last[i] = now;
  }
  l->rise = sum / all;
  l->level = sqrtf(power / 1.5f);
  return 1;
}
