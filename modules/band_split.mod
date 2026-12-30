# the sound in up to 4 parts, from low to high, each with an output of its own, to do something different with each. drag the lines in the picture, and drag
# up and down between them for the volume. a double-click makes a new line, or takes one away. added together again, they are as loud as before

module band_split
group filters
uses gfx fft crossover
values bands 1 = 0 min 0 max 4                       # how many there are. 0 is the three it begins with
values edges 7 = 0 min 0 max 1                       # where the lines are. 0 is 20 Hz, and 1 is 20000 Hz
values level 8 = 0 min -36 max 12                    # in dB. the lowest is silence
values off 8 = 0 min 0 max 2                         # 1 is mute, and 2 is solo
in signal left
in signal right = left
out signal left_1                                    # the lowest one
out signal right_1
out signal left_2
out signal right_2
out signal left_3
out signal right_3
out signal left_4                                    # silent when there are only three
out signal right_4
size 420 160
state:
    crossover split;
    crossover_past past;
    float now[4];
    float want[4];
    float speed;
    int started;
init:
    crossover_start(&s.split,sr);
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
block:
    crossover_block(&s.split,edges,fminf(bands[0],4.0f));
    for (int i=0; i<4; i++) {
      s.want[i] = (crossover_is_on(off,s.split.want_count,i) && (level[i] > -35.9f)) ? powf(10.0f,level[i] * 0.05f) : 0.0f;
      if (!s.started) s.now[i] = s.want[i];
    }
    s.started = 1;
sample:
    float a[8] = { 0 }, b[8] = { 0 };
    crossover_next(&s.split);
    crossover_run(&s.split,0,left,a);
    crossover_run(&s.split,1,right,b);
    crossover_align(&s.split,0,a);
    crossover_align(&s.split,1,b);
    for (int i=0; i<4; i++) {
      s.now[i] += s.speed * (s.want[i] - s.now[i]);
      a[i] *= s.now[i] * s.split.fade;
      b[i] *= s.now[i] * s.split.fade;
    }
    left_1 = a[0]; right_1 = b[0];
    left_2 = a[1]; right_2 = b[1];
    left_3 = a[2]; right_3 = b[2];
    left_4 = a[3]; right_4 = b[3];
    crossover_add(&s.past,0.5f * (left + right),0.5f * (a[0] + a[1] + a[2] + a[3] + b[0] + b[1] + b[2] + b[3]));
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 12.0f;
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? crossover_at(edges,bands[0],mouse_x,mouse_y,6,6,w,h) : 0;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    crossover_draw_sound(gfx,&s.past,sr,6,6,w,h);
    crossover_draw(gfx,edges,bands[0],level,-36,12,"dB",off,hot,6,6,w,h);
mouse:
    float count = bands[0];
    if (crossover_mouse(4,edges,&count,level,-36,12,0,0,0,off,mouse_keep,mouse_x,mouse_y,mouse_move_x,mouse_move_y,mouse_wheel,
                        mouse_begin,mouse_down,mouse_twice,mouse_shift,mouse_ctrl,6,6,gfx_w - 12.0f,gfx_h - 12.0f)) bands[0] = count;
