// wavetable: waves that are read with any pitch, without tones that are too high. used by wavetable.mod and
// wavetable_file.mod and shape_file.mod. write "uses fft wavetable" in a module, and it can make others.
//
//   tables:   wavetable_wave waves[8];
//   prepare:  wavetable_fill(waves[n],samples,1.0f);          samples: wavetable_size of them, one round
//   sample:   out = wavetable_play(tables.waves,8,place,phase,freq / sr);
//
// place is from 0, the first wave, to 1, the last. phase is from 0 to 1

enum { wavetable_size = 2048, wavetable_tones = 512, wavetable_octaves = 10 };   // tones: how many overtones the lowest notes have

typedef float wavetable_wave[wavetable_octaves][wavetable_size + 1];    // each has half as many overtones as the one before

// volume 0 = as loud as a sine

static inline void wavetable_fill(wavetable_wave wave, const float* samples, float volume) {
  float re[wavetable_size], im[wavetable_size], some_re[wavetable_size], some_im[wavetable_size];
  float power = 0.0f;
  for (int i=0; i<wavetable_size; i++) { re[i] = samples[i]; im[i] = 0.0f; }
  fft(re,im,wavetable_size);
  for (int i=1; i<=wavetable_tones; i++) power += re[i] * re[i] + im[i] * im[i];
  if (volume <= 0.0f) volume = (power > 0.0f) ? 0.5f * (float)wavetable_size / sqrtf(power) : 0.0f;
  for (int octave=0; octave<wavetable_octaves; octave++) {
    for (int i=0; i<wavetable_size; i++) {
      int tone = (i <= wavetable_size/2) ? i : wavetable_size - i;
      int is_used = (tone > 0) && (tone <= (wavetable_tones >> octave));
      some_re[i] = is_used ? re[i] * volume : 0.0f;
      some_im[i] = is_used ? im[i] * volume : 0.0f;
    }
    fft_back(some_re,some_im,wavetable_size);
    for (int i=0; i<wavetable_size; i++) wave[octave][i] = some_re[i];
    wave[octave][wavetable_size] = some_re[0];
  }
}

// from a sound file, where each wave is wavetable_size samples. a shorter one is stretched to one wave, and if there are more than
// most, they are spread evenly. nothing is a sine. returns how many waves there are

static inline int wavetable_load(wavetable_wave* waves, int most, const float* sound, int length) {
  float samples[wavetable_size];
  int number = length / wavetable_size;
  int count = (number > most) ? most : (number > 1) ? number : 1;
  for (int i=0; i<count; i++) {
    int from = (count > 1) ? (int)((double)i * (number - 1) / (count - 1) + 0.5) * wavetable_size : 0;
    for (int j=0; j<wavetable_size; j++) {
      if (length == 0) samples[j] = sinf(6.2831853f * (float)j / (float)wavetable_size);
      else if (number > 0) samples[j] = sound[from + j];
      else {
        double x = (double)j * length / wavetable_size;
        int at = (int)x;
        float a = sound[at], b = sound[(at + 1) % length];
        samples[j] = a + (b - a) * (float)(x - at);
      }
    }
    wavetable_fill(waves[i],samples,1.0f);
  }
  return count;
}

static inline float wavetable_read(const float* wave, float x) {
  int i = (int)x;
  return wave[i] + (x - (float)i) * (wave[i + 1] - wave[i]);
}

// step: how far phase goes in one sample

static inline float wavetable_play(const wavetable_wave* waves, int count, float place, float phase, float step) {
  float octave = log2f(2.0f * (float)wavetable_tones * fabsf(step) + 1e-9f) + 1.0f;       // from here, no overtone is too high
  float top = (float)(wavetable_octaves - 1);
  octave = (octave > 0.0f) ? ((octave < top) ? octave : top) : 0.0f;
  int low = (int)octave;
  int high = (low < wavetable_octaves - 1) ? low + 1 : low;
  float darker = octave - (float)low;
  float x = phase * (float)wavetable_size;
  place = ((place > 0.0f) ? ((place < 1.0f) ? place : 1.0f) : 0.0f) * (float)(count - 1);
  int number = (int)place;
  float result = 0.0f;
  for (int i=0; i<2; i++) {
    float amount = i ? place - (float)number : 1.0f - (place - (float)number);
    if (amount <= 0.0f) continue;
    result += amount * ((1.0f - darker) * wavetable_read(waves[number + i][low],x) + darker * wavetable_read(waves[number + i][high],x));
  }
  return result;
}
