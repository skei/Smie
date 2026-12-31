# soft balls that float around, and melt together when they meet. the surface is made of triangles, in a grid of small cubes (marching cubes), as in the
# demos from the nineties. connect a picture, and the balls are shiny and have it all around them. they are a sound too: connect a phasor to phase, and
# ring is what you hear on the way around the middle, where a ball that is near is loud and bright. drag to turn, and the wheel makes them larger

module picture_metaballs
group pictures
uses gfx
main balls size melt speed
icon c 9 10 5 c 16 15 4 m 11 14 13 18 m 13 7 17 11
in picture in                                               # what you see in them, like a mirror
in param balls = 5 min 1 max 8 face number show whole
in param size = 0.4 min 0 max 1
in param melt = 0.5 min 0 max 1                             # how far away they feel each other
in param speed = 0.12 min -2 max 2                          # how fast they float around
in param spread = 0.7 min 0 max 1                           # how far from the middle they go
in param turn = 0 min 0 max 1                               # 1 is all the way around
in param tilt = 0 min -0.25 max 0.25
in param cubes = 24 min 6 max 24 show whole                 # how many small cubes there are each way. few of them is the old look
in param flat = 0 min 0 max 1                               # 1 shows the triangles
in param hue = 0.95 min 0 max 1
in param colors = 0.3 min -1 max 1                          # how different their colors are
in param behind = 0.15 min 0 max 1                          # how light it is behind them
in signal push                                              # added to speed
in signal grow                                              # added to size, for a beat or an envelope
in signal phase                                             # 0 to 1, all the way around the middle
out picture out
out signal ring                                             # the wave when you go around in the picture, about -1 to 1
out signal ring_side                                        # the same, but seen from the side
out signal touch                                            # 1 for a short time each time two of them melt together
out signal apart                                            # how far from each other they are, 0 to 1
size 170 170
include:
    enum { metaballs_most = 8, metaballs_points = 25, metaballs_all = 25 * 25 * 25 };
    typedef struct { float x, y, z, r2, tint; } metaballs_ball;
    typedef struct { metaballs_ball balls[8]; int count; float weight[3]; } metaballs_group;         // weight: for 1/distance, squared, and squared again
    typedef struct { float x, y, z, nx, ny, nz, tint; } metaballs_corner;
    typedef struct { float depth, nx, ny, tint; } metaballs_dot;
    typedef struct { signed char edges[25]; } metaballs_cube;                                        // three for each triangle, and -1 after the last
    /* how strong all of them are there, and 1 is the surface. a ball alone is as large as its size, whatever melt is */
    static inline float metaballs_field(const metaballs_group* g, float x, float y, float z) {
      float sum = 0.0f;
      for (int i=0; i<g->count; i++) {
        const metaballs_ball* b = &g->balls[i];
        const float dx = x - b->x, dy = y - b->y, dz = z - b->z, f = b->r2 / (dx * dx + dy * dy + dz * dz + 1e-4f), ff = f * f;
        sum += f * g->weight[0] + ff * (g->weight[1] + ff * g->weight[2]);
      }
      return fminf(sum,1e6f);
    }
    /* which way the surface looks there, and the color */
    static inline void metaballs_normal(const metaballs_group* g, metaballs_corner* c) {
      float nx = 0.0f, ny = 0.0f, nz = 0.0f, tint = 0.0f, all = 1e-9f;
      for (int i=0; i<g->count; i++) {
        const metaballs_ball* b = &g->balls[i];
        const float dx = c->x - b->x, dy = c->y - b->y, dz = c->z - b->z, less = 1.0f / (dx * dx + dy * dy + dz * dz + 1e-4f), f = fminf(b->r2 * less,100.0f), ff = f * f;
        const float steep = (f * g->weight[0] + 2.0f * ff * g->weight[1] + 4.0f * ff * ff * g->weight[2]) * less, much = f * g->weight[0] + ff * (g->weight[1] + ff * g->weight[2]);
        nx += dx * steep; ny += dy * steep; nz += dz * steep;
        tint += b->tint * much; all += much;
      }
      const float one = 1.0f / sqrtf(nx * nx + ny * ny + nz * nz + 1e-12f);
      c->nx = nx * one; c->ny = ny * one; c->nz = nz * one; c->tint = tint / all;
    }
    /* one triangle, seen from the front. what is nearer than before is kept */
    static void metaballs_triangle(metaballs_dot* dots, const metaballs_corner* a, const metaballs_corner* b, const metaballs_corner* c, float flat) {
      const metaballs_corner* v[3] = { a, b, c };
      float px[3], py[3], less[3], n[3][3], fx, fy, fz;
      for (int i=0; i<3; i++) { less[i] = 1.0f / (v[i]->z + 4.0f); px[i] = 64.0f + 176.0f * v[i]->x * less[i]; py[i] = 64.0f - 176.0f * v[i]->y * less[i]; }
      const float area = (px[1] - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (py[1] - py[0]);
      if (!(fabsf(area) > 1e-6f)) return;
      fx = (b->y - a->y) * (c->z - a->z) - (b->z - a->z) * (c->y - a->y);
      fy = (b->z - a->z) * (c->x - a->x) - (b->x - a->x) * (c->z - a->z);
      fz = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
      const float same = fx * a->nx + fy * a->ny + fz * a->nz, one = ((same < 0.0f) ? -flat : flat) / sqrtf(fx * fx + fy * fy + fz * fz + 1e-20f);
      for (int i=0; i<3; i++) { n[i][0] = v[i]->nx * (1.0f - flat) + fx * one; n[i][1] = v[i]->ny * (1.0f - flat) + fy * one; n[i][2] = v[i]->nz * (1.0f - flat) + fz * one; }
      const int x0 = (int)fmaxf(ceilf(fminf(px[0],fminf(px[1],px[2])) - 0.5f),0.0f), x1 = (int)fminf(floorf(fmaxf(px[0],fmaxf(px[1],px[2])) - 0.5f),127.0f);
      const int y0 = (int)fmaxf(ceilf(fminf(py[0],fminf(py[1],py[2])) - 0.5f),0.0f), y1 = (int)fminf(floorf(fmaxf(py[0],fmaxf(py[1],py[2])) - 0.5f),127.0f);
      const float each = 1.0f / area;
      for (int y=y0; y<=y1; y++) for (int x=x0; x<=x1; x++) {
        const float at_x = (float)x + 0.5f, at_y = (float)y + 0.5f;
        const float k1 = ((at_x - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (at_y - py[0])) * each, k2 = ((px[1] - px[0]) * (at_y - py[0]) - (at_x - px[0]) * (py[1] - py[0])) * each, k0 = 1.0f - k1 - k2;
        if ((k0 < -1e-4f) || (k1 < -1e-4f) || (k2 < -1e-4f)) continue;
        const float near = k0 * less[0] + k1 * less[1] + k2 * less[2];
        metaballs_dot* dot = &dots[y * 128 + x];
        if (near <= dot->depth) continue;
        const float nx = k0 * n[0][0] + k1 * n[1][0] + k2 * n[2][0], ny = k0 * n[0][1] + k1 * n[1][1] + k2 * n[2][1], nz = k0 * n[0][2] + k1 * n[1][2] + k2 * n[2][2];
        const float length = 1.0f / sqrtf(nx * nx + ny * ny + nz * nz + 1e-12f);
        dot->depth = near;
        dot->nx = nx * length;
        dot->ny = ny * length;
        dot->tint = k0 * a->tint + k1 * b->tint + k2 * c->tint;
      }
    }
    /* the triangles in one small cube. x, y and z are the corner with the largest numbers */
    static void metaballs_march(const metaballs_group* g, const metaballs_cube* cubes, const float* grid, metaballs_dot* dots, int x, int y, int z, int points, float flat) {
      float value[8];
      int inside = 0;
      const float step = 2.6f / (float)(points - 1);
      for (int i=0; i<8; i++) {
        value[i] = grid[((z - 1 + (i >> 2)) * points + y - 1 + ((i >> 1) & 1)) * points + x - 1 + (i & 1)];
        if (value[i] > 1.0f) inside |= 1 << i;
      }
      if ((inside == 0) || (inside == 255)) return;
      const signed char* edges = cubes[inside].edges;
      metaballs_corner corners[12];
      int made = 0;
      for (; *edges >= 0; edges+=3) {
        for (int i=0; i<3; i++) {
          const int edge = edges[i], way = edge / 4, low = edge % 4;
          if (made & (1 << edge)) continue;
          made |= 1 << edge;
          const int one = (way == 0) ? low * 2 : (way == 1) ? (low & 1) + (low >> 1) * 4 : low, two = one + (1 << way);          // the corners it is between
          const float part = fminf(fmaxf((1.0f - value[one]) / (value[two] - value[one]),0.0f),1.0f);
          metaballs_corner* c = &corners[edge];
          c->x = ((float)(x - 1 + (one & 1)) + ((way == 0) ? part : 0.0f)) * step - 1.3f;
          c->y = ((float)(y - 1 + ((one >> 1) & 1)) + ((way == 1) ? part : 0.0f)) * step - 1.3f;
          c->z = ((float)(z - 1 + (one >> 2)) + ((way == 2) ? part : 0.0f)) * step - 1.3f;
          metaballs_normal(g,c);
        }
        metaballs_triangle(dots,&corners[edges[0]],&corners[edges[1]],&corners[edges[2]],flat);
      }
    }
    /* one ball on the way around: 1 / the distance squared, which is a soft or a sharp top, once each time around. it goes around zero, and most is how
       many tones over the first one there is room for, as how much weaker each of them must be than the one before */
    static inline float metaballs_top(float x, float y, float z, float r2, float c, float d, float most) {
      const float away = sqrtf(x * x + y * y), swing = 1.6f * away;
      if (swing < 1e-5f) return 0.0f;
      float middle = 0.64f + x * x + y * y + z * z;
      middle -= fminf(r2,0.97f * (middle - swing));
      middle = fmaxf(middle,swing * (1.0f + most * most) / (2.0f * most));
      const float least = middle - swing;
      return least / (middle - 1.6f * (x * c + y * d)) - sqrtf(least / (middle + swing));
    }
tables:
    metaballs_cube cubes[256];
prepare:
    /* which edges the surface goes through, for each way the 8 corners can be inside or outside. on each side of the cube there is a line around the corners
       that are inside, and the lines go together to rings. each ring is cut in triangles. edge: 0-3 go along x, 4-7 along y, 8-11 along z */
    static const int sides[6][4] = { { 0, 4, 6, 2 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 2, 3, 1 }, { 4, 5, 7, 6 } };
    for (int inside=0; inside<256; inside++) {
      int next[12], count = 0;
      for (int i=0; i<12; i++) next[i] = -1;
      for (int side=0; side<6; side++) {
        const int* corner = sides[side];
        for (int i=0; i<4; i++) {
          if (!((inside >> corner[i]) & 1) || ((inside >> corner[(i + 1) & 3]) & 1)) continue;         // it goes out here
          int j = i;
          while ((inside >> corner[(j + 3) & 3]) & 1) j--;                                            // and in there
          int edge[2];
          for (int k=0; k<2; k++) {
            const int a = corner[(k ? j + 3 : i) & 3], b = corner[(k ? j : i + 1) & 3], low = (a < b) ? a : b, way = (a ^ b) >> 1;
            edge[k] = way * 4 + ((way == 0) ? low >> 1 : (way == 1) ? (low & 1) + (low >> 2) * 2 : low);
          }
          next[edge[0]] = edge[1];
        }
      }
      for (int i=0; i<12; i++) {
        if (next[i] < 0) continue;
        int second = next[i], third = next[second];
        next[i] = -1;
        while (third != i) {
          if (count < 24) { tables.cubes[inside].edges[count++] = (signed char)i; tables.cubes[inside].edges[count++] = (signed char)second; tables.cubes[inside].edges[count++] = (signed char)third; }
          next[second] = -1;
          second = third;
          third = next[third];
        }
        next[second] = -1;
      }
      tables.cubes[inside].edges[count] = -1;
    }
state:
    moving_maker maker;
    metaballs_group groups[3];                              // as the pictures in the maker
    float grid[25 * 25 * 25];
    metaballs_dot dots[2][128 * 128];                       // one is made now, and the other is painted
    double place;
    int now, points, touching;
    float flat, grow, phase, most, apart, open;
sample:
    s.place += (double)((speed + fminf(fmaxf(push,-100.0f),100.0f)) / sr);
    if (fabs(s.place) >= 100000.0) s.place = 0.0;
    s.grow = fminf(fmaxf(grow,-1.0f),2.0f);
    const moving_work work = moving_with(&s.maker,in,sr);
    metaballs_group* g = &s.groups[s.maker.which];
    if (work.is_new) {
      static const float ways[8][3] = { { 1.0f, 1.31f, 0.83f }, { 0.77f, 0.91f, 1.23f }, { 1.17f, 0.71f, 1.07f }, { 0.67f, 1.13f, 0.93f }, { 1.29f, 0.79f, 0.73f }, { 0.89f, 1.03f, 1.37f }, { 1.09f, 0.61f, 0.97f }, { 0.73f, 1.21f, 1.11f } };
      const float c = cosf(6.2831853f * turn), d = sinf(6.2831853f * turn), e = cosf(6.2831853f * tilt), f = sinf(6.2831853f * tilt);
      const float radius = (0.12f + 0.45f * size) * fmaxf(1.0f + s.grow,0.05f), solid = 1.0f - melt;
      s.now = !s.now;
      s.points = (int)(cubes + 0.5f) + 1;
      s.flat = flat;
      g->count = (int)(balls + 0.5f);
      g->weight[0] = melt * melt; g->weight[1] = 2.0f * melt * solid; g->weight[2] = solid * solid;
      for (int i=0; i<8; i++) {                             // each has a way of its own
        float at[3];
        for (int k=0; k<3; k++) at[k] = 0.85f * spread * (float)sin(6.283185307179586 * (s.place * (double)ways[i][k] + (double)(i * 3 + k) * 0.6180339887));
        metaballs_ball* b = &g->balls[i];
        const float r = radius * (0.8f + 0.1f * (float)((i * 3) % 5)), z = at[2] * c - at[0] * d;
        b->x = at[0] * c + at[2] * d;
        b->y = at[1] * e - z * f;
        b->z = z * e + at[1] * f;
        b->r2 = r * r;
        b->tint = (float)i / (float)g->count;
      }
      metaballs_dot* dots = s.dots[s.now];
      for (int i=0; i<moving_all; i++) dots[i].depth = 0.0f;
      float far = 0.0f;
      int new_touch = 0;
      for (int i=0, pair=0; i<8; i++) for (int j=i+1; j<8; j++, pair++) {
        const metaballs_ball* a = &g->balls[i];
        const metaballs_ball* b = &g->balls[j];
        if (j >= g->count) { s.touching &= ~(1 << pair); continue; }
        const float dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z, share = sqrtf(a->r2) / (sqrtf(a->r2) + sqrtf(b->r2));
        const float between = metaballs_field(g,a->x - dx * share,a->y - dy * share,a->z - dz * share);
        far += sqrtf(dx * dx + dy * dy + dz * dz);
        if ((between > 1.05f) && !((s.touching >> pair) & 1)) { s.touching |= 1 << pair; new_touch = 1; }
        if (between < 0.95f) s.touching &= ~(1 << pair);
      }
      s.apart = (g->count > 1) ? fminf(far / (float)(g->count * (g->count - 1) / 2) * 0.6f,1.0f) : 0.0f;
      if (new_touch) s.open = 0.02f * sr;
    }
    /* the surface of this picture is made while the one before it is painted, a little of both in each sample */
    const int points = s.points, all = points * points * points;
    const float step = 2.6f / (float)(points - 1);
    for (int i=(work.first * all) / moving_all; i<(work.last * all) / moving_all; i++) {
      const int x = i % points, y = (i / points) % points, z = i / (points * points);
      const int is_edge = !x || !y || !z || (x == points - 1) || (y == points - 1) || (z == points - 1);
      s.grid[i] = is_edge ? 0.0f : metaballs_field(g,(float)x * step - 1.3f,(float)y * step - 1.3f,(float)z * step - 1.3f);
      if (x && y && z) metaballs_march(g,tables.cubes,s.grid,s.dots[s.now],x,y,z,points,s.flat);
    }
    const metaballs_dot* dots = s.dots[!s.now];
    for (int i=work.first; i<work.last; i++) {
      const metaballs_dot* dot = &dots[i];
      const float x = moving_x(i), y = moving_y(i);
      float rgb[3];
      if (dot->depth <= 0.0f) {
        if (in) moving_rgb(in,x,y,rgb);
        else moving_hue(hue + 0.5f,0.6f,0.3f + 0.7f * y,rgb);
        for (int k=0; k<3; k++) rgb[k] *= behind;
      }
      else {
        const float nx = dot->nx, ny = dot->ny, nz = sqrtf(fmaxf(1.0f - nx * nx - ny * ny,0.0f)), light = fmaxf(0.7f * nz + 0.55f * ny - 0.45f * nx,0.0f), side = 1.0f - nz;
        const float high = fmaxf(0.94f * nz + 0.27f * ny - 0.22f * nx,0.0f), h2 = high * high, h4 = h2 * h2, h16 = h4 * h4 * h4 * h4, shine = h16 * h16 * h4;
        if (in) {                                           // which way the surface looks is where in the picture it is a mirror of
          float own[3];
          moving_rgb(in,0.5f + 0.46f * nx,0.5f - 0.46f * ny,rgb);
          moving_hue(hue + colors * dot->tint,0.5f,1.0f,own);
          for (int k=0; k<3; k++) rgb[k] = rgb[k] * (0.55f + 0.6f * light) * (0.6f + 0.6f * own[k]) + 0.35f * shine;
        }
        else {
          moving_hue(hue + colors * dot->tint,0.8f,1.0f,rgb);
          for (int k=0; k<3; k++) rgb[k] = rgb[k] * (0.1f + 0.75f * light) + 0.8f * shine + 0.25f * side * side * (0.4f + 0.3f * (float)k);
        }
      }
      moving_set(&s.maker,i,rgb[0],rgb[1],rgb[2]);
    }
    const moving_picture* made = moving_end(&s.maker);
    const metaballs_group* before = &s.groups[(s.maker.which + 1) % 3];
    const metaballs_group* after = &s.groups[(s.maker.which + 2) % 3];
    const float at = moving_part(phase), gone = fabsf(at - s.phase - floorf(at - s.phase + 0.5f)), c = cosf(6.2831853f * at), d = sinf(6.2831853f * at);
    s.phase = at;
    s.most += (fmaxf(0.97f * expf(-14.0f * gone),0.001f) - s.most) * fminf(200.0f / sr,1.0f);
    float sum = 0.0f, sum_side = 0.0f;
    for (int i=0; i<after->count; i++) {                    // they glide from the picture before to this one
      const metaballs_ball* a = &before->balls[i];
      const metaballs_ball* b = &after->balls[i];
      const float x = a->x + (b->x - a->x) * made->part, y = a->y + (b->y - a->y) * made->part, z = a->z + (b->z - a->z) * made->part, r2 = a->r2 + (b->r2 - a->r2) * made->part;
      sum += metaballs_top(x,y,z,r2,c,d,s.most);
      sum_side += metaballs_top(z,y,x,r2,c,d,s.most);
    }
    const float much = 1.25f / sqrtf((float)((after->count > 0) ? after->count : 1));
    ring = sum * much;
    ring_side = sum_side * much;
    touch = (s.open > 0.0f) ? 1.0f : 0.0f;
    s.open -= 1.0f;
    apart = s.apart;
    out = made;
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
mouse:
    if (mouse_wheel != 0.0f) size = fminf(fmaxf(size + 0.05f * mouse_wheel,0.0f),1.0f);
    if (mouse_down) {
      turn += 0.5f * mouse_move_x / gfx_w;
      turn -= floorf(turn);
      tilt = fminf(fmaxf(tilt + 0.25f * mouse_move_y / gfx_h,-0.25f),0.25f);
    }
    if (mouse_twice) { turn = 0.0f; tilt = 0.0f; }
