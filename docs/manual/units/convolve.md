One sound through another, where the other can change while it plays. In mathematics it is called *convolution*, and in studios it is a reverb with a recording of a real room. If the room never changes, the module `convolution` is better: it isn't late, and costs less.

Give it any sound to be the room. This one makes a room of noise that dies out, and makes a new one now and then:

```
module noise_room
group effects
uses fft convolve
in signal in
out signal left
out signal right
state:
    convolve c;
    uint32_t seed;
    float wait;
init:
    s.seed = 1;
sample:
    s.wait -= 1.0f;
    if (s.wait < 0.0f) { convolve_change(&s.c,1.0f,sr); s.wait = 4.0f * sr; }
    if (convolve_next(&s.c,in,in,sr) == convolve_fill) {
      for (int i=0; i<convolve_size; i++) {
        float time = (float)(s.c.part * convolve_size + i) / sr;
        float loud = 0.02f * expf(-time * 5.0f);
        s.seed = s.seed * 1664525u + 1013904223u;
        s.c.re[i] = loud * ((float)(s.seed >> 8) / 8388608.0f - 1.0f);
        s.seed = s.seed * 1664525u + 1013904223u;
        s.c.im[i] = loud * ((float)(s.seed >> 8) / 8388608.0f - 1.0f);
      }
    }
    left = s.c.left;
    right = s.c.right;
```
