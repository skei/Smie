# puts each copy in its own place from left to right, in a container that has several of what is inside

module copy_pan
group mixing
in signal in
in param width = 0.8 smooth 0.005            # 0 = all of them in the middle
out signal left
out signal right
sample:
      int other = copy_count - 1 - copy_number;
      float place = (copy_count > 1) ? width * (2.0f * (float)copy_number / (float)(copy_count - 1) - 1.0f) : 0.0f;
      if (((copy_number < other) ? copy_number : other) & 1) place = -place;      // so the highest aren't all on one side
      place = (place < -1.0f) ? -1.0f : (place > 1.0f) ? 1.0f : place;
      left = in * sqrtf(1.0f - place);                      // 1 in the middle, and the same loudness everywhere
      right = in * sqrtf(1.0f + place);
