The sound in 1 to 8 parts, from low to high, and the picture to drag them in: lines to the side, levels up and down, mute, solo, and a double-click for more parts or fewer. It is for `band_levels`, `band_compressor` and `band_split`. Unlike `widgets`, the sound is in it too, because making parts that fit together again is the difficult half. 

This is an effect that makes each part a little dirtier than the one below. The lines are its own:

```
module dirty_parts
group effects
uses gfx crossover
values bands 1 = 0 min 0 max 8
values edges 7 = 0 min 0 max 1
values dirt 8 = 1 min 1 max 20
values off 8 = 0 min 0 max 2
in signal in
out signal out
size 400 160
state:
    crossover split;
    crossover_past past;
init:
    crossover_start(&s.split,sr);
block:
    crossover_block(&s.split,edges,bands[0]);
sample:
    float part[8];
    crossover_next(&s.split);
    crossover_run(&s.split,0,in,part);
    for (int i=0; i<s.split.count; i++) {
      part[i] = tanhf(part[i] * dirt[i]) / tanhf(dirt[i]);
      if (!crossover_is_on(off,s.split.count,i)) part[i] = 0.0f;
    }
    out = crossover_sum(&s.split,0,part) * s.split.fade;
    crossover_add(&s.past,in,out);
gfx:
    const int hot = mouse_down ? (int)mouse_keep[0] : mouse_over ? crossover_at(edges,bands[0],mouse_x,mouse_y,0,0,gfx_w,gfx_h) : 0;
    crossover_draw_sound(gfx,&s.past,sr,0,0,gfx_w,gfx_h);
    crossover_draw(gfx,edges,bands[0],dirt,1,20,"",off,hot,0,0,gfx_w,gfx_h);
mouse:
    float count = bands[0];
    if (crossover_mouse(8,edges,&count,dirt,1,20,1,0,0,off,mouse_keep,mouse_x,mouse_y,mouse_move_x,mouse_move_y,mouse_wheel,
                        mouse_begin,mouse_down,mouse_twice,mouse_shift,mouse_ctrl,0,0,gfx_w,gfx_h)) bands[0] = count;
```
