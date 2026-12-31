# four sounds in and four out, and squares to click: what goes where. each row is one that comes in, with the first at the top, and each column is one
# that goes out. several in a column are added. also for lfos and envelopes, to try what should move what

module matrix
group mixing
uses gfx widgets
main much
values on 16 = 0 min 0 max 1                                   # four for each that comes in
values made 1 = 0 min 0 max 1                                  # 0: nobody has clicked yet, and each goes straight through
in signal in1
in signal in2
in signal in3
in signal in4
in param much = 1 min 0 max 2                                  # how much of all of it
in param fade = 10 min 1 max 5000 unit ms scale log            # how slowly they are turned on and off
out signal out1
out signal out2
out signal out3
out signal out4
size 150 150
include:
    static float matrix_get(const float* on, float made, int row, int column) { return (made > 0.5f) ? on[row * 4 + column] : (row == column) ? 1.0f : 0.0f; }
state:
    float now[16];
    int started;
    float loud[4];                                             // for the picture
block:
    if (!s.started) for (int i=0; i<16; i++) s.now[i] = much * matrix_get(on,made[0],i / 4,i % 4);
    s.started = 1;
sample:
    const float in[4] = { in1, in2, in3, in4 }, speed = 1.0f - expf(-3000.0f / (fade * sr));
    float sum[4] = { 0, 0, 0, 0 };
    for (int i=0; i<16; i++) {
      s.now[i] += speed * (much * matrix_get(on,made[0],i / 4,i % 4) - s.now[i]);
      sum[i % 4] += in[i / 4] * s.now[i];
    }
    for (int i=0; i<4; i++) s.loud[i] = fmaxf(s.loud[i] * (1.0f - 4.0f / sr),fabsf(in[i]));
    out1 = sum[0];
    out2 = sum[1];
    out3 = sum[2];
    out4 = sum[3];
gfx:
    float list[16];
    const float x = 16.0f, y = 16.0f, w = gfx_w - 18.0f, h = gfx_h - 18.0f;
    for (int i=0; i<16; i++) list[(3 - i / 4) * 4 + i % 4] = matrix_get(on,made[0],i / 4,i % 4);      // the lowest row is the first in a widget
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    for (int i=0; i<4; i++) {
      gfx_theme(gfx_bright,0.35f + 0.65f * widget_limit(s.loud[i]));                                  // brighter when something comes in
      gfx_number(8,y + h * ((float)i + 0.5f) / 4.0f + 4.0f,11,0,(float)(i + 1),0);
      gfx_theme(gfx_bright,0.7f);
      gfx_number(x + w * ((float)i + 0.5f) / 4.0f,12,11,0,(float)(i + 1),0);
    }
    widget_cells_draw(gfx,list,4,4,4,4,-1,x,y,w,h);
mouse:
    float list[16];
    for (int i=0; i<16; i++) list[(3 - i / 4) * 4 + i % 4] = matrix_get(on,made[0],i / 4,i % 4);
    if (widget_cells_mouse(list,4,4,4,2,mouse,16,16,gfx_w - 18.0f,gfx_h - 18.0f)) {
      for (int i=0; i<16; i++) on[i] = list[(3 - i / 4) * 4 + i % 4];
      made[0] = 1.0f;
    }
