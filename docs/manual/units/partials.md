The wire with sines, and what plays them. A module that has one coming in, looks at the list when there is a new one, about 750 times a second, and sends its own.

This one moves every second partial a little up, so the tone beats against itself:

```
module partials_beat
group partials
in partials in
in param hz = 1.5 min 0 max 20 unit Hz
out partials out
state:
    partials_own made;
sample:
    if (in) {
      partials_copy(&s.made,in);
      for (int i=1; i<in->count; i+=2) s.made.hz[i] += hz;
      out = partials_send(&s.made,0);
    }
```

With up to 512 of them in each note, `log2f` and `exp2f` take time. `partials_log2` and `partials_exp2` are good enough here, and much quicker.
