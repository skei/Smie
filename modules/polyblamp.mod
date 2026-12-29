# less aliasing in a wave with a corner where the phase starts over. use one for each corner: move the phase with phase_shift, so the
# corner is at 0. for shape_triangle: shift 0.75 and bend -8, and then shift 0.25 and bend 8

module polyblamp
group building blocks
uses polyblep
in signal in              # the wave
in signal phase
in signal step            # from the phasor
in param bend = -8 min -16 max 16     # how much steeper the wave gets, counted for a whole wave. a triangle goes 4 up, and then 4 down
out signal out
sample:
      float dt = fabsf(step);
      if (dt > 0.5f) dt = 0.5f;
      out = in;
      if (dt > 0.0f) out += bend * dt * polyblamp(phase,dt);
