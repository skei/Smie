# eight waves in a row, and position moves smoothly through them. set chooses the row:
# 0 from soft to sharp, 1 a wave that is started again and again, 2 vowels, 3 fm

module wavetable
group sources
uses fft wavetable
size 120 60
in param freq = 110 min 20 max 10000 unit Hz scale log
in param set = 0 min 0 max 3 face number                    # between two of them is a mix
in param position = 0 min 0 max 1 smooth 0.01
in signal fm                                                # added to the frequency, in Hz
in signal move                                              # added to the position, for an lfo or envelope
out signal out
include:
// x is from 0 to 1 through the wave, and place from 0 to 1 through the set

static float wavetable_make(int set, float place, float x) {
  const float pi2 = 6.2831853f;
  if (set == 0) {                                           // sine, triangle, saw, square, and then a thinner and thinner pulse
    float sine = sinf(pi2 * x), saw = 1.0f - 2.0f * x;
    float triangle = (x < 0.25f) ? 4.0f * x : (x < 0.75f) ? 2.0f - 4.0f * x : 4.0f * x - 4.0f;
    int number = (int)(place * 7.0f + 0.5f);
    if (number == 0) return sine;
    if (number == 1) return triangle;
    if (number == 2) return 0.5f * (triangle + saw);
    if (number == 3) return saw;
    return (x < 0.5f - 0.15f * (float)(number - 4)) ? 1.0f : -1.0f;
  }
  if (set == 1) {
    float y = x * (1.0f + place * 7.0f);
    return sinf(pi2 * y) * (1.0f - x);
  }
  if (set == 2) {                                           // three tones that are strongest, as in a mouth
    static const float tones[8][3] = {                      // for a note around 110 Hz: oo, oh, aw, ah, ae, eh, ey, ee
      { 3, 8, 21 }, { 4, 8, 22 }, { 5, 8, 22 }, { 7, 10, 22 }, { 6, 16, 22 }, { 5, 17, 23 }, { 4, 19, 24 }, { 2, 21, 28 }
    };
    const float* tone = tones[(int)(place * 7.0f + 0.5f)];
    float sum = 0.0f;
    for (int i=1; i<=40; i++) {
      float level = 0.06f;
      for (int j=0; j<3; j++) level += (1.0f - 0.25f * (float)j) / (1.0f + ((float)i - tone[j]) * ((float)i - tone[j]) * 0.7f);
      sum += level * sinf(pi2 * (float)i * x) / sqrtf((float)i);
    }
    return sum;
  }
  return sinf(pi2 * x + place * place * 6.0f * sinf(pi2 * 3.0f * x));
}
tables:
    wavetable_wave waves[4][8];
prepare:
    float samples[wavetable_size];
    for (int set=0; set<4; set++) {
      for (int number=0; number<8; number++) {
        for (int i=0; i<wavetable_size; i++) samples[i] = wavetable_make(set,(float)number / 7.0f,(float)i / (float)wavetable_size);
        wavetable_fill(tables.waves[set][number],samples,0.0f);
      }
    }
state:
    float phase;
    float moved;            // for the picture
init:
    s.phase = copy_start;
sample:
      float step = (freq + fm) / sr;
      step = (step > -0.5f) ? ((step < 0.5f) ? step : 0.5f) : -0.5f;
      int first = (set < 3.0f) ? (int)set : 2;
      float other = set - (float)first;
      float place = position + move;
      s.moved = move;
      if (other < 1.0f) out = (1.0f - other) * wavetable_play(tables.waves[first],8,place,s.phase,step);
      if (other > 0.0f) out += other * wavetable_play(tables.waves[first + 1],8,place,s.phase,step);
      s.phase += step;
      s.phase -= floorf(s.phase);
      if (s.phase >= 1.0f) s.phase = 0.0f;
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    int first = (set < 3.0f) ? (int)set : 2;
    float other = set - (float)first;
    const float place = position + s.moved;                 // also when no notes are played
    gfx_begin();
    for (int i=0; i<=64; i++) {
      float phase = (float)i / 64.0f;
      float a = wavetable_play(tables.waves[first],8,place,phase,0.004f);
      float b = wavetable_play(tables.waves[first + 1],8,place,phase,0.004f);
      float x = gfx_w * (0.04f + 0.92f * phase);
      float y = gfx_h * (0.5f - 0.2f * (a + (b - a) * other));
      if (i) gfx_to(x,y); else gfx_move(x,y);
    }
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_stroke();
    gfx_theme(gfx_dim,0.5f);                                // where we are
    gfx_rect(gfx_w * 0.04f,gfx_h - 4.0f,gfx_w * 0.92f,2.0f);
    gfx_theme(gfx_accent,1.0f);
    gfx_rect(gfx_w * 0.04f + (gfx_w * 0.92f - 6.0f) * fminf(fmaxf(place,0.0f),1.0f),gfx_h - 4.0f,6.0f,2.0f);
mouse:
    // drag to another wave: to the right or up is further
    if (mouse_begin) mouse_keep[0] = position;
    if (mouse_down) position = fminf(fmaxf(mouse_keep[0] + (mouse_x - mouse_start_x - mouse_y + mouse_start_y) / gfx_w,0.0f),1.0f);
