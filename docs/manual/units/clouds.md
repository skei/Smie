For sound that has no beginning. A long piece of sound becomes frequencies, each of them is turned to a random place in time, and what is left is only the color of it. Two such clouds overlap all the time, so it never stops. `paulstretch`, `stretch` and `padsynth` are three ways to use it.

You only say what should be in the next cloud. Here it is a list of tones, a chord that never moves in the same way twice:

```
module still_chord
group physical
uses fft clouds
in param low = 110 min 40 max 440 unit Hz scale log
out signal left
out signal right
state:
    clouds c;
init:
    clouds_start(&s.c);
    s.c.is_made = 1;
sample:
    switch (clouds_next(&s.c,0.6f,sr)) {
      case clouds_fill:
        for (int i=s.c.from; i<s.c.until; i++) {
          float hz = (float)i * sr / (float)s.c.size, loud = 0.0f;
          const float tones[4] = { 1.0f, 1.5f, 2.0f, 2.52f };
          for (int n=0; n<4; n++) { float x = (hz - low * tones[n]) / 1.5f; loud += expf(-x * x); }
          s.c.level[i] = 0.2f * loud;
        }
        break;
      default: break;
    }
    left = clouds_left(&s.c);
    right = clouds_right(&s.c);
```
