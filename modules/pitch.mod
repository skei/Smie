# finds the tone of a sound with one note at a time. it stays on the last one when it gets silent. a leap must last a little before it
# is believed, because voices are full of short moments that look like another octave. for yodeling, turn steady down

module pitch
group analysis
in signal in
in param lowest = 60 min 30 max 500 unit Hz scale log
in param highest = 1000 min 200 max 4000 unit Hz scale log
in param steady = 80 min 0 max 500 unit ms                  # how long an octave must last. smaller leaps are quicker. 0 believes everything
out signal freq           # in Hz
out signal sure           # 0 to 1. below 0.5 it is probably not a tone
include:
/* compares the sound with itself a little earlier (yin, by de Cheveigne and Kawahara), a few distances for each sample */
#define PITCH_SIZE 1024
static inline float pitch_semis(float a, float b) { return 12.0f * log2f(a / b); }
/* the exact place of a dip, between the distances */
static inline float pitch_place(const float* work, int at) {
  float bend = work[at - 1] - 2.0f * work[at] + work[at + 1];
  return (float)at + ((bend > 1e-9f) ? 0.5f * (work[at - 1] - work[at + 1]) / bend : 0.0f);
}
state:
    float buffer[4096];
    float work[1024];
    float low[2];    // takes away the overtones that are too high
    float total;
    float freq;
    float sure;
    float other;     // where it may be on the way to, and for how long
    float lasted;    // in ms
    float usual;     // where the voice has been in the last seconds, in semitones from 440 Hz
    uint32_t pos;
    uint32_t start;
    uint32_t wait;
    uint32_t skip;   // only every this many samples
    int distance;
    int longest;
init:
    s.skip = (uint32_t)(sr / 16000.0f);
    if (s.skip < 1u) s.skip = 1u;
sample:
      float cut = 1.0f - expf(-6.2831853f * 2.0f * highest / sr);
      s.low[0] += cut * (in - s.low[0]);
      s.low[1] += cut * (s.low[0] - s.low[1]);
      if (s.wait == 0u) {
        float rate = sr / (float)s.skip;
        s.buffer[s.pos & 4095u] = s.low[1];
        s.pos += 1u;
        s.wait = s.skip;
        if (s.distance == 0) {                              // begin again with the newest sound
          s.longest = (int)(rate / lowest);
          if (s.longest > 700) s.longest = 700;
          s.start = s.pos - (uint32_t)(PITCH_SIZE + s.longest + 1);
          s.total = 0.0f;
          s.work[0] = 1.0f;
          s.distance = 1;
        }
        for (int n=0; (n < 4) && (s.distance <= s.longest); n++) {
          float sum = 0.0f;
          for (int i=0; i<PITCH_SIZE; i+=4) {
            float d = s.buffer[(s.start + (uint32_t)i) & 4095u] - s.buffer[(s.start + (uint32_t)(i + s.distance)) & 4095u];
            sum += d * d;
          }
          s.total += sum;
          s.work[s.distance] = (s.total > 1e-9f) ? sum * (float)s.distance / s.total : 1.0f;
          s.distance++;
        }
        if (s.distance > s.longest) {
          int first = (int)(rate / highest), found = 0;
          float least = 1.0f;
          if (first < 2) first = 2;
          for (int i=first; i<s.longest; i++) if (s.work[i] < least) { least = s.work[i]; found = i; }
          for (int i=first; i<s.longest; i++) {             // the first one that is nearly as good, else it can be an octave too low
            if ((s.work[i] < least + 0.1f) && (s.work[i] <= s.work[i + 1]) && (s.work[i] <= s.work[i - 1])) { found = i; break; }
          }
          s.sure = 1.0f - least;
          if (found && (least < 0.5f)) {
            const float now = rate / pitch_place(s.work,found), time = 1000.0f * (float)((s.longest + 3) / 4) / rate;
            if (s.freq <= 0.0f) { s.freq = now; s.usual = pitch_semis(now,440.0f); }
            const float leap = pitch_semis(now,s.freq);
            if ((fabsf(leap) < 2.5f) || (steady <= 0.0f)) {
              s.freq = now;
              s.lasted = fmaxf(s.lasted - time,0.0f);
            }
            else {
              int near = 0;                                 // is the tone from before still there?
              for (int i=(int)(rate / s.freq * 0.87f); i<=(int)(rate / s.freq * 1.15f); i++) {
                if ((i < first) || (i >= s.longest) || (s.work[i] > s.work[i + 1]) || (s.work[i] > s.work[i - 1])) continue;
                if (!near || (s.work[i] < s.work[near])) near = i;
              }
              const int still = near && (s.work[near] < least + 0.35f);
              if ((s.other <= 0.0f) || (fabsf(pitch_semis(now,s.other)) > 1.5f)) s.lasted = 0.0f;
              s.other = now;
              // up: the old one is always there too, so the new one must be as clear. down: the old one must be weaker than the new
              if ((s.work[found] < 0.25f) && (!near || ((leap > 0.0f) ? (s.work[found] < s.work[near] * 1.5f + 0.005f) : (s.work[near] > least + 0.1f)))) s.lasted += time;
              const float home = pitch_semis(now,440.0f) - s.usual, away = pitch_semis(s.freq,440.0f) - s.usual;
              float need = steady;
              if (fabsf(leap) < 9.0f) need *= 0.4f;
              if (fabsf(home) < fabsf(away) - 3.0f) need *= 0.4f;       // back to where the voice usually is
              else if (leap < -9.0f) need *= 2.5f;                      // a creak is an octave down, and there are more of those than of leaps
              if (s.lasted >= need) { s.freq = now; s.lasted = 0.0f; s.other = 0.0f; }
              else if (still) s.freq = rate / pitch_place(s.work,near);
            }
            s.usual += (pitch_semis(s.freq,440.0f) - s.usual) * fminf(time / 1500.0f,1.0f);
          }
          s.distance = 0;
        }
      }
      s.wait--;
      freq = s.freq;
      sure = s.sure;
