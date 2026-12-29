# one sample of delay. put this in a loop to allow it

module delay1
group effects
in signal in
out signal out
state:
    float z;
early:
      out = s.z;
sample:
      s.z = in;
