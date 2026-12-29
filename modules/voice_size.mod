# makes the head of a singer smaller or larger, and the pitch stays: a child, a giant, or something between. whisper takes away the
# voice, and leaves the breath and the words. nothing is late, so you can hear yourself. after pitch_shift, it puts the mouth back

module voice_size
group effects
uses fft lpc gfx
tail 0.1
main size whisper
in signal in
in param size = 0 min -12 max 12 unit st                    # up is a smaller head, down is a larger one
in param whisper = 0 min 0 max 1 smooth 0.02
in param detail = 0.6 min 0 max 1
out signal out
size 200 70
state:
    lpc_sound voice;
    lpc_shape was, shape;
    lpc_filter take, give;
    uint32_t random;
init:
    lpc_start(&s.voice,sr);
    s.random = 1u;
sample:
    if (lpc_hear(&s.voice,in)) {
      const int count = lpc_count(detail,sr);
      lpc_find(&s.voice,&s.was,count,90.0f,1.0f);
      lpc_find(&s.voice,&s.shape,count,90.0f,powf(2.0f,size / 12.0f));
    }
    lpc_move(&s.was);
    lpc_move(&s.shape);
    s.random = s.random * 1664525u + 1013904223u;
    float x = lpc_take(&s.take,&s.was,in);
    x += (((float)(s.random >> 8) / 8388608.0f - 1.0f) * 1.7f * s.was.loud - x) * whisper;
    out = lpc_give(&s.give,&s.shape,x * (s.shape.loud + 1e-9f) / (s.was.loud + 1e-9f));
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
