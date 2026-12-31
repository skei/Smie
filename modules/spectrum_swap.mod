# the octaves in the sound change places: the bass becomes hiss, and the hiss becomes a voice. each tone is moved by itself, so it is still a tone. the lower
# row is what comes in, and the upper one is where it goes. drag a color to another place, and the two swap. a double-click puts them all back. turn move, and
# they glide there

module spectrum_swap
group spectrum
uses gfx spectral spectral_look
main move balance mix
values to 8 = 0 min -7 max 7                                   # how many places up, for each octave
values made 1 = 0 min 0 max 1                                  # 0: nobody has dragged yet, and it is as it begins
in spectrum left
in spectrum right
in param move = 1 min 0 max 1                                  # how far they have come on the way
in param balance = 0.8 min 0 max 1                             # each place is as loud as it was before
in param mix = 1 min 0 max 1
out spectrum left_out
out spectrum right_out
size 420 170
include:
    static void spectrum_swap_get(const float* to, float made, float* list) {
      const float begin[8] = { 0, 0, 3, 1, -1, -3, 0, 0 };     // the middle ones, so there is something to hear
      for (int i=0; i<8; i++) list[i] = (made > 0.5f) ? floorf(to[i] + 0.5f) : begin[i];
    }
    static int spectrum_swap_place(float hz) {                 // which octave. 100 Hz, 200, 400 .. are between them
      const int place = (hz > 50.0f) ? (int)floorf(log2f(hz / 50.0f)) : 0;
      return (place > 7) ? 7 : place;
    }
state:
    fft_spectrum made[2];
    spectral_tones tones[2];
    spectral_look look;
    float gain[2][8];
init:
    for (int i=0; i<8; i++) s.gain[0][i] = s.gain[1][i] = 1.0f;
sample:
    const fft_spectrum* in[2] = { left, right };
    if (left || right) {
      float list[8], octaves[8];
      spectrum_swap_get(to,made[0],list);
      for (int i=0; i<8; i++) octaves[i] = powf(2.0f,list[i] * move) - 1.0f;
      for (int j=0; j<2; j++) {
        if (!in[j]) continue;
        fft_spectrum* out = &s.made[j];
        const int half = in[j]->size / 2;
        const float hz_each = sr / (float)in[j]->size;
        int from = 0, until;
        float hz, was[8], is[8];
        spectral_begin(&s.tones[j],in[j],out);
        while (spectral_next(&s.tones[j],in[j],sr,&from,&until,&hz)) {
          const float more = hz * octaves[spectrum_swap_place(hz)];
          if ((more <= 0.0f) || (hz + more < sr * 0.49f)) spectral_move(&s.tones[j],in[j],out,sr,from,until,more);
          from = until;
        }
        for (int i=0; i<8; i++) was[i] = is[i] = 1e-9f;
        for (int i=1; i<=half; i++) {
          const int place = spectrum_swap_place((float)i * hz_each);
          was[place] += s.tones[j].size[i];
          is[place] += out->re[i] * out->re[i] + out->im[i] * out->im[i];
        }
        for (int i=0; i<8; i++) {
          const float want = powf(was[i] / is[i],0.5f * balance);
          s.gain[j][i] += ((want < 4.0f ? want : 4.0f) - s.gain[j][i]) * ((want < s.gain[j][i]) ? 1.0f : 0.3f);
        }
        for (int i=0; i<=half; i++) {
          const float x = mix * s.gain[j][spectrum_swap_place((float)i * hz_each)];
          out->re[i] = in[j]->re[i] * (1.0f - mix) + out->re[i] * x;
          out->im[i] = in[j]->im[i] * (1.0f - mix) + out->im[i] * x;
        }
      }
      if (left) left_out = &s.made[0];
      if (right) right_out = &s.made[1];
      spectral_see(&s.look,left ? &s.made[0] : &s.made[1],sr);
    }
gfx:
    const float w = gfx_w / 8.0f, low = gfx_h - 26.0f, high = gfx_h * 0.5f;
    const int held = mouse_down ? (int)mouse_keep[0] - 1 : -1;
    float list[8];
    spectrum_swap_get(to,made[0],list);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    for (int pass=0; pass<2; pass++) for (int i=0; i<8; i++) {
      if ((i == held) != pass) continue;                       // the one that is dragged is on top
      const float x = w * (float)i, there = (i == held) ? gfx_limit(mouse_x - w * 0.5f,0.0f,gfx_w - w) : w * ((float)i + list[i] * move), hue = 0.02f + 0.1f * (float)i;
      gfx_hue(hue,0.75f,0.55f,(i == held) ? 0.75f : 0.42f);    // from where it was, to where it goes
      gfx_begin();
      gfx_move(x + 2.0f,low);
      gfx_curve(x + 2.0f,(low + high) * 0.5f,there + 2.0f,(low + high) * 0.5f,there + 2.0f,high);
      gfx_to(there + w - 2.0f,high);
      gfx_curve(there + w - 2.0f,(low + high) * 0.5f,x + w - 2.0f,(low + high) * 0.5f,x + w - 2.0f,low);
      gfx_to(x + 2.0f,low);
      gfx_fill();
      gfx_hue(hue,0.75f,0.55f,1.0f);
      gfx_box(x + 2.0f,low,w - 4.0f,22.0f,3);
      for (int k=0; k<10; k++) {                               // how loud it is there now. the picture is from 20 Hz, and this from 50
        const float at = (there / w + ((float)k + 0.5f) / 10.0f) * 0.30103f + 0.69897f - 0.30103f;
        const int bar = (int)(at / 3.0f * (float)spectral_bars);
        const float loud = s.look.bars[(bar < 0) ? 0 : (bar > spectral_bars - 1) ? spectral_bars - 1 : bar] * (high - 6.0f);
        gfx_rect(there + 2.0f + (w - 4.0f) * (float)k / 10.0f,high - 3.0f - loud,(w - 4.0f) / 10.0f - 1.0f,loud + 3.0f);
      }
      char text[16];
      if (i < 5) snprintf(text,sizeof(text),"%i",i ? 50 << i : 20); else snprintf(text,sizeof(text),"%.1fk",0.05f * (float)(1 << i));
      gfx_theme(gfx_back,0.95f);
      gfx_text(x + w * 0.5f,low + 15.0f,11,0,text);
    }
mouse:
    const int place = (int)gfx_limit(floorf(mouse_x / gfx_w * 8.0f),0.0f,7.0f);
    float list[8];
    spectrum_swap_get(to,made[0],list);
    if (mouse_twice) { for (int i=0; i<8; i++) to[i] = 0.0f; made[0] = 1.0f; mouse_keep[0] = 0.0f; }
    else if (mouse_begin) {                                    // in the lower half it is the one that comes from there, in the upper half the one that is there
      int found = place;
      for (int i=0; i<8; i++) if ((mouse_y < gfx_h * 0.5f) && (i + (int)list[i] == place)) found = i;
      mouse_keep[0] = (float)(found + 1);
      mouse_keep[1] = (float)place;
    }
    else if (mouse_down && (mouse_keep[0] > 0.5f) && (place != (int)mouse_keep[1])) {
      const int mine = (int)mouse_keep[0] - 1, was = mine + (int)list[mine];
      mouse_keep[1] = (float)place;
      for (int i=0; i<8; i++) if ((i != mine) && (i + (int)list[i] == place)) { list[i] = (float)(was - i); break; }
      list[mine] = (float)(place - mine);
      for (int i=0; i<8; i++) to[i] = list[i];
      made[0] = 1.0f;
    }
