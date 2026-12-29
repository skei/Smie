# finds the beat in music that comes in, and how fast it is. it needs some seconds, and goes on by itself in the pauses.
# for a sound that isn't in time with the song. if it is, use clock

module beat
group analysis
uses fft listen
in signal in
in param slowest = 75 min 40 max 120                           # beats in a minute. it finds a speed from this to twice as much
in param split = 1 min 1 max 8 face number show whole          # how many times the gate opens in each beat
in param move = 0 min -0.5 max 0.5                             # the gate comes later, or earlier. 0.5 is between two beats
out signal gate
out signal phase                                               # from 0 to 1 in each beat
out signal bpm
out signal time                                                # seconds from one beat to the next. for the time in a delay
out signal sure                                                # 0 to 1. above 0.3 it has probably found something
include:
enum { beat_kept = 4096, beat_window = 1024 };
/* between two of the numbers */
static inline float beat_at(const float* list, float place) {
  int one = (int)place;
  return list[one] + (place - (float)one) * (list[one + 1] - list[one]);
}
state:
    listen_sound ear;
    float rise[beat_kept];
    float like[2050];        // how much it is like itself, this many steps earlier
    uint32_t pos;
    uint32_t start;
    int count;               // of like, that are ready
    int longest;
    float average;
    float period;            // steps from one beat to the next. 0 = nothing found yet
    float sure;
    float phase;
    float push;              // moves the phase a little for each sample, until it is right
    int wrong;               // how many times it has looked like another beat
init:
    listen_start(&s.ear,sr);
sample:
      float step = (float)(s.ear.sound.size / 4);              // samples
      if (listen_next(&s.ear,in,20.0f,20000.0f,sr)) {
        float rate = sr / step;
        s.rise[s.pos++ & (beat_kept - 1)] = s.ear.rise;
        if (s.count == 0) {
          s.start = s.pos;
          s.average = 0.0f;
          for (uint32_t i=1; i<=beat_window; i++) s.average += s.rise[(s.start - i) & (beat_kept - 1)] / (float)beat_window;
          s.longest = (int)(4.0f * rate * 60.0f / slowest) + 2;
          if (s.longest > 2049) s.longest = 2049;
        }
        for (int n=0; (n < s.longest / 80 + 1) && (s.count <= s.longest); n++) {      // some of them each time
          float sum = 0.0f;
          for (uint32_t i=1; i<=beat_window; i++) {
            sum += (s.rise[(s.start - i) & (beat_kept - 1)] - s.average) * (s.rise[(s.start - i - (uint32_t)s.count) & (beat_kept - 1)] - s.average);
          }
          s.like[s.count++] = sum;
        }
        if (s.count > s.longest) {
          float shortest = rate * 30.0f / slowest;
          float best = 0.0f, found = 0.0f, now = 0.0f;
          for (float p=shortest; p<=shortest*2.0f; p*=1.002f) {                      // it should fit one to four beats earlier
            float sum = 0.0f;
            int times = 0;
            for (int k=1; k<=4; k++) if (p * (float)k < (float)(s.longest - 1)) { sum += beat_at(s.like,p * (float)k); times++; }
            if (times > 0) sum /= (float)times;
            if (sum > best) { best = sum; found = p; }
            if ((s.period > 0.0f) && (fabsf(p / s.period - 1.0f) < 0.03f) && (sum > now)) now = sum;
          }
          float level = s.like[0];
          if ((level > 0.001f) && (best > 0.05f * level)) {
            s.sure = fminf(best / level,1.0f);
            if ((s.period == 0.0f) || (best > now * 1.15f) || (fabsf(found / s.period - 1.0f) < 0.03f)) {
              if (fabsf(found / fmaxf(s.period,1.0f) - 1.0f) < 0.03f) s.period += 0.3f * (found - s.period);
              else { s.period = found; s.wrong = 9; }
            }
            float most = 0.0f, place = 0.0f;                                         // when was the last beat?
            for (float d=0.0f; d<s.period; d+=1.0f) {
              float sum = 0.0f, much = 1.0f;
              for (int k=0; k<8; k++) {
                float back = d + s.period * (float)k;
                uint32_t one = s.pos - 1u - (uint32_t)back;
                float part = back - (float)(uint32_t)back;
                sum += much * (s.rise[one & (beat_kept - 1)] * (1.0f - part) + s.rise[(one - 1u) & (beat_kept - 1)] * part);
                much *= 0.9f;
              }
              if (sum > most) { most = sum; place = d; }
            }
            float error = (place + 1.5f) / s.period - s.phase;                       // it hears everything 1.5 steps late
            error -= floorf(error + 0.5f);
            s.wrong = (fabsf(error) > 0.15f) ? s.wrong + 1 : 0;
            if (s.wrong > 4) { s.phase += error; s.phase -= floorf(s.phase); s.wrong = 0; error = 0.0f; }
            s.push = (fabsf(error) > 0.15f) ? 0.0f : 0.4f * error / (step * 81.0f);
          }
          else { s.sure *= 0.8f; s.push = 0.0f; }
          s.count = 0;
        }
      }
      time = 0.5f;                                             // until it knows
      if (s.period > 0.0f) {
        s.phase += 1.0f / (s.period * step) + s.push;
        s.phase -= floorf(s.phase);
        float place = s.phase + 1.0f - move;
        phase = place - floorf(place);
        place = phase * floorf(split + 0.5f);
        gate = (place - floorf(place) < 0.5f) ? 1.0f : 0.0f;
        time = s.period * step / sr;
      }
      bpm = 60.0f / time;
      sure = s.sure;
