# repeats small pieces of the sound now and then, in time with the song. drums love it. each step has a chance to be cut up,
# and another pattern gives other places. made after sa_botage in SA_Toolkit2

module stutter
group tempo
main chance step
in signal left
in signal right = left
in param chance = 0.3                                          # how often a step is cut up. 1 is all of them
in param step = 1 min 0.25 max 4 face number                   # how long they are. 1 is a quarter note
in param repeats = 8 min 2 max 32 face number show whole       # the most pieces in one step
in param reverse = 0.2                                         # how often the pieces are played backwards
in param speed = 0.2                                           # how often they are played at half or double speed
in param pattern = 1 min 1 max 100 face number show whole      # the same number gives the same pattern, every time the song plays
in param now = 0 min 0 max 1 face button                       # cuts it up at once, as long as it is held
out signal left_out
out signal right_out
out signal cut                  # 1 while a step is cut up
meter active
include:
/* 0 to 1, always the same for the same place in the song */
static float stutter_chance(uint32_t pattern, uint32_t step, uint32_t which) {
  uint32_t x = pattern * 2654435761u ^ (step * 2246822519u + which * 3266489917u);
  x ^= x >> 15; x *= 2246822519u;
  x ^= x >> 13; x *= 3266489917u;
  x ^= x >> 16;
  return (float)(x >> 8) / 16777216.0f;
}
state:
    float buffer[2][65536];     // the first piece of the step
    double step;                // which one we are in
    int started;
    int is_on;
    int was_now;
    uint32_t count;             // samples since it began
    uint32_t length;            // of each piece
    float speed;                // below 0 is backwards
    float last[2];              // what came out, to go softly from one piece to the next
    float jump[2];
    float fall;
    float active;
init:
    s.fall = expf(-1.0f / (0.001f * sr));
sample:
      const int counts[9] = { 2, 3, 4, 6, 8, 12, 16, 24, 32 };
      const double place = floor(song_beat / step);
      const int is_now = (now >= 0.5f);
      const float in[2] = { left, right };
      float raw[2] = { left, right };
      int is_edge = 0;
      if ((!s.started || (place != s.step) || (is_now != s.was_now)) && !(is_now && s.was_now)) {
        const uint32_t p = (uint32_t)(pattern + 0.5f);
        const uint32_t k = (uint32_t)(int64_t)place;
        const float whole = step * 60.0f / song_tempo * sr;
        const int was_on = s.is_on;
        const int is_step = !s.started || (place != s.step);
        int most = 1, pieces;
        while ((most < 9) && (counts[most] <= (int)(repeats + 0.5f))) most++;
        pieces = is_now ? counts[most - 1] : counts[(int)(stutter_chance(p,k,1u) * (float)most)];
        s.is_on = is_now || (s.started && is_step && (stutter_chance(p,k,0u) < chance));     // not in the middle of the first one
        while (whole / (float)pieces > 65536.0f) pieces *= 2;
        s.length = (uint32_t)(whole / (float)pieces);
        if (s.length < 32u) s.length = 32u;
        s.speed = 1.0f;
        if (stutter_chance(p,k,2u) < speed) s.speed = (stutter_chance(p,k,3u) < 0.5f) ? 0.5f : 2.0f;
        if (stutter_chance(p,k,4u) < reverse) s.speed = -s.speed;
        s.count = 0u;
        s.started = 1;
        is_edge = was_on;
      }
      s.step = place;
      s.was_now = is_now;
      if (s.is_on) {
        const uint32_t pos = s.count % s.length;
        if (s.count < s.length) for (int i=0; i<2; i++) s.buffer[i][s.count] = in[i];
        else {
          double at = fmod((double)pos * fabsf(s.speed),(double)s.length);
          uint32_t a, b;
          float part;
          if (s.speed < 0.0f) at = (double)(s.length - 1u) - at;
          if (at < 0.0) at = 0.0;
          a = (uint32_t)at;
          b = (a + 1u < s.length) ? a + 1u : a;
          part = (float)(at - (double)a);
          for (int i=0; i<2; i++) raw[i] = s.buffer[i][a] + part * (s.buffer[i][b] - s.buffer[i][a]);
          if ((pos == 0u) || (floor((double)pos * fabsf(s.speed) / s.length) != floor((double)(pos - 1u) * fabsf(s.speed) / s.length))) is_edge = 1;
        }
        s.count++;
      }
      for (int i=0; i<2; i++) {
        s.jump[i] = is_edge ? s.last[i] - raw[i] : s.jump[i] * s.fall;
        s.last[i] = raw[i] + s.jump[i];
      }
      left_out = s.last[0];
      right_out = s.last[1];
      s.active = s.is_on ? 1.0f : 0.0f;
      cut = s.active;
