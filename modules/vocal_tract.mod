# a throat, a mouth and a nose, as a row of short pipes. drag in the picture: the tongue, the lips to the right, and the nose at the top.
# connect vocal_cords to in, or anything else, and it talks. vowel_shape makes a, e, i, o and u

module vocal_tract
group physical
main tongue height lips
uses pipe
tail 0.3
in signal in
in signal air                                               # more air, for s and sh when the tongue almost closes the mouth
in param tongue = 0.4                                       # where it is highest. 0 is in the throat, and 1 behind the teeth
in param height = 0.3                                       # 1 closes the mouth
in param lips = 0.7                                         # 0 is closed, as in m
in param nose = 0                                           # how much goes through the nose
in param size = 1 min 0.3 max 3 scale log                   # 1 is 17.5 cm. children are smaller, and giants larger
in param noise = 0.3                                        # where it is narrow
out signal out
size 240 130
include:
enum { tract_parts = 44, tract_nose = 28, tract_door = 20 };                    /* the nose begins between two parts */

/* how wide it is in each part, in cm. the first are the throat, and the last are the lips */

static inline float tract_width(int i, float tongue, float height, float lips) {
  const float x = (float)i;
  if (i < 6) return 0.7f + 0.05f * x;
  float away = (x - 11.0f - 23.0f * tongue) / 22.0f;
  float up = (fabsf(away) < 1.0f) ? cosf(3.14159265f * away) : -1.0f;           /* it isn't larger when it moves, so it is lower beside */
  if (up < 0.0f) up *= 0.6f;
  float ends = fminf((x - 5.0f) * 0.25f,1.0f) * fminf(fmaxf((41.0f - x) / 3.0f,0.0f),1.0f);
  float width = fmaxf(1.6f - 1.6f * height * up * ends,0.02f);
  if (i > 38) {
    float part = fminf((x - 38.0f) * 0.5f,1.0f);
    width += part * (fmaxf(1.9f * lips,0.02f) - width);
  }
  return width;
}

static inline float tract_nose_width(int i) { return (i < 8) ? 0.6f + 0.15f * (float)i : 1.7f - 0.045f * (float)(i - 8); }

typedef struct {
  float right[tract_parts], left[tract_parts];              /* the sound that goes each way */
  float bend[tract_parts], want[tract_parts];               /* how much turns back before each part, now and soon */
  float nose_right[tract_nose], nose_left[tract_nose], nose_bend[tract_nose];
  float door[4], door_want[4];
  float lip, lip_want, lip_low, nose_low;
} tract_sound;

__attribute__((optimize("O3"))) static float tract_step(tract_sound* t, float in, float hiss, int place, float speed) {
  float a[tract_parts], b[tract_parts];
  const float keep = 0.9985f;
  int i;
  for (i=1; i<tract_parts; i++) {
    t->bend[i] += speed * (t->want[i] - t->bend[i]);
    float back = t->bend[i] * (t->right[i - 1] - t->left[i]);
    a[i] = keep * (t->right[i - 1] + back);
    b[i - 1] = keep * (t->left[i] + back);
  }
  for (i=0; i<4; i++) t->door[i] += speed * (t->door_want[i] - t->door[i]);
  float all = t->door[0] * t->right[tract_door - 1] + t->door[1] * t->left[tract_door] + t->door[2] * t->nose_left[0];
  a[tract_door] = keep * (all - t->left[tract_door]);
  b[tract_door - 1] = keep * (all - t->right[tract_door - 1]);
  float into = keep * t->door[3] * (all - t->nose_left[0]);
  a[0] = fminf(fmaxf(in + 0.9f * t->left[0],-8.0f),8.0f);
  a[place] += hiss;
  float end = t->right[tract_parts - 1];
  t->lip += speed * (t->lip_want - t->lip);
  b[tract_parts - 1] = -0.9f * pipe_low(&t->lip_low,end,0.2f);
  float out = end * t->lip;
  end = t->nose_right[tract_nose - 1];
  float turned = -0.9f * pipe_low(&t->nose_low,end,0.3f);
  out += 0.7f * end;
  float c[tract_nose], d[tract_nose];
  for (i=1; i<tract_nose; i++) {
    float back = t->nose_bend[i] * (t->nose_right[i - 1] - t->nose_left[i]);
    c[i] = 0.995f * (t->nose_right[i - 1] + back);
    d[i - 1] = 0.995f * (t->nose_left[i] + back);
  }
  c[0] = into;
  d[tract_nose - 1] = turned;
  memcpy(t->right,a,sizeof(a));
  memcpy(t->left,b,sizeof(b));
  memcpy(t->nose_right,c,sizeof(c));
  memcpy(t->nose_left,d,sizeof(d));
  return out;
}
state:
    tract_sound tract;
    int started;
    int place;       // the narrowest one
    float hiss;      // how much noise there is
    float loud;
    float time;
    float speed;
    float last_in;
    float out0, out1;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
    for (int i=1; i<tract_nose; i++) {
      float one = tract_nose_width(i - 1), two = tract_nose_width(i);
      s.tract.nose_bend[i] = (one * one - two * two) / (one * one + two * two);
    }
block:
    float area[tract_parts];
    float least = 9.0f;
    for (int i=0; i<tract_parts; i++) {
      float width = tract_width(i,fminf(fmaxf(tongue,0.0f),1.0f),fminf(fmaxf(height,0.0f),1.0f),fminf(fmaxf(lips,0.0f),1.0f));
      area[i] = width * width;
      if ((i > 8) && (i < 42) && (width < least)) { least = width; s.place = i; }
      if (i > 0) s.tract.want[i] = (area[i - 1] - area[i]) / (area[i - 1] + area[i]);
      if (i == tract_parts - 1) s.tract.lip_want = fminf((width - 0.02f) * 0.8f,1.0f);
    }
    float open = 0.6f * fminf(fmaxf(nose,0.0f),1.0f);
    float all = 2.0f / (area[tract_door - 1] + area[tract_door] + open * open);
    s.tract.door_want[0] = all * area[tract_door - 1];
    s.tract.door_want[1] = all * area[tract_door];
    s.tract.door_want[2] = all * open * open;
    s.tract.door_want[3] = 2.0f * open * open / (open * open + 0.36f);         // narrow, and then the nose
    s.hiss = noise * fminf(fmaxf((0.5f - least) * 3.0f,0.0f),1.0f) * fminf(fmaxf((least - 0.02f) * 20.0f,0.0f),1.0f);     // nothing comes out if it is closed
    s.speed = 88000.0f / (fminf(fmaxf(size,0.3f),3.0f) * sr);          // the parts are always 4 mm at size 1, so this is how many steps they need
    if (!s.started) {
      for (int i=0; i<tract_parts; i++) s.tract.bend[i] = s.tract.want[i];
      for (int i=0; i<4; i++) s.tract.door[i] = s.tract.door_want[i];
      s.tract.lip = s.tract.lip_want;
      s.started = 1;
    }
sample:
    float x = fminf(fmaxf(in,-4.0f),4.0f);
    s.loud += (fminf(fabsf(x) + fabsf(air),1.0f) - s.loud) * fminf(150.0f / sr,1.0f);
    s.time += s.speed;
    while (s.time >= 1.0f) {
      s.time -= 1.0f;
      float part = fminf(s.time / s.speed,1.0f);
      s.out1 = s.out0;
      s.out0 = tract_step(&s.tract,x + part * (s.last_in - x),s.hiss * s.loud * pipe_noise(&s.seed),s.place,0.003f);
    }
    s.last_in = x;
    out = 1.5f * (s.out1 + s.time * (s.out0 - s.out1));
gfx:
    const float w = gfx_w / (float)(tract_parts - 1);
    const float high = gfx_h * 0.3f;                        // the roof of the mouth. the nose is above
    const float cm = gfx_h * 0.24f;
    int i;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    gfx_begin();                                            // the nose, and the door to it
    for (i=0; i<tract_nose; i++) gfx_to(w * (float)(tract_door + i * 22 / (tract_nose - 1)),high * (0.5f - 0.13f * tract_nose_width(i)));
    for (i=tract_nose-1; i>=0; i--) gfx_to(w * (float)(tract_door + i * 22 / (tract_nose - 1)),high * (0.5f + 0.13f * tract_nose_width(i)));
    gfx_theme(gfx_second,0.12f + 0.4f * nose);
    gfx_fill();
    gfx_theme(gfx_second,0.4f + 0.6f * nose);
    gfx_width(1.0f + 5.0f * nose);
    if (nose > 0.01f) gfx_line(w * (float)tract_door,high,w * (float)tract_door,high * 0.6f);
    gfx_begin();                                            // the tongue
    gfx_move(0,gfx_h);
    for (i=0; i<tract_parts; i++) gfx_to(w * (float)i,high + cm * tract_width(i,tongue,height,lips));
    gfx_to(gfx_w,gfx_h);
    gfx_theme(gfx_accent,0.35f);
    gfx_fill();
    gfx_begin();
    for (i=0; i<tract_parts; i++) gfx_to(w * (float)i,high + cm * tract_width(i,tongue,height,lips));
    gfx_theme(gfx_accent,1.0f);
    gfx_width(2);
    gfx_stroke();
    gfx_theme(gfx_dim,1.0f);
    gfx_line(0,high,gfx_w,high);
    gfx_begin();                                            // the sound in it
    for (i=0; i<tract_parts; i++) {
      float half = 0.5f * cm * tract_width(i,tongue,height,lips);
      float now = 0.5f * (s.tract.right[i] + s.tract.left[i]);
      gfx_to(w * (float)i,high + half - half * now / (0.3f + fabsf(now)));
    }
    gfx_theme(gfx_bright,0.6f);
    gfx_width(1);
    gfx_stroke();
    gfx_theme(gfx_accent,1.0f);                             // what can be dragged
    gfx_disc(w * (11.0f + 23.0f * tongue),high + cm * tract_width((int)(11.5f + 23.0f * tongue),tongue,height,lips),4);
    gfx_disc(gfx_w - 5.0f,high + cm * 1.9f * lips,4);
    gfx_theme(gfx_second,1.0f);
    gfx_disc(w * (float)tract_door,high * (0.85f - 0.7f * nose),4);
mouse:
    const float high = gfx_h * 0.3f;
    const float cm = gfx_h * 0.24f;
    const float down = (mouse_y - high) / cm;               // cm below the roof
    if (mouse_down) {
      if (mouse_start_x > gfx_w * 0.88f) lips = fminf(fmaxf(down / 1.9f,0.0f),1.0f);
      else if (mouse_start_y < high) nose = fminf(fmaxf((0.85f - mouse_y / high) / 0.7f,0.0f),1.0f);
      else {
        tongue = fminf(fmaxf((mouse_x / gfx_w * (float)(tract_parts - 1) - 11.0f) / 23.0f,0.0f),1.0f);
        height = fminf(fmaxf(1.0f - down / 1.6f,0.0f),1.0f);
      }
    }
