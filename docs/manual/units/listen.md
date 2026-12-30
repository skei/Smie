Finds where something begins in a sound. It isn't enough to look for what is loud, because a long note is loud all the time. This one looks for what got *louder*, between two frequencies you choose. So it can find a hihat behind a bass.

A gate that opens for each hit in the high part:

```
module high_hits
group analysis
uses fft listen
in signal in
in param limit = 0.05 min 0.001 max 1 scale log
out signal out
state:
    listen_sound ear;
    float open;
init:
    listen_start(&s.ear,sr);
sample:
    if (listen_next(&s.ear,in,5000.0f,16000.0f,sr) && (s.ear.rise > limit)) s.open = 0.03f * sr;
    out = (s.open > 0.0f) ? 1.0f : 0.0f;
    s.open -= 1.0f;
```
