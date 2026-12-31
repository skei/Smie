# a filter for partials. as steep as you like, and as it only turns each sine up or down, it never rings or gets loud by itself. follow moves it with the keys

module partials_filter
group partials
icon m 3 6 12 6 b 12 6 15 6 16 12 17 20 m 4 20 4 10 m 8 20 8 10 m 12 20 12 10
uses gfx
main freq slope peak
in partials in
in param type = 0 min 0 max 3 show low/high/band/notch         # what is let through. band is only what is near, and notch is all the rest
in param freq = 1000 min 20 max 20000 unit Hz scale log
in signal move                                                 # added to freq, in octaves. for an envelope or an lfo
in param slope = 24 min 3 max 96 unit dB                       # how much softer it is, one octave further out
in param width = 1 min 0.05 max 8 unit oct                     # of band and notch
in param peak = 0 min 0 max 30 unit dB                         # how much louder the ones right at freq are
in param follow = 0 min 0 max 1                                # 1 follows the keys, and then freq is where it is for the c in the middle
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
sample:
    if (in) {
      partials_copy(&s.made,in);
      const int what = (int)(type + 0.5f);
      const float middle = partials_log2(freq) + move + follow * partials_log2(in->freq / 261.6256f);
      const float steep = slope / 3.0103f, up = peak * 0.16609640f, half = 0.5f * width;
      for (int i=0; i<in->count; i++) {
        const float x = partials_log2(in->hz[i]) - middle;     // octaves from freq
        const float out_there = (what == 0) ? x : (what == 1) ? -x : fabsf(x) - half;
        float gain = 1.0f / sqrtf(1.0f + partials_exp2(out_there * steep));
        if (what == 3) gain = 1.0f - gain;
        if (peak > 0.0f) {
          const float near = (what < 2) ? x : fabsf(x) - half;
          gain *= partials_exp2(up / (1.0f + 40.0f * near * near));
        }
        s.made.level[i] *= gain;
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
