# dots in space that turn, and each of them is a tone: high up is a high tone, low down is a deep one, left is left and right is right, and the ones that
# are near are louder. with blip, they only sound when they pass in front of you. drag in the picture to turn it yourself

module turning_dots
group sources
uses tones gfx
main shape count speed blip
in param freq = 110 min 20 max 2000 unit Hz scale log       # the lowest tone
in param octaves = 4 min 0.5 max 8                          # from the lowest to the highest
in param tune = 4 min 0 max 6 show free/semitones/major/minor/pentatonic/whole/overtones      # which tones there are. free glides
in param shape = 0 min 0 max 5 show ball/cube/ring/spiral/wave/cloud
in param count = 24 min 1 max 64 show whole                 # how many dots
in param speed = 0.1 min -4 max 4 unit Hz                   # how many times it goes around in a second
in param turn = 0 min 0 max 1                               # added to it. 1 is all the way around
in param tilt = 0.08 min -0.5 max 0.5                       # leans it towards you. 0.25 is lying down
in param roll = 0 min -4 max 4 unit Hz                      # it goes around the other way too
in param blip = 0.5 min 0 max 1                             # 0: all of them sound, all the time. 1: only just when they are in front
in param size = 1 min 0 max 1                               # small: all of the tones are close to each other
in param wide = 0.8 min 0 max 1
in signal spin                                              # added to turn, for an lfo or something else
out signal left_out
out signal right_out
size 200 200
include:
    /* where a dot is, before it is turned. all of them are inside of a ball with radius 1 */
    static void turning_dots_place(int shape, int i, int count, float* x, float* y, float* z) {
      const float pi2 = 6.2831853f, part = ((float)i + 0.5f) / (float)count;
      *x = *y = *z = 0.0f;
      if (shape == 0) {                                     // as far from each other as they can be, on a ball
        const float a = pi2 * 0.618034f * (float)i;
        *y = 1.0f - 2.0f * part;
        const float r = sqrtf(1.0f - *y * *y);
        *x = r * cosf(a);
        *z = r * sinf(a);
      }
      else if (shape == 1) {                                // on the 12 edges of a cube
        const int edge = i % 12, more = count / 12 + ((i % 12) < (count % 12) ? 1 : 0);
        const float along = (more > 1) ? 1.1f * (((float)(i / 12) + 0.5f) / (float)more) - 0.55f : -0.55f;
        const float a = (edge & 1) ? 0.55f : -0.55f, b = (edge & 2) ? 0.55f : -0.55f;
        if (edge < 4) { *x = along; *y = a; *z = b; }
        else if (edge < 8) { *x = b; *y = along; *z = a; }
        else { *x = a; *y = b; *z = along; }
      }
      else if (shape == 2) { *x = cosf(pi2 * part); *y = 0.25f * sinf(pi2 * part); *z = 0.968f * sinf(pi2 * part); }
      else if (shape == 3) { *y = 1.8f * part - 0.9f; *x = 0.43f * cosf(pi2 * 3.0f * part); *z = 0.43f * sinf(pi2 * 3.0f * part); }
      else if (shape == 4) { *x = 0.85f * cosf(pi2 * part); *z = 0.85f * sinf(pi2 * part); *y = 0.5f * sinf(pi2 * 3.0f * part); }
      else {
        uint32_t n = (uint32_t)(i + 1) * 2654435761u;       // anywhere, but always the same places
        float at[3];
        for (int j=0; j<3; j++) { n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; at[j] = (float)(n >> 8) / 8388608.0f - 1.0f; }
        const float far = sqrtf(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]), less = (far > 1.0f) ? 1.0f / far : 1.0f;
        *x = at[0] * less; *y = at[1] * less; *z = at[2] * less;
      }
    }
    typedef struct { float a, b, c, d, e, f; } turning_dots_way;      // cosines and sines
    static turning_dots_way turning_dots_turn(float around, float tilt, float over) {
      const float pi2 = 6.2831853f;
      const turning_dots_way way = { cosf(pi2 * around), sinf(pi2 * around), cosf(pi2 * tilt), sinf(pi2 * tilt), cosf(pi2 * over), sinf(pi2 * over) };
      return way;
    }
    static void turning_dots_move(const turning_dots_way* way, float* x, float* y, float* z) {
      const float x1 = *x * way->e - *y * way->f, y1 = *x * way->f + *y * way->e;            // over
      const float x2 = x1 * way->a + *z * way->b, z2 = *z * way->a - x1 * way->b;              // around
      *x = x2;
      *y = y1 * way->c + z2 * way->d;                                                       // and towards you
      *z = z2 * way->c - y1 * way->d;
    }
    /* how loud it is. z: 1 is the nearest */
    static inline float turning_dots_loud(float z, float blip) {
      const float near = 0.5f + 0.5f * ((z > 1.0f) ? 1.0f : (z < -1.0f) ? -1.0f : z);
      return powf(near,0.4f + blip * blip * 40.0f);
    }
state:
    tones_bank bank;
    double around, over;
    float seen_around, seen_over;          // for the picture
    float gain;
    float steps[64];                       // the tone each of them has now
    int wait, started;
sample:
    s.around += (double)(speed / sr);
    s.over += (double)(roll / sr);
    s.around -= floor(s.around);
    s.over -= floor(s.over);
    if (s.wait <= 0) {
      const int frames = (int)(sr / 700.0f) + 1, kind = (int)(tune + 0.5f), many = (int)(count + 0.5f), steps = tones_steps(kind,octaves);
      s.wait = frames;
      const float around = (float)s.around + turn + fminf(fmaxf(spin,-1000.0f),1000.0f);
      const turning_dots_way way = turning_dots_turn(around,tilt,(float)s.over);
      s.seen_around = around - floorf(around);
      s.seen_over = (float)s.over;
      float power = 0.0f, hz[64], l[64], r[64];
      for (int i=0; i<many; i++) {
        float x, y, z;
        turning_dots_place((int)(shape + 0.5f),i,many,&x,&y,&z);
        turning_dots_move(&way,&x,&y,&z);
        const float up = fminf(fmaxf(0.5f + 0.5f * y * size,0.0f),1.0f);
        if (kind == 0) hz[i] = freq * exp2f(octaves * up);
        else {
          const float at = up * (float)(steps - 1);
          if (!s.started || (fabsf(at - s.steps[i]) > 0.7f)) s.steps[i] = floorf(at + 0.5f);      // it doesn't shake between two of them
          if (s.steps[i] > (float)(steps - 1)) s.steps[i] = (float)(steps - 1);
          hz[i] = tones_pitch(kind,(int)s.steps[i],steps,freq,octaves);
        }
        const float loud = turning_dots_loud(z,blip) / sqrtf(1.0f + hz[i] / 1500.0f), side = 0.785398f * (1.0f + fminf(fmaxf(x * wide,-1.0f),1.0f));
        l[i] = loud * cosf(side);
        r[i] = loud * sinf(side);
        if (hz[i] < 0.45f * sr) power += loud * loud;
      }
      const float gain = 0.35f / sqrtf(power * 0.5f + 0.6f);
      s.gain = s.started ? s.gain + 0.02f * (gain - s.gain) : gain;
      tones_begin(&s.bank);
      for (int i=0; i<64; i++) tones_set(&s.bank,i,(i < many) ? hz[i] : s.bank.hz[i],(i < many) ? l[i] * s.gain : 0.0f,(i < many) ? r[i] * s.gain : 0.0f,sr,frames);
      s.started = 1;
    }
    s.wait--;
    float l = 0.0f, r = 0.0f;
    tones_play(&s.bank,&l,&r);
    left_out = l;
    right_out = r;
gfx:
    const float w = gfx_w, h = gfx_h, large = 0.5f * fminf(w,h);
    const int many = (int)(count + 0.5f);
    const turning_dots_way way = turning_dots_turn(s.seen_around,tilt,s.seen_over);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,w,h);
    gfx_clip(0,0,w,h);
    float at[64][3];
    for (int i=0; i<many; i++) {
      turning_dots_place((int)(shape + 0.5f),i,many,&at[i][0],&at[i][1],&at[i][2]);
      turning_dots_move(&way,&at[i][0],&at[i][1],&at[i][2]);
    }
    for (int layer=0; layer<8; layer++) {                    // the ones that are far away first
      for (int i=0; i<many; i++) {
        const float z = at[i][2];
        const int in_layer = (int)gfx_limit((z + 1.0f) * 4.0f,0.0f,7.0f);
        if (in_layer != layer) continue;
        const float near = 1.0f / (1.0f - 0.35f * z), loud = turning_dots_loud(z,blip);      // things are larger when they are near
        const float x = w * 0.5f + at[i][0] * large * near * 0.8f, y = h * 0.5f - at[i][1] * large * near * 0.8f, dot = large * 0.04f * near;
        const float hue = 0.62f - 0.6f * gfx_limit(0.5f + 0.5f * at[i][1],0.0f,1.0f);
        if (loud > 0.02f) { gfx_hue(hue,0.8f,0.65f,0.28f * loud); gfx_disc(x,y,dot + large * 0.12f * loud); }
        gfx_hue(hue,0.7f,0.42f + 0.3f * loud,0.5f + 0.5f * gfx_limit(0.5f + 0.5f * z + loud,0.0f,1.0f));
        gfx_disc(x,y,dot * (1.0f + 0.8f * loud));
      }
    }
mouse:
    if (mouse_wheel != 0.0f) size = size + mouse_wheel * 0.05f;
    if (mouse_down) {
      float around = turn + mouse_move_x / gfx_w * 0.5f;
      turn = around - floorf(around);
      tilt = tilt + mouse_move_y / gfx_h * 0.5f;
    }
    if (mouse_twice) { turn = 0.0f; tilt = 0.08f; size = 1.0f; }
