# an arpeggio that you draw: time is to the right, and the keys you hold are upwards, the lowest at the bottom. a block is a note, as long as the block
# and as hard as it is high, and blocks above each other are a chord. when there are more rows than keys, the rows above begin again an octave higher.
# drag in an empty place for a new block, its right end to make it longer, and the middle to move it. a double-click takes it away. there are eight
# patterns: click on a number, or drag it to another number to copy it. random draws one for you. it sends the notes itself, to the instrument after it,
# and freq, gate and velocity are the newest of them, for something in the graph

module pattern_arp
group midi
uses timeline
main steps rows
values block 512 = 0 min 0 max 1                               # 64 for each row, and the first is the one at the top
values mute 8 = 0 min 0 max 1
values block2 512 = 0 min 0 max 1
values block3 512 = 0 min 0 max 1
values block4 512 = 0 min 0 max 1
values block5 512 = 0 min 0 max 1
values block6 512 = 0 min 0 max 1
values block7 512 = 0 min 0 max 1
values block8 512 = 0 min 0 max 1
values look 1 = 0 min 0 max 8                                  # the pattern in the picture, when a chain is played. 0 is the one that plays
values chance 1 = 0.2 min 0 max 1                              # how much random blocks fill
values seed 1 = 0 min 0 max 65535
values drawn 1 = 0 min 0 max 1                                 # 0 until something is drawn. pattern 1 has a simple one until then
in param steps = 16 min 2 max 64 face number show whole        # then it begins again
in param beats = 0.25 min 0.0625 max 1 face number             # how long a step is. 1 is a quarter note
in param rows = 8 min 1 max 8 face number show whole
in param above = 1 min 0 max 2 show silent/octave/again        # the rows above the last key: nothing, the same keys an octave up, or just the same keys
in param order = 0 min 0 max 1 show low/played                 # the bottom row is the lowest key, or the first one that was hit
in param transpose = 0 min -48 max 48 face number show whole
in param length = 0.9 min 0.05 max 1                           # how much of a block is heard
in param swing = 0 min 0 max 0.6                               # every second step comes later
in param touch = 0.5 min 0 max 1                               # how much it matters how hard the keys are hit
in param hold = 0 min 0 max 1 show off/on                      # goes on when the keys are up, until you hit new ones
in param start = 0 min 0 max 1 show song/key                   # where the pattern begins: with the song, or with the first key
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
in param pattern = 1 min 1 max 8 face number show whole        # which one is played. click on the numbers below the picture
in param chain = 1 min 1 max 8 face number show whole          # plays this many patterns one after the other, from that one
in param send = 1 min 0 max 1 show off/on                      # sends the notes to what comes after it in the DAW
in param channel = 1 min 1 max 16 face number show whole
out signal freq                                                # in Hz
out signal gate
out signal velocity
size 420 198
include:
    static const float pattern_arp_amounts[8] = { 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f };
    /* the key of a row, or -1. rows are counted from the bottom, and keys are sorted */
    static int pattern_arp_key(const int* list, int count, int row, int above, int transpose) {
      if ((count < 1) || ((row >= count) && (above == 0))) return -1;
      int key = list[row % count] + ((above == 1) ? 12 * (row / count) : 0) + transpose;
      while (key > 127) key -= 12;
      while (key < 0) key += 12;
      return key;
    }
state:
    timeline_place place[8];
    double now;                             // where it is, in steps, for the picture
    double from;                            // where the song was at the first key
    int step;
    int which;                              // the pattern, from 0
    int count;                              // the keys it plays, the lowest first, or as they were hit
    int key[16];
    float hard[16];
    int held;                               // the last ones, to see if there is something new
    int number;
    int is_new;
    int wait;                               // samples until the hand is done
    int block_of[8];                        // the block each row has begun, or -1
    int sent[8];                            // the key it plays, or -1
    int newest;                             // the row of the newest note, or -1
    int is_first;
    float freq;
    float velocity;
    float simple[512];                      // the pattern that is there before anything is drawn
init:
    s.step = -1;
    s.now = -1.0;
    s.newest = -1;
    s.freq = 440.0f;
    for (int i=0; i<8; i++) s.place[i].begin = s.block_of[i] = s.sent[i] = -1;
    for (int i=0; i<16; i++) s.simple[((i < 8) ? 7 - i : i - 8) * 64 + i] = (i % 4 == 0) ? 1.0f : 0.7f;       // up and down
block:
    const float* const patterns[8] = { (drawn[0] > 0.5f) ? block : s.simple, block2, block3, block4, block5, block6, block7, block8 };
    timeline_look(s.place,8,patterns[s.which],mute,s.step,(int)(steps + 0.5f));
    const int is_hit = (last_note_number != s.number);
    if (is_hit || (last_note_held != s.held)) s.is_new = 1;
    if (is_hit && (last_note_held > 0) && ((s.held == 0) || (s.count == 0))) s.is_first = 1;
    s.number = last_note_number;
    s.held = last_note_held;
    if (s.is_new && ((last_note_held > 0) || (hold < 0.5f)) && (is_hit || (hold < 0.5f))) {
      s.count = (last_note_held < 16) ? last_note_held : 16;
      for (int i=0; i<s.count; i++) {
        int to = i;
        if (order < 0.5f) for (; (to > 0) && (s.key[to - 1] > last_note_keys[i]); to--) { s.key[to] = s.key[to - 1]; s.hard[to] = s.hard[to - 1]; }
        s.key[to] = last_note_keys[i];
        s.hard[to] = last_note_velocities[i];
      }
      if (is_hit) s.wait = (int)(0.008f * sr);                    // fingers don't land at the same time
    }
    if ((hold < 0.5f) && (last_note_held == 0)) s.count = 0;
    s.is_new = 0;
sample:
    const float* const patterns[8] = { (drawn[0] > 0.5f) ? block : s.simple, block2, block3, block4, block5, block6, block7, block8 };
    const double count = floor(steps + 0.5), per = beats * 60.0 / fmaxf(song_tempo,10.0f) * sr;
    const int lanes = (int)(rows + 0.5f);
    if (s.is_first) { s.from = song_beat; s.is_first = 0; if (start > 0.5f) timeline_forget(s.place,8,&s.step); }
    double beat = (start > 0.5f) ? song_beat - s.from : song_beat;
    if ((start > 0.5f) && (beat < 0.0)) { s.from = song_beat; beat = 0.0; }          // the song has jumped back
    const double pairs = floor(beat / (2.0 * beats)), part = beat / (2.0 * beats) - pairs, middle = 0.5 + 0.25 * swing;
    double now = pairs * 2.0 + ((part < middle) ? part / middle : 1.0 + (part - middle) / (1.0 - middle));
    const int which = timeline_which(now,(int)count,pattern,chain);
    now -= floor(now / count) * count;
    if (((free < 0.5f) && !song_playing) || ((start > 0.5f) && (s.count == 0))) now = -1.0;
    s.now = now;
    if (which != s.which) timeline_forget(s.place,8,&s.step);
    s.which = which;
    const int step = s.step;
    timeline_next(s.place,8,patterns[which],mute,&s.step,now,(int)count,per);
    if (s.wait > 0) s.wait--;
    int is_again = 0;
    for (int i=0; i<8; i++) {
      const timeline_place* p = &s.place[i];
      const int row = lanes - 1 - i, is_on = p->on && (row >= 0) && (now - (double)p->begin < (double)(p->end - p->begin) * length) && (s.count > 0);
      if (!p->on || ((step != s.step) && (s.step == p->begin))) s.block_of[i] = -1;                 // the next one is another, also when it is at the same place
      if ((s.sent[i] >= 0) && (!is_on || (s.block_of[i] < 0))) {
        note_send_part(i);
        note_send((int)(channel - 0.5f),s.sent[i],0.0f);
        s.sent[i] = -1;
      }
      if (!is_on || (s.block_of[i] >= 0) || (s.wait > 0)) continue;
      const int key = pattern_arp_key(s.key,s.count,row,(int)(above + 0.5f),(int)floorf(transpose + 0.5f));
      s.block_of[i] = p->begin;
      if (key < 0) continue;
      const float hard = fmaxf(p->amount * (1.0f - touch + touch * s.hard[row % s.count]),0.01f);
      note_send_part(i);
      if (send > 0.5f) note_send((int)(channel - 0.5f),key,hard);
      s.sent[i] = key;
      s.newest = i;
      s.freq = 440.0f * exp2f((float)(key - 69) / 12.0f);
      s.velocity = hard;
      is_again = 1;
    }
    freq = s.freq;
    velocity = s.velocity;
    gate = ((s.newest >= 0) && (s.sent[s.newest] >= 0) && !is_again) ? 1.0f : 0.0f;                   // closed for one sample, so an envelope begins again
gfx:
    const float* const patterns[8] = { (drawn[0] > 0.5f) ? block : s.simple, block2, block3, block4, block5, block6, block7, block8 };
    const int shown = timeline_shown(s.which,pattern,chain,look[0]), lanes = (int)(rows + 0.5f);
    const float lanes_h = timeline_lanes_h(gfx_h);
    const int in_lanes = (mouse_keep[0] < 10.0f) && (mouse_y < lanes_h);
    static const char* const letters[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    char text[8][16];
    const char* names[8];
    for (int i=0; i<8; i++) {                                     // the keys that the rows are now
      const int row = lanes - 1 - i, key = (row < 0) ? -1 : pattern_arp_key(s.key,s.count,row,(int)(above + 0.5f),(int)floorf(transpose + 0.5f));
      if (key >= 0) snprintf(text[i],sizeof(text[i]),"%s%d",letters[key % 12],key / 12 - 1);
      else if ((row >= 0) && (s.count == 0)) snprintf(text[i],sizeof(text[i]),"%d",row + 1);
      else text[i][0] = 0;
      names[i] = text[i];
    }
    timeline_draw(gfx,patterns[shown],mute,lanes,names,pattern_arp_amounts,(int)(steps + 0.5f),1.0f / beats,(shown == s.which) ? (float)s.now : -1.0f,mouse_over && in_lanes,mouse_down && (mouse_keep[0] < 10.0f),mouse_x,mouse_y,mouse_keep,gfx_w,lanes_h);
    timeline_numbers(gfx,patterns,512,shown,s.which,pattern,chain,look[0],mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
    timeline_dice(gfx,chance[0],lanes,mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
mouse:
    float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const int shown = timeline_shown(s.which,pattern,chain,look[0]), lanes = (int)(rows + 0.5f);
    const float lanes_h = timeline_lanes_h(gfx_h);
    if ((mouse_begin || (mouse_wheel != 0.0f)) && (drawn[0] < 0.5f)) {                                 // the simple one is yours to change now
      for (int i=0; i<512; i++) block[i] = s.simple[i];
      drawn[0] = 1.0f;
    }
    const int clicked = timeline_click(patterns,512,mouse_keep,mouse_x,mouse_y,mouse_begin,mouse_end,gfx_w,gfx_h);
    if (clicked && (chain < 1.5f)) pattern = fabsf((float)clicked);
    else if (clicked) look[0] = (look[0] == (float)clicked) ? 0.0f : fabsf((float)clicked);
    timeline_roll(patterns[shown],mute,lanes,pattern_arp_amounts,(int)(steps + 0.5f),1.0f / beats,chance,seed,mouse_keep,mouse_x,mouse_y,mouse_start_x,mouse_begin,mouse_down,mouse_end,gfx_w,gfx_h);
    if (mouse_keep[0] < 10.0f) {
      if (mouse_begin && (chain > 1.5f)) look[0] = (float)(shown + 1);         // it stays with the one you draw in
      timeline_mouse(patterns[shown],mute,lanes,pattern_arp_amounts,(int)(steps + 0.5f),mouse_keep,mouse_x,mouse_y,mouse_start_x,mouse_start_y,mouse_move_y,mouse_wheel,mouse_begin,mouse_down,mouse_twice,mouse_shift,gfx_w,lanes_h);
    }
