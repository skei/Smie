# shows how loud a sound is, or any number from 0 to 1, with a film strip: the first frame is silent, and the last one is as loud as it gets.
# the one it comes with is the green eye from old radios

module film_meter
group controls
uses gfx widgets
picture film = eye.png                                # choose another one in the inspector, or with the right button
in signal in
in param shows = 0 min 0 max 1 show loud/number       # number is 0 to 1, for an lfo or an envelope
in param least = -40 min -80 max -1 unit dB           # how loud the first frame is. the last one is 0 dB
in param fall = 0.3 min 0.01 max 3 unit s scale log   # how fast it comes back
in param count = 0 min 0 max 512 face number show whole      # 0 finds out by itself, when the frames are square
out signal out                                        # the same as in
size 90 90
state:
    float now;
sample:
    const float loud = (shows > 0.5f) ? widget_limit(in) : fabsf(in);
    s.now = (loud > s.now) ? s.now + (loud - s.now) * fminf(400.0f / sr,1.0f) : s.now + (loud - s.now) / (1.0f + fall * 0.4f * sr);
    out = in;
gfx:
    const float value = (shows > 0.5f) ? s.now : 1.0f - 20.0f * log10f(s.now + 1e-6f) / least;
    if (!widget_film(gfx,film,count,value,0,0,gfx_w,gfx_h)) {
      gfx_theme(gfx_back,1.0f);
      gfx_rect(0,0,gfx_w,gfx_h);
      gfx_theme(gfx_accent,1.0f);
      gfx_rect(0,gfx_h * (1.0f - widget_limit(value)),gfx_w,gfx_h * widget_limit(value));
    }
