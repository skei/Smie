# messes up loops, in time with the song: draw blocks in the lanes, and the effect is on inside of them. drag in an empty place
# for a new one, its right end to make it longer, and the middle to move it. up and down is how much, and the wheel too. a double-click takes
# it away. click on a name to turn off the lane. with lanes you can do the same with effects of your own. there are
# eight patterns: click on a number, or drag it to another number to copy it. automate pattern, or let chain play some after each other. a click on
# random fills all lanes that are on, and a drag there says how much. the die beside a name does it for one lane. with keys, each lane has a key

module timeline
group effects
uses timeline dynamics
tail fmaxf(room,(again > 0.99f) ? 1e9f : echo_beats * (1.0f + 3.0f / -log10f(fmaxf(again,0.001f))))
main steps echo_beats again room
values block 640 = 0 min 0 max 1                               # 64 for each lane
values mute 10 = 0 min 0 max 1
values block2 640 = 0 min 0 max 1
values block3 640 = 0 min 0 max 1
values block4 640 = 0 min 0 max 1
values block5 640 = 0 min 0 max 1
values block6 640 = 0 min 0 max 1
values block7 640 = 0 min 0 max 1
values block8 640 = 0 min 0 max 1
values look 1 = 0 min 0 max 8                                  # the pattern in the picture, when a chain is played. 0 is the one that plays
in signal left
in signal right = left
values chance 1 = 0.25 min 0 max 1                            # how much random blocks fill
values seed 1 = 0 min 0 max 65535
in param steps = 32 min 4 max 64 face number show whole        # then it begins again
in param beats = 0.25 min 0.0625 max 1 face number             # how long a step is. 1 is a quarter note
in param echo_beats = 0.75 min 0.125 max 2 face number         # from one echo to the next
in param again = 0.5 min 0 max 0.95                            # how much is left of the echo each time
in param room = 2.5 min 0.2 max 20 unit s scale log            # how long the reverb is
in param peak = 0.5                                            # how much the filter rings
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
in param pattern = 1 min 1 max 8 face number show whole        # which one is played. click on the numbers below the lanes
in param chain = 1 min 1 max 8 face number show whole          # plays this many patterns one after the other, from that one
in param keys = 0 min 0 max 2 show off/add/only                # keys turn on the lanes too, or only the keys do it
in param first_key = 36 min 0 max 127 face number show whole   # for the lane at the top. the one above it is for the next lane
in param key_amount = 0 min 0 max 127 face number show whole   # 0: how hard the key is hit. or a controller that is how much, like 1 for the mod wheel
out signal left_out
out signal right_out
size 460 238
include:
    enum { timeline_repeat, timeline_reverse, timeline_stop, timeline_half, timeline_double, timeline_crush, timeline_gate, timeline_filter, timeline_echo, timeline_reverb, timeline_lanes };
    enum { timeline_size = 1048576, timeline_echo_size = 262144, timeline_room_size = 16384 };
    static const char* const timeline_names[timeline_lanes] = { "Repeat", "Reverse", "Stop", "Half", "Double", "Crush", "Gate", "Filter", "Echo", "Reverb" };
    static const float timeline_amounts[timeline_lanes] = { 0.6f, -1.0f, 1.0f, -1.0f, -1.0f, 0.5f, 0.35f, 0.0f, 0.8f, 0.7f };      /* what a new block has. -1: there is nothing to choose */
    static const float timeline_pieces[8] = { 4.0f, 3.0f, 2.0f, 1.5f, 1.0f, 0.75f, 0.5f, 0.25f };                                  /* steps */
    static const float timeline_chops[8] = { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f };                                    /* times in each step */
    static const float timeline_long[8] = { 31.3f, 37.1f, 41.9f, 47.3f, 55.1f, 60.7f, 67.3f, 74.9f };                              /* ms */
    static float timeline_choose(const float* list, float amount) { return list[(int)(amount * 7.99f)]; }
    static float timeline_read(const float* buffer, uint32_t mask, double place) {
      const double whole = floor(place);
      const uint32_t at = (uint32_t)(int64_t)whole;
      const float x = (float)(place - whole);
      const float y0 = buffer[(at - 1u) & mask], y1 = buffer[at & mask], y2 = buffer[(at + 1u) & mask], y3 = buffer[(at + 2u) & mask];
      if (x == 0.0f) return y1;
      return (((0.5f * (y3 - y0) + 1.5f * (y1 - y2)) * x + y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3) * x + 0.5f * (y2 - y0)) * x + y1;
    }
state:
    float buffer[2][timeline_size];         // what came in. 21 s at 48 kHz
    float echo[2][timeline_echo_size];
    float reverb[8][timeline_room_size];
    timeline_place place[timeline_lanes];
    timeline_place play[timeline_lanes];    // the same, with the keys
    float hand[timeline_lanes];             // the keys that are down
    float open[timeline_lanes];             // follows the blocks in a few ms, so nothing clicks
    double last;                            // the place in buffer that was played
    float played[2];
    float jump[2];                          // from what was played to the new place, and it goes away fast
    float fall;
    float fast;
    float slow;
    float chop;
    float held[2];                          // for crush
    float hold;
    float filter[2][2];
    float echo_low[2];
    float reverb_low[8];
    float reverb_gain[8];
    float echo_seconds;
    double now;                             // where the song is, in steps, for the picture
    int64_t pos;
    int step;
    int which;                              // the pattern, from 0
init:
    s.step = -1;
    s.now = -1.0;
    s.fall = expf(-1.0f / (0.0015f * sr));
    s.fast = 1.0f - expf(-1.0f / (0.001f * sr));
    s.slow = 1.0f - expf(-1.0f / (0.003f * sr));
    for (int i=0; i<timeline_lanes; i++) s.place[i].begin = -1;
    s.pos = timeline_size;
    s.chop = 1.0f;
block:
    const float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    timeline_look(s.place,timeline_lanes,patterns[s.which],mute,s.step,(int)(steps + 0.5f));
    timeline_keys(s.hand,timeline_lanes,last_note_keys,last_note_velocities,(keys > 0.5f) ? last_note_held : 0,(int)(first_key + 0.5f),(key_amount > 0.5f) ? fmaxf(midi_controls[(int)(key_amount + 0.5f)],0.0f) : -1.0f);
    for (int i=0; i<8; i++) s.reverb_gain[i] = 0.35355339f * powf(10.0f,-0.003f * timeline_long[i] / room);
sample:
    const float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const double count = floor(steps + 0.5), per = beats * 60.0 / fmaxf(song_tempo,10.0f) * sr;
    double place = song_beat / beats;
    place -= floor(place / count) * count;
    if ((free < 0.5f) && !song_playing) place = -1.0;
    s.now = place;
    const int which = timeline_which(song_beat / beats,(int)count,pattern,chain);
    if (which != s.which) timeline_forget(s.place,timeline_lanes,&s.step);
    s.which = which;
    timeline_next(s.place,timeline_lanes,patterns[which],mute,&s.step,place,(int)count,per);
    const timeline_place* p = s.place;
    if (keys > 0.5f) {
      p = timeline_hands(s.play,s.place,timeline_lanes,s.hand,keys > 1.5f,4.0 * per);
      timeline_place* fast = &s.play[timeline_double];         // it can only be ahead for so long, so it begins again
      if ((fast->begin == -2) && (fast->count >= fast->length)) fast->count = 0.0;
    }
    for (int i=0; i<timeline_lanes; i++) s.open[i] += s.slow * ((p[i].on ? 1.0f : 0.0f) - s.open[i]);

    /* the first five lanes only change where the sound is played from. each of them says it for itself, so they can be used together */
    const double now = (double)s.pos;
    double at = now;
    s.buffer[0][s.pos & (timeline_size - 1)] = left;
    s.buffer[1][s.pos & (timeline_size - 1)] = right;
    if (p[timeline_stop].on) {                                 // slower and slower, and it stands still when so much of the block is over
      const timeline_place* lane = &p[timeline_stop];
      const double end = lane->length * (0.1 + 0.9 * lane->amount), t = fmin(lane->count,end);
      at += t - t * t / (2.0 * end) - lane->count;
    }
    if (p[timeline_half].on) { const double from = now - p[timeline_half].count; at = from + 0.5 * (at - from); }
    if (p[timeline_double].on) { const double from = now - p[timeline_double].count; at = from + 2.0 * (at - from); }
    double piece = p[timeline_double].length;
    if (p[timeline_repeat].on) {
      const timeline_place* lane = &p[timeline_repeat];
      const double from = now - lane->count;
      piece = fmax(timeline_choose(timeline_pieces,lane->amount) * per,32.0);
      const double t = at - from;
      at = from + t - piece * floor(t / piece);
    }
    if (p[timeline_reverse].on) at = 2.0 * (now - p[timeline_reverse].count) - at;
    else if (p[timeline_double].on) at -= piece;               // it can't play what hasn't come yet, so it begins a little earlier
    at = fmin(fmax(at,now - (double)(timeline_size - 8)),now);
    float sound[2];
    const int is_jump = fabs(at - s.last) > 3.0;
    for (int j=0; j<2; j++) {
      sound[j] = (at > now - 2.0) ? s.buffer[j][(int64_t)floor(at + 0.5) & (timeline_size - 1)] : timeline_read(s.buffer[j],timeline_size - 1u,at);
      if (is_jump) s.jump[j] = s.played[j] - sound[j];
      else s.jump[j] *= s.fall;
      sound[j] += s.jump[j];
      s.played[j] = sound[j];
    }
    s.last = at;
    s.pos++;

    if (s.open[timeline_crush] > 0.0001f) {
      const float amount = p[timeline_crush].amount, levels = powf(2.0f,11.0f - 9.0f * amount);
      s.hold += 24000.0f * powf(0.04f,amount) / sr;
      if (s.hold >= 1.0f) {
        s.hold -= floorf(s.hold);
        for (int j=0; j<2; j++) s.held[j] = roundf(sound[j] * levels) / levels;
      }
      for (int j=0; j<2; j++) sound[j] += s.open[timeline_crush] * (s.held[j] - sound[j]);
    }
    if (s.open[timeline_filter] > 0.0001f) {                   // less than half: it closes. more: it opens
      const timeline_place* lane = &p[timeline_filter];
      const float far = 2.0f * lane->amount - 1.0f;
      const float t = lane->on ? fminf((float)(lane->count / fmax(lane->length,1.0)),1.0f) : 1.0f;
      const float hz = 16000.0f * powf(2.0f,-7.3f * fabsf(far) * ((far < 0.0f) ? t : 1.0f - t));
      const float g = tanf(3.14159265f * fminf(hz / sr,0.45f)), k = 1.6f - 1.45f * peak, a = 1.0f / (1.0f + g * (g + k));
      for (int j=0; j<2; j++) {
        float* z = s.filter[j];
        const float band = a * (z[0] + g * (sound[j] - z[1])), low = z[1] + g * band;
        z[0] = 2.0f * band - z[0];
        z[1] = 2.0f * low - z[1];
        sound[j] += s.open[timeline_filter] * (low - sound[j]);
      }
    }
    else s.filter[0][0] = s.filter[0][1] = s.filter[1][0] = s.filter[1][1] = 0.0f;
    float is_open = 1.0f;
    if (p[timeline_gate].on) {
      const double t = p[timeline_gate].count / per * timeline_choose(timeline_chops,p[timeline_gate].amount);
      is_open = (t - floor(t) < 0.5) ? 1.0f : 0.0f;
    }
    s.chop += s.fast * (is_open - s.chop);
    for (int j=0; j<2; j++) sound[j] *= s.chop;

    /* only what is in the blocks goes into the echo and the reverb, but they ring on after them */
    const float to_echo = s.open[timeline_echo] * p[timeline_echo].amount, to_reverb = s.open[timeline_reverb] * p[timeline_reverb].amount;
    const float seconds = fminf(echo_beats * 60.0f / fmaxf(song_tempo,10.0f),(float)(timeline_echo_size - 8) / sr);
    if (s.echo_seconds == 0.0f) s.echo_seconds = seconds;
    s.echo_seconds += s.slow * 0.05f * (seconds - s.echo_seconds);
    float heard[2];
    for (int j=0; j<2; j++) {
      const float back = timeline_read(s.echo[j],timeline_echo_size - 1u,(double)s.pos - (double)(s.echo_seconds * sr));
      s.echo_low[j] += fminf(38000.0f / sr,1.0f) * (back - s.echo_low[j]);
      heard[j] = s.echo_low[j];
    }
    s.echo[0][s.pos & (timeline_echo_size - 1)] = 0.5f * (sound[0] + sound[1]) * to_echo + again * heard[1] + 1e-15f;       // from side to side
    s.echo[1][s.pos & (timeline_echo_size - 1)] = again * heard[0];
    float y[8];
    for (int i=0; i<8; i++) {
      const uint32_t late = (uint32_t)(timeline_long[i] * 0.001f * fminf(sr,200000.0f));
      const float back = s.reverb[i][(s.pos - late) & (timeline_room_size - 1)];
      s.reverb_low[i] += fminf(30000.0f / sr,1.0f) * (back - s.reverb_low[i]);
      y[i] = s.reverb_low[i];
    }
    const float wet[2] = { y[0] - y[2] + y[4] + y[6], y[1] + y[3] - y[5] + y[7] };
    for (int i=0; i<8; i++) y[i] *= s.reverb_gain[i];
    for (int jump=1; jump<8; jump*=2) for (int i=0; i<8; i++) if (!(i & jump)) {
      const float one = y[i], two = y[i + jump];
      y[i] = one + two;
      y[i + jump] = one - two;
    }
    for (int i=0; i<8; i++) s.reverb[i][s.pos & (timeline_room_size - 1)] = y[i] + sound[i & 1] * to_reverb + 1e-15f;
    left_out = sound[0] + heard[0] + 0.4f * wet[0];
    right_out = sound[1] + heard[1] + 0.4f * wet[1];
gfx:
    const float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const int shown = timeline_shown(s.which,pattern,chain,look[0]);
    const float lanes_h = timeline_lanes_h(gfx_h);
    const int in_lanes = (mouse_keep[0] < 10.0f) && (mouse_y < lanes_h);
    const timeline_spot hot = timeline_draw(gfx,patterns[shown],mute,timeline_lanes,timeline_names,timeline_amounts,(int)(steps + 0.5f),1.0f / beats,(shown == s.which) ? (float)s.now : -1.0f,mouse_over && in_lanes,mouse_down && (mouse_keep[0] < 10.0f),mouse_x,mouse_y,mouse_keep,gfx_w,lanes_h);
    timeline_numbers(gfx,patterns,640,shown,s.which,pattern,chain,look[0],mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
    timeline_dice(gfx,chance[0],timeline_lanes,mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
    if (keys > 0.5f) timeline_draw_hands(gfx,s.hand,timeline_lanes,gfx_w,gfx_h);
    if ((hot.begin >= 0) && (timeline_amounts[hot.lane] >= 0.0f)) {
      const float amount = timeline_amount(patterns[shown][hot.lane * TIMELINE_STEPS + hot.begin]), high = lanes_h / (float)timeline_lanes;
      const float x = TIMELINE_NAMES + (gfx_w - TIMELINE_NAMES) * (float)hot.begin / steps + 70.0f, y = high * (float)hot.lane + ((hot.lane < 2) ? high + 11.0f : -8.0f);
      if (hot.lane == timeline_repeat) dynamics_text(gfx,x,y,gfx_w,timeline_choose(timeline_pieces,amount),2,"steps");
      else if (hot.lane == timeline_gate) dynamics_text(gfx,x,y,gfx_w,timeline_choose(timeline_chops,amount),1,"each step");
      else if (hot.lane == timeline_filter) dynamics_text(gfx,x,y,gfx_w,fabsf(200.0f * amount - 100.0f),0,(amount < 0.5f) ? "% closes" : "% opens");
      else dynamics_text(gfx,x,y,gfx_w,amount * 100.0f,0,"%");
    }
mouse:
    float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const int shown = timeline_shown(s.which,pattern,chain,look[0]);
    const float lanes_h = timeline_lanes_h(gfx_h);
    const int clicked = timeline_click(patterns,640,mouse_keep,mouse_x,mouse_y,mouse_begin,mouse_end,gfx_w,gfx_h);
    if (clicked && (chain < 1.5f)) pattern = fabsf((float)clicked);
    else if (clicked) look[0] = (look[0] == (float)clicked) ? 0.0f : fabsf((float)clicked);
    timeline_roll(patterns[shown],mute,timeline_lanes,timeline_amounts,(int)(steps + 0.5f),1.0f / beats,chance,seed,mouse_keep,mouse_x,mouse_y,mouse_start_x,mouse_begin,mouse_down,mouse_end,gfx_w,gfx_h);
    if (mouse_keep[0] < 10.0f) {
      if (mouse_begin && (chain > 1.5f)) look[0] = (float)(shown + 1);         // it stays with the one you draw in
      timeline_mouse(patterns[shown],mute,timeline_lanes,timeline_amounts,(int)(steps + 0.5f),mouse_keep,mouse_x,mouse_y,mouse_start_x,mouse_start_y,mouse_move_y,mouse_wheel,mouse_begin,mouse_down,mouse_twice,mouse_shift,gfx_w,lanes_h);
    }
