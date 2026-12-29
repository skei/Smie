# plays a note on something else, like another instrument in the DAW. one note at a time, but after notes it is one for each of them.
# it begins when the gate opens, and ends when it closes

module note_out
group midi
main transpose channel
takes bend exact
takes pressure pressure
takes timbre timbre
in signal gate
in signal freq            # which key, from something in Hz. without it: the key that is played, or key below
in signal semitones       # added to the key. exact from steps fits here
in param key = 60 min 0 max 127 face number show whole
in param transpose = 0 min -48 max 48 face number show whole
in param velocity = 0.8 min 0 max 1
in param channel = 1 min 1 max 16 face number show whole
in param follow = 0 min 0 max 1 face switch   # 1: a new note also when the key changes while the gate is open
in param exact = 0 min 0 max 1 face switch    # 1: pitch bend too, for what is between the keys. so bend and glide from notes go out
in param pressure = 0 min 0 max 1             # for this note only. not all instruments use it
in param timbre = 0 min 0 max 1               # the same
state:
    int is_open;
    int key;
    float bend;           // what was sent
    float pressure;
    float timbre;
sample:
      const int open = (gate > 0.5f);
      if (open || s.is_open) {
        float now = (freq > 1.0f) ? 69.0f + 12.0f * log2f(freq / 440.0f) : (note_key > 0.0f) ? note_key + ((exact > 0.5f) ? note_bend : 0.0f) : key;
        float pitch = now + semitones + transpose;
        int nearest = (int)floorf(pitch + 0.5f);
        if ((open != s.is_open) || (open && (follow > 0.5f) && (nearest != s.key))) {
          note_send((int)(channel - 0.5f),nearest,open ? fmaxf(velocity,0.01f) : 0.0f);
          s.key = nearest;
          s.bend = s.pressure = s.timbre = 0.0f;
        }
        if (open) {
          const float bend = (exact > 0.5f) ? pitch - (float)s.key : 0.0f;
          if (fabsf(bend - s.bend) > 0.002f) { note_send_bend(bend); s.bend = bend; }
          if (fabsf(pressure - s.pressure) > 0.002f) { note_send_pressure(pressure); s.pressure = pressure; }
          if (fabsf(timbre - s.timbre) > 0.002f) { note_send_timbre(timbre); s.timbre = timbre; }
        }
        s.is_open = open;
      }
