# a sine from a phase. phase_bend or phase_shift before it makes overtones

module shape_sine
group phase
in signal phase
out signal out
sample:
      out = sinf(6.2831853f * phase);
