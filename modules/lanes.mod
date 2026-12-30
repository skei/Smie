# lanes with blocks that you draw, in time with the song, to turn anything on and off: the mix of an effect, a pitch, a filter. a gate is open
# inside of a block, as much as the block is high, and a ramp goes from 0 to 1 through it. drag in an empty place for a new one, its right end to
# make it longer, and the middle to move it. a double-click takes it away. the first lane is at the top. there are
# eight patterns: click on a number, or drag it to another number to copy it. automate pattern, or let chain play some after each other. a click on
# random fills all lanes that are on, and a drag there says how much. the die beside a name does it for one lane. with keys, each lane has a key.
# and it can follow place instead of the song: then one knob goes through all of the blocks, and turns many things at once

module lanes
group tempo
uses timeline
main steps tracks
values block 512 = 0 min 0 max 1                               # 64 for each lane
values mute 8 = 0 min 0 max 1
values block2 512 = 0 min 0 max 1
values block3 512 = 0 min 0 max 1
values block4 512 = 0 min 0 max 1
values block5 512 = 0 min 0 max 1
values block6 512 = 0 min 0 max 1
values block7 512 = 0 min 0 max 1
values block8 512 = 0 min 0 max 1
values look 1 = 0 min 0 max 8                                  # the pattern in the picture, when a chain is played. 0 is the one that plays
values chance 1 = 0.25 min 0 max 1                            # how much random blocks fill
values seed 1 = 0 min 0 max 65535
in param steps = 32 min 4 max 64 face number show whole        # then it begins again
in param beats = 0.25 min 0.0625 max 1 face number             # how long a step is. 1 is a quarter note
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
in param pattern = 1 min 1 max 8 face number show whole        # which one is played. click on the numbers below the lanes
in param chain = 1 min 1 max 8 face number show whole          # plays this many patterns one after the other, from that one
in param tracks = 8 min 1 max 8 face number show whole         # how many lanes there are
in param follow = 0 min 0 max 1 show song/place                # what goes through the blocks
in param place = 0 min 0 max 1                                 # where it is, from the left to the right, when it doesn't follow the song
in param gates = 0 min 0 max 1 show height/open                # what a gate gives: how high the block is, or 1
in param ramps = 0 min 0 max 3 show up/down/height/stays       # what a ramp gives: up or down through the block, how high it is, or how high the last one was
in param keys = 0 min 0 max 2 show off/add/only                # keys turn on the lanes too, or only the keys do it
in param first_key = 36 min 0 max 127 face number show whole   # for the lane at the top. the one above it is for the next lane
in param key_amount = 0 min 0 max 127 face number show whole   # 0: how hard the key is hit. or a controller that is how much, like 1 for the mod wheel
out signal gate1
out signal gate2
out signal gate3
out signal gate4
out signal gate5
out signal gate6
out signal gate7
out signal gate8
out signal ramp1                                               # 0 when there is no block
out signal ramp2
out signal ramp3
out signal ramp4
out signal ramp5
out signal ramp6
out signal ramp7
out signal ramp8
size 420 198
include:
    static const char* const lanes_names[8] = { "1", "2", "3", "4", "5", "6", "7", "8" };
    static const float lanes_amounts[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
state:
    timeline_place place[8];
    timeline_place play[8];                                    // the same, with the keys
    float hand[8];                                             // the keys that are down
    float height[8];                                           // of the last block
    double now;                                                // where the song is, in steps, for the picture
    int step;
    int which;                              // the pattern, from 0
init:
    s.step = -1;
    s.now = -1.0;
    for (int i=0; i<8; i++) s.place[i].begin = -1;
block:
    const float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    timeline_look(s.place,8,patterns[s.which],mute,s.step,(int)(steps + 0.5f));
    timeline_keys(s.hand,8,last_note_keys,last_note_velocities,(keys > 0.5f) ? last_note_held : 0,(int)(first_key + 0.5f),(key_amount > 0.5f) ? fmaxf(midi_controls[(int)(key_amount + 0.5f)],0.0f) : -1.0f);
sample:
    const float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const double count = floor(steps + 0.5), per = beats * 60.0 / fmaxf(song_tempo,10.0f) * sr;
    const int by_place = (follow > 0.5f), lanes = (int)(tracks + 0.5f);
    double now = song_beat / beats;
    now -= floor(now / count) * count;
    if ((free < 0.5f) && !song_playing) now = -1.0;
    if (by_place) now = fmin(place,0.99999) * count;
    s.now = now;
    const int which = timeline_which(by_place ? 0.0 : song_beat / beats,(int)count,pattern,by_place ? 1.0f : chain);
    if (which != s.which) timeline_forget(s.place,8,&s.step);
    s.which = which;
    timeline_next(s.place,8,patterns[which],mute,&s.step,now,(int)count,per);
    const timeline_place* p = (keys > 0.5f) ? timeline_hands(s.play,s.place,8,s.hand,keys > 1.5f,4.0 * per) : s.place;
    float gate[8], ramp[8];
    for (int i=0; i<8; i++) {
      const int is_on = p[i].on && (i < lanes);
      float part = is_on ? fminf((float)(p[i].count / p[i].length),1.0f) : 0.0f;
      if (is_on && by_place && (p[i].begin >= 0)) part = fminf((float)(now - (double)p[i].begin) / (float)(p[i].end - p[i].begin),1.0f);
      if (is_on) s.height[i] = p[i].amount;
      gate[i] = !is_on ? 0.0f : (gates > 0.5f) ? 1.0f : p[i].amount;
      ramp[i] = (ramps > 2.5f) ? s.height[i] : !is_on ? 0.0f : (ramps > 1.5f) ? p[i].amount : (ramps > 0.5f) ? 1.0f - part : part;
    }
    gate1 = gate[0]; gate2 = gate[1]; gate3 = gate[2]; gate4 = gate[3]; gate5 = gate[4]; gate6 = gate[5]; gate7 = gate[6]; gate8 = gate[7];
    ramp1 = ramp[0]; ramp2 = ramp[1]; ramp3 = ramp[2]; ramp4 = ramp[3]; ramp5 = ramp[4]; ramp6 = ramp[5]; ramp7 = ramp[6]; ramp8 = ramp[7];
gfx:
    const float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const int shown = timeline_shown(s.which,pattern,chain,look[0]), lanes = (int)(tracks + 0.5f);
    const float lanes_h = timeline_lanes_h(gfx_h);
    const int in_lanes = (mouse_keep[0] < 10.0f) && (mouse_y < lanes_h);
    timeline_draw(gfx,patterns[shown],mute,lanes,lanes_names,lanes_amounts,(int)(steps + 0.5f),1.0f / beats,(shown == s.which) ? (float)s.now : -1.0f,mouse_over && in_lanes,mouse_down && (mouse_keep[0] < 10.0f),mouse_x,mouse_y,mouse_keep,gfx_w,lanes_h);
    timeline_numbers(gfx,patterns,512,shown,s.which,pattern,chain,look[0],mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
    timeline_dice(gfx,chance[0],lanes,mouse_over,mouse_down,mouse_x,mouse_y,mouse_keep,gfx_w,gfx_h);
    if (keys > 0.5f) timeline_draw_hands(gfx,s.hand,lanes,gfx_w,gfx_h);
mouse:
    float* const patterns[8] = { block, block2, block3, block4, block5, block6, block7, block8 };
    const int shown = timeline_shown(s.which,pattern,chain,look[0]), lanes = (int)(tracks + 0.5f);
    const float lanes_h = timeline_lanes_h(gfx_h);
    const int clicked = timeline_click(patterns,512,mouse_keep,mouse_x,mouse_y,mouse_begin,mouse_end,gfx_w,gfx_h);
    if (clicked && (chain < 1.5f)) pattern = fabsf((float)clicked);
    else if (clicked) look[0] = (look[0] == (float)clicked) ? 0.0f : fabsf((float)clicked);
    timeline_roll(patterns[shown],mute,lanes,lanes_amounts,(int)(steps + 0.5f),1.0f / beats,chance,seed,mouse_keep,mouse_x,mouse_y,mouse_start_x,mouse_begin,mouse_down,mouse_end,gfx_w,gfx_h);
    if (mouse_keep[0] < 10.0f) {
      if (mouse_begin && (chain > 1.5f)) look[0] = (float)(shown + 1);         // it stays with the one you draw in
      timeline_mouse(patterns[shown],mute,lanes,lanes_amounts,(int)(steps + 0.5f),mouse_keep,mouse_x,mouse_y,mouse_start_x,mouse_start_y,mouse_move_y,mouse_wheel,mouse_begin,mouse_down,mouse_twice,mouse_shift,gfx_w,lanes_h);
    }
