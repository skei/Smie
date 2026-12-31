Shows a spectrum in a picture, from 20 Hz at the left to 20000 Hz at the right. It is by itself, and not in `spectral`, so plugins without pictures don't have to carry it. It needs three: `gfx`, `spectral` and `spectral_look`.

```
module spectrum_view
group spectrum
uses gfx spectral spectral_look
in spectrum in
out spectrum out
size 240 100
state:
    spectral_look look;
sample:
    if (in) spectral_see(&s.look,in,sr);
    out = in;
gfx:
    gfx_theme(gfx_back,1);
    gfx_rect(0,0,gfx_w,gfx_h);
    spectral_grid(gfx,0,0,gfx_w,gfx_h);
    gfx_theme(gfx_accent,0.7f);
    spectral_draw(gfx,&s.look,0,0,gfx_w,gfx_h);
```
