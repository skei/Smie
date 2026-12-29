# splits a sound in two: the hits, like drums and fingers on strings, and the rest, like tones and rooms. added together again,
# they are the sound as it was. made with wavelets, and listens for what is suddenly louder than it just was, in each octave

module split_hits
group dynamics
uses wavelets
latency 0.025 or 0.01 0.045 0.09
tail latency
in signal left
in signal right = left
in param sense = 0.5                                       # how little it takes to be a hit
in param length = 60 min 5 max 500 unit ms scale log         # about how long a hit is
out signal left_hits
out signal right_hits
out signal left_rest
out signal right_rest
state:
    wavelets_sound sound[2];
    float usual[wavelets_levels + 1];     // how loud each octave has been
    float before[2][65536];               // the sound itself, as late as the hits
    uint32_t pos;
    uint32_t late;
init:
    wavelets_start(&s.sound[0],latency,sr);
    wavelets_start(&s.sound[1],latency,sr);
    s.late = (uint32_t)(latency * sr);
    if (s.late > 65535u) s.late = 65535u;
sample:
    const int is_new = wavelets_next(&s.sound[0],left,&left_hits);
    wavelets_next(&s.sound[1],right,&right_hits);
    if (is_new) {
      const float over = powf(10.0f,(24.0f - 24.0f * sense) / 10.0f);        // 0 to 24 dB more than usual
      for (int i=0; i<=s.sound[0].levels; i++) {
        const int count = s.sound[0].count[i];
        const float speed = 1.0f - expf(-(float)s.sound[0].size / (float)count / (length * 0.001f * sr));
        float* a = s.sound[0].list[i];
        float* b = s.sound[1].list[i];
        float usual = s.usual[i];
        for (int k=0; k<count; k++) {
          const float loud = a[k] * a[k] + b[k] * b[k];
          const float much = loud / (over * usual + 1e-9f), part = much * much / (1.0f + much * much);
          usual += speed * (fminf(loud,usual * 16.0f + 1e-8f) - usual);      // a hit is only a little of what is usual, until it stays
          a[k] *= part;
          b[k] *= part;
        }
        s.usual[i] = usual;
      }
      wavelets_finish(&s.sound[0]);
      wavelets_finish(&s.sound[1]);
    }
    s.before[0][s.pos & 65535u] = left;
    s.before[1][s.pos & 65535u] = right;
    left_rest = s.before[0][(s.pos - s.late) & 65535u] - left_hits;
    right_rest = s.before[1][(s.pos - s.late) & 65535u] - right_hits;
    s.pos++;
