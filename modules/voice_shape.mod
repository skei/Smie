# makes a tone talk or sing, without being late: the tone gets the shape of the mouth in the speech, and keeps its own pitch. like
# vocoder, but it hears what a throat does, and makes a hiss for the s and t. turn on hold, and the mouth stays as it is.
# the best tones have many overtones, like saws

module voice_shape
group effects
uses fft lpc gfx
tail (hold >= 0.5f) ? 1e9f : 0.1f
main size hiss
in signal tone
in signal speech
in param detail = 0.6 min 0 max 1                           # less is softer, more is easier to understand
in param size = 0 min -12 max 12 unit st                    # up is a smaller head, down is a larger one
in param hiss = 0.5 min 0 max 1                             # noise in the s and t, where the tone has too little
in param hold = 0 min 0 max 1 face switch
in param gain = 0 min -24 max 24 unit dB smooth 0.02
out signal out
size 200 70
state:
    lpc_sound voice, tone;
    lpc_shape shape, flat;
    lpc_filter take, give;
    float noise;
    float noise_want;
    uint32_t random;
init:
    lpc_start(&s.voice,sr);
    lpc_start(&s.tone,sr);
    s.random = 1u;
sample:
    if (lpc_hear(&s.voice,speech) && (hold < 0.5f)) {
      lpc_find(&s.voice,&s.shape,lpc_count(detail,sr),90.0f,powf(2.0f,size / 12.0f));
      s.noise_want = hiss * gfx_ease(s.voice.high * 2.0f - 0.3f);
    }
    if (lpc_hear(&s.tone,tone)) lpc_find(&s.tone,&s.flat,lpc_count(0.2f,sr),250.0f,1.0f);
    lpc_move(&s.shape);
    lpc_move(&s.flat);
    s.noise += (s.noise_want - s.noise) * fminf(200.0f / sr,1.0f);
    s.random = s.random * 1664525u + 1013904223u;
    const float x = lpc_take(&s.take,&s.flat,tone) / (s.flat.loud + 0.0003f);                // as loud as 1, all of it. but silence stays silence
    const float hiss_now = ((float)(s.random >> 8) / 8388608.0f - 1.0f) * 1.7f * fminf(s.flat.level * 100.0f,1.0f);
    float y = lpc_give(&s.give,&s.shape,(x + (hiss_now - x) * s.noise) * s.shape.loud);
    const float most = 4.0f * s.shape.level + 1e-6f, over = fabsf(y) / most - 1.0f;           // a drum changes too fast for this, and then it could bang
    if (over > 0.0f) y = copysignf(most * (1.0f + 0.25f * tanhf(4.0f * over)),y);
    out = y * powf(10.0f,gain / 20.0f);
gfx:
    float a[lpc_most + 1];
    float list[121];
    lpc_list(&s.shape,a);
    for (int i=0; i<=120; i++) {
      const float hz = 80.0f * powf(150.0f,(float)i / 120.0f);                  // to 12 kHz
      const float loud = (hz < 0.49f * sr) ? lpc_look(&s.shape,a,hz,sr) : 0.0f;
      list[i] = gfx_part(20.0f * log10f(loud + 1e-6f) + 6.0f * log2f(hz / 1000.0f),-75.0f,0.0f);      // high ones are weaker, so they are lifted a little
    }
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_theme(gfx_accent,0.25f);
    gfx_wave_fill(list,121,0,0,gfx_w,gfx_h,0,1);
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.5f);
    gfx_wave(list,121,0,0,gfx_w,gfx_h,0,1);
