# which copy this is, in a container that has several of what is inside. connect it to what should be different in each of them

module copy
group modulation
in param set = 1 min 1 max 100 show whole     # other random numbers
out param number          # 0 in the first copy, 1 in the next, and so on
out param count           # how many there are
out param side            # from -1 in the first to 1 in the last. 0 if there is only one
out param part            # from 0 in the first to 1 in the last
out param chance          # random from 0 to 1, and always the same for the same copy
include:
static float copy_chance(uint32_t n) {
  n = (n ^ (n >> 16)) * 73244475u;
  n = (n ^ (n >> 16)) * 73244475u;
  return (float)((n ^ (n >> 16)) >> 8) / 16777216.0f;
}
block:
    number = (float)copy_number;
    count = (float)copy_count;
    part = (copy_count > 1) ? fminf(number / (count - 1.0f),1.0f) : 0.0f;
    side = (copy_count > 1) ? 2.0f * part - 1.0f : 0.0f;
    chance = copy_chance(copy_seed + (uint32_t)set * 7919u);
