// surface: a sheet with points in rows and columns, that are pulled up and down. two numbers in, how far to the right and how far in, and how high it
// is there comes out. for the module surface, and for your own: "uses surface" for the sound, and surface_look has the picture and the mouse.
//
//   values:   values height 64 = 0 min 0 max 1       how high each of them is: 8 in each row, also when fewer are used
//             values made 1 = 0 min 0 max 8          how many there were in each direction when they were pulled. 0: nobody has done it yet
//   state:    float grid[64];
//   block:    surface_make(height,made[0],start,points,s.grid);      the heights for so many points as there are now, 2 to 8 in each direction
//   sample:   out = surface_read(s.grid,points,is_soft,x,y);           all of it from 0 to 1. y is 0 at the front
//
//   start: how it looks before somebody has pulled in it. 0 a hill, 1 a slope, 2 a corner (x times y), 3 a saddle, 4 stairs, 5 waves, 6 flat, 7 any way

enum { surface_most = 8 };

static inline float surface_limit(float x) { return (x > 0.0f) ? ((x < 1.0f) ? x : 1.0f) : 0.0f; }

static inline float surface_begin(int start, float x, float y) {
  if (start == 0) return expf(-5.0f * ((x - 0.5f) * (x - 0.5f) + (y - 0.5f) * (y - 0.5f))) * 1.25f - 0.25f;
  if (start == 1) return 0.5f * (x + y);
  if (start == 2) return x * y;
  if (start == 3) return 0.5f + 2.0f * ((x - 0.5f) * (x - 0.5f) - (y - 0.5f) * (y - 0.5f));
  if (start == 4) return floorf(x * 3.99f) / 3.0f * (0.4f + 0.6f * y);
  if (start == 5) return 0.5f + 0.5f * cosf(9.42478f * x) * cosf(6.2831853f * y);
  if (start == 6) return 0.5f;
  uint32_t n = (uint32_t)(int)(x * 97.0f + 0.5f) * 2654435761u ^ (uint32_t)(int)(y * 89.0f + 0.5f) * 2246822519u ^ 977u;
  n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; n ^= n >> 16;
  return (float)(n >> 8) / 16777216.0f;
}

static inline void surface_make(const float* height, float made, float start, float points, float* grid) {
  const int n = (int)(points + 0.5f), old = (int)(made + 0.5f);
  for (int j=0; j<n; j++) for (int i=0; i<n; i++) {
    const float x = (float)i / (float)(n - 1), y = (float)j / (float)(n - 1);
    float z;
    if (old < 2) z = surface_begin((int)(start + 0.5f),x,y);
    else if (old == n) z = height[j * 8 + i];
    else {                                                   // there are more or fewer now: the same shape
      const float px = x * (float)(old - 1), py = y * (float)(old - 1);
      const int a = (px < (float)(old - 2)) ? (int)px : old - 2, b = (py < (float)(old - 2)) ? (int)py : old - 2;
      const float dx = px - (float)a, dy = py - (float)b;
      const float *row = height + b * 8 + a;
      z = (row[0] + (row[1] - row[0]) * dx) * (1.0f - dy) + (row[8] + (row[9] - row[8]) * dx) * dy;
    }
    grid[j * 8 + i] = surface_limit(z);
  }
}

static inline float surface_line(float a, float b, float c, float d, float x) { return b + 0.5f * x * (c - a + x * (2.0f * a - 5.0f * b + 4.0f * c - d + x * (3.0f * (b - c) + d - a))); }

static inline float surface_read(const float* grid, float points, int is_soft, float x, float y) {
  const int n = (int)(points + 0.5f);
  const float px = surface_limit(x) * (float)(n - 1), py = surface_limit(y) * (float)(n - 1);
  const int a = (px < (float)(n - 2)) ? (int)px : n - 2, b = (py < (float)(n - 2)) ? (int)py : n - 2;
  const float dx = px - (float)a, dy = py - (float)b;
  if (!is_soft) {
    const float* row = grid + b * 8 + a;
    return (row[0] + (row[1] - row[0]) * dx) * (1.0f - dy) + (row[8] + (row[9] - row[8]) * dx) * dy;
  }
  float line[4];                                             // a curve through all of the points. outside of the edges it goes on straight ahead
  for (int j=0; j<4; j++) {
    const int at = b + j - 1;
    float v[4];
    for (int i=0; i<4; i++) {
      const int to = a + i - 1;
      const int i0 = (to < 0) ? 0 : (to > n - 1) ? n - 1 : to, j0 = (at < 0) ? 0 : (at > n - 1) ? n - 1 : at;
      const int i1 = (to < 0) ? 1 : (to > n - 1) ? n - 2 : i0, j1 = (at < 0) ? 1 : (at > n - 1) ? n - 2 : j0;
      v[i] = grid[j0 * 8 + i0];
      if (i1 != i0) v[i] += grid[j0 * 8 + i0] - grid[j0 * 8 + i1];
      if (j1 != j0) v[i] += grid[j0 * 8 + i0] - grid[j1 * 8 + i0];
    }
    line[j] = surface_line(v[0],v[1],v[2],v[3],dx);
  }
  return surface_limit(surface_line(line[0],line[1],line[2],line[3],dy));
}
