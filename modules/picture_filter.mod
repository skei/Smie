# a picture as a filter that moves: it goes from the left to the right, and what is light there lets the sound through, high frequencies at the top
# and low ones at the bottom. what is black is silent. with colors, red is for the left side and blue for the right. choose your own .png or .jpg

module picture_filter
group spectrum
uses image spectral gfx
file image picture
main seconds depth turn zoom
values from 1 = 0 min 0 max 1                               # where it was clicked, and how many times, for the sound
values clicks 1 = 0 min 0 max 1000
in spectrum left
in spectrum right
in param seconds = 8 min 0.1 max 120 unit s scale log       # from the left to the right. then it begins again
in param beats = 0 min 0 max 64 show whole                  # follows the song instead, and this is how long it is. 0 doesn't
in param depth = 1 min 0 max 2                              # how much is taken away where it is dark. 0 is nothing
in param colors = 1 min 0 max 1 show off/on                 # red is left and blue is right. off: only how light it is
in param dark = 0 min 0 max 1 show off/on                   # the dark places let it through, and white doesn't
in param turn = 0 min 0 max 1                               # 1 is all the way around
in param zoom = 1 min 0.25 max 8 scale log                  # larger, around the middle
in picture look                                             # a moving picture on a wire, instead of the file
in signal start                                             # begins at the left again, when this goes up from 0
in signal move                                              # added to the place, 0 to 1
out spectrum left_out
out spectrum right_out
out signal place                                            # 0 to 1, where it is now
size 320 180
tables:
    float image[image_colors][image_all];
prepare:
    image_load(files.image,tables.image);
state:
    moving_look seen_look;
    fft_spectrum made[2];
    double at;
    double seen;
    float last_start, clicks;
    int started;
sample:
    if (look) moving_see(&s.seen_look,look);
    s.at += 1.0 / ((double)seconds * (double)sr);
    if ((start > 0.0f) && (s.last_start <= 0.0f)) s.at = 0.0;
    s.last_start = start;
    if (clicks[0] != s.clicks) { if (s.started) s.at = (double)from[0]; s.clicks = clicks[0]; }
    s.started = 1;
    s.at -= floor(s.at);
    const fft_spectrum* in[2] = { left, right };
    const fft_spectrum* any = left ? left : right;
    if (any) {
      double now = (beats >= 1.0f) ? song_beat / (double)floorf(beats + 0.5f) : s.at;
      now += (double)fminf(fmaxf(move,-1000.0f),1000.0f);
      now -= floor(now);
      if (beats >= 1.0f) s.at = now;
      s.seen = now;
      const float hz = sr / (float)any->size;
      const int is_dark = (dark >= 0.5f), has_colors = (colors >= 0.5f);
      const float turn_c = cosf(6.2831853f * turn) / zoom, turn_d = sinf(6.2831853f * turn) / zoom, a = (float)now - 0.5f;
      for (int j=0; j<2; j++) if (in[j]) s.made[j].size = in[j]->size;
      for (int i=0; i<=any->size/2; i++) {
        const float up = spectral_place((float)i * hz), b = 0.5f - ((up < 1.0f) ? up : 1.0f);
        const float px = 0.5f + a * turn_c + b * turn_d, py = 0.5f + b * turn_c - a * turn_d;
        const float light = has_colors ? 0.0f : (look ? moving_read(look,moving_light,px,py) : image_read(tables.image[image_light],px,py)), green = has_colors ? (look ? moving_read(look,moving_green,px,py) : image_read(tables.image[image_green],px,py)) : 0.0f;
        for (int j=0; j<2; j++) {
          if (!in[j]) continue;
          float x = has_colors ? fmaxf((look ? moving_read(look,j ? moving_blue : moving_red,px,py) : image_read(tables.image[j ? image_blue : image_red],px,py)),green) : light;
          if (is_dark) x = 1.0f - x;
          const float gain = (depth > 0.0f) ? powf(fmaxf(x,1e-4f),2.0f * depth) : 1.0f;
          s.made[j].re[i] = in[j]->re[i] * gain;
          s.made[j].im[i] = in[j]->im[i] * gain;
        }
      }
      if (left) left_out = &s.made[0];
      if (right) right_out = &s.made[1];
    }
    place = (float)s.seen;
gfx:
    unsigned int pixels[256 * 128];
    const float w = gfx_w, h = gfx_h, at = (float)s.seen;
    for (int i=0; i<256*128; i++) {
      float x = ((float)(i % 256) + 0.5f) / 256.0f, y = ((float)(i / 256) + 0.5f) / 128.0f;
      image_turn(&x,&y,turn,zoom);
      const float light = (wired_look ? moving_seen(&s.seen_look,moving_light,x,y) : image_read(tables.image[0],x,y));
      pixels[i] = (colors >= 0.5f) ? wired_look ? gfx_pixel(moving_seen(&s.seen_look,moving_red,x,y),moving_seen(&s.seen_look,moving_green,x,y),moving_seen(&s.seen_look,moving_blue,x,y),1.0f) : image_pixel(tables.image,x,y) : gfx_pixel(light,light,light,1.0f);
    }
    gfx_pixels(pixels,256,128,0,0,w,h,1);
    gfx_theme(gfx_bright,0.9f);
    gfx_width(1.5f);
    gfx_line(at * w,0,at * w,h);
    if (mouse_over) {
      char text[32];
      gfx_theme(gfx_bright,0.3f);
      gfx_line(mouse_x,0,mouse_x,h);
      snprintf(text,sizeof(text),"%.0f Hz",spectral_hz(1.0f - gfx_limit(mouse_y / h,0.0f,1.0f)));
      gfx_theme(gfx_bright,0.9f);
      gfx_text((mouse_x < w * 0.7f) ? mouse_x + 8.0f : mouse_x - 8.0f,gfx_limit(mouse_y,12.0f,h - 4.0f),11,(mouse_x < w * 0.7f) ? -1 : 1,text);
    }
mouse:
    if (mouse_begin || (mouse_down && (mouse_move_x != 0.0f))) {
      from[0] = fminf(fmaxf(mouse_x / gfx_w,0.0f),0.999f);
      clicks[0] = (clicks[0] >= 999.0f) ? 0.0f : clicks[0] + 1.0f;
    }
