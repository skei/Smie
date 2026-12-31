# two lists of partials become one: a second tone, or two halves that have been through different modules. there is room for 512 together

module partials_add
group partials
icon m 12 4 12 20 m 4 12 20 12
uses gfx
main level
in partials a
in partials b
in param level = 1 min 0 max 2                                 # how loud b is
out partials out
size 220 90
state:
    partials_own made, other;                                  // b is kept until the next time a comes
    partials_look look;
    int age;                                                   // samples since b came
sample:
    s.age++;
    if (b) { partials_copy(&s.other,b); s.age = 0; }
    if (a || (b && !wired_a)) {
      const int most_b = (b || (s.age <= partials_frames_most * 2)) ? s.other.list.count : 0, all_a = a ? a->count : 0;
      int count_a = all_a, count_b = most_b;
      if (count_a + count_b > partials_most) {                 // half of the room for each, or what the other one doesn't need
        count_a = (all_a < partials_most / 2) ? all_a : (most_b < partials_most / 2) ? partials_most - most_b : partials_most / 2;
        count_b = partials_most - count_a;
      }
      s.made.list = a ? *a : *b;
      s.made.list.count = count_a + count_b;
      for (int i=0; i<count_a; i++) { s.made.hz[i] = a->hz[i]; s.made.level[i] = a->level[i]; }
      for (int i=0; i<count_b; i++) { s.made.hz[count_a + i] = s.other.hz[i]; s.made.level[count_a + i] = s.other.level[i] * level; }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
