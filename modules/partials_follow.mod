# each partial becomes as loud as another sound is at that frequency. put a voice, a drum loop or a sound file through to_spectrum, and the notes you play
# get its shape. how loud the partials were before doesn't matter, so put the other modules after this one

module partials_follow
group partials
icon b 2 9 6 1 9 3 12 7 b 12 7 15 10 19 9 22 10 m 5 21 5 14 m 10 21 10 15 m 15 21 15 18 m 20 21 20 18
uses gfx
main amount shift gain
in partials in
in spectrum sound
in param amount = 1 min 0 max 1                                # 0 is as they were
in param shift = 0 min -4 max 4 unit oct                       # listens so much lower or higher, so a large voice becomes a small one
in param contrast = 1 min 0.25 max 4                           # above 1 only the loudest parts are left, and below 1 it is more even
in param gain = 0 min -40 max 40 unit dB
in param fall = 40 min 0 max 5000 unit ms                      # how slowly they fade
in param freeze = 0 min 0 max 1 show off/on                    # keeps what it heard last
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float heard[fft_most / 2 + 1];                             // how loud each frequency is
    float loud[partials_most];
    int size;                                                  // of the spectrum, or 0
sample:
    if (sound && (freeze < 0.5f)) {
      s.size = sound->size;
      const float each = 4.0f / (float)sound->size;            // a sine from -1 to 1 is 1
      for (int i=0; i<=sound->size/2; i++) s.heard[i] = each * sqrtf(sound->re[i] * sound->re[i] + sound->im[i] * sound->im[i]);
    }
    if (in) {
      partials_copy(&s.made,in);
      const float keep = (fall < 0.5f) ? 0.0f : partials_exp2(-9965.784f * (float)in->frames / (fall * sr)), loud = partials_db(gain);
      const float bins = partials_exp2(-shift) * (float)s.size / sr;
      for (int i=0; i<in->count; i++) {
        float x = 0.0f;
        const float at = in->hz[i] * bins;
        if ((s.size > 0) && (at > 0.0f) && (at < (float)(s.size / 2 - 1))) {
          float far = 1.0f;                                    // half the way to the next one, but not more than a few semitones
          if (i + 1 < in->count) far = fminf(fabsf(in->hz[i + 1] - in->hz[i]) * bins * 0.5f,0.15f * at);
          int first = (int)(at - far + 0.5f), last = (int)(at + far + 0.5f);
          if (first < 0) first = 0;
          if (last > s.size / 2) last = s.size / 2;
          for (int j=first; j<=last; j++) if (s.heard[j] > x) x = s.heard[j];
          if (contrast != 1.0f) x = partials_exp2(partials_log2(x * 20.0f + 1e-9f) * contrast) * 0.05f;
          x *= loud;
        }
        s.loud[i] = fmaxf(x,s.loud[i] * keep);
        s.made.level[i] += amount * (((in->level[i] < 0.0f) ? -s.loud[i] : s.loud[i]) - s.made.level[i]);
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
