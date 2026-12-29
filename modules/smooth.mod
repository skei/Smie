# makes steps and fast changes slower, like the values from a midi controller

module smooth
group math
tail time * 0.007f                      # the time is in ms
in signal in
in param time = 20 min 1 max 5000 unit ms scale log
out signal out
state:
    float value;
    float speed;
    int started;
block:
    s.speed = 1.0f - expf(-1000.0f / (time * sr));
sample:
      if (!s.started) { s.value = in; s.started = 1; }
      s.value += s.speed * (in - s.value);
      out = s.value;
