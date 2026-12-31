# melodies from numbers: each number is the two before it, added together, and when it goes over the top it begins again from the bottom. so
# there is always a pattern that comes back, and small changes of the numbers make another one. it is added to the keys you play. without a
# clock, each key you hit gets the next number. with one, the keys you hold move all the time. it sends the notes itself, to the instrument
# after it, and freq and gate are for something in the graph. the picture has all the numbers in a ring, and the way between them. after
# Tor-Helge Skei's midi_fibonacci (2009) and sa_cred. (leonardo fibonacci wrote about the numbers in 1202)

module fibonacci
group midi
main first second top scale
in signal clock
in param first = 0 min -12 max 12 face number show whole     # the two numbers it begins with
in param second = 1 min -12 max 12 face number show whole
in param top = 12 min 2 max 48 face number show whole        # how many numbers there are: 12 is 0 to 11
in param scale = 0 min 0 max 3 show semitones/major/minor/pentatonic      # what a number is: a semitone, or a step in a scale from the key you play
in param down = 0 min 0 max 1 show off/on                    # downwards from the key
in param restart = 1 min 0 max 2 show never/song/hand        # begins again when the song starts, or also when all keys have been up
in param send = 1 min 0 max 1 show off/on                    # sends the notes to what comes after it in the DAW
in param channel = 1 min 1 max 16 face number show whole
out signal freq                                              # in Hz
out signal gate
out signal velocity
out signal number                                            # the number itself, from 0 to 1
size 190 190
icon c 12 12 9 m 12 3 19 18 3 10 21 11 6 19 12 3
include:
    static inline int fibonacci_inside(int x, int top) { x %= top; return (x < 0) ? x + top : x; }
    static int fibonacci_semitones(int number, int scale) {
      static const int steps[3][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 3, 5, 7, 10, 0, 0 } };
      const int count = (scale == 3) ? 5 : 7;
      return (scale < 1) ? number : steps[scale - 1][number % count] + 12 * (number / count);
    }
    static inline void fibonacci_place(int number, int top, float x, float y, float radius, float* px, float* py) {
      const float a = 6.2831853f * (float)number / (float)top;
      *px = x + radius * sinf(a);
      *py = y - radius * cosf(a);
    }
    static inline int fibonacci_next(int* one, int* two, int top) {
      const int now = *one, sum = fibonacci_inside(*one + *two,top);
      *one = *two;
      *two = sum;
      return now;
    }
state:
    int one, two, top, from_one, from_two;                   // the next number, and the one after it
    int key[16], sent[16];                                   // the keys that are down, and what each of them plays. both are one more, and 0 is nothing
    int held, was_playing, clock_up, number, newest, started, blink;
    float freq, velocity;
init:
    s.freq = 440.0f;
    s.newest = -1;
block:
    const int most = (int)(top + 0.5f), one = (int)floorf(first + 0.5f), two = (int)floorf(second + 0.5f), channel_now = (int)(channel - 0.5f);
    const int begins = (song_playing && !s.was_playing && (restart > 0.5f)) || ((restart > 1.5f) && (s.held == 0) && (last_note_held > 0));
    if (!s.started || begins || (most != s.top) || (one != s.from_one) || (two != s.from_two)) {
      s.top = most; s.from_one = one; s.from_two = two;
      s.one = fibonacci_inside(one,most);
      s.two = fibonacci_inside(two,most);
      s.started = 1;
    }
    s.was_playing = song_playing;
    s.held = last_note_held;
    for (int i=0; i<16; i++) {                               // keys that are up
      int is_down = 0;
      for (int k=0; k<last_note_held; k++) if (last_note_keys[k] + 1 == s.key[i]) is_down = 1;
      if (is_down || !s.key[i]) continue;
      if (s.sent[i]) { note_send_part(i); note_send(channel_now,s.sent[i] - 1,0.0f); }
      s.key[i] = s.sent[i] = 0;
    }
    for (int k=0; k<last_note_held; k++) {                   // and new ones
      int place = -1, empty = -1;
      for (int i=15; i>=0; i--) { if (s.key[i] == last_note_keys[k] + 1) place = i; if (!s.key[i]) empty = i; }
      if ((place >= 0) || (empty < 0)) continue;
      s.key[empty] = last_note_keys[k] + 1;
      s.newest = empty;
      s.velocity = last_note_velocities[k];
      if (wired_clock) continue;
      s.number = fibonacci_next(&s.one,&s.two,s.top);
      const int step = fibonacci_semitones(s.number,(int)(scale + 0.5f)), key = last_note_keys[k] + ((down > 0.5f) ? -step : step);
      if ((key < 0) || (key > 127)) continue;
      s.freq = 440.0f * exp2f((float)(key - 69) / 12.0f);
      s.blink = 1;
      s.sent[empty] = key + 1;
      note_send_part(empty);
      if (send > 0.5f) note_send(channel_now,key,fmaxf(s.velocity,0.01f));
    }
sample:
    const int up = (clock > 0.5f);
    if (wired_clock && (up != s.clock_up)) {
      if (up && (s.held > 0)) s.number = fibonacci_next(&s.one,&s.two,s.top);
      const int step = fibonacci_semitones(s.number,(int)(scale + 0.5f));
      for (int i=0; i<16; i++) {
        if (s.sent[i]) { note_send_part(i); note_send((int)(channel - 0.5f),s.sent[i] - 1,0.0f); s.sent[i] = 0; }
        if (!up || !s.key[i]) continue;
        const int key = s.key[i] - 1 + ((down > 0.5f) ? -step : step);
        if ((key < 0) || (key > 127)) continue;
        note_send_part(i);
        if (send > 0.5f) note_send((int)(channel - 0.5f),key,fmaxf(s.velocity,0.01f));
        s.sent[i] = key + 1;
        if (i == s.newest) s.freq = 440.0f * exp2f((float)(key - 69) / 12.0f);
      }
    }
    s.clock_up = up;
    freq = s.freq;
    velocity = s.velocity;
    number = (float)s.number / (float)((s.top > 1) ? s.top - 1 : 1);
    gate = ((s.newest >= 0) && s.sent[s.newest] && !s.blink) ? 1.0f : 0.0f;      // closed for one sample, so an envelope begins again
    s.blink = 0;
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    const int most = (int)(top + 0.5f);
    int one = fibonacci_inside((int)floorf(first + 0.5f),most), two = fibonacci_inside((int)floorf(second + 0.5f),most), count = 0;
    const int from_one = one, from_two = two;
    const float text = fmaxf(gfx_h * 0.06f,7.0f), x = gfx_w * 0.5f, y = (gfx_h - text * 1.4f) * 0.5f, radius = fminf(x,y) * 0.88f;
    gfx_theme(gfx_dim,0.4f);
    gfx_width(1.0f);
    gfx_circle(x,y,radius);
    gfx_theme(gfx_accent,0.4f);
    gfx_begin();
    for (; count<400; ) {                                    // until the first two come again
      float px, py;
      fibonacci_place(one,most,x,y,radius,&px,&py);
      if (count == 0) gfx_move(px,py); else gfx_to(px,py);
      fibonacci_next(&one,&two,most);
      count++;
      if ((one == from_one) && (two == from_two)) { fibonacci_place(one,most,x,y,radius,&px,&py); gfx_to(px,py); break; }
    }
    gfx_stroke();
    for (int i=0; i<most; i++) {
      float px, py;
      fibonacci_place(i,most,x,y,radius,&px,&py);
      const int is_now = (i == s.number) && (s.newest >= 0);
      gfx_theme(is_now ? gfx_second : gfx_dim,1.0f);
      gfx_disc(px,py,is_now ? radius * 0.07f : radius * 0.025f);
    }
    char words[40];
    snprintf(words,sizeof(words),"%d numbers, and again",count);
    gfx_theme(gfx_dim,1.0f);
    gfx_text(x,gfx_h - text * 0.5f,text,0,words);
