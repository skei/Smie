# colors that move with the sound. each pixel is calculated by the module itself, see gfx_pixels

module plasma
group look
uses gfx
in signal in
in param size = 1 min 0.2 max 5 scale log       # of the waves
in param speed = 1 min 0 max 5
in param color = 0 min 0 max 1                  # which colors there are
out signal out            # the same as in
size 200 120
state:
    float low;            // the deep part of the sound
    float loud;
    float punch;
    double time;
block:
    s.time += (double)speed * (1.0 + 3.0 * (double)s.loud) * (double)frames / (double)sr;
sample:
    s.low += (in - s.low) * 0.02f;
    s.loud += (fabsf(in) - s.loud) * 4.0f / sr;
    float hit = fabsf(s.low);
    s.punch += (hit > s.punch) ? (hit - s.punch) * 200.0f / sr : (hit - s.punch) * 6.0f / sr;
    out = in;
gfx:
    unsigned int pixels[80 * 48];
    float time = (float)fmod(s.time,10000.0), punch = gfx_limit(s.punch * 3.0f,0.0f,1.5f), loud = gfx_limit(s.loud * 4.0f,0.0f,1.0f);
    float shape = gfx_w / gfx_h;
    for (int y=0; y<48; y++) {
      for (int x=0; x<80; x++) {
        float a = ((float)x / 79.0f - 0.5f) * shape * 6.0f / size;
        float b = ((float)y / 47.0f - 0.5f) * 6.0f / size;
        float far = sqrtf(a * a + b * b);
        float wave = sinf(a + time * 0.7f) + sinf(b * 1.3f - time * 0.9f) + sinf((a + b) * 0.7f + time * 0.5f) + sinf(far * 2.0f - time * 2.0f) * (0.5f + punch * 2.0f);
        float light = 0.25f + 0.5f * loud + punch * 0.5f * expf(-far);
        pixels[y * 80 + x] = gfx_hue_pixel(color + wave * 0.09f,0.85f - 0.3f * punch,gfx_limit(light + wave * 0.08f,0.0f,1.0f));
      }
    }
    gfx_pixels(pixels,80,48,0,0,gfx_w,gfx_h,1);
