# the sound in 1 to 8 parts, from low to high, with a volume for each. drag a line to the side, and drag anywhere between two lines to make that part
# louder or quieter. a double-click in an empty place makes a new line, and on a line it takes it away. M is mute, and S is solo

module band_levels
group filters
uses gfx fft crossover
values bands 1 = 0 min 0 max 8                       # how many there are. 0 is the three it begins with
values edges 7 = 0 min 0 max 1                       # where the lines are. 0 is 20 Hz, and 1 is 20000 Hz
values level 8 = 0 min -36 max 12                    # in dB. the lowest is silence
values off 8 = 0 min 0 max 2                         # 1 is mute, and 2 is solo
in signal left
in signal right = left
in param amount = 1 min 0 max 2                      # how much of all the levels: 0 is as it came in, and 2 is twice as much
out signal left_out
out signal right_out
size 420 200
state:
    crossover split;
    crossover_past past;
    float now[8];
    float want[8];
    float speed;
    int started;
init:
    crossover_start(&s.split,sr);
    s.speed = 1.0f - expf(-1.0f / (0.01f * sr));
block:
    crossover_block(&s.split,edges,bands[0]);
    for (int i=0; i<8; i++) {
      const float db = level[i] * amount;
      s.want[i] = (crossover_is_on(off,s.split.want_count,i) && ((level[i] > -35.9f) || (amount < 0.01f))) ? powf(10.0f,db * 0.05f) : 0.0f;
      if (!s.started) s.now[i] = s.want[i];
    }
    s.started = 1;
sample:
    float a[8], b[8];
    crossover_next(&s.split);
    crossover_run(&s.split,0,left,a);
    crossover_run(&s.split,1,right,b);
    for (int i=0; i<s.split.count; i++) {
      s.now[i] += s.speed * (s.want[i] - s.now[i]);
      a[i] *= s.now[i];
      b[i] *= s.now[i];
    }
    left_out = crossover_sum(&s.split,0,a) * s.split.fade;
    right_out = crossover_sum(&s.split,1,b) * s.split.fade;
    crossover_add(&s.past,0.5f * (left + right),0.5f * (left_out + right_out));
gfx:
    const float w = gfx_w - 12.0f, h = gfx_h - 12.0f, zero = crossover_y(0,-36,12,6,h);
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? crossover_at(edges,bands[0],mouse_x,mouse_y,6,6,w,h) : 0;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    crossover_draw_sound(gfx,&s.past,sr,6,6,w,h);
    gfx_theme(gfx_dim,0.4f);
    gfx_width(1);
    gfx_line(6,zero,6.0f + w,zero);
    crossover_draw(gfx,edges,bands[0],level,-36,12,"dB",off,hot,6,6,w,h);
mouse:
    float count = bands[0];
    if (crossover_mouse(8,edges,&count,level,-36,12,0,0,0,off,mouse_keep,mouse_x,mouse_y,mouse_move_x,mouse_move_y,mouse_wheel,
                        mouse_begin,mouse_down,mouse_twice,mouse_shift,mouse_ctrl,6,6,gfx_w - 12.0f,gfx_h - 12.0f)) bands[0] = count;
