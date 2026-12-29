# how loud the sound is on average, close to how we hear it. the output is as loud as a square wave that sounds the same

module rms
group analysis
in signal in
in param time = 100 min 5 max 2000 unit ms scale log
out signal out
meter value
state:
    float sum;
    float value;
    float speed;
block:
    s.speed = 1.0f - expf(-1.0f / (time * 0.001f * sr));
sample:
    s.sum += s.speed * (in * in - s.sum);
    s.value = sqrtf(s.sum);
    out = s.value;
