// wavelets: splits sound into octaves, and puts it together again. an fft is as slow for the high tones as for the low ones,
// but here the high octaves are quick and the low ones are slow, so a hit stays a hit. write "uses wavelets" in a module.
//
//   state:   wavelets_sound sound;                    one for each channel
//   init:    wavelets_start(&s.sound,latency,sr);     and "latency 0.045 or 0.01 0.025 0.09" at the top of the module. a longer one
//                                                     separates the octaves better. 0.01 is the simplest wavelet, and sounds square
//   sample:  if (wavelets_next(&s.sound,in,&out)) {   now and then there are new numbers
//              for (int i=0; i<=s.sound.levels; i++) {
//                float* list = s.sound.list[i];             change them. 0 is what is below the lowest octave, and
//                int count = s.sound.count[i];              the last one is the highest octave. it has the most numbers
//              }
//              wavelets_finish(&s.sound);
//            }
//
// all the lists are about the same little piece of time, s.sound.size samples. if nothing is changed, the sound is the same as before,
// only later. a number is a small wave, in one place, in one octave. few of them must carry a low sound, so they are larger there:
// divide with wavelets_large(&s.sound,i), and they are as loud as the sound is.
// wavelets_octave(&s.sound,i) is where octave i belongs in a picture with 0 to 8, so it is the same at all sample rates
//
// they can also go in a wire, so each module does one thing: "in wavelets in" and "out wavelets out". to_wavelets and from_wavelets are at the ends.
// the wire is 0 most of the time, and a wavelets_piece in the sample where there are new numbers:
//
// wire: wavelets wavelets_piece color 6fd6a8
//
//   in->list[i][k]             the numbers, that can only be read. in->count[i], in->levels and in->size are as above
//
//   to change them:   state:   wavelets_own made;
//                     sample:  if (in) {
//                                wavelets_copy(&s.made,in);                   now s.made.list[i][k] can be changed
//                                out = &s.made.piece;
//                              }
//   with two wires:   if (in && wavelets_same(a,b))                           both must come from to_wavelets with the same latency

enum { wavelets_levels = 10, wavelets_most = 1024, wavelets_taps = 16, wavelets_room = 32768 };

typedef struct {
  float  list[wavelets_levels + 1][wavelets_most / 2];
  int    count[wavelets_levels + 1];
  int    levels;
  int    size;                                               // samples each time
  int    taps;                                               // how long the wavelet is
  int    pos;
  float  in[wavelets_most];
  float  out[wavelets_most];
  float  before[wavelets_levels][wavelets_taps];             // the end of the last piece, on the way down
  float  after[wavelets_levels][wavelets_taps];              // what is left over for the next one, on the way up
  float  late[wavelets_levels][wavelets_room / 4];           // the quick octaves wait for the slow ones
  int    late_pos[wavelets_levels];
  float  end[wavelets_room];                                 // and the sound waits until it is as late as it said
  int    end_size;
  int    end_pos;
} wavelets_sound;

typedef struct {
  const float* list[wavelets_levels + 1];
  int   count[wavelets_levels + 1];
  int   levels, size, taps, end_size;
} wavelets_piece;

typedef struct {
  wavelets_piece piece;
  float list[wavelets_levels + 1][wavelets_most / 2];
} wavelets_own;

// the wavelets of haar, daubechies (4), and two that are nearly the same both ways (symlets, 8 and 16)

static inline const float* wavelets_shape(int taps) {
  static const float two[2] = { 0.7071067812f, 0.7071067812f };
  static const float four[4] = { 0.4829629131f, 0.8365163037f, 0.2241438680f, -0.1294095226f };
  static const float eight[8] = { 0.0322231006f, -0.0126039673f, -0.0992195436f, 0.2978577956f, 0.8037387518f, 0.4976186676f, -0.0296355276f, -0.0757657148f };
  static const float sixteen[16] = { 0.0018899503f, -0.0003029205f, -0.0149522583f, 0.0038087520f, 0.0491371797f, -0.0272190299f, -0.0519458381f, 0.3644418948f,
    0.7771857517f, 0.4813596513f, -0.0612733591f, -0.1432942384f, 0.0076074873f, 0.0316950878f, -0.0005421323f, -0.0033824160f };
  return (taps == 2) ? two : (taps == 4) ? four : (taps == 8) ? eight : sixteen;
}

static inline int wavelets_octave(const wavelets_sound* w, int i) {
  return (i < 8) ? i : 8;                                    // above 24 kHz they are together with the highest
}

static inline float wavelets_large(const wavelets_sound* w, int i) {
  return sqrtf((float)(w->size / w->count[i]));
}

static inline void wavelets_start(wavelets_sound* w, float seconds, float sr) {
  memset(w,0,sizeof(*w));
  const int late = (int)(seconds * sr);
  int levels = (int)lroundf(log2f(sr / 187.5f));             // the lowest octave is from about 90 Hz
  if (levels < 3) levels = 3;
  if (levels > wavelets_levels) levels = wavelets_levels;
  while ((levels > 1) && ((1 << levels) > late)) levels--;
  w->levels = levels;
  w->size = 1 << levels;
  w->taps = 2;
  for (int taps=4; taps<=wavelets_taps; taps*=2) if (w->size + (taps - 2) * (w->size - 1) <= late) w->taps = taps;
  w->count[0] = 1;
  for (int i=1; i<=levels; i++) w->count[i] = 1 << (i - 1);
  w->end_size = late - w->size - (w->taps - 2) * (w->size - 1);
  if (w->end_size < 0) w->end_size = 0;
  if (w->end_size > wavelets_room - 1) w->end_size = wavelets_room - 1;
}

static inline void wavelets_split(wavelets_sound* w) {
  const float* shape = wavelets_shape(w->taps);
  const int taps = w->taps, keep = taps - 2;
  float now[wavelets_most + wavelets_taps], low[wavelets_most / 2];
  int count = w->size;
  memcpy(now + keep,w->in,sizeof(float) * (size_t)count);
  for (int level=w->levels; level>=1; level--) {             // the highest octave first, and then what is left
    float* before = w->before[level - 1];
    float* late = w->late[level - 1];
    const int wait = keep * ((1 << (level - 1)) - 1), half = count / 2;
    memcpy(now,before,sizeof(float) * (size_t)keep);
    for (int i=0; i<half; i++) {
      const float* x = now + i * 2;
      float a = 0.0f, b = 0.0f;
      for (int j=0; j<taps; j+=2) {
        a += shape[j] * x[j] + shape[j + 1] * x[j + 1];
        b += shape[taps - 1 - j] * x[j] - shape[taps - 2 - j] * x[j + 1];
      }
      low[i] = a;
      if (wait) {
        int* pos = &w->late_pos[level - 1];
        w->list[level][i] = late[*pos];
        late[*pos] = b;
        if (++*pos >= wait) *pos = 0;
      }
      else w->list[level][i] = b;
    }
    memcpy(before,now + count,sizeof(float) * (size_t)keep);
    memcpy(now + keep,low,sizeof(float) * (size_t)half);
    count = half;
  }
  w->list[0][0] = now[keep];
}

static inline void wavelets_finish(wavelets_sound* w) {
  const float* shape = wavelets_shape(w->taps);
  const int taps = w->taps, keep = taps - 2;
  float now[wavelets_most + wavelets_taps], low[wavelets_most];
  low[0] = w->list[0][0];
  for (int level=1; level<=w->levels; level++) {
    float* after = w->after[level - 1];
    const float* high = w->list[level];
    const int half = w->count[level], count = half * 2;
    memcpy(now,after,sizeof(float) * (size_t)keep);
    memset(now + keep,0,sizeof(float) * (size_t)count);
    for (int i=0; i<half; i++) {
      float* x = now + i * 2;
      for (int j=0; j<taps; j+=2) {
        x[j]     += shape[j]     * low[i] + shape[taps - 1 - j] * high[i];
        x[j + 1] += shape[j + 1] * low[i] - shape[taps - 2 - j] * high[i];
      }
    }
    memcpy(low,now,sizeof(float) * (size_t)count);
    memcpy(after,now + count,sizeof(float) * (size_t)keep);
  }
  memcpy(w->out,low,sizeof(float) * (size_t)w->size);
}

// one sample in, and one out. 1 when there are new numbers

static inline int wavelets_next(wavelets_sound* w, float in, float* out) {
  float x = w->out[w->pos];
  if (w->end_size) {
    const float y = w->end[w->end_pos];
    w->end[w->end_pos] = x;
    if (++w->end_pos >= w->end_size) w->end_pos = 0;
    x = y;
  }
  *out = x;
  w->in[w->pos] = in;
  if (++w->pos < w->size) return 0;
  w->pos = 0;
  wavelets_split(w);
  return 1;
}

//---------- in wires

static inline const wavelets_piece* wavelets_give(wavelets_piece* p, const wavelets_sound* w) {
  for (int i=0; i<=wavelets_levels; i++) {
    p->list[i] = w->list[i];
    p->count[i] = w->count[i];
  }
  p->levels = w->levels;
  p->size = w->size;
  p->taps = w->taps;
  p->end_size = w->end_size;
  return p;
}

static inline void wavelets_copy(wavelets_own* own, const wavelets_piece* in) {
  own->piece = *in;
  for (int i=0; i<=in->levels; i++) {
    memcpy(own->list[i],in->list[i],sizeof(float) * (size_t)in->count[i]);
    own->piece.list[i] = own->list[i];
  }
}

static inline int wavelets_same(const wavelets_piece* a, const wavelets_piece* b) {
  return a && b && (a->size == b->size) && (a->taps == b->taps) && (a->end_size == b->end_size);
}

// what a number in octave i can be, when the sound is 1

static inline float wavelets_piece_large(const wavelets_piece* p, int i) { return sqrtf((float)(p->size / p->count[i])); }

// sound again. first play one sample, and then take what is new, if there is something

static inline float wavelets_play(wavelets_sound* w) {
  const float x = (w->pos < w->size) ? w->out[w->pos] : 0.0f;
  if (w->pos < w->size) w->pos++;
  if (!w->end_size) return x;
  const float y = w->end[w->end_pos];
  w->end[w->end_pos] = x;
  if (++w->end_pos >= w->end_size) w->end_pos = 0;
  return y;
}

static inline void wavelets_take(wavelets_sound* w, const wavelets_piece* in) {
  if ((w->size != in->size) || (w->taps != in->taps) || (w->end_size != in->end_size)) {     // the first one, or another latency
    memset(w,0,sizeof(*w));
    w->levels = in->levels;
    w->size = in->size;
    w->taps = in->taps;
    w->end_size = in->end_size;
    for (int i=0; i<=in->levels; i++) w->count[i] = in->count[i];
  }
  for (int i=0; i<=in->levels; i++) memcpy(w->list[i],in->list[i],sizeof(float) * (size_t)in->count[i]);
  wavelets_finish(w);
  w->pos = 0;
}
