# a string with a bow, like a violin or a cello. bow is how fast the bow moves, 0 to 1: use an envelope. a slow attack starts softly.
# after the Synthesis ToolKit

module bowed_string
group physical
main pressure place
uses pipe
tail 1
in signal bow
in signal in                                                # goes into the string too
in param freq = 220 min 20 max 4000 unit Hz scale log
in param pressure = 0.75                                    # little: thin and full of air. much: it scratches
in param place = 0.13 min 0.02 max 0.5                      # where the bow is. close to 0 is at the bridge
in param bright = 8000 min 500 max 15000 unit Hz scale log
in param body = 0.6                                         # the wooden box
out signal out
include:
/* the tones in the box: Hz, how long, how loud */
static const float bowed_string_box[5][3] = { { 280.0f, 12.0f, 1.0f }, { 460.0f, 15.0f, 1.1f }, { 700.0f, 12.0f, 0.6f }, { 1200.0f, 8.0f, 0.5f }, { 2600.0f, 3.0f, 0.9f } };
state:
    pipe_line neck, bridge;
    float neck_length, bridge_length;
    float neck_want, bridge_want;
    float pole, low;
    float dc;
    float f[5], q[5], y1[5], y2[5];
init:
    for (int i=0; i<5; i++) {
      s.f[i] = tanf(3.1415927f * fminf(bowed_string_box[i][0] / sr,0.4f));
      s.q[i] = 1.0f / bowed_string_box[i][1];
    }
block:
    float hz = fminf(freq,0.2f * sr);
    float period = sr / hz;
    s.pole = pipe_pole(bright,sr);
    float wait = pipe_wait(s.pole,hz,sr);
    s.bridge_want = fmaxf(period * place - wait,2.0f);
    s.neck_want = period - wait - s.bridge_want;
sample:
    pipe_glide(&s.bridge_length,s.bridge_want,sr);
    pipe_glide(&s.neck_length,s.neck_want,sr);
    float at_bridge = pipe_read(&s.bridge,s.bridge_length);
    float from_bridge = -0.95f * pipe_low(&s.low,at_bridge,s.pole);
    float from_neck = -pipe_read(&s.neck,s.neck_length);
    float slip = 0.18f * bow - from_bridge - from_neck;
    float hold = powf(fabsf((slip + 0.001f) * (5.0f - 4.0f * pressure)) + 0.75f,-4.0f);
    float force = slip * fminf(fmaxf(hold,0.01f),0.98f) * fminf(fabsf(bow) * 20.0f,1.0f) + in;     // lifted from the string when it is still
    pipe_write(&s.neck,from_bridge + force);
    pipe_write(&s.bridge,from_neck + force);
    float x = pipe_no_dc(&s.dc,at_bridge,sr), sum = 0.0f;
    for (int i=0; i<5; i++) {
      float g = s.f[i], v = (x - s.y2[i] - (g + s.q[i]) * s.y1[i]) / (1.0f + g * (g + s.q[i]));       // a filter for each tone
      float band = g * v + s.y1[i];
      s.y1[i] = band + g * v;
      s.y2[i] += 2.0f * g * band;
      sum += band * s.q[i] * bowed_string_box[i][2];
    }
    out = x * (1.0f - body) + 3.0f * sum * body;
