# lets each partial ring for a while, and the high ones shorter, like a string or a bell. connect the gate from notes, and it is plucked, and needs no
# envelope. without a gate, all that comes in rings on after it is gone, like a reverb where nothing is late

module partials_ring
group partials
icon m 3 20 3 3 b 3 3 5 14 12 19 21 20 m 8 20 8 14 m 13 20 13 18
uses gfx
main ring high
tail ring
in partials in
in signal gate                                                 # plucks it each time it opens
in param ring = 3 min 0.02 max 60 unit s scale log             # how long the tone itself is heard
in param high = 0.5 min 0 max 1                                # how much shorter the high ones are. 0 is as long as the low ones
in param release = 0.3 min 0.01 max 60 unit s scale log        # the longest they ring after the gate is closed
in param floor = 0 min 0 max 1                                 # how loud they stay while the gate is open, or while something comes in
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float loud[partials_most];                                 // how far each of them has come: from 1 to 0, or how loud it is
    int count, open, hit;
    float most;
sample:
    if ((gate > 0.5f) && !s.open) s.hit = 1;
    s.open = gate > 0.5f;
    if (in) {
      partials_copy(&s.made,in);
      for (int i=s.count; i<in->count; i++) s.loud[i] = 0.0f;
      s.count = in->count;
      if (s.hit) for (int i=0; i<in->count; i++) s.loud[i] = 1.0f;
      s.hit = 0;
      const float low = partials_log2(in->freq), each = -9.965784f * (float)in->frames / sr;         // 60 dB in the time it rings
      const float steep = 1.2f * high, slowest = (wired_gate && !s.open) ? 1.0f / release : 0.0f, stay = (s.open || !wired_gate) ? floor : 0.0f;
      s.most = 0.0f;
      for (int i=0; i<in->count; i++) {
        float up = partials_log2(in->hz[i]) - low;
        if (up < 0.0f) up = 0.0f;
        const float fast = fmaxf(partials_exp2(up * steep) / ring,slowest), keep = partials_exp2(each * fast);
        if (wired_gate) {
          s.loud[i] = stay + (s.loud[i] - stay) * keep;
          if (s.loud[i] < 1e-5f) s.loud[i] = 0.0f;
          s.made.level[i] *= s.loud[i];
        }
        else {                                                 // up at once, and down slowly
          const float now = in->level[i], before = s.loud[i] * keep;
          s.loud[i] = (fabsf(now) >= fabsf(before)) ? now : before;
          s.made.level[i] = s.loud[i] + floor * (now - s.loud[i]);
        }
        s.most = fmaxf(s.most,fabsf(s.made.level[i]));
      }
      out = partials_send(&s.made,&s.look);
    }
    if (wired_gate && (s.hit || (s.most > 0.0001f))) voice_busy = 1;
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
