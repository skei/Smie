# a compressor for each part of the sound, from low to high. drag the lines to the side. between them, drag up and down for how loud it can be before
# it is turned down: the dim box is how loud that part is now, and what hangs from the top is how much is taken away. the wheel makes a part louder
# or quieter. a double-click makes a new line, or takes one away. low parts are slower than high ones, so nothing has to be set up first

module band_compressor
group effects
uses gfx fft crossover
main down up time
values bands 1 = 0 min 0 max 8                       # how many there are. 0 is the three it begins with
values edges 7 = 0 min 0 max 1                       # where the lines are. 0 is 20 Hz, and 1 is 20000 Hz
values threshold 8 = -24 min -60 max 0               # in dB
values gain 8 = 0 min -24 max 24                     # in dB, afterwards
values off 8 = 0 min 0 max 2                         # 1 is mute, and 2 is solo
in signal left
in signal right = left
in param down = 0.6 min 0 max 1                      # how much of what is above the threshold is taken away. 1 is all of it
in param up = 0 min 0 max 1                          # makes what is below it louder, so small sounds come forward
in param time = 1 min 0.1 max 10 scale log           # how slow it is
in param automatic = 1 min 0 max 1 show off/on       # makes it about as loud as before
in param output = 0 min -24 max 24 unit dB
in param mix = 1 min 0 max 1 smooth 0.01
out signal left_out
out signal right_out
size 420 200
state:
    crossover split;
    crossover_past past;
    float less[8];                                   // what is taken away now, in dB. below 0 when it is made louder
    float loud[8];                                   // how loud it is, for the picture
    float volume[8];
    float want[8];
    float faster[8];
    float slower[8];
    float fall;
    float speed;
    int started;
init:
    crossover_start(&s.split,sr);
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
    s.fall = expf(-1.0f / (0.12f * sr));
block:
    const crossover_places p = crossover_get(edges,bands[0]);
    crossover_block(&s.split,edges,bands[0]);
    for (int i=0; i<p.count; i++) {
      const float middle = 0.5f * (p.edge[i] + p.edge[i + 1]), slow = time * powf(1000.0f,0.3f * (0.5f - middle));      // 1 at 630 Hz, and 3 to 4 times as slow at the bottom
      const float make_up = (automatic > 0.5f) ? -0.35f * down * threshold[i] : 0.0f;
      s.faster[i] = 1.0f - expf(-1.0f / (0.006f * slow * sr));
      s.slower[i] = 1.0f - expf(-1.0f / (0.1f * slow * sr));
      s.want[i] = crossover_is_on(off,p.count,i) ? powf(10.0f,(gain[i] + output + make_up) * 0.05f) : 0.0f;
      if (!s.started) s.volume[i] = s.want[i];
    }
    s.started = 1;
sample:
    float a[8], b[8];
    crossover_next(&s.split);
    crossover_run(&s.split,0,left,a);
    crossover_run(&s.split,1,right,b);
    for (int i=0; i<s.split.count; i++) {
      const float peak = fmaxf(fabsf(a[i]),fabsf(b[i]));
      s.loud[i] = (peak > s.loud[i]) ? peak : s.loud[i] * s.fall;
      const float over = 20.0f * log10f(s.loud[i] + 1e-6f) - threshold[i];
      float less = 0.0f;
      if (over > 3.0f) less = over * down;
      else if (over > -3.0f) less = (over + 3.0f) * (over + 3.0f) / 12.0f * down;               // the bend is soft
      if ((over < 0.0f) && (up > 0.0f)) {
        const float quiet = over + threshold[i];                                                // silence stays silent
        less += fmaxf(over,-30.0f) * up * 0.7f * gfx_limit((quiet + 75.0f) / 20.0f,0.0f,1.0f);
      }
      s.less[i] += ((less > s.less[i]) ? s.faster[i] : s.slower[i]) * (less - s.less[i]);
      s.volume[i] += s.speed * (s.want[i] - s.volume[i]);
      const float volume = s.volume[i] * expf(-0.11512925f * s.less[i]);
      a[i] *= volume * mix + 1.0f - mix;                                                        // the two are equally late, so they can be mixed
      b[i] *= volume * mix + 1.0f - mix;
    }
    left_out = crossover_sum(&s.split,0,a) * s.split.fade;
    right_out = crossover_sum(&s.split,1,b) * s.split.fade;
    crossover_add(&s.past,0.5f * (left + right),0.5f * (left_out + right_out));
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 12.0f;
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? crossover_at(edges,bands[0],mouse_x,mouse_y,6,6,w,h) : 0;
    const crossover_places p = crossover_get(edges,bands[0]);
    char text[32];
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    crossover_draw_sound(gfx,&s.past,sr,6,6,w,h);
    for (int i=0; i<p.count; i++) {
      const float x = 6.0f + w * p.edge[i] + 2.0f, wide = w * (p.edge[i + 1] - p.edge[i]) - 4.0f;
      const float top = crossover_y(20.0f * log10f(s.loud[i] + 1e-6f),-60,0,6,h), less = gfx_limit(s.less[i] / 60.0f,-1.0f,1.0f) * h;
      gfx_theme(gfx_bright,0.09f);
      gfx_rect(x,top,wide,6.0f + h - top);
      if (less > 0.5f) { gfx_theme(gfx_second,0.45f); gfx_rect(x,6,wide,less); }
      if (less < -0.5f) { gfx_theme(gfx_accent,0.45f); gfx_rect(x,top + less,wide,-less); }     // made louder: on top of the box
      if ((fabsf(gain[i]) > 0.05f) && (wide > 30.0f)) {
        snprintf(text,sizeof(text),"%+.1f",gain[i]);
        gfx_theme(gfx_bright,0.9f);
        gfx_text(x + wide * 0.5f,20,10,0,text);
      }
    }
    crossover_draw(gfx,edges,bands[0],threshold,-60,0,"dB",off,hot,6,6,w,h);
mouse:
    float count = bands[0];
    if (crossover_mouse(8,edges,&count,threshold,-60,0,-24,gain,24,off,mouse_keep,mouse_x,mouse_y,mouse_move_x,mouse_move_y,mouse_wheel,
                        mouse_begin,mouse_down,mouse_twice,mouse_shift,mouse_ctrl,6,6,gfx_w - 12.0f,gfx_h - 12.0f)) bands[0] = count;
