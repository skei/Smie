# a room with walls that can move, and so can the sound in it. each echo is as late as the way it goes, so when a wall comes closer,
# the echo from it gets higher, like a car on its way to you. wire an lfo to move, x or y. put it after voices, so there is only one

module room
group effects
main depth bounce mix
size 160 90
tail (mix > 0.0f) ? 0.5f + 0.06f / (-logf(fmaxf(bounce,0.01f)) * (1.0f / width + 1.0f / depth + 1.0f / height)) : 0.0f
in signal left                                              # left and right come from the same place
in signal right = left
in signal move                                              # all the walls. 1 = twice as large, -1 = half
in param width = 7 min 1 max 40 unit m scale log
in param depth = 11 min 1 max 40 unit m scale log
in param height = 4 min 1 max 40 unit m scale log
in param x = 0.3                                            # where the sound is, from left to right. you are in the middle
in param y = 0.75                                           # from behind you to in front of you
in param bounce = 0.92 min 0 max 0.99                       # how much of the sound comes back from a wall
in param damping = 0.3                                      # how much the walls take of the high part
in param slow = 0.1 min 0.005 max 5 unit s scale log        # how heavy the walls are. low is wild
in param mix = 1 smooth 0.02                                # with 1, also the sound itself comes from its place in the room
out signal left_out
out signal right_out
include:
// the echoes are the same sound from other rooms behind the walls, as in mirrors. the 26 closest are calculated one by one, for each ear.
// all the later ones are eight delays that go round, as long as different ways through the room

enum { room_images = 27, room_every = 16, room_in = 131072, room_loop = 65536 };

static float room_read(const float* buffer, uint32_t mask, uint32_t pos, float samples) {
  uint32_t whole = (uint32_t)samples;
  float x = samples - (float)whole;
  float a = buffer[(pos - whole + 1u) & mask], b = buffer[(pos - whole) & mask];
  float c = buffer[(pos - whole - 1u) & mask], d = buffer[(pos - whole - 2u) & mask];
  return b + 0.5f * x * (c - a + x * (2.0f * a - 5.0f * b + 4.0f * c - d + x * (3.0f * (b - c) + d - a)));
}
state:
    float in[room_in];
    float loop[8][room_loop];
    float first[5], now[5];                                 // width, depth, height, x, y, on their way
    float late[2][room_images], late_step[2][room_images];  // in samples
    float gain[2][room_images], gain_step[2][room_images];
    float loop_late[8], loop_step[8], loop_gain[8];
    float low[8];
    float dull[2][3];
    float damp;
    int wait, started;
    uint32_t pos;
sample:
    if (s.wait <= 0) {
      const float speed = 343.0f, larger = powf(2.0f,(move < -3.0f) ? -3.0f : (move > 3.0f) ? 3.0f : move);
      float want[5] = { width * larger, depth * larger, height * larger, x, y };
      float amount = 1.0f - expf(-(float)room_every / (fmaxf(slow,0.001f) * 0.5f * sr));
      for (int i=0; i<5; i++) {
        want[i] = fmaxf((i < 3) ? 0.5f : 0.02f,fminf((i < 3) ? 40.0f : 0.98f,want[i]));
        if (!s.started) s.first[i] = s.now[i] = want[i];
        s.first[i] += amount * (want[i] - s.first[i]);
        s.now[i] += amount * (s.first[i] - s.now[i]);
      }
      const float w = s.now[0], d = s.now[1], h = s.now[2];
      const float per_meter = ((sr < 192000.0f) ? sr : 192000.0f) / speed, most = (float)(room_in - 8);
      const float near = 0.35f * sqrtf(w * d);              // from here, the sound is as loud as it came in
      const float part = 1.0f / (float)room_every;
      int number = 0;
      for (int i=-1; i<=1; i++) for (int j=-1; j<=1; j++) for (int k=-1; k<=1; k++) {
        float from_x = (i == 0) ? s.now[3] * w : (i < 0) ? -s.now[3] * w : (2.0f - s.now[3]) * w;
        float from_y = (j == 0) ? s.now[4] * d : (j < 0) ? -s.now[4] * d : (2.0f - s.now[4]) * d;
        float from_z = (k == 0) ? 0.45f * h : (k < 0) ? -0.45f * h : 1.55f * h;
        for (int ear=0; ear<2; ear++) {
          float a = from_x - 0.5f * w + (ear ? -0.09f : 0.09f), b = from_y - 0.45f * d, c = from_z - 0.4f * h;
          float away = sqrtf(a * a + b * b + c * c) + 0.05f;
          float side = (ear ? a : -a) / away;
          float late = fminf(away * per_meter + 2.0f,most);
          float gain = near / fmaxf(away,0.3f * near) * sqrtf(1.0f + 0.7f * side);
          if (!s.started) { s.late[ear][number] = late; s.gain[ear][number] = gain; }
          s.late_step[ear][number] = (late - s.late[ear][number]) * part;
          s.gain_step[ear][number] = (gain - s.gain[ear][number]) * part;
        }
        number++;
      }
      const float ways[8] = { w, d * 1.07f, h * 1.71f, (w + d) * 0.57f, sqrtf(w * w + d * d), sqrtf(w * w + h * h) * 0.93f, sqrtf(d * d + h * h) * 1.05f, sqrtf(w * w + d * d + h * h) };
      const float between = 2.0f * w * d * h / (w * d + w * h + d * h);       // how far it goes from wall to wall, as a mean
      for (int i=0; i<8; i++) {
        float way = 1.5f * ways[i];
        float late = fminf(way * per_meter + 2.0f,(float)(room_loop - 8));
        if (!s.started) s.loop_late[i] = late;
        s.loop_step[i] = (late - s.loop_late[i]) * part;
        s.loop_gain[i] = 0.35355339f * powf(fmaxf(0.001f,fminf(0.99f,bounce)),fmaxf(way / between,0.2f));
      }
      s.damp = expf(-6.2831853f * 18000.0f * powf(0.05f,damping) / sr);
      s.started = 1;
      s.wait = room_every;
    }
    s.wait--;
    const float back = fmaxf(0.0f,fminf(0.99f,bounce));
    s.in[s.pos & (room_in - 1)] = 0.5f * (left + right) + 1e-15f;             // never quite 0, because very small numbers are slow
    float out[2];
    for (int ear=0; ear<2; ear++) {
      float sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };            // after 0, 1, 2 and 3 walls
      for (int i=0; i<room_images; i++) {
        int walls = (i / 9 != 1) + ((i / 3) % 3 != 1) + (i % 3 != 1);
        s.late[ear][i] += s.late_step[ear][i];
        s.gain[ear][i] += s.gain_step[ear][i];
        sum[walls] += s.gain[ear][i] * room_read(s.in,room_in - 1,s.pos,s.late[ear][i]);
      }
      float a = 0.0f;
      for (int i=2; i>=0; i--) {                            // each wall takes some
        a = (a + sum[i + 1]) * back;
        s.dull[ear][i] = a + s.damp * (s.dull[ear][i] - a);
        a = s.dull[ear][i];
      }
      out[ear] = sum[0] + a;
    }
    float y8[8];
    for (int i=0; i<8; i++) {
      s.loop_late[i] += s.loop_step[i];
      float a = room_read(s.loop[i],room_loop - 1,s.pos,s.loop_late[i]);
      s.low[i] = a + s.damp * (s.low[i] - a);
      y8[i] = s.low[i];
    }
    out[0] += 0.5f * back * (y8[0] + y8[2] - y8[4] + y8[6]);
    out[1] += 0.5f * back * (y8[1] - y8[3] + y8[5] + y8[7]);
    for (int i=0; i<8; i++) y8[i] *= s.loop_gain[i];
    for (int step=1; step<8; step*=2) {                     // all into all, with the same energy
      for (int i=0; i<8; i++) if (!(i & step)) {
        float p = y8[i], q = y8[i + step];
        y8[i] = p + q;
        y8[i + step] = p - q;
      }
    }
    float into = s.in[s.pos & (room_in - 1)];
    for (int i=0; i<8; i++) s.loop[i][s.pos & (room_loop - 1)] = y8[i] + ((i & 2) ? -into : into);
    s.pos += 1u;
    left_out = left + mix * (out[0] - left);
    right_out = right + mix * (out[1] - right);
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    if (s.started) {                                        // from above
      float scale = 0.92f * fminf(gfx_w / fmaxf(s.now[0],1.0f),gfx_h / fmaxf(s.now[1],1.0f));
      float fits = 0.6f * fminf(gfx_w / width,gfx_h / depth);
      if (fits < scale) scale = fits;
      float w = s.now[0] * scale, d = s.now[1] * scale, a = 0.5f * (gfx_w - w), b = 0.5f * (gfx_h - d);
      gfx_theme(gfx_accent,1.0f);
      gfx_width(2.0f);
      gfx_line(a,b,a + w,b);
      gfx_line(a + w,b,a + w,b + d);
      gfx_line(a + w,b + d,a,b + d);
      gfx_line(a,b + d,a,b);
      gfx_circle(a + s.now[3] * w,b + (1.0f - s.now[4]) * d,3.0f);
      gfx_theme(gfx_bright,1.0f);
      gfx_circle(a + 0.5f * w,b + 0.55f * d,2.5f);
    }
