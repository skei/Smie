# a meter with a needle, as on old mixers. it is as slow as they were, so it shows how loud something sounds, and not the peaks.
# the lamp is for those

module needle
group look
uses gfx
in signal in
in param zero = -14 min -30 max 0 unit dB       # what 0 on the scale means
out signal out            # the same as in
size 180 110
state:
    float power;
    float place;          // of the needle. 0 is silence, 1 is 0 dB
    float speed;
    float lamp;
    float gain;
init:
    s.gain = 1.0f;
block:
    s.gain = powf(10.0f,-zero / 20.0f);
sample:
    s.power += (in * in - s.power) * 30.0f / sr;
    float aim = sqrtf(s.power * 2.0f) * s.gain;
    if (aim > 1.6f) aim = 1.6f;
    s.speed += ((aim - s.place) * 220.0f - s.speed * 24.0f) / sr;         // a weight on a spring
    s.place += s.speed / sr;
    s.lamp *= 1.0f - 4.0f / sr;
    if (fabsf(in) > 0.98f) s.lamp = 1.0f;
    out = in;
gfx:
    const float marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    const char* const names[] = { "20", "10", "7", "5", "3", "2", "1", "0", "1", "2", "3" };
    float z = (gfx_w / 180.0f < gfx_h / 110.0f) ? gfx_w / 180.0f : gfx_h / 110.0f;
    float x = gfx_w * 0.5f, y = gfx_h * 0.5f + 62.0f * z, r = 88.0f * z;
    gfx_color(0.98f,0.93f,0.78f,1);                                       // the paper, with a lamp behind it
    gfx_color(0.80f,0.66f,0.42f,1);
    gfx_fade_round(x,gfx_h * 0.75f,10.0f * z,120.0f * z);
    gfx_box(0,0,gfx_w,gfx_h,6.0f * z);
    for (int i=0; i<11; i++) {
      float at = powf(10.0f,marks[i] / 20.0f) / 1.42f;
      float angle = -1.5707963f + (at - 0.5f) * 1.7f;
      float dx = cosf(angle), dy = sinf(angle);
      if (marks[i] > 0.0f) gfx_color(0.75f,0.10f,0.08f,1);
      else gfx_color(0.12f,0.10f,0.08f,1);
      gfx_width(1.2f * z);
      gfx_line(x + dx * r,y + dy * r,x + dx * (r + 7.0f * z),y + dy * (r + 7.0f * z));
      gfx_text(x + dx * (r + 13.0f * z),y + dy * (r + 13.0f * z) + 3.0f * z,9.0f * z,0,names[i]);
    }
    float red = -1.5707963f + (1.0f / 1.42f - 0.5f) * 1.7f;
    gfx_color(0.12f,0.10f,0.08f,1);
    gfx_arc(x,y,r,-1.5707963f - 0.80f,red);
    gfx_color(0.75f,0.10f,0.08f,1);
    gfx_width(3.0f * z);
    gfx_arc(x,y,r + 1.0f * z,red,-1.5707963f + 0.85f);
    gfx_color(0.12f,0.10f,0.08f,1);
    gfx_text(x,gfx_h * 0.5f + 16.0f * z,13.0f * z,0,"VU");
    float angle = -1.5707963f + (gfx_limit(s.place / 1.42f,-0.02f,1.03f) - 0.5f) * 1.7f;
    gfx_push();                                                           // the shadow, and then the needle
    gfx_clip(0,0,gfx_w,gfx_h);
    gfx_ends(1);
    gfx_width(1.6f * z);
    gfx_color(0,0,0,0.2f);
    gfx_line(x + 3.0f * z,y + 3.0f * z,x + 3.0f * z + cosf(angle) * (r + 3.0f * z),y + 3.0f * z + sinf(angle) * (r + 3.0f * z));
    gfx_color(0.1f,0.08f,0.07f,1);
    gfx_line(x,y,x + cosf(angle) * (r + 3.0f * z),y + sinf(angle) * (r + 3.0f * z));
    gfx_pop();
    gfx_color(0.95f,0.15f,0.08f,1);
    gfx_lamp(gfx_w - 14.0f * z,gfx_h - 14.0f * z,4.0f * z,s.lamp);
    gfx_push();                                                           // the glass
    gfx_clip(0,0,gfx_w,gfx_h * 0.45f);
    gfx_color(1,1,1,0.22f);
    gfx_color(1,1,1,0.03f);
    gfx_fade(0,0,0,gfx_h * 0.45f);
    gfx_oval(-gfx_w * 0.2f,-gfx_h * 0.5f,gfx_w * 1.4f,gfx_h * 0.9f);
    gfx_pop();
