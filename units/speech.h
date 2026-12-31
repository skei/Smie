// speech: a small voice that can say the sounds of a language, one after the other. write "uses speech" in a module.
//
//   state:   speech_voice voice;
//   sample:  speech_say(&s.voice,which,next);                          a new sound begins. which is a place in speech_sounds, and next is the one after it,
//                                                                      or 0. p, t and k can't be heard without the next one
//            out = speech_next(&s.voice,freq,size,breath,sr);          size is the head: 1 is a man, 1.17 a woman, and 1.35 a child. breath is 0 to 1
//            speech_time(which)                                        about how long this sound lasts, in seconds, when nobody is in a hurry
//            speech_find("sh")                                         which one has this name, or 0
//            speech_write(list,most,"h a l ah uu")                        the numbers of many of them, and returns how many there are
//
// it is a buzz, like the one in the throat, and a hiss, through five filters after each other. the filters slide all the time, and never jump: that is
// what we hear as speech. s and sh are hiss with a filter of their own. the frequencies of the vowels are averages that were measured by
// peterson and barney in 1952, and the rest is common knowledge about voices

enum { speech_vowel, speech_open, speech_hiss, speech_stop, speech_quiet };

typedef struct {
  const char* name;
  const char* as;                          // a word where it is
  float f1, f2, f3;                        // where the mouth is
  float voice, air;                        // how much buzz and breath goes through the mouth
  float hiss, hiss_hz, hiss_wide;          // and what is made between the teeth
  float ms;
  int   kind;
} speech_sound;

static const speech_sound speech_sounds[] = {
  { "",   "a pause", 500, 1500, 2500,  0.0f, 0.0f,   0.0f,  4000, 2000,  90, speech_quiet },
  { "ee", "see",     270, 2290, 3010,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "i",  "sit",     390, 1990, 2550,  1.0f, 0.0f,   0.0f,  4000, 2000, 110, speech_vowel },
  { "e",  "bed",     530, 1840, 2480,  1.0f, 0.0f,   0.0f,  4000, 2000, 120, speech_vowel },
  { "ae", "cat",     660, 1720, 2410,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "ah", "father",  730, 1090, 2440,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "o",  "or",      500,  820, 2410,  1.0f, 0.0f,   0.0f,  4000, 2000, 140, speech_vowel },
  { "u",  "but",     640, 1190, 2390,  1.0f, 0.0f,   0.0f,  4000, 2000, 110, speech_vowel },
  { "uu", "book",    440, 1020, 2240,  1.0f, 0.0f,   0.0f,  4000, 2000, 100, speech_vowel },
  { "oo", "you",     300,  870, 2240,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "er", "her",     490, 1350, 1690,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "a",  "about",   500, 1450, 2450,  0.8f, 0.0f,   0.0f,  4000, 2000,  70, speech_vowel },
  { "y",  "über",    280, 1850, 2200,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "oe", "schön",   390, 1550, 2250,  1.0f, 0.0f,   0.0f,  4000, 2000, 150, speech_vowel },
  { "w",  "we",      290,  650, 2200,  0.7f, 0.0f,   0.0f,  4000, 2000,  70, speech_open },
  { "j",  "yes",     270, 2250, 3000,  0.7f, 0.0f,   0.0f,  4000, 2000,  70, speech_open },
  { "r",  "red",     330, 1100, 1550,  0.7f, 0.0f,   0.0f,  4000, 2000,  80, speech_open },
  { "l",  "let",     350, 1050, 2800,  0.6f, 0.0f,   0.0f,  4000, 2000,  80, speech_open },
  { "m",  "me",      250, 1050, 2200,  0.55f, 0.0f,  0.0f,  4000, 2000,  85, speech_open },
  { "n",  "no",      250, 1550, 2550,  0.55f, 0.0f,  0.0f,  4000, 2000,  80, speech_open },
  { "ng", "sing",    250, 2100, 2700,  0.55f, 0.0f,  0.0f,  4000, 2000,  90, speech_open },
  { "h",  "hat",       0,    0,    0,  0.0f, 0.8f,   0.0f,  4000, 2000,  80, speech_hiss },     // the mouth is where the next one is
  { "s",  "so",      320, 1600, 2600,  0.0f, 0.0f,   0.35f, 6200, 1800, 120, speech_hiss },
  { "sh", "she",     320, 1800, 2500,  0.0f, 0.05f,  0.45f, 2800, 1000, 120, speech_hiss },
  { "f",  "far",     330, 1050, 2200,  0.0f, 0.03f,  0.10f, 4500, 7000, 100, speech_hiss },
  { "th", "thin",    330, 1350, 2550,  0.0f, 0.03f,  0.08f, 6000, 6000,  90, speech_hiss },
  { "z",  "zoo",     300, 1600, 2600,  0.4f, 0.0f,   0.20f, 6200, 1800,  90, speech_hiss },
  { "zh", "beige",   300, 1800, 2500,  0.4f, 0.0f,   0.25f, 2800, 1000,  90, speech_hiss },
  { "v",  "very",    300, 1050, 2200,  0.5f, 0.0f,   0.05f, 4500, 7000,  65, speech_hiss },
  { "dh", "this",    300, 1350, 2550,  0.5f, 0.0f,   0.04f, 6000, 6000,  55, speech_hiss },
  { "p",  "pen",     250,  850, 2150,  0.0f, 0.45f,  0.12f, 1000, 1500, 120, speech_stop },
  { "b",  "bed",     250,  850, 2150,  0.15f, 0.0f,  0.10f, 1000, 1500,  75, speech_stop },
  { "t",  "ten",     250, 1750, 2700,  0.0f, 0.35f,  0.35f, 4300, 2500, 115, speech_stop },
  { "d",  "day",     250, 1750, 2700,  0.15f, 0.0f,  0.22f, 4300, 2500,  70, speech_stop },
  { "k",  "cat",     250, 1900, 2350,  0.0f, 0.45f,  0.35f, 2000,  900, 120, speech_stop },
  { "g",  "go",      250, 1900, 2350,  0.15f, 0.0f,  0.22f, 2000,  900,  80, speech_stop },
  { "ch", "chair",   250, 1800, 2600,  0.0f, 0.1f,   0.45f, 2900, 1200, 160, speech_stop },
  { "dj", "joy",     250, 1800, 2600,  0.15f, 0.0f,  0.30f, 2900, 1200, 110, speech_stop },
};
enum { speech_count = (int)(sizeof(speech_sounds) / sizeof(speech_sounds[0])) };

typedef struct { double b, c, a, y1, y2; } speech_filter;

typedef struct {
  int    now, after;
  int    age;                              // samples since it began
  int    wait;                             // until the filters are moved again
  float  f1, f2, f3, voice, air, hiss;     // these glide
  float  hz, wide, phase, soft, before;
  uint32_t noise;
  speech_filter mouth[5], teeth;
} speech_voice;

static inline float speech_time(int which) { return speech_sounds[which].ms * 0.001f; }

static inline int speech_find(const char* name) {
  for (int i=1; i<speech_count; i++) if (!strcmp(name,speech_sounds[i].name)) return i;
  return 0;
}

static inline int speech_write(float* list, int most, const char* text) {
  int count = 0;
  while (*text && (count < most)) {
    char name[4] = { 0, 0, 0, 0 };
    for (int i=0; *text && (*text != ' '); text++) if (i < 3) name[i++] = *text;
    while (*text == ' ') text++;
    list[count++] = (float)speech_find(name);
  }
  return count;
}

static inline void speech_say(speech_voice* v, int which, int next) {
  v->now = ((which > 0) && (which < speech_count)) ? which : 0;
  v->after = ((next > 0) && (next < speech_count)) ? next : 0;
  v->age = 0;
}

static inline void speech_tune(speech_filter* f, float hz, float wide, float sr) {
  const double r = exp(-3.14159265358979 * (double)wide / (double)sr);
  f->c = -r * r;
  f->b = 2.0 * r * cos(6.28318530717959 * fmin((double)hz,0.48 * (double)sr) / (double)sr);
  f->a = 1.0 - f->b - f->c;
}

static inline double speech_run(speech_filter* f, double in) {
  const double y = f->a * in + f->b * f->y1 + f->c * f->y2 + 1e-20;
  f->y2 = f->y1;
  f->y1 = y;
  return y;
}

static inline float speech_next(speech_voice* v, float freq, float size, float breath, float sr) {
  const speech_sound* now = &speech_sounds[v->now];
  const speech_sound* to = now;                                          // where the mouth goes
  const float ms = 1000.0f * (float)v->age / sr;
  float voice = now->voice, air = now->air, hiss = now->hiss, quick = 5.0f, slide = 16.0f;
  if ((now->f1 < 1.0f) && v->after) to = &speech_sounds[v->after];
  if (now->kind == speech_stop) {
    const float closed = (now->ms > 100.0f) ? 60.0f : 45.0f, burst = (now->ms > 150.0f) ? 70.0f : (now->ms < 111.0f) && (now->ms > 100.0f) ? 45.0f : 14.0f;
    quick = 2.0f;
    slide = 8.0f;
    if (ms < closed) { air = 0.0f; hiss = 0.0f; }                        // the mouth is closed, and nothing comes out
    else {
      if (ms > closed + burst) hiss = 0.0f;
      if (v->after && (speech_sounds[v->after].f1 > 1.0f)) { to = &speech_sounds[v->after]; slide = 18.0f; }
      if (now->voice > 0.0f) voice = 0.5f;
    }
  }
  const float move = 1.0f - expf(-1000.0f / (slide * sr)), fast = 1.0f - expf(-1000.0f / (quick * sr));
  if (v->f1 < 1.0f) { v->f1 = 500.0f; v->f2 = 1500.0f; v->f3 = 2500.0f; v->noise = 12345u; }
  if ((now->kind != speech_quiet) && (to->f1 > 1.0f)) {                  // a pause doesn't move the mouth
    v->f1 += (to->f1 - v->f1) * move;
    v->f2 += (to->f2 - v->f2) * move;
    v->f3 += (to->f3 - v->f3) * move;
  }
  v->voice += (voice - v->voice) * fast;
  v->air += (air - v->air) * fast;
  v->hiss += (hiss - v->hiss) * ((hiss > v->hiss) ? fast : 1.0f - expf(-1000.0f / (8.0f * sr)));
  if (hiss > 0.0f) { v->hz = now->hiss_hz; v->wide = now->hiss_wide; }
  v->age++;
  if (--v->wait < 0) {
    v->wait = 15;
    const int is_nose = (now->kind == speech_open) && (now->voice < 0.58f);
    speech_tune(&v->mouth[0],v->f1 * size,is_nose ? 90.0f : 65.0f,sr);
    speech_tune(&v->mouth[1],v->f2 * size,is_nose ? 200.0f : 90.0f,sr);
    speech_tune(&v->mouth[2],v->f3 * size,is_nose ? 250.0f : 140.0f,sr);
    speech_tune(&v->mouth[3],3500.0f * size,220.0f,sr);
    speech_tune(&v->mouth[4],4500.0f * size,300.0f,sr);
    speech_tune(&v->teeth,fmaxf(v->hz,500.0f),fmaxf(v->wide,500.0f),sr);
  }
  v->phase += fminf(fmaxf(freq,1.0f) / sr,0.5f);
  if (v->phase >= 1.0f) v->phase -= 1.0f;
  v->noise = v->noise * 1664525u + 1013904223u;
  const float white = (float)(v->noise >> 8) / 8388608.0f - 1.0f, open = v->phase / 0.62f;
  const float buzz = (open < 1.0f) ? 2.0f * open - 3.0f * open * open : 0.0f;         // the air that comes through when the cords are open, and how fast it changes
  const float blow = white * ((open < 1.0f) ? 1.0f : 0.5f);
  double x = (double)(1.6f * v->voice * (buzz * (1.0f - breath) + 0.35f * breath * blow) + 0.5f * v->air * white);
  for (int i=4; i>=0; i--) x = speech_run(&v->mouth[i],x);
  const float teeth = (float)speech_run(&v->teeth,(double)(white * v->hiss));
  return 0.24f * (float)x + 0.32f * teeth;
}
