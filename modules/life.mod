# squares that live their own life, as drums or notes. a square with two or three neighbors lives on, an empty one with three comes to life, and the others
# die (it is the game of life, by john conway). they play from left to right, one row for each gate, and change each time around. click to put new ones
# there. when nothing happens any more, it begins again from where you left it

module life
group tempo
uses gfx widgets
main beats every
values cell 128 = 0 min 0 max 1                                # where it begins, 16 for each row
values made 1 = 0 min 0 max 1                                  # 0: nobody has clicked yet
in param beats = 0.25 min 0.03125 max 4 face number            # how long each column is. 1 is a quarter note
in param every = 16 min 0 max 64 face number show whole        # how many columns there are between each time they change. 0: they don't
in param again = 1 min 0 max 1 show off/on                     # begins again when nothing happens any more
in param length = 0.5 min 0.05 max 0.95                        # how much of the step the gate is open
in param free = 1 min 0 max 1 show off/on                      # goes on when the song has stopped
out signal gate1                                               # the lowest row
out signal gate2
out signal gate3
out signal gate4
out signal gate5
out signal gate6
out signal gate7
out signal gate8
size 320 168
include:
    static float life_get(const float* cell, float made, int i) {
      static const char usual[] = "................" "..#.....##......" "#..#...#..#....." "....#...##...#.." "#...#.......#.#." ".####........##." "................" "................";
      return (made > 0.5f) ? cell[i] : (usual[i] == '#') ? 1.0f : 0.0f;
    }
state:
    float now[128];
    float before[128];                                         // the one before it, to see if it only goes back and forth
    float from[128];                                           // cell, when it began
    double last;                                               // the column, counted from the start of the song
    int column;                                                // the one that plays, or -1
    int age;
    int started;
block:
    float begin[128];
    for (int i=0; i<128; i++) begin[i] = life_get(cell,made[0],i);
    if (!s.started || memcmp(begin,s.from,sizeof(begin))) {    // somebody clicked
      memcpy(s.from,begin,sizeof(begin));
      memcpy(s.now,begin,sizeof(begin));
      s.age = 0;
      s.started = 1;
    }
sample:
    const int goes = (free > 0.5f) || song_playing, turn = (int)(every + 0.5f);
    const double at = song_beat / beats, whole = floor(at);
    const int column = (int)(whole - floor(whole / 16.0) * 16.0);
    if (goes && (whole != s.last) && (turn > 0) && (floor(whole / turn) != floor(s.last / turn))) {
      float next[128];
      int same = 1, back = 1, any = 0;
      for (int i=0; i<128; i++) {
        int near = 0;
        for (int j=0; j<9; j++) if ((j != 4) && (s.now[(((i >> 4) + j / 3 + 7) & 7) * 16 + ((i + j % 3 + 15) & 15)] > 0.5f)) near++;      // the edges are connected
        next[i] = ((near == 3) || ((near == 2) && (s.now[i] > 0.5f))) ? 1.0f : 0.0f;
        if (next[i] > 0.5f) any = 1;
        if (next[i] != s.now[i]) same = 0;
        if ((s.age < 1) || (next[i] != s.before[i])) back = 0;
      }
      if ((again > 0.5f) && (same || back || !any)) { memcpy(s.now,s.from,sizeof(s.now)); s.age = 0; }
      else {
        memcpy(s.before,s.now,sizeof(s.now));
        memcpy(s.now,next,sizeof(s.now));
        s.age++;
      }
    }
    if (goes) s.last = whole;
    s.column = goes ? column : -1;
    const float open = (goes && ((float)(at - whole) < length)) ? 1.0f : 0.0f;
    gate1 = open * s.now[column];
    gate2 = open * s.now[column + 16];
    gate3 = open * s.now[column + 32];
    gate4 = open * s.now[column + 48];
    gate5 = open * s.now[column + 64];
    gate6 = open * s.now[column + 80];
    gate7 = open * s.now[column + 96];
    gate8 = open * s.now[column + 112];
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    widget_cells_draw(gfx,s.now,16,8,16,16,s.column,0,0,gfx_w,gfx_h);
mouse:
    float list[128];                                           // from how it looks now
    memcpy(list,mouse_begin ? s.now : cell,sizeof(list));
    if (widget_cells_mouse(list,16,8,16,2,mouse,0,0,gfx_w,gfx_h)) {
      memcpy(cell,list,sizeof(list));
      made[0] = 1.0f;
    }
