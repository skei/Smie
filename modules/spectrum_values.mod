# how loud each part of a sound is, as a row of values. as the ear hears it they go from the low to the high. for the overtones of a tone, the first one is
# how loud it is at freq, the second at twice as much, and so on. connect that to overtones, with the same freq, and what comes in decides how the tone sounds

module spectrum_values
group values
uses gfx
main freq fall gain
in spectrum in
in param freq = 110 min 20 max 10000 unit Hz scale log
in param places = 0 min 0 max 1 show ear/overtones
in param parts = 32 min 1 max 64 face number show whole
in param gain = 0 min -40 max 40 unit dB
in param tilt = 3 min -12 max 12 unit dB                    # how much louder each octave is. most sounds are softer at the top
in param fall = 60 min 0 max 5000 unit ms                   # how slowly they sink
out values out like bars
size 260 110
state:
    float heard[fft_most / 2 + 1];                          // how loud each frequency is
    float list[64], room[2 * 64];
    int size;                                               // of the spectrum
    values_maker maker;
    values_look look;
sample:
    if (in) {
      s.size = in->size;
      for (int i=0; i<=in->size/2; i++) s.heard[i] = 2.0f * sqrtf(in->re[i] * in->re[i] + in->im[i] * in->im[i]) / (float)in->size;
    }
    out = values_end(&s.maker,s.room,sr);
    values_see(&s.look,out);
block:
    const int count = (int)(parts + 0.5f);
    const float slow = expf(-1000.0f * (float)frames / (fmaxf(fall,0.01f) * 0.4f * sr)), loud = powf(10.0f,gain / 20.0f) * 2.5f;
    for (int i=0; i<count; i++) {
      float x = 0.0f;
      if (s.size > 0) {
        const float each = sr / (float)s.size, part = 1.0f / (float)count;
        const float middle = (places > 0.5f) ? freq * (float)(i + 1) : 40.0f * powf(400.0f,((float)i + 0.5f) * part);
        const float low = (places > 0.5f) ? middle - 0.5f * freq : 40.0f * powf(400.0f,(float)i * part), high = (places > 0.5f) ? middle + 0.5f * freq : 40.0f * powf(400.0f,(float)(i + 1) * part);
        int first = (int)ceilf(low / each), last = (int)floorf(high / each);
        if (last < first) first = last = (int)(middle / each + 0.5f);
        if (last > s.size / 2) last = s.size / 2;
        float sum = 0.0f;
        for (int j=first; j<=last; j++) sum += s.heard[j] * s.heard[j];
        x = sqrtf(sum) * loud * powf(10.0f,tilt * log2f(middle / 200.0f) / 20.0f);
        x = values_limit(sqrtf(x));                         // softer ones are seen better so, and overtones wants them like that
      }
      s.list[i] = fmaxf(x,s.list[i] * slow);
    }
    values_give(&s.maker,s.room,s.list,1,count);
gfx:
    values_show(gfx,&s.look,0,0,gfx_w,gfx_h);
