# keeps notes in a scale: click on the keys that are in it, the same in all octaves. what comes in goes to the closest one that is on. connect freq from
# something that plays, or let up move a melody: an lfo, random or bars there plays only notes that fit. all keys off is all notes on

module in_key
group midi
uses gfx widgets
main root glide
values key 12 = 0 min 0 max 1                                  # c, c sharp, d...
values made 1 = 0 min 0 max 1                                  # 0: nobody has clicked yet, and it is the white keys
in signal freq = 261.6256
in signal up                                                   # semitones that are added first
in param root = 0 min 0 max 11 show c/db/d/eb/e/f/gb/g/ab/a/bb/b   # moves the scale. the white keys are c major, and with root d it is d major
in param glide = 0 min 0 max 1000 unit ms
out signal out                                                 # in Hz
out signal number                                              # which key it is. 60 is the c in the middle
out signal hit                                                 # goes up for a moment when it is another note, for an envelope
size 220 80
include:
    static float in_key_get(const float* key, float made, int i) {
      static const float white[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
      return (made > 0.5f) ? key[i] : white[i];
    }
state:
    float on[12];                                              // with root
    float at;                                                  // the note, and where it glides
    float slide;
    float left;                                                // samples of hit
    int any;
    int started;
block:
    s.any = 0;
    for (int i=0; i<12; i++) {
      s.on[(i + (int)(root + 0.5f)) % 12] = in_key_get(key,made[0],i);
      if (in_key_get(key,made[0],i) > 0.5f) s.any = 1;
    }
sample:
    const float note = 69.0f + 12.0f * log2f(fminf(fmaxf(fabsf(freq),1.0f),20000.0f) / 440.0f) + up;
    float best = s.at, near = 1e9f;
    const int middle = (int)floorf(note + 0.5f);
    for (int i=middle-7; i<=middle+7; i++) {
      if (s.any && !(s.on[((i % 12) + 12) % 12] > 0.5f)) continue;
      float away = fabsf(note - (float)i);
      if (s.started && ((float)i == s.at)) away -= 0.1f;       // it stays a little longer on the one it has, so it doesn't tremble between two
      if (away < near) { near = away; best = (float)i; }
    }
    if (!s.started || (best != s.at)) {
      s.at = best;
      if (!s.started) s.slide = best;
      s.left = 0.005f * sr;
      s.started = 1;
    }
    s.slide += (s.at - s.slide) * ((glide > 0.02f) ? 1.0f - expf(-3000.0f / (glide * sr)) : 1.0f);
    out = 440.0f * exp2f((s.slide - 69.0f) / 12.0f);
    number = s.at;
    hit = (s.left > 0.0f) ? 1.0f : 0.0f;
    if (s.left > 0.0f) s.left -= 1.0f;
gfx:
    float list[12], x, y;
    const int now = (((int)s.at - (int)(root + 0.5f)) % 12 + 12) % 12;
    for (int i=0; i<12; i++) list[i] = in_key_get(key,made[0],i);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    widget_keys_draw(gfx,list,1,1,4,4,gfx_w - 8.0f,gfx_h - 8.0f);
    if (s.started) {
      const float wide = widget_keys_place(1,now,4,4,gfx_w - 8.0f,gfx_h - 8.0f,&x,&y);
      gfx_theme(gfx_second,1.0f);
      gfx_disc(x,y,fminf(wide * 0.25f,6.0f));
    }
mouse:
    if (mouse_begin && (made[0] < 0.5f)) {
      for (int i=0; i<12; i++) key[i] = in_key_get(key,0.0f,i);
      made[0] = 1.0f;
    }
    widget_keys_mouse(key,1,mouse,4,4,gfx_w - 8.0f,gfx_h - 8.0f);
