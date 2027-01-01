# tunes each copy a little differently, in a container that has several of what is inside. put it before the oscillator

module copy_tune
group modulation
in param freq = 110 min 1 max 20000 unit Hz scale log
in param cents = 15 min 0 max 100            # how far the outer ones are from the middle. 100 is a semitone
in param uneven = 0.5                        # 0 = the same distance between all of them. more sounds less like a machine
out param out
block:
    float side = 0.0f;
    if (copy_count > 1) {
      float step = 2.0f / (float)(copy_count - 1);
      float chance = copy_start * 2.0f - 1.0f;
      side = step * (float)copy_number - 1.0f;
      if ((copy_number > 0) && (copy_number < copy_count - 1)) side += 0.7f * uneven * step * chance;     // not the outer ones
    }
    out = freq * powf(2.0f,side * cents / 1200.0f);
