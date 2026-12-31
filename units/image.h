// image: a picture as numbers, to make sound of. write "uses image", and "file image picture" in the header of a module. then
// the one who uses it can choose a .png or .jpg, in the inspector or with the right button on the front
//
//   tables:   float image[image_colors][image_all];
//   prepare:  image_load(files.image,tables.image);              the picture, stretched to 256 x 256. one that is made here if there is none
//   sample:   float x = image_read(tables.image[color],x,y);     how light it is there, 0 to 1. y is 0 at the top, and
//                                                                outside of 0 to 1 the same picture begins again
//   color:    image_light, image_red, image_green or image_blue
//
//   image_turn(&x,&y,turn,zoom)       another place: where x,y is after the picture was turned around its middle, 1 is all the way, and made larger
//   image_pixel(tables.image,x,y)     for gfx_pixels in gfx: (needs the unit gfx too, and only works there)
//
// without this unit: files.image.left is light, red, green and blue after each other, each one line by line from the top.
// files.image.rate is how wide it is, and files.image.length is all of it, or 0 if there is no picture

enum { image_size = 256, image_all = 256 * 256, image_colors = 4 };
enum { image_light, image_red, image_green, image_blue };

// when nobody has chosen one: soft hills in three colors, and the edges fit

static inline float image_own(int color, float x, float y) {
  const float pi2 = 6.2831853f, a = pi2 * x, b = pi2 * y, c = (float)color * 2.1f;
  const float bend = 0.9f * sinf(b + c) + 0.5f * sinf(2.0f * a - b);
  const float wave = 0.6f * sinf(a + bend + c) + 0.4f * sinf(2.0f * b + a - c) + 0.25f * sinf(3.0f * a - 2.0f * b + bend + c);
  const float light = 0.45f + 0.42f * wave;
  return (light < 0.0f) ? 0.0f : (light > 1.0f) ? 1.0f : light;
}

static inline void image_make(const float* all, int length, float rate, float (*to)[image_all]) {
  const int w = (int)(rate + 0.5f), h = ((length > 0) && (w > 0)) ? length / (4 * w) : 0;
  if (h < 1) {
    for (int c=1; c<image_colors; c++) for (int i=0; i<image_all; i++) to[c][i] = image_own(c - 1,(float)(i % image_size) / (float)image_size,(float)(i / image_size) / (float)image_size);
    for (int i=0; i<image_all; i++) to[0][i] = 0.299f * to[1][i] + 0.587f * to[2][i] + 0.114f * to[3][i];
    return;
  }
  const float step_x = (float)w / (float)image_size, step_y = (float)h / (float)image_size;
  const int many_x = (int)ceilf(step_x), many_y = (int)ceilf(step_y);
  for (int c=0; c<image_colors; c++) {
    const float* from = all + (size_t)c * (size_t)w * (size_t)h;
    for (int y=0; y<image_size; y++) for (int x=0; x<image_size; x++) {
      float sum = 0.0f;                                      // the middle of the points that are here, or between the ones beside it
      for (int j=0; j<many_y; j++) for (int i=0; i<many_x; i++) {
        float px = ((float)x + ((float)i + 0.5f) / (float)many_x) * step_x - 0.5f, py = ((float)y + ((float)j + 0.5f) / (float)many_y) * step_y - 0.5f;
        px = (px < 0.0f) ? 0.0f : (px > (float)(w - 1)) ? (float)(w - 1) : px;
        py = (py < 0.0f) ? 0.0f : (py > (float)(h - 1)) ? (float)(h - 1) : py;
        const int x0 = (int)px, y0 = (int)py, x1 = (x0 < w - 1) ? x0 + 1 : x0, y1 = (y0 < h - 1) ? y0 + 1 : y0;
        const float a = px - (float)x0, b = py - (float)y0;
        const float *row0 = from + (size_t)y0 * (size_t)w, *row1 = from + (size_t)y1 * (size_t)w;
        sum += (row0[x0] + (row0[x1] - row0[x0]) * a) * (1.0f - b) + (row1[x0] + (row1[x1] - row1[x0]) * a) * b;
      }
      to[c][y * image_size + x] = sum / (float)(many_x * many_y);
    }
  }
}

#define image_load(file,to) image_make((file).left,(file).length,(file).rate,to)

static inline float image_part(float x) { const float part = x - floorf(x); return (part < 1.0f) ? part : 0.0f; }     // what is after the comma

static inline float image_read(const float* all, float x, float y) {
  const float px = image_part(x) * (float)image_size, py = image_part(y) * (float)image_size;
  const int x0 = (int)px & (image_size - 1), y0 = (int)py & (image_size - 1), x1 = (x0 + 1) & (image_size - 1), y1 = (y0 + 1) & (image_size - 1);
  const float a = px - floorf(px), b = py - floorf(py);
  const float *row0 = all + y0 * image_size, *row1 = all + y1 * image_size;
  const float top = row0[x0] + (row0[x1] - row0[x0]) * a, bottom = row1[x0] + (row1[x1] - row1[x0]) * a;
  return top + (bottom - top) * b;
}

static inline void image_turn(float* x, float* y, float turn, float zoom) {
  const float c = cosf(6.2831853f * turn) / zoom, d = sinf(6.2831853f * turn) / zoom, a = *x - 0.5f, b = *y - 0.5f;
  *x = 0.5f + a * c + b * d;
  *y = 0.5f + b * c - a * d;
}

#define image_pixel(all,x,y) gfx_pixel(image_read((all)[1],x,y),image_read((all)[2],x,y),image_read((all)[3],x,y),1.0f)
