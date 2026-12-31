# a knob that looks like you want: a film strip, with all of its frames below each other or beside each other in one .png file. there are many of them
# to find, made for other plugins, and programs to make them with. a switch can be a film too, with two frames

module film_knob
group controls
uses gfx widgets
picture film = knob_metal.png                         # choose another one in the inspector, or with the right button
in param value = 0.5 min 0 max 1 face gfx
in param low = 0 min -20000 max 20000 face number     # what comes out when it is all the way down
in param high = 1 min -20000 max 20000 face number    # and all the way up
in param count = 0 min 0 max 512 face number show whole      # 0 finds out by itself, when the frames are square
out param out
size 80 80
block:
    out = low + value * (high - low);
gfx:
    if (!widget_film(gfx,film,count,value,0,0,gfx_w,gfx_h)) {
      gfx_theme(gfx_dim,0.5f);
      gfx_width(1);
      gfx_circle(gfx_w * 0.5f,gfx_h * 0.5f,fminf(gfx_w,gfx_h) * 0.45f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,11,0,"no film");
    }
