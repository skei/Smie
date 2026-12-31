Many sines at once, up to 96, each with its own frequency, and its own loudness in each side. You say where they should be, some hundred times a second, and they glide there. There are scales too, so number 5 can be the fifth tone in a minor scale.

A small organ that plays all the notes in a pentatonic scale, and turns them up one after the other:

```
module wave_of_tones
group sources
uses tones
in param freq = 110 min 20 max 1000 unit Hz scale log
out signal left
out signal right
state:
    tones_bank bank;
    float at;
    int wait;
sample:
    if (s.wait <= 0) {
      s.wait = 64;
      s.at += 64.0f * 0.2f / sr;
      if (s.at >= 1.0f) s.at -= 1.0f;
      tones_begin(&s.bank);
      for (int i=0; i<16; i++) {
        const float loud = 0.1f * powf(0.5f + 0.5f * cosf(6.2831853f * (s.at - (float)i / 16.0f)),4.0f);
        tones_set(&s.bank,i,tones_pitch(4,i,16,freq,3.0f),loud,loud,sr,64);
      }
    }
    s.wait--;
    float l = 0.0f, r = 0.0f;
    tones_play(&s.bank,&l,&r);
    left = l;
    right = r;
```
