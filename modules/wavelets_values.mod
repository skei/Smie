# how loud each octave of a sound is, as a row of nine values, with the lowest first. quicker than spectrum_values for the high tones, so it can hear hits.
# connect it to wavelets_loud, and one sound decides how loud the octaves in another one are

module wavelets_values
group values
uses gfx
main gain fall
in wavelets in
in param gain = 0 min -40 max 40 unit dB
in param tilt = 3 min -12 max 12 unit dB                   # how much louder each octave is. most sounds are softer at the top
in param fall = 80 min 0 max 5000 unit ms                  # how slowly they sink
out values out like bars
size 200 110
state:
    float heard[9], list[9], room[2 * 9];
    values_maker maker;
    values_look look;
sample:
    if (in) {
      for (int i=0; i<9; i++) s.heard[i] = 0.0f;
      for (int i=0; i<=in->levels; i++) {
        float sum = 0.0f;
        for (int k=0; k<in->count[i]; k++) sum += in->list[i][k] * in->list[i][k];
        s.heard[(i < 8) ? i : 8] += sum / (float)in->size;      // the numbers have as much power as the sound
      }
    }
    out = values_end(&s.maker,s.room,sr);
    values_see(&s.look,out);
block:
    const float slow = expf(-1000.0f * (float)frames / (fmaxf(fall,0.01f) * 0.4f * sr));
    for (int i=0; i<9; i++) {
      const float x = values_limit(sqrtf(sqrtf(s.heard[i]) * 2.5f * powf(10.0f,(gain + tilt * (float)(i - 2)) / 20.0f)));
      s.list[i] = fmaxf(x,s.list[i] * slow);
    }
    values_give(&s.maker,s.room,s.list,1,9);
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
