#ifndef smie_image_file_included
#define smie_image_file_included
//----------------------------------------------------------------------

/*
  reads a .png or .jpg file as numbers, for modules that make sound of pictures ("file image picture").
  it goes the same way as a sound: four of them after each other, light, red, green and blue, from 0 to 1, line by line
  from the top. the rate is how wide it is. a large picture is made smaller, so it can be inside of a plugin.
  include it after the toolkit, which has stb_image too
*/

#include <math.h>
#include <string.h>
#include <string>
#include <vector>

#ifndef STBI_INCLUDE_STB_IMAGE_H
  #pragma GCC diagnostic push
  #pragma GCC diagnostic ignored "-Wunused-function"
  #pragma GCC diagnostic ignored "-Wsign-compare"
  #pragma GCC diagnostic ignored "-Wunused-parameter"
  #define STB_IMAGE_STATIC
  #define STB_IMAGE_IMPLEMENTATION
  #define STBI_ONLY_PNG
  #define STBI_ONLY_JPEG
  #define STBI_NO_STDIO
  #include "extern/stb_image.h"
  #pragma GCC diagnostic pop
#endif

#define SMIE_IMAGE_ENDINGS ".png .jpg .jpeg"

enum { SMIE_MAX_IMAGE = 131072, SMIE_MAX_IMAGE_SIDE = 1024 };       // so many points are kept: 362 x 362, or 512 x 256

//----------------------------------------------------------------------

// returns what is wrong, or an empty text

inline std::string SMIE_ReadImage(const std::string& AData, std::vector<float>* AList, int* AWidth) {
  const unsigned char* data = (const unsigned char*)AData.data();
  int width = 0, height = 0, channels = 0;
  bool is_png = (AData.size() > 8) && !memcmp(data,"\x89PNG",4);
  bool is_jpg = (AData.size() > 3) && !memcmp(data,"\xff\xd8\xff",3);
  if (!is_png && !is_jpg) return "this is not a .png or .jpg file";
  if ((AData.size() > 100000000) || !stbi_info_from_memory(data,(int)AData.size(),&width,&height,&channels) || (width < 1) || (height < 1)) return "the picture is broken";
  if ((double)width * height > 50e6) return "the picture is too large";
  unsigned char* pixels = stbi_load_from_memory(data,(int)AData.size(),&width,&height,&channels,4);
  if (!pixels) return "the picture is broken";
  double scale = fmin(1.0,sqrt((double)SMIE_MAX_IMAGE / ((double)width * height)));
  scale = fmin(scale,(double)SMIE_MAX_IMAGE_SIDE / (double)((width > height) ? width : height));
  int w = (int)(width * scale + 1e-6), h = (int)(height * scale + 1e-6);
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  const size_t all = (size_t)w * h;
  AList->assign(all * 4,0.0f);
  for (int y=0; y<h; y++) {
    const int top = (int)((long long)y * height / h), bottom = (int)((long long)(y + 1) * height / h);
    for (int x=0; x<w; x++) {                                // the middle of all the points that become this one
      const int left = (int)((long long)x * width / w), right = (int)((long long)(x + 1) * width / w);
      float sum[3] = { 0.0f, 0.0f, 0.0f };
      for (int j=top; j<bottom; j++) for (int i=left; i<right; i++) {
        const unsigned char* pixel = pixels + ((size_t)j * width + i) * 4;
        for (int c=0; c<3; c++) sum[c] += (float)pixel[c] * (float)pixel[3];             // see-through is black
      }
      const float much = 1.0f / (255.0f * 255.0f * (float)((bottom - top) * (right - left)));
      const size_t at = (size_t)y * w + x;
      for (int c=0; c<3; c++) (*AList)[all * (c + 1) + at] = roundf(sum[c] * much * 1000.0f) / 1000.0f;
      (*AList)[at] = roundf((sum[0] * 0.299f + sum[1] * 0.587f + sum[2] * 0.114f) * much * 1000.0f) / 1000.0f;
    }
  }
  stbi_image_free(pixels);
  *AWidth = w;
  return "";
}

//----------------------------------------------------------------------
#endif
