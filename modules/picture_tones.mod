# plays a picture from the left to the right, as if it was notes: high up is a high tone, and low down is a deep one, and light is loud, and black is
# silent. red is in the left side, blue in the right, and green and white in the middle. choose your own .png or .jpg, or draw one. turn the picture,
# or go closer, while it plays. click in it, and it goes on from there

module picture_tones
group sources
uses image tones gfx
file image picture
main seconds clean turn zoom
values from 1 = 0 min 0 max 1                               # where it was clicked, and how many times, for the sound
values clicks 1 = 0 min 0 max 1000
in param freq = 55 min 20 max 2000 unit Hz scale log        # the lowest tone
in param octaves = 6 min 1 max 9                            # from the bottom to the top
in param tune = 4 min 0 max 6 show free/semitones/major/minor/pentatonic/whole/overtones      # which tones there are. free is so many that they glide into each other
in param seconds = 8 min 0.1 max 120 unit s scale log       # from the left to the right. then it begins again
in param beats = 0 min 0 max 64 show whole                  # follows the song instead, and this is how long it is. 0 doesn't
in param clean = 0.25 min 0 max 0.95                        # what is darker than this is silent
in param dark = 0 min 0 max 1 show off/on                   # the dark places sound, and white is silent. for drawings on white paper
in param turn = 0 min 0 max 1                               # 1 is all the way around
in param zoom = 1 min 0.25 max 8 scale log                  # larger, around the middle
in param bright = 0.5 min 0 max 1                           # how loud the high tones are
in param wide = 1 min 0 max 1                               # 0 is the same in both sides
in picture look                                             # a moving picture on a wire, instead of the file
in signal start                                             # begins at the left again, when this goes up from 0. for a gate
in signal move                                              # added to the place, 0 to 1. with seconds as long as they can be, an lfo can play it
out signal left_out
out signal right_out
out signal place                                            # 0 to 1, where it is now
size 320 180
tables:
    float image[image_colors][image_all];
prepare:
    image_load(files.image,tables.image);
state:
    moving_look seen_look;
    tones_bank bank;
    double at;
    double seen;              // where it is, for the picture
    float gain, last_start, clicks;
    int wait, started;
include:
    /* how light a place is, when what is under clean is gone */
    static inline float picture_tones_light(float x, float clean, int dark) {
      if (dark) x = 1.0f - x;
      x = (x - clean) / (1.0f - clean);
      return (x > 0.0f) ? x * x : 0.0f;
    }
sample:
    if (look) moving_see(&s.seen_look,look);
    s.at += 1.0 / ((double)seconds * (double)sr);
    if ((start > 0.0f) && (s.last_start <= 0.0f)) s.at = 0.0;
    s.last_start = start;
    if (clicks[0] != s.clicks) { if (s.started) s.at = (double)from[0]; s.clicks = clicks[0]; }
    s.at -= floor(s.at);
    if (s.wait <= 0) {                                      // 700 times in a second is enough
      const int frames = (int)(sr / 700.0f) + 1, kind = (int)(tune + 0.5f), is_dark = (dark >= 0.5f);
      double now = (beats >= 1.0f) ? song_beat / (double)floorf(beats + 0.5f) : s.at;
      now += (double)fminf(fmaxf(move,-1000.0f),1000.0f);
      now -= floor(now);
      if (beats >= 1.0f) s.at = now;
      s.seen = now;
      s.wait = frames;
      const int count = tones_steps(kind,octaves);
      float power = 0.0f, l[tones_most], r[tones_most];
      for (int i=0; i<count; i++) {
        const float hz = tones_pitch(kind,i,count,freq,octaves);
        float px = (float)now, py = 1.0f - ((float)i + 0.5f) / (float)count;
        l[i] = r[i] = 0.0f;
        if (kind >= 2) py = 1.0f - (log2f(hz / freq) / octaves * 0.97f + 0.015f);      // some steps are larger than others
        if (py < 0.0f) continue;
        image_turn(&px,&py,turn,zoom);
        const float red = picture_tones_light((look ? moving_read(look,moving_red,px,py) : image_read(tables.image[image_red],px,py)),clean,is_dark);
        const float green = picture_tones_light((look ? moving_read(look,moving_green,px,py) : image_read(tables.image[image_green],px,py)),clean,is_dark);
        const float blue = picture_tones_light((look ? moving_read(look,moving_blue,px,py) : image_read(tables.image[image_blue],px,py)),clean,is_dark);
        const float soft = expf(-(1.0f - bright) * 1.4f * log2f(fmaxf(hz / 55.0f,1.0f)) * 0.7f);
        const float a = (red + 0.5f * green) * soft, b = (blue + 0.5f * green) * soft, middle = 0.5f * (a + b);
        l[i] = middle + (a - middle) * wide;
        r[i] = middle + (b - middle) * wide;
        if (hz < 0.45f * sr) power += l[i] * l[i] + r[i] * r[i];
      }
      const float gain = 0.3f / sqrtf(power * 0.25f + 0.35f);                          // many tones aren't much louder than a few
      s.gain = s.started ? s.gain + 0.05f * (gain - s.gain) : gain;
      tones_begin(&s.bank);
      for (int i=0; i<tones_most; i++) tones_set(&s.bank,i,(i < count) ? tones_pitch(kind,i,count,freq,octaves) : 0.0f,(i < count) ? l[i] * s.gain : 0.0f,(i < count) ? r[i] * s.gain : 0.0f,sr,frames);
      s.started = 1;
    }
    s.wait--;
    float l = 0.0f, r = 0.0f;
    tones_play(&s.bank,&l,&r);
    left_out = l;
    right_out = r;
    place = (float)s.seen;
gfx:
    unsigned int pixels[256 * 128];
    const int is_dark = (dark >= 0.5f), kind = (int)(tune + 0.5f);
    const float w = gfx_w, h = gfx_h, at = (float)s.seen;
    for (int i=0; i<256*128; i++) {
      float x = ((float)(i % 256) + 0.5f) / 256.0f, y = ((float)(i / 256) + 0.5f) / 128.0f, light = 0.35f;
      image_turn(&x,&y,turn,zoom);
      const float most = fmaxf((wired_look ? moving_seen(&s.seen_look,moving_red,x,y) : image_read(tables.image[1],x,y)),fmaxf((wired_look ? moving_seen(&s.seen_look,moving_green,x,y) : image_read(tables.image[2],x,y)),(wired_look ? moving_seen(&s.seen_look,moving_blue,x,y) : image_read(tables.image[3],x,y))));
      const float least = fminf((wired_look ? moving_seen(&s.seen_look,moving_red,x,y) : image_read(tables.image[1],x,y)),fminf((wired_look ? moving_seen(&s.seen_look,moving_green,x,y) : image_read(tables.image[2],x,y)),(wired_look ? moving_seen(&s.seen_look,moving_blue,x,y) : image_read(tables.image[3],x,y))));
      if (is_dark ? (1.0f - least > clean) : (most > clean)) light = 1.0f;      // what is silent is darker
      pixels[i] = gfx_pixel((wired_look ? moving_seen(&s.seen_look,moving_red,x,y) : image_read(tables.image[1],x,y)) * light,(wired_look ? moving_seen(&s.seen_look,moving_green,x,y) : image_read(tables.image[2],x,y)) * light,(wired_look ? moving_seen(&s.seen_look,moving_blue,x,y) : image_read(tables.image[3],x,y)) * light,1.0f);
    }
    gfx_pixels(pixels,256,128,0,0,w,h,1);
    gfx_theme(gfx_bright,0.9f);
    gfx_width(1.5f);
    gfx_line(at * w,0,at * w,h);
    for (int j=0; j<s.bank.count; j++) {                    // the tones that sound now
      const int i = s.bank.used[j];
      if ((i < 0) || (i >= tones_most)) break;
      const float loud = fabsf(s.bank.left[i]) + fabsf(s.bank.right[i]);
      if ((loud < 0.004f) || !(s.bank.hz[i] > 0.0f)) continue;
      const float up = log2f(s.bank.hz[i] / freq) / octaves * ((kind >= 2) ? 0.97f : 1.0f) + ((kind >= 2) ? 0.015f : 0.0f);
      gfx_theme(gfx_accent,1.0f);
      gfx_disc(at * w,h * (1.0f - up),fminf(1.5f + 14.0f * sqrtf(loud),9.0f));
    }
    if (mouse_over) {
      gfx_theme(gfx_bright,0.3f);
      gfx_line(mouse_x,0,mouse_x,h);
    }
mouse:
    if (mouse_begin || (mouse_down && (mouse_move_x != 0.0f))) {
      from[0] = fminf(fmaxf(mouse_x / gfx_w,0.0f),0.999f);
      clicks[0] = (clicks[0] >= 999.0f) ? 0.0f : clicks[0] + 1.0f;
    }
