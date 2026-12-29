#ifndef smie_pictures_included
#define smie_pictures_included
//----------------------------------------------------------------------

/*
  pictures from files, on the front and in what modules draw: .png and .jpg. a picture for a knob can have several frames, above or
  beside each other, as most programs that make knobs save them. used by smie and the exported plugins
*/

#include <math.h>
#include <string.h>
#include <map>
#include <memory>
#include <tuple>
#include <vector>
#include "gui/sat_painter.h"      // nanovg, and stb_image

//----------------------------------------------------------------------

struct SMIE_Picture {
  int                   width   = 0;
  int                   height  = 0;
  std::vector<uint8_t>  pixels  = {};       // red, green, blue, alpha. the colors are multiplied by alpha

  // AFrames: how many there are, or 0 if the shape says it: square ones, and it must be exact

  int countFrames(int AFrames) const {
    int length = (height >= width) ? height : width;
    int side = (height >= width) ? width : height;
    if (AFrames > 0) return (AFrames < length) ? AFrames : length;
    return ((side > 0) && (length % side == 0)) ? length / side : 1;
  }

  // where one of them is

  void getFrame(int AFrame, int AFrames, int* AX, int* AY, int* AWidth, int* AHeight) const {
    bool is_down = (height >= width);
    *AWidth = is_down ? width : width / AFrames;
    *AHeight = is_down ? height / AFrames : height;
    *AX = is_down ? 0 : *AWidth * AFrame;
    *AY = is_down ? *AHeight * AFrame : 0;
  }
};

typedef std::shared_ptr<const SMIE_Picture> SMIE_PicturePtr;

// from what is in the file. nullptr if it isn't a picture

inline SMIE_PicturePtr SMIE_ReadPicture(const void* AData, size_t ASize) {
  int width = 0, height = 0, channels = 0;
  const unsigned char* data = (const unsigned char*)AData;
  // stb_image reads more kinds, but those parts are used less, and tested less
  bool is_png = (ASize > 8) && !memcmp(data,"\x89PNG",4);
  bool is_jpg = (ASize > 3) && !memcmp(data,"\xff\xd8\xff",3);
  if (!is_png && !is_jpg) return nullptr;
  if ((ASize > 100000000) || !stbi_info_from_memory(data,(int)ASize,&width,&height,&channels)) return nullptr;
  if ((width < 1) || (height < 1) || ((double)width * height > 50e6)) return nullptr;
  unsigned char* pixels = stbi_load_from_memory(data,(int)ASize,&width,&height,&channels,4);
  if (!pixels) return nullptr;
  std::shared_ptr<SMIE_Picture> picture = std::make_shared<SMIE_Picture>();
  picture->width = width;
  picture->height = height;
  picture->pixels.assign(pixels,pixels + (size_t)width * height * 4);
  stbi_image_free(pixels);
  std::vector<uint8_t>& p = picture->pixels;
  for (size_t i=0; i<p.size(); i+=4) for (int j=0; j<3; j++) p[i+j] = (uint8_t)((p[i+j] * p[i+3] + 127) / 255);
  return picture;
}

//----------------------------------------------------------------------

/*
  one for each window. the graphics card gets one frame at a time, when it is needed, and not much larger
  than it is shown, so small knobs look smooth. frames that aren't used for a while are thrown away
*/

class SMIE_PictureDrawing {

private:

  enum { KEEP = 600, LARGEST = 4096 };

  struct Image {
    int             image;
    uint32_t        used;       // the last time
    SMIE_PicturePtr picture;    // so nothing else gets the same address
  };

  typedef std::tuple<const SMIE_Picture*,int,int,int> Key;    // the picture, how many frames, which one, how many times it is halved

  std::map<Key,Image> MImages = {};
  // pixels that a module has made itself. they are new each time, but the images can be used again

  struct Pixels {
    int       image;
    int       width;
    int       height;
    bool      smooth;
    uint32_t  used;
  };

  std::vector<Pixels> MPixels  = {};
  SAT_Painter*        MPainter = nullptr;
  uint32_t            MTime = 0;

public:

  // before each time the front is drawn

  void begin(SAT_Painter* APainter) {
    if (APainter != MPainter) forget();
    MPainter = APainter;
    MTime++;
    for (std::map<Key,Image>::iterator it = MImages.begin(); it != MImages.end(); ) {
      if (MTime - it->second.used < KEEP) { ++it; continue; }
      nvgDeleteImage(MPainter->getNvgContext(),it->second.image);
      it = MImages.erase(it);
    }
    for (size_t i=MPixels.size(); i-- > 0; ) {
      if (MTime - MPixels[i].used < KEEP) continue;
      nvgDeleteImage(MPainter->getNvgContext(),MPixels[i].image);
      MPixels.erase(MPixels.begin() + i);
    }
  }

  // the window is another one, or was closed. then the images in it are gone too

  void forget() { MImages.clear(); MPixels.clear(); }

  //----------

  // AX, AY: the middle. AAngle: how far it is turned, in radians

  void draw(const SMIE_PicturePtr& APicture, int AFrame, int AFrames, double AX, double AY, double AWidth, double AHeight, double AAngle=0.0, double AAlpha=1.0) {
    if (!APicture || (AWidth < 1.0) || (AHeight < 1.0)) return;
    int x, y, w, h, halved = 0;
    APicture->getFrame(AFrame,AFrames,&x,&y,&w,&h);
    if ((w < 1) || (h < 1)) return;
    while (((w >> (halved + 1)) >= AWidth) && ((h >> (halved + 1)) >= AHeight)) halved++;
    while (((w >> halved) > LARGEST) || ((h >> halved) > LARGEST)) halved++;
    NVGcontext* context = MPainter->getNvgContext();
    int image = getImage(APicture,AFrame,AFrames,halved);
    if (image <= 0) return;
    double left = AWidth * -0.5, top = AHeight * -0.5;
    if (AAngle == 0.0) {                                // exactly on the pixels, so it is sharp
      left = floor(AX + left + 0.5) - AX;
      top = floor(AY + top + 0.5) - AY;
    }
    nvgSave(context);
    nvgTranslate(context,AX,AY);
    nvgRotate(context,AAngle);
    nvgBeginPath(context);
    nvgRect(context,left,top,AWidth,AHeight);
    nvgFillPaint(context,nvgImagePattern(context,left,top,AWidth,AHeight,0.0,image,AAlpha));
    nvgFill(context);
    nvgRestore(context);
  }

  // APart and APlace: x, y, w, h. AScale: how many pixels there are on the screen for each unit in APlace. AColor: what white becomes.
  // it is drawn with what nanovg is set to, so it can be turned

  void drawPart(const SMIE_PicturePtr& APicture, const double* APart, const double* APlace, double AScale, NVGcolor AColor) {
    if (!APicture || !(APart[2] > 0.0) || !(APart[3] > 0.0) || !(APlace[2] > 0.0) || !(APlace[3] > 0.0)) return;
    double across = APlace[2] / APart[2], down = APlace[3] / APart[3];      // units for each pixel in the picture
    int halved = 0;
    while ((halved < 12) && (across * AScale * (2 << halved) <= 1.0) && (down * AScale * (2 << halved) <= 1.0)) halved++;
    while (((APicture->width >> halved) > LARGEST) || ((APicture->height >> halved) > LARGEST)) halved++;
    int image = getImage(APicture,0,1,halved);
    if (image > 0) fillPlace(image,APlace,APlace[0] - APart[0] * across,APlace[1] - APart[1] * down,APicture->width * across,APicture->height * down,AColor);
  }

  // red + green * 256 + blue * 65536 + alpha * 16777216

  void drawPixels(const uint32_t* APixels, int AWidth, int AHeight, const double* APlace, bool ASmooth) {
    if (!APixels || (AWidth < 1) || (AHeight < 1) || (AWidth > 2048) || (AHeight > 2048) || !(APlace[2] > 0.0) || !(APlace[3] > 0.0)) return;
    NVGcontext* context = MPainter->getNvgContext();
    const unsigned char* data = (const unsigned char*)APixels;
    Pixels* place = nullptr;
    for (Pixels& pixels : MPixels) {
      if ((pixels.used != MTime) && (pixels.width == AWidth) && (pixels.height == AHeight) && (pixels.smooth == ASmooth)) { place = &pixels; break; }
    }
    if (place) nvgUpdateImage(context,place->image,data);
    else {
      if (MPixels.size() >= 256) return;
      int image = nvgCreateImageRGBA(context,AWidth,AHeight,ASmooth ? 0 : NVG_IMAGE_NEAREST,data);
      if (image <= 0) return;
      MPixels.push_back({ image, AWidth, AHeight, ASmooth, MTime });
      place = &MPixels.back();
    }
    place->used = MTime;
    fillPlace(place->image,APlace,APlace[0],APlace[1],APlace[2],APlace[3],nvgRGBAf(1,1,1,1));
  }

//------------------------------
private:
//------------------------------

  // the whole image is in AX, AY, AWidth, AHeight, and only what is inside of APlace is drawn

  void fillPlace(int AImage, const double* APlace, double AX, double AY, double AWidth, double AHeight, NVGcolor AColor) {
    NVGcontext* context = MPainter->getNvgContext();
    NVGpaint paint = nvgImagePattern(context,AX,AY,AWidth,AHeight,0.0,AImage,1.0);
    paint.innerColor = paint.outerColor = AColor;
    nvgBeginPath(context);
    nvgRect(context,APlace[0],APlace[1],APlace[2],APlace[3]);
    nvgFillPaint(context,paint);
    nvgFill(context);
  }

  int getImage(const SMIE_PicturePtr& APicture, int AFrame, int AFrames, int AHalved) {
    Key key(APicture.get(),AFrames,AFrame,AHalved);
    std::map<Key,Image>::iterator it = MImages.find(key);
    if (it == MImages.end()) {
      int x, y, w, h;
      APicture->getFrame(AFrame,AFrames,&x,&y,&w,&h);
      int width = (w >> AHalved) ? (w >> AHalved) : 1;
      int height = (h >> AHalved) ? (h >> AHalved) : 1;
      std::vector<uint8_t> pixels = shrink(*APicture,x,y,w,h,width,height);
      int image = nvgCreateImageRGBA(MPainter->getNvgContext(),width,height,NVG_IMAGE_PREMULTIPLIED,pixels.data());
      it = MImages.insert({ key, { image, MTime, APicture } }).first;
    }
    it->second.used = MTime;
    return it->second.image;
  }

  // each new pixel is the average of the ones it covers

  static std::vector<uint8_t> shrink(const SMIE_Picture& APicture, int AX, int AY, int AWidth, int AHeight, int ANewWidth, int ANewHeight) {
    std::vector<uint8_t> result((size_t)ANewWidth * ANewHeight * 4);
    std::vector<float> line((size_t)ANewWidth * 4);
    double across = (double)AWidth / ANewWidth;
    double down = (double)AHeight / ANewHeight;
    for (int i=0; i<ANewHeight; i++) {
      std::fill(line.begin(),line.end(),0.0f);
      double top = i * down, bottom = top + down;
      for (int y=(int)top; (y < AHeight) && (y < bottom); y++) {
        float part = (float)((fmin(bottom,y + 1.0) - fmax(top,y)) / down);
        const uint8_t* source = &APicture.pixels[((size_t)(AY + y) * APicture.width + AX) * 4];
        for (int j=0; j<ANewWidth; j++) {
          double left = j * across, right = left + across;
          for (int x=(int)left; (x < AWidth) && (x < right); x++) {
            float much = part * (float)((fmin(right,x + 1.0) - fmax(left,x)) / across);
            for (int c=0; c<4; c++) line[j * 4 + c] += source[x * 4 + c] * much;
          }
        }
      }
      for (size_t j=0; j<line.size(); j++) result[(size_t)i * line.size() + j] = (uint8_t)fminf(line[j] + 0.5f,255.0f);
    }
    return result;
  }

};

//----------------------------------------------------------------------
#endif
