# less aliasing in a wave that jumps where the phase starts over. use one for each jump: move the phase with phase_shift, so the jump is at 0

module polyblep
group building blocks
uses polyblep
in signal in              # the wave
in signal phase
in signal step            # from the phasor
in param jump = -2 min -2 max 2       # how far it jumps: -2 for a saw, 2 where a pulse goes up, and -2 where it goes down
out signal out
sample:
      float dt = fabsf(step);
      if (dt > 0.5f) dt = 0.5f;
      out = in;
      if (dt > 0.0f) out += ((step < 0.0f) ? -0.5f : 0.5f) * jump * polyblep(phase,dt);
