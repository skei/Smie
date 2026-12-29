# one sound goes through another that is played now: drums through a voice, a voice through a chord. what they have in common is heard.
# the room is the last seconds of what comes in to room, and new sound takes the place of the oldest. 0.03 s behind

module convolution_live
group effects
uses fft convolve
tail (mix > 0.0f) ? length + 0.1f : 0.0f
in signal left
in signal right = left
in signal room_left
in signal room_right = room_left
in param length = 0.5 min 0.02 max 4 unit s scale log
in param hold = 0 min 0 max 1 face switch                   # keeps the room as it is
in param fade = 0.3                                         # how fast it gets quiet on the way to the end
in param mix = 1 smooth 0.02
out signal left_out
out signal right_out
state:
    convolve c;
    float heard[2][convolve_most][convolve_size];
    float length, fade;
    float loud_in, loud_out, gain;
    int part, pos;                                          // where new sound goes
sample:
    if ((length != s.length) || (fade != s.fade)) {
      s.length = length;
      s.fade = fade;
      convolve_change(&s.c,length,sr);
    }
    if (hold < 0.5f) {
      s.heard[0][s.part][s.pos] = room_left;
      s.heard[1][s.part][s.pos] = room_right;
      if (++s.pos >= convolve_size) {
        s.pos = 0;
        convolve_change_part(&s.c,s.part);
        if (++s.part >= s.c.count) s.part = 0;
      }
    }
    if (convolve_next(&s.c,left,right,sr) == convolve_fill) {
      float all = (float)(s.c.count * convolve_size);
      float gain = expf(-6.9f * s.fade * (float)(s.c.part * convolve_size) / all), next = expf(-6.9f * s.fade / all);
      for (int i=0; i<convolve_size; i++, gain*=next) {
        s.c.re[i] = gain * s.heard[0][s.c.part][i];
        s.c.im[i] = gain * s.heard[1][s.c.part][i];
      }
    }
    // two sounds with the same tone give very much of it, so it is never louder than what came in
    float in = left * left + right * right, out = s.c.left * s.c.left + s.c.right * s.c.right;
    s.loud_in += (in - s.loud_in) / (((in > s.loud_in) ? 0.05f : 0.2f + fmaxf(length,0.0f)) * sr);
    s.loud_out += (out - s.loud_out) / (((out > s.loud_out) ? 0.002f : 0.2f + fmaxf(length,0.0f)) * sr);
    if (s.loud_out < 0.15f * out) s.loud_out = 0.15f * out;                                  // at once, when it begins
    float gain = (s.loud_out > s.loud_in) ? sqrtf(s.loud_in / (s.loud_out + 1e-12f)) : 1.0f;
    s.gain = (gain < s.gain) ? gain : s.gain + (gain - s.gain) / (0.005f * sr);
    left_out = left + mix * (s.gain * s.c.left - left);
    right_out = right + mix * (s.gain * s.c.right - right);
