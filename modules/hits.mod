# opens a gate each time something begins in the sound, like a drum or a string. so a drum loop can play something else.
# low and high choose what it listens to: 20 to 150 Hz is the kick, and above 6000 Hz the hihat. about 15 ms late

module hits
group analysis
main sensitive
uses fft listen
in signal in
in param sensitive = 0.5                                       # higher finds softer ones, but then it can find too many
in param low = 20 min 20 max 20000 unit Hz scale log
in param high = 20000 min 20 max 20000 unit Hz scale log
in param length = 30 min 5 max 1000 unit ms scale log          # how long the gate is open
in param pause = 80 min 20 max 1000 unit ms scale log          # the next one can't come sooner than this
out signal gate
out signal level                                               # how loud the last one was, 0 to 1
state:
    listen_sound ear;
    float before;      // the rise, one and two times ago
    float before2;
    float usual;
    float level;
    float since;       // samples
    float open;
init:
    listen_start(&s.ear,sr);
    s.since = 1e9f;
sample:
      s.since += 1.0f;
      if (listen_next(&s.ear,in,low,high,sr)) {
        float rise = s.ear.rise;
        float shy = 1.0f - sensitive;
        float least = 0.02f + 0.5f * shy * shy + s.usual * (1.5f + 3.0f * shy);
        if ((s.before > least) && (s.before >= rise) && (s.before > s.before2) && (s.since > pause * 0.001f * sr)) {
          s.level = fminf(s.ear.level,1.0f);
          s.since = 0.0f;
          s.open = length * 0.001f * sr;
        }
        s.usual += 0.02f * (rise - s.usual);
        s.before2 = s.before;
        s.before = rise;
      }
      gate = (s.open > 0.0f) ? 1.0f : 0.0f;
      s.open -= 1.0f;
      level = s.level;
