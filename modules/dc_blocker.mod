# takes away a sound that isn't centered around 0, which can make clicks and steal volume. use it after drive, fold and loops

module dc_blocker
group filters
in signal in
out signal out
state:
    float last;
    float value;
    float keep;
init:
    s.keep = expf(-6.2831853f * 8.0f / sr);       // from 8 Hz and down
sample:
    s.value = in - s.last + s.keep * s.value;
    s.last = in;
    out = s.value;
