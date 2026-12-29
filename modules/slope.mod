# how much the signal has changed since the last sample

module slope
group building blocks
in signal in
out signal out
state:
    float z;
sample:
      out = in - s.z;
      s.z = in;
