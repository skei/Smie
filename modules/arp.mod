# plays the keys that are down one by one, a new one each time the clock goes up. connect clock from the module clock,
# and freq, gate and velocity to note_out, or to something that makes sound. up to 16 keys

module arp
group midi
in signal clock
in param order = 1 min 1 max 5 show up/down/up-down/played/random   # 1 is up, 2 down, 3 up and down, 4 as you hit them, 5 any of them
in param octaves = 1 min 1 max 4 face number show whole   # then the same keys higher up
in param hold = 0 min 0 max 1 face switch       # 1: goes on when the keys are up, until you hit new ones
out signal freq           # in Hz
out signal gate           # the clock, while there is something to play
out param velocity        # how hard that key was hit
include:
/* which one comes at this step: a place in keys, plus count for each octave up */
static int arp_choose(const int* keys, int count, int octaves, int order, int step, uint32_t seed) {
  int all = count * octaves;
  int turn = (all > 1) ? all * 2 - 2 : 1;
  int which = step % all;
  int i, place, lower;
  if (order == 2) which = all - 1 - which;
  if (order == 3) which = (step % turn < all) ? step % turn : turn - step % turn;
  if (order == 4) return which;
  if (order == 5) return (int)((seed >> 8) % (uint32_t)all);
  for (place=0; place<count; place++) {                         /* the one that has so many below it */
    for (i=0, lower=0; i<count; i++) if ((keys[i] < keys[place]) || ((keys[i] == keys[place]) && (i < place))) lower++;
    if (lower == which % count) break;
  }
  return which - which % count + place;
}
state:
    int count;            // the keys it plays, in the order they were hit
    int keys[16];
    float velocities[16];
    int number;
    int step;
    uint32_t seed;
    int clock_up;
    int is_open;
    float freq;
    float velocity;
init:
    s.seed = 987654321u + copy_seed;
    s.freq = 440.0f;
block:
    int i;
    const int is_new = (last_note_number != s.number);
    s.number = last_note_number;
    if (is_new && (last_note_held == 1)) s.step = 0;            // the first after nothing
    if (is_new || (hold < 0.5f)) {
      s.count = last_note_held;
      for (i=0; i<s.count; i++) {
        s.keys[i] = last_note_keys[i];
        s.velocities[i] = last_note_velocities[i];
      }
    }
    if (s.count == 0) s.is_open = 0;
    if (!s.is_open && (s.count > 0)) {                          // the one that comes next, because others read it before the gate opens
      i = arp_choose(s.keys,s.count,(int)(octaves + 0.5f),(int)(order + 0.5f),s.step,s.seed);
      s.velocity = s.velocities[i % s.count];
    }
    velocity = s.velocity;
sample:
      const int up = (clock > 0.5f);
      if (up && !s.clock_up && (s.count > 0)) {
        int which = arp_choose(s.keys,s.count,(int)(octaves + 0.5f),(int)(order + 0.5f),s.step,s.seed);
        int key = s.keys[which % s.count] + 12 * (which / s.count);
        while (key > 127) key -= 12;
        s.freq = 440.0f * powf(2.0f,(float)(key - 69) / 12.0f);
        s.velocity = s.velocities[which % s.count];
        s.is_open = 1;
        s.step = (s.step + 1) & 0xffffff;
        s.seed ^= s.seed << 13;
        s.seed ^= s.seed >> 17;
        s.seed ^= s.seed << 5;
      }
      if (!up) s.is_open = 0;
      s.clock_up = up;
      freq = s.freq;
      gate = s.is_open ? 1.0f : 0.0f;
