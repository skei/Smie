Tables of numbers on wires: what `in values` and `out values` point at, and how to read, make and show them. It comes by itself when a module has a pin like that. How it works is in [[Wires with values]].

This one makes each number the middle of itself and its neighbors, so sharp bars are round:

```
module values_soft
group values
in values in
out values out
state:
    float list[64], made[64], room[2 * 64];
    int seen;
    values_maker maker;
sample:
    if (values_is_new(in,&s.seen)) values_list(in,0,s.list,64);
    out = values_end(&s.maker,s.room,sr);
block:
    for (int i=0; i<64; i++) s.made[i] = 0.25f * s.list[i ? i - 1 : 0] + 0.5f * s.list[i] + 0.25f * s.list[(i < 63) ? i + 1 : 63];
    values_give(&s.maker,s.room,s.made,1,64);
```

The pin is read in `sample:`, and the work is done in `block:`. `room` is twice as large as the numbers, because the old ones are kept too, for the glide.
