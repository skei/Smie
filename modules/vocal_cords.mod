# what makes the sound in a throat. alone it only buzzes: it is made for vocal_tract, but a filter is fine too.
# breath is how hard it is, 0 to 1: use an envelope

module vocal_cords
group physical
main tense air
uses pipe polyblep
in signal breath
in param freq = 140 min 20 max 4000 unit Hz scale log
in param tense = 0.5                                        # 0 is soft and dark, 1 is loud and bright
in param air = 0.15                                         # whisper. at 1 there is nothing else
in param vibrato = 0.2                                      # up to a semitone each way
in param human = 0.3                                        # nobody is always in tune
out signal out
out signal hiss                                             # only the air. goes to air in vocal_tract
state:
    float phase;
    float turn;      // of the vibrato
    float drift, drift_want;
    float wait;
    float low;
    uint32_t seed;
init:
    s.seed = 1u + copy_seed;
sample:
    if ((s.wait -= 1.0f) < 0.0f) {                          // a new place to go to, some times in a second
      s.wait = (0.05f + 0.1f * fabsf(pipe_noise(&s.seed))) * sr;
      s.drift_want = pipe_noise(&s.seed);
    }
    s.drift += (s.drift_want - s.drift) * fminf(12.0f / sr,1.0f);
    s.turn += (5.4f + 0.6f * s.drift) / sr;
    s.turn -= floorf(s.turn);
    float bend = (0.4f * human * s.drift + vibrato * sinf(6.2831853f * s.turn)) / 12.0f;
    float step = fminf(fmaxf(freq,1.0f) * exp2f(bend) / sr,0.2f);
    s.phase += step;
    s.phase -= floorf(s.phase);
    const float open = 0.8f - 0.4f * tense;                 // for how much of the wave air comes through
    float x = 0.0f, flow = 0.0f;
    if (s.phase < open) {
      const float u = s.phase / open;
      x = u * (2.0f - 3.0f * u);                            // opens slowly, and closes at once
      flow = 6.75f * u * u * (1.0f - u);
    }
    float since = s.phase - open;
    if (since < 0.0f) since += 1.0f;
    x += 0.5f * polyblep(since,step);
    const float loud = fminf(fmaxf(breath,0.0f),1.5f);
    x = pipe_low(&s.low,x,pipe_pole(700.0f * exp2f(4.0f * tense) * (0.4f + 0.6f * loud) + freq,sr));
    hiss = loud * air * pipe_noise(&s.seed) * (0.3f + 0.7f * flow);
    out = loud * (1.0f - air) * x + 0.4f * hiss;
