# shows which frequencies there are, from 20 Hz to 20000 Hz. the top is 0 dB, and the bottom -90 dB

module spectrum
group look
uses analyzer
in signal in
out signal out            # the same as in
size 240 100
state:
    analyzer_past past;
sample:
    analyzer_add(&s.past,in);
    out = in;
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    analyzer_lines(gfx,0,0,gfx_w,gfx_h);
    analyzer_shape(gfx,&s.past,sr,-90.0f,0.0f,0,0,0,gfx_w,gfx_h);
    gfx_theme(gfx_accent,0.35f);
    gfx_fill();
    gfx_theme(gfx_accent,1.0f);
    gfx_width(1.2f);
    gfx_stroke();
