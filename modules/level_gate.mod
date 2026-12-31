# a gate that is open while the sound is louder than the line. for starting something with a sound: a note, an envelope, a light. drag the line in the
# picture. the sound has color where it is loud enough. a double-click takes the line back

module level_gate
group analysis
uses dynamics
main threshold hold
in signal in
in param threshold = -24 min -60 max 0 unit dB
in param hold = 60 min 1 max 1000 unit ms scale log        # how long it stays open after the sound was loud enough
out signal gate
out signal over                                            # how much louder than the line it is: 0 at the line, and 1 is 24 dB over it
meter open
size 240 100
state:
    dynamics_past past;
    float open;
    float peak;
    float fall;
    float left;                                            // samples
    float over;
    float speed;
init:
    s.fall = expf(-1.0f / (0.02f * sr));
    s.speed = 1.0f - expf(-1.0f / (0.003f * sr));
sample:
    const float x = fabsf(in);
    s.peak = (x > s.peak) ? x : s.peak * s.fall;
    if (x > powf(10.0f,threshold * 0.05f)) s.left = hold * 0.001f * sr + 1.0f;
    s.open = (s.left > 0.0f) ? 1.0f : 0.0f;
    s.left -= s.open;
    s.over += s.speed * (fminf(fmaxf((dynamics_db(s.peak) - threshold) / 24.0f,0.0f),1.0f) - s.over);
    gate = s.open;
    over = s.over;
    dynamics_add(&s.past,x,in * s.open,0.0f,0.0f,sr);
gfx:
    dynamics_level(gfx,&s.past,threshold,"dB",0,0,gfx_w,gfx_h,-60,6);
mouse:
    dynamics_level_mouse(mouse,&threshold,-24.0f,gfx_h,-60,6);
