# a filter that you paint: low frequencies at the left, high ones at the right, and as loud as you draw them. all the way down is off, and the line is 0 dB.
# hold shift to paint on the line again. the sound is behind it. wire an lfo to move, and the whole painting slides up and down, as many octaves as it says

module spectrum_paint
group spectrum
uses gfx widgets spectral spectral_look
main depth
values paint 64 = 0.75 min 0 max 1
in spectrum left
in spectrum right
in signal move
in param shift = 0 min -10 max 10 unit oct                     # what goes out at one end comes in at the other
in param depth = 1 min 0 max 2                                 # how much of the painting. 0 is nothing, 2 is twice as much
out spectrum left_out
out spectrum right_out
size 420 150
state:
    fft_spectrum made[2];
    spectral_look look;
    float gain[fft_most / 2 + 1];
    float place;                                               // how far it has slid, 0 to 1, for the picture
include:
    static float spectrum_paint_gain(float y, float depth) {   // 0.75 is 0 dB, and 1 is 12 dB
      const float x = powf(10.0f,(y - 0.75f) * 48.0f * depth / 20.0f);
      return (y < 0.08f) ? x * powf(y / 0.08f,depth) : x;
    }
sample:
    const fft_spectrum* in[2] = { left, right };
    const fft_spectrum* any = left ? left : right;
    if (any) {
      const float octaves = 9.9657843f;                        // from 20 to 20000 Hz
      float slide = (shift + move) / octaves;
      slide -= floorf(slide);
      s.place = slide;
      const float hz = sr / (float)any->size;
      for (int i=0; i<=any->size/2; i++) {
        float at = spectral_place((float)i * hz) - slide;
        if (at > 1.0f) at = 1.0f;
        if (slide > 0.0f) at -= floorf(at);
        const float x = at * 64.0f - 0.5f;
        const int first = (int)floorf(x);
        const int a = (first < 0) ? ((slide > 0.0f) ? 63 : 0) : first, b = (first + 1 > 63) ? ((slide > 0.0f) ? 0 : 63) : first + 1;
        const float y = paint[a & 63] + (paint[b & 63] - paint[a & 63]) * (x - (float)first);
        s.gain[i] = (depth > 0.0f) ? spectrum_paint_gain(y,depth) : 1.0f;
      }
      for (int j=0; j<2; j++) {
        if (!in[j]) continue;
        s.made[j].size = in[j]->size;
        for (int i=0; i<=in[j]->size/2; i++) {
          s.made[j].re[i] = in[j]->re[i] * s.gain[i];
          s.made[j].im[i] = in[j]->im[i] * s.gain[i];
        }
      }
      if (left) left_out = &s.made[0];
      if (right) right_out = &s.made[1];
      spectral_see(&s.look,left ? &s.made[0] : &s.made[1],sr);
    }
gfx:
    const float w = gfx_w, h = gfx_h, step = w / 64.0f;
    const int slid = (int)(s.place * 64.0f + 0.5f);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    spectral_grid(gfx,0,0,w,h);
    widget_bars_draw(gfx,paint,64,-slid,0,1,64,-1,0,0,w,h);
    gfx_theme(gfx_bright,0.35f);
    spectral_draw(gfx,&s.look,0,0,w,h);
    gfx_theme(gfx_bright,0.3f);
    gfx_dashes(0,h * 0.25f,w,h * 0.25f,3,4);                    // 0 dB
    if (mouse_over || mouse_down) {
      const float x = gfx_limit(mouse_x,0.0f,w - 1.0f);
      const float y = paint[((int)(x / step) - slid + 640) & 63], hz = spectral_hz(x / w), db = (y - 0.75f) * 48.0f * depth;
      char text[48];
      if (y < 0.01f) snprintf(text,sizeof(text),"%.0f Hz, off",hz);
      else snprintf(text,sizeof(text),"%.0f Hz, %.1f dB",hz,db);
      gfx_theme(gfx_bright,0.9f);
      gfx_text((x < w * 0.7f) ? x + 10.0f : x - 10.0f,h - 8.0f,11,(x < w * 0.7f) ? -1 : 1,text);
    }
mouse:
    if (mouse_begin) mouse_keep[1] = floorf(s.place * 64.0f + 0.5f);       // it can slide on while it is painted
    widget_bars_mouse(paint,64,-(int)mouse_keep[1],0,1,0,0.75f,mouse,0,0,gfx_w,gfx_h);
