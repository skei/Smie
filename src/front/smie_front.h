#ifndef smie_front_included
#define smie_front_included
//----------------------------------------------------------------------

/*
  draws the front of a plugin, and turns its knobs. used by the front panel in smie, and by the
  window of the exported plugins, so they look the same. needs SA_Toolkit2.

  what the knobs are, and what turning them does, is up to the one that uses this
*/

#include <math.h>
#include <algorithm>
#include <chrono>
#include <functional>
#include <string>
#include <vector>
#include "sat.h"
#include "gui/sat_painter.h"
#include "front/smie_canvas.h"
#include "front/smie_front_areas.h"
#include "front/smie_front_item.h"
#include "front/smie_knob_sign.h"
#include "front/smie_pictures.h"

//----------------------------------------------------------------------

// the exported plugins have the colors from their theme written into them. in smie they are from the files in themes/

struct SMIE_FrontTheme {
  SAT_Color colors[6] = {                         // SMIE_ThemeColor, what gfx_theme uses
    hex(0x21242a), hex(0x99a1ad), hex(0xe6e8ed), hex(0xfaa640), hex(0x66b8fa), hex(0xfaa640)
  };
  SAT_Color panel     = hex(0x2e3038);            // behind everything
  SAT_Color box       = hex(0x363842);
  SAT_Color line      = hex(0x525763);            // around boxes and buttons
  SAT_Color dial      = hex(0x4a4f5c);
  std::vector<int> from_track = {};               // these get the color of the track, when it is known: 0 to 4 as above, 5 = panel, 6 = box, 7 = line, 8 = dial

  static SAT_Color hex(uint32_t AColor) {         // 0xrrggbb
    return SAT_Color(((AColor >> 16) & 255) / 255.0,((AColor >> 8) & 255) / 255.0,(AColor & 255) / 255.0);
  }

  // ATrack: nullptr if nobody knows the color of the track

  SMIE_FrontTheme withTrack(const uint32_t* ATrack) const {
    SMIE_FrontTheme result = *this;
    SAT_Color* others[] = { &result.panel, &result.box, &result.line, &result.dial };
    if (ATrack) for (int i : from_track) *((i < 5) ? &result.colors[i] : others[(i - 5) & 3]) = hex(*ATrack);
    result.colors[SMIE_THEME_TRACK] = ATrack ? hex(*ATrack) : result.colors[SMIE_THEME_ACCENT];
    return result;
  }
};

//----------------------------------------------------------------------
//
// what the modules draw on
//
//----------------------------------------------------------------------

// gives the picture for a number, from the file with that place in <prefix>_get_picture

typedef std::function<SMIE_PicturePtr(int)> SMIE_FindPicture;

class SMIE_PainterCanvas {

private:

  enum { MOST_PUSHED = 12 };          // nanovg has room for 32, and the window uses some

  struct Settings {
    SAT_Color color       = {};
    SAT_Color last        = {};       // the one before
    double    width       = 1.5;
    bool      has_paint   = false;    // a gradient, instead of the color
    NVGpaint  paint       = {};
  };

  SAT_Painter*  MPainter  = nullptr;
  NVGcontext*   MContext  = nullptr;
  double        MX        = 0.0;
  double        MY        = 0.0;
  double        MScale    = 1.0;
  bool          MIsEmpty  = true;     // nothing in the shape yet
  SMIE_FrontTheme MTheme  = {};
  Settings      MNow      = {};
  std::vector<Settings> MPushed = {};
  int           MTooMany  = 0;        // the ones there was no room for
  SMIE_PictureDrawing*  MPictures = nullptr;
  SMIE_FindPicture      MFindPicture = nullptr;

public:

  // AX, AY: the corner of the picture, in pixels. AScale: pixels for each unit.
  // APictures and AFind can be nullptr, and then there are no pictures from files

  SMIE_PainterCanvas(SAT_Painter* APainter, double AX, double AY, double AScale, const SMIE_FrontTheme& ATheme, SMIE_PictureDrawing* APictures=nullptr, SMIE_FindPicture AFind=nullptr) {
    MTheme = ATheme;
    MNow.color = MNow.last = ATheme.colors[SMIE_THEME_BRIGHT];
    MPainter = APainter;
    MContext = APainter->getNvgContext();
    MX = AX;
    MY = AY;
    MScale = AScale;
    MPictures = APictures;
    MFindPicture = AFind;
    nvgSave(MContext);
  }

  // whatever it has turned or clipped, the rest of the window doesn't see it

  ~SMIE_PainterCanvas() {
    for (size_t i=0; i<=MPushed.size(); i++) nvgRestore(MContext);
  }

  SMIE_PainterCanvas(const SMIE_PainterCanvas&) = delete;
  SMIE_PainterCanvas& operator = (const SMIE_PainterCanvas&) = delete;

  SMIE_Canvas getCanvas() {
    SMIE_Canvas canvas  = {};
    canvas.user         = this;
    canvas.color        = color;
    canvas.theme        = theme;
    canvas.width        = width;
    canvas.begin        = begin;
    canvas.move         = move;
    canvas.to           = to;
    canvas.stroke       = stroke;
    canvas.fill         = fill;
    canvas.text         = text;
    canvas.time         = getTime();
    canvas.curve        = curve;
    canvas.close        = close;
    canvas.hole         = hole;
    canvas.ends         = ends;
    canvas.push         = push;
    canvas.pop          = pop;
    canvas.shift        = shift;
    canvas.turn         = turn;
    canvas.scale        = scale;
    canvas.clip         = clip;
    canvas.alpha        = alpha;
    canvas.blend        = blend;
    canvas.gradient     = gradient;
    canvas.text_width   = textWidth;
    canvas.picture      = picture;
    canvas.picture_size = pictureSize;
    canvas.pixels       = pixels;
    return canvas;
  }

  // since the first picture was drawn

  static float getTime() {
    static const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - begin).count();
  }

private:

  static SMIE_PainterCanvas* get(void* AUser) { return (SMIE_PainterCanvas*)AUser; }

  // numbers that aren't numbers can make a mess of everything

  static bool isBad(float A, float B=0.0f, float C=0.0f, float D=0.0f) { return !(fabsf(A) < 1e6f) || !(fabsf(B) < 1e6f) || !(fabsf(C) < 1e6f) || !(fabsf(D) < 1e6f); }
  static float limit(float A) { return (A > 0.0f) ? ((A < 1.0f) ? A : 1.0f) : 0.0f; }
  static NVGcolor getColor(const SAT_Color& AColor) { return nvgRGBAf(AColor.r,AColor.g,AColor.b,AColor.a); }

  double px(double x) const { return MX + x * MScale; }
  double py(double y) const { return MY + y * MScale; }

  //---------- colors

  void setColor(const SAT_Color& AColor) {
    MNow.last = MNow.color;
    MNow.color = AColor;
    MNow.has_paint = false;
  }

  static void color(void* AUser, float r, float g, float b, float a) {
    get(AUser)->setColor(SAT_Color(limit(r),limit(g),limit(b),limit(a)));
  }

  static void theme(void* AUser, int AWhich, float AAlpha) {
    SAT_Color color = get(AUser)->MTheme.colors[((AWhich >= 0) && (AWhich <= SMIE_THEME_TRACK)) ? AWhich : 2];
    color.a = limit(AAlpha);
    get(AUser)->setColor(color);
  }

  static void gradient(void* AUser, int AKind, const float* n) {
    SMIE_PainterCanvas* c = get(AUser);
    if (isBad(n[0],n[1],n[2],n[3]) || isBad(n[4],n[5])) return;
    NVGcolor from = getColor(c->MNow.last), to = getColor(c->MNow.color);
    double z = c->MScale;
    if (AKind == 0) c->MNow.paint = nvgLinearGradient(c->MContext,c->px(n[0]),c->py(n[1]),c->px(n[2]),c->py(n[3]),from,to);
    else if (AKind == 1) c->MNow.paint = nvgRadialGradient(c->MContext,c->px(n[0]),c->py(n[1]),fmaxf(n[2],0.0f) * z,fmaxf(n[3],0.0f) * z,from,to);
    else if (AKind == 2) c->MNow.paint = nvgBoxGradient(c->MContext,c->px(n[0]),c->py(n[1]),n[2] * z,n[3] * z,fmaxf(n[4],0.0f) * z,fmaxf(n[5],0.01f) * z,from,to);
    c->MNow.has_paint = (AKind >= 0) && (AKind <= 2);
  }

  static void width(void* AUser, float AWidth) {
    if (!isBad(AWidth)) get(AUser)->MNow.width = fmaxf(AWidth,0.1f);
  }

  static void ends(void* AUser, int ARound) {
    nvgLineCap(get(AUser)->MContext,ARound ? NVG_ROUND : NVG_BUTT);
    nvgLineJoin(get(AUser)->MContext,ARound ? NVG_ROUND : NVG_MITER);
  }

  static void alpha(void* AUser, float AAlpha) { nvgGlobalAlpha(get(AUser)->MContext,limit(AAlpha)); }

  static void blend(void* AUser, int AAdd) {
    if (AAdd) nvgGlobalCompositeBlendFunc(get(AUser)->MContext,NVG_ONE,NVG_ONE);
    else nvgGlobalCompositeOperation(get(AUser)->MContext,NVG_SOURCE_OVER);
  }

  //---------- shapes

  static void begin(void* AUser) {
    get(AUser)->MPainter->beginPath();
    get(AUser)->MIsEmpty = true;
  }

  static void move(void* AUser, float x, float y) {
    if (isBad(x,y)) return;
    SMIE_PainterCanvas* c = get(AUser);
    c->MPainter->moveTo(c->px(x),c->py(y));
    c->MIsEmpty = false;
  }

  static void to(void* AUser, float x, float y) {
    SMIE_PainterCanvas* c = get(AUser);
    if (c->MIsEmpty) { move(AUser,x,y); return; }
    if (!isBad(x,y)) c->MPainter->lineTo(c->px(x),c->py(y));
  }

  static void curve(void* AUser, float x1, float y1, float x2, float y2, float x, float y) {
    SMIE_PainterCanvas* c = get(AUser);
    if (c->MIsEmpty) { move(AUser,x,y); return; }
    if (!isBad(x1,y1,x2,y2) && !isBad(x,y)) nvgBezierTo(c->MContext,c->px(x1),c->py(y1),c->px(x2),c->py(y2),c->px(x),c->py(y));
  }

  static void close(void* AUser) { if (!get(AUser)->MIsEmpty) nvgClosePath(get(AUser)->MContext); }
  static void hole(void* AUser)  { if (!get(AUser)->MIsEmpty) nvgPathWinding(get(AUser)->MContext,NVG_HOLE); }

  static void stroke(void* AUser) {
    SMIE_PainterCanvas* c = get(AUser);
    c->MPainter->setDrawColor(c->MNow.color);
    if (c->MNow.has_paint) nvgStrokePaint(c->MContext,c->MNow.paint);
    c->MPainter->setLineWidth(c->MNow.width * c->MScale);
    c->MPainter->stroke();
  }

  static void fill(void* AUser) {
    SMIE_PainterCanvas* c = get(AUser);
    c->MPainter->setFillColor(c->MNow.color);
    if (c->MNow.has_paint) nvgFillPaint(c->MContext,c->MNow.paint);
    c->MPainter->fill();
  }

  //---------- text

  static bool isText(const char* AText, float ASize) { return AText && AText[0] && (ASize > 0.0f) && (ASize <= 500.0f); }

  static void text(void* AUser, float x, float y, float ASize, int AAlign, const char* AText) {
    SMIE_PainterCanvas* c = get(AUser);
    if (!isText(AText,ASize) || isBad(x,y)) return;
    double bounds[4];
    c->MPainter->setTextSize(ASize * c->MScale);
    c->MPainter->setTextColor(c->MNow.color);
    double left = c->px(x);
    if (AAlign >= 0) left -= c->MPainter->getTextBounds(AText,bounds) * ((AAlign == 0) ? 0.5 : 1.0);
    c->MPainter->drawText(left,c->py(y),AText);
  }

  static float textWidth(void* AUser, float ASize, const char* AText) {
    SMIE_PainterCanvas* c = get(AUser);
    if (!isText(AText,ASize)) return 0.0f;
    double bounds[4];
    c->MPainter->setTextSize(ASize * c->MScale);
    return (float)(c->MPainter->getTextBounds(AText,bounds) / c->MScale);
  }

  //---------- places. what nanovg turns and moves is in pixels, so the corner of the picture must be the middle of it

  static void push(void* AUser) {
    SMIE_PainterCanvas* c = get(AUser);
    if (c->MPushed.size() >= MOST_PUSHED) { c->MTooMany++; return; }
    nvgSave(c->MContext);
    c->MPushed.push_back(c->MNow);
  }

  static void pop(void* AUser) {
    SMIE_PainterCanvas* c = get(AUser);
    if (c->MTooMany > 0) { c->MTooMany--; return; }
    if (c->MPushed.empty()) return;
    nvgRestore(c->MContext);
    c->MNow = c->MPushed.back();
    c->MPushed.pop_back();
  }

  static void shift(void* AUser, float x, float y) {
    SMIE_PainterCanvas* c = get(AUser);
    if (!isBad(x,y)) nvgTranslate(c->MContext,x * c->MScale,y * c->MScale);
  }

  static void turn(void* AUser, float AAngle) {
    SMIE_PainterCanvas* c = get(AUser);
    if (isBad(AAngle)) return;
    nvgTranslate(c->MContext,c->MX,c->MY);
    nvgRotate(c->MContext,AAngle);
    nvgTranslate(c->MContext,-c->MX,-c->MY);
  }

  static void scale(void* AUser, float x, float y) {
    SMIE_PainterCanvas* c = get(AUser);
    if (isBad(x,y)) return;
    nvgTranslate(c->MContext,c->MX,c->MY);
    nvgScale(c->MContext,x,y);
    nvgTranslate(c->MContext,-c->MX,-c->MY);
  }

  static void clip(void* AUser, float x, float y, float w, float h) {
    SMIE_PainterCanvas* c = get(AUser);
    if (!isBad(x,y,w,h)) nvgIntersectScissor(c->MContext,c->px(x),c->py(y),fmaxf(w,0.0f) * c->MScale,fmaxf(h,0.0f) * c->MScale);
  }

  //---------- pictures

  SMIE_PicturePtr find(int AWhich) const { return ((AWhich >= 0) && MPictures && MFindPicture) ? MFindPicture(AWhich) : nullptr; }

  bool getPlace(const float* APlace, double* AResult) const {
    if (isBad(APlace[0],APlace[1],APlace[2],APlace[3])) return false;
    AResult[0] = px(APlace[0]);
    AResult[1] = py(APlace[1]);
    AResult[2] = APlace[2] * MScale;
    AResult[3] = APlace[3] * MScale;
    return true;
  }

  static void pictureSize(void* AUser, int AWhich, float* AWidth, float* AHeight) {
    SMIE_PicturePtr picture = get(AUser)->find(AWhich);
    *AWidth = picture ? (float)picture->width : 0.0f;
    *AHeight = picture ? (float)picture->height : 0.0f;
  }

  static void picture(void* AUser, int AWhich, const float* APart, const float* APlace, int AColored) {
    SMIE_PainterCanvas* c = get(AUser);
    SMIE_PicturePtr picture = c->find(AWhich);
    double place[4], part[4];
    if (!picture || !c->getPlace(APlace,place) || isBad(APart[0],APart[1],APart[2],APart[3])) return;
    for (int i=0; i<4; i++) part[i] = APart[i];
    if (APart[2] == 0.0f) { part[0] = part[1] = 0.0; part[2] = picture->width; part[3] = picture->height; }
    float now[6];
    nvgCurrentTransform(c->MContext,now);
    double size = fmax(hypot(now[0],now[1]),hypot(now[2],now[3]));      // it can be scaled
    c->MPictures->drawPart(picture,part,place,size,AColored ? getColor(c->MNow.color) : nvgRGBAf(1,1,1,1));
  }

  static void pixels(void* AUser, const uint32_t* APixels, int AAcross, int ADown, const float* APlace, int ASmooth) {
    SMIE_PainterCanvas* c = get(AUser);
    double place[4];
    if (c->MPictures && c->getPlace(APlace,place)) c->MPictures->drawPixels(APixels,AAcross,ADown,place,ASmooth);
  }

};

//----------------------------------------------------------------------
//
// what the host says about a knob
//
//----------------------------------------------------------------------

class SMIE_SignDrawing {

private:

  static constexpr double SIZE = 11.0;            // units

  // how much room the controller needs, in pixels. it has a dot when there is no room for the letters

  static double getLabelWidth(SAT_Painter* APainter, const SMIE_KnobSign& ASign, double AScale) {
    if (ASign.label.empty()) return 0.0;
    double bounds[4];
    APainter->setTextSize(8.5 * AScale);
    return APainter->getTextBounds(ASign.label.c_str(),bounds) + 6.0 * AScale;
  }

public:

  // the controller is to the left: its name, or a dot. the automation is to the right: a ring, which is filled
  // when it plays, has a dot when it is recorded, and a line across when somebody turns the knob themselves.
  // ARect is in pixels, and AScale is pixels for each unit

  static void draw(SAT_Painter* APainter, SAT_Rect ARect, double AScale, const SMIE_KnobSign& ASign) {
    double r = SIZE * 0.5 * AScale;
    double y = ARect.y + r;
    if (ASign.is_mapped) {
      SAT_Color color = SMIE_FrontTheme::hex(ASign.mapped_color);
      double width = getLabelWidth(APainter,ASign,AScale);
      APainter->setFillColor(color);
      if ((width > 0.0) && (width <= ARect.w * 0.35)) {
        bool is_bright = (color.r * 0.3 + color.g * 0.59 + color.b * 0.11) > 0.5;
        APainter->fillRoundedRect(ARect.x,ARect.y,width,r * 2.0,3.0 * AScale);
        APainter->setTextColor(is_bright ? SAT_Color(0.0,0.0,0.0) : SAT_Color(1.0,1.0,1.0));
        APainter->drawText(ARect.x + 3.0 * AScale,y + 3.0 * AScale,ASign.label.c_str());
      }
      else APainter->fillCircle(ARect.x + r,y,r * 0.7);
    }
    if (ASign.automation != SMIE_KnobSign::NONE) {
      SAT_Color color = SMIE_FrontTheme::hex(ASign.automation_color);
      double x = ARect.x + ARect.w - r;
      APainter->setFillColor(color);
      APainter->setDrawColor(color);
      APainter->setLineWidth(1.5 * AScale);
      if (ASign.automation == SMIE_KnobSign::PLAYING) APainter->fillCircle(x,y,r * 0.75);
      else APainter->drawCircle(x,y,r * 0.65);
      if (ASign.automation == SMIE_KnobSign::RECORDING) APainter->fillCircle(x,y,r * 0.35);
      if (ASign.automation == SMIE_KnobSign::OVERRIDING) APainter->drawLine(x - r * 0.8,y + r * 0.8,x + r * 0.8,y - r * 0.8);
    }
  }

};

//----------------------------------------------------------------------
//
// the front
//
//----------------------------------------------------------------------

class SMIE_FrontDrawing {

protected:

  SMIE_FrontTheme             MTheme      = {};
  std::vector<SMIE_FrontTheme> MBoxThemes = {};         // for boxes with their own colors, and what is in them
  std::vector<SMIE_FrontItem> MAllItems   = {};
  std::vector<SMIE_FrontItem> MItems      = {};         // the ones that can be seen now, where they are now
  SMIE_FrontAreas             MFrontAreas      = {};         // boxes with pages, or that scroll
  std::vector<SMIE_PicturePtr> MPictures  = {};         // the files. nullptr if one can't be read
  double                      MFrontWidth = 0.0;    // in units
  double                      MFrontHeight = 0.0;
  SMIE_KnobSigns*             MSigns      = nullptr;    // what the host says about the knobs, or nullptr

private:

  SMIE_PictureDrawing         MPictureDrawing = {};
  SAT_Painter*                MFrontPainter = nullptr;    // while drawing
  std::vector<SMIE_FrontTheme> MNow          = {};         // both, with the color of the track. the first is MTheme
  const SMIE_FrontTheme*      MColors     = &MTheme;      // the same, for what is being drawn
  double                      MLeft       = 0.0;    // where the front is in the window, in pixels
  double                      MTop        = 0.0;
  double                      MZoom       = 1.0;    // pixels for each unit
  double                      MFrontX     = -1e6;   // the mouse, in units
  double                      MFrontY     = -1e6;
  int                         MTurning    = -1;     // the knob being turned, or -1
  double                      MTurnValue  = 0.0;
  double                      MTurnLength = 200.0;
  bool                        MTurnRight  = false;  // to the right is more. else up
  int                         MPushed     = -1;     // the button being held, or -1
  SMIE_OrderDrag              MOrder      = {};     // the block being dragged, when the knob being turned has blocks
  int                         MPictureItem = -1;    // the picture with a mouse: that has the mouse, or -1
  SMIE_PictureMouse           MPicture    = {};
  bool                        MShift      = false;
  bool                        MCtrl       = false;
  bool                        MListOpen   = false;  // a list to choose from. it is over everything else
  int                         MListKnob   = -1;     // the knob it is for, or -1 when it is the presets
  int                         MListFirst  = 0;      // the first one that can be seen, when there isn't room for all

public:

  virtual ~SMIE_FrontDrawing() {}

//------------------------------
public: // for the one that uses it. knob values are from 0 to 1
//------------------------------

  virtual double      getKnob(int AKnob) = 0;
  virtual void        setKnob(int AKnob, double AValue) = 0;
  virtual void        endKnob(int AKnob) {}                       // the button was released
  virtual double      getKnobDefault(int AKnob) = 0;
  virtual double      getKnobStep(int AKnob) { return 0.0; }      // when it can only be at some places: how far there is between them
  virtual std::string getKnobText(int AKnob, double AValue) = 0;  // "440 Hz"
  virtual void        drawView(const SMIE_FrontItem& AItem, const SMIE_Canvas* ACanvas) = 0;
  virtual SMIE_PicturePtr getViewPicture(int AWhich) { return nullptr; }      // the files that the modules draw
  virtual void        mouseView(const SMIE_FrontItem& AItem, SMIE_PictureMouse* AMouse) {}    // for modules with mouse:
  virtual void        endView(const SMIE_FrontItem& AItem) {}     // the button was released
  virtual void        drawOver(const SMIE_FrontTheme& ATheme) {}  // over everything else, with fillPart and the others

//------------------------------
public: // the same, for the presets. they are numbers from 0
//------------------------------

  virtual int         getNumPresets() { return 0; }
  virtual std::string getPresetName(int APreset) { return ""; }
  virtual int         getPreset() { return -1; }                  // the one that was chosen, or -1
  virtual bool        isPresetChanged() { return false; }         // a knob has been turned since then
  virtual void        choosePreset(int APreset) {}

//------------------------------
public: // from the window. in pixels
//------------------------------

  // as large as there is room for, in the middle

  // the window was opened, or it is another one

  void forgetPictures() { MPictureDrawing.forget(); }

  void drawFront(SAT_Painter* APainter, SAT_Rect ARect, double AMaxZoom=10.0) {
    if ((MFrontWidth <= 0.0) || (MFrontHeight <= 0.0) || (ARect.w < 1.0) || (ARect.h < 1.0)) return;
    MFrontPainter = APainter;
    findSeen();
    MPictureDrawing.begin(APainter);
    MZoom = fmin(fmin(ARect.w / MFrontWidth,ARect.h / MFrontHeight),AMaxZoom);
    MLeft = floor(ARect.x + (ARect.w - MFrontWidth * MZoom) * 0.5);
    MTop = floor(ARect.y + (ARect.h - MFrontHeight * MZoom) * 0.5);
    uint32_t track = 0;
    const uint32_t* color = (MSigns && MSigns->getTrackColor(&track)) ? &track : nullptr;
    MNow.assign(1,MTheme.withTrack(color));
    for (const SMIE_FrontTheme& theme : MBoxThemes) MNow.push_back(theme.withTrack(color));
    fillPart(0,0,MFrontWidth,MFrontHeight,MNow[0].panel);
    for (const SMIE_FrontItem& item : MItems) {
      MColors = getColors(item);
      if (item.is_clipped) MFrontPainter->pushOverlappingClip(getFrontRect(item.clip_x,item.clip_y,item.clip_w,item.clip_h));
      switch (item.kind) {
        case SMIE_FRONT_BOX:  drawBox(item); break;
        case SMIE_FRONT_VIEW: drawPicture(item); break;
        case SMIE_FRONT_KNOB: drawKnob(item); break;
        case SMIE_FRONT_TEXT: drawLabel(item.x,item.y,item.w,item.h,item.text,item.size,MColors->colors[SMIE_THEME_BRIGHT],-1); break;
        case SMIE_FRONT_PRESETS: drawPresets(item); break;
        case SMIE_FRONT_PICTURE: drawPictureFile(item); break;
      }
      if (item.is_clipped) MFrontPainter->popClip();
    }
    for (const SMIE_FrontItem& item : MItems) if (item.owns > 0) drawBar(item);
    drawList();
    MColors = &MNow[0];
    drawOver(MNow[0]);
    MFrontPainter = nullptr;
  }

  //----------

  void setFrontMouse(double AX, double AY) {
    MFrontX = (AX - MLeft) / MZoom;
    MFrontY = (AY - MTop) / MZoom;
  }

  // after MAllItems is changed, or another page is shown

  void findSeen() { MItems = MFrontAreas.getSeen(MAllItems); }

  // before pressFront and the others

  void setFrontKeys(bool AShift, bool ACtrl) { MShift = AShift; MCtrl = ACtrl; }

  void leaveFront() { MFrontX = MFrontY = -1e6; }

  // where the mouse is on the front, in units

  double getFrontX() const { return MFrontX; }
  double getFrontY() const { return MFrontY; }

  double getFrontZoom() const { return MZoom; }

  SAT_Rect getFrontRect(double AX, double AY, double AWidth, double AHeight) const {
    return SAT_Rect(MLeft + AX * MZoom,MTop + AY * MZoom,AWidth * MZoom,AHeight * MZoom);
  }

  //----------

  // the one on top. ATurns: only what can be turned. returns -1 if there is nothing

  int findItem(bool ATurns=false) const {
    if (MListOpen) return -1;
    for (size_t i=MItems.size(); i-- > 0; ) if ((!ATurns || (MItems[i].knob >= 0) || hasMouse(MItems[i])) && isOver(MItems[i])) return (int)i;
    return -1;
  }

  // a hand over the pictures that can be dragged, because nobody can see it on them. it stays while something is turned

  bool wantsHand() const {
    if (isTurning()) return getPicture() != nullptr;
    int index = findItem();
    return (index >= 0) && hasMouse(MItems[index]) && !MFrontAreas.isDragging();
  }

  //----------

  // returns true if something was turned, or will be

  bool pressFront() {
    if (pressList()) return true;
    if (MFrontAreas.press(MItems,MFrontX,MFrontY) >= 0) { findSeen(); return true; }
    int index = findItem(true);
    if (index < 0) return false;
    const SMIE_FrontItem& item = MItems[index];
    if (hasMouse(item)) {
      MPictureItem = index;
      MPicture.press((float)(MFrontX - item.x),(float)(MFrontY - item.y),MShift,MCtrl);
      mouseView(item,&MPicture);
      return true;
    }
    double value = getKnob(item.knob);
    if (item.face == "switch") {
      setKnob(item.knob,(value > 0.5) ? 0.0 : 1.0);
      endKnob(item.knob);
      return true;
    }
    if (item.face == "button") {
      MPushed = item.knob;
      setKnob(item.knob,1.0);
      return true;
    }
    if (hasList(item)) {
      openList(item,item.knob);
      return true;
    }
    bool slider = (item.face == "slider");
    MTurning = item.knob;
    SMIE_OrderBlocks blocks;
    int order[SMIE_MAX_ORDER];
    MOrder.which = -1;
    if (getBlocks(item,&blocks,order)) { MOrder.press(blocks,order,MFrontX,MFrontY); return true; }
    MTurnValue = value;
    MTurnRight = slider && (item.w >= item.h);
    MTurnLength = slider ? fmax(getTravel(item) * MZoom,20.0) : 200.0 * fmin(fmax(MZoom,0.75),2.0);
    return true;
  }

  void moveFront(double ADeltaX, double ADeltaY, bool ASlowly) {
    if (MFrontAreas.isDragging()) { MFrontAreas.move(MItems,MFrontY); findSeen(); return; }
    if (const SMIE_FrontItem* item = getPicture()) {
      MPicture.moveTo((float)(MFrontX - item->x),(float)(MFrontY - item->y),MShift,MCtrl);
      mouseView(*item,&MPicture);
      return;
    }
    if (MTurning < 0) return;
    if (MOrder.which >= 0) {
      SMIE_OrderBlocks blocks;
      int order[SMIE_MAX_ORDER];
      for (const SMIE_FrontItem& item : MItems) {
        if ((item.knob != MTurning) || !getBlocks(item,&blocks,order)) continue;
        if (MOrder.move(blocks,order,MFrontX,MFrontY)) setOrder(MTurning,order,blocks.count);
        return;
      }
      return;
    }
    MTurnValue += (MTurnRight ? ADeltaX : -ADeltaY) / MTurnLength * (ASlowly ? 0.1 : 1.0);
    MTurnValue = fmin(fmax(MTurnValue,0.0),1.0);
    setKnob(MTurning,MTurnValue);
  }

  void releaseFront() {
    MFrontAreas.release();
    if (const SMIE_FrontItem* item = getPicture()) {
      MPicture.release();
      mouseView(*item,&MPicture);
      endView(*item);
    }
    MPictureItem = -1;
    int knob = (MPushed >= 0) ? MPushed : MTurning;
    if (MPushed >= 0) setKnob(MPushed,0.0);
    MPushed = MTurning = MOrder.which = -1;
    if (knob >= 0) endKnob(knob);
  }

  // back to where it was from the beginning

  void doubleClickFront() {
    if (const SMIE_FrontItem* item = getPicture()) { MPicture.clickAgain(); mouseView(*item,&MPicture); return; }
    if (MTurning < 0) return;
    setKnob(MTurning,getKnobDefault(MTurning));
    releaseFront();
  }

  // returns true if it was over something

  bool turnWheel(double ASteps, bool ASlowly) {
    const SMIE_FrontItem* presets = findPresets();
    if (MListOpen) {
      MListFirst -= (ASteps > 0.0) ? 1 : -1;                      // getList keeps it inside
      return true;
    }
    if (presets && isOver(*presets) && !isTurning()) {
      stepPreset((ASteps > 0.0) ? -1 : 1);
      return true;
    }
    int index = findItem(true);
    if (!isTurning() && MFrontAreas.turn(MItems,MFrontX,MFrontY,ASteps,index < 0)) { findSeen(); return true; }
    if ((index < 0) || (MTurning >= 0) || (MItems[index].face == "button")) return false;
    if (hasMouse(MItems[index])) {
      if (MPictureItem >= 0) return true;
      MPicture.turn((float)(MFrontX - MItems[index].x),(float)(MFrontY - MItems[index].y),(float)ASteps,ASlowly,false);
      mouseView(MItems[index],&MPicture);
      endView(MItems[index]);
      return true;
    }
    int knob = MItems[index].knob;
    SMIE_OrderBlocks blocks;
    int order[SMIE_MAX_ORDER];
    if (getBlocks(MItems[index],&blocks,order)) {                 // the one under the mouse is earlier or later
      const int from = blocks.find(MFrontX,MFrontY), to = from + ((ASteps > 0.0) ? -1 : 1);
      if ((to < 0) || (to >= blocks.count)) return true;
      SMIE_MoveInOrder(order,from,to);
      setOrder(knob,order,blocks.count);
      endKnob(knob);
      return true;
    }
    if (hasList(MItems[index])) ASteps = -ASteps;                 // down is the next one, as in the list
    double step = (MItems[index].face == "switch") ? 1.0 : fmax(ASlowly ? 0.005 : 0.03,getKnobStep(knob));
    setKnob(knob,fmin(fmax(getKnob(knob) + ASteps * step,0.0),1.0));
    endKnob(knob);
    return true;
  }

  bool isTurning() const { return (MTurning >= 0) || (MPushed >= 0) || (MPictureItem >= 0) || MFrontAreas.isDragging(); }

  static bool hasMouse(const SMIE_FrontItem& AItem) { return (AItem.kind == SMIE_FRONT_VIEW) && (AItem.face == "mouse"); }

  const SMIE_FrontItem* getPicture() const { return ((MPictureItem >= 0) && (MPictureItem < (int)MItems.size())) ? &MItems[MPictureItem] : nullptr; }

  bool isListOpen() const { return MListOpen; }
  void closeList() { MListOpen = false; }

//------------------------------
private: // blocks that can come in any order. in units
//------------------------------

  // false if it is something else. AList gets which one is in each place

  bool getBlocks(const SMIE_FrontItem& AItem, SMIE_OrderBlocks* ABlocks, int* AList) {
    if ((AItem.kind != SMIE_FRONT_KNOB) || (AItem.face != "order") || (getKnobStep(AItem.knob) <= 0.0)) return false;
    if (getKnobText(AItem.knob,getKnob(AItem.knob)).find(" > ") == std::string::npos) return false;
    const int orders = countValues(AItem.knob);
    SAT_Rect rect = getKnobRect(AItem);
    ABlocks->x = rect.x;
    ABlocks->y = rect.y;
    ABlocks->w = rect.w;
    ABlocks->h = rect.h;
    ABlocks->gap = 12.0;
    for (ABlocks->count = 1; (ABlocks->count < SMIE_MAX_ORDER) && (SMIE_CountOrders(ABlocks->count) < orders); ) ABlocks->count++;
    SMIE_GetOrder((int)floor(getKnob(AItem.knob) / getKnobStep(AItem.knob) + 0.5),ABlocks->count,AList);
    return SMIE_CountOrders(ABlocks->count) == orders;
  }

  void setOrder(int AKnob, const int* AList, int ACount) { setKnob(AKnob,fmin(SMIE_GetOrderNumber(AList,ACount) * getKnobStep(AKnob),1.0)); }

  // the arrows are between them, and the one that is dragged is over the others

  void drawBlocks(const SMIE_FrontItem& AItem, const SMIE_OrderBlocks& ABlocks, const int* AList) {
    const std::string text = getKnobText(AItem.knob,getKnob(AItem.knob));
    std::string names[SMIE_MAX_ORDER];
    size_t begin = 0;
    for (int i=0; (i<ABlocks.count) && (begin <= text.size()); i++) {
      const size_t end = std::min(text.find(" > ",begin),text.size());
      names[i] = text.substr(begin,end - begin);
      begin = end + 3;
    }
    const bool is_mine = (MTurning == AItem.knob) && (MOrder.which >= 0);
    const int over = (isBright(AItem) && !isTurning()) ? ABlocks.find(MFrontX,MFrontY) : -1;
    const double thick = fmin(ABlocks.isWide() ? ABlocks.h : ABlocks.w,ABlocks.isWide() ? 26.0 : 1000.0);
    for (int layer=0; layer<2; layer++) {
      for (int i=0; i<ABlocks.count; i++) {
        const bool is_held = is_mine && (AList[i] == MOrder.which);
        double x, y, w, h;
        ABlocks.getBlock(i,&x,&y,&w,&h);
        if ((layer == 0) && (i + 1 < ABlocks.count)) {
          const double cx = ABlocks.isWide() ? x + w + ABlocks.gap * 0.5 : x + w * 0.5, cy = ABlocks.isWide() ? y + h * 0.5 : y + h + ABlocks.gap * 0.5;
          if (ABlocks.isWide()) drawArrowRight(cx,cy,3.0,MColors->colors[SMIE_THEME_DIM]);
          else drawArrowDown(cx,cy,3.0,MColors->colors[SMIE_THEME_DIM]);
        }
        if (is_held != (layer == 1)) continue;
        if (is_held) ABlocks.getBlock(MOrder.at,&x,&y,&w,&h);
        if (ABlocks.isWide()) { y += (h - thick) * 0.5; h = thick; }
        const bool is_bright = is_held || (i == over);
        fillPart(x,y,w,h,is_held ? MColors->dial : MColors->colors[SMIE_THEME_BACK],4.0);
        framePart(x,y,w,h,is_bright ? MColors->colors[SMIE_THEME_ACCENT] : MColors->line,4.0);
        drawLabel(x + 3.0,y,w - 6.0,h,names[i],12.0,MColors->colors[is_bright ? SMIE_THEME_ACCENT : SMIE_THEME_BRIGHT],0);
      }
    }
  }

//------------------------------
private: // presets and lists. in units
//------------------------------

  static constexpr double LINE = 20.0;            // the height of one in the list

  const SMIE_FrontItem* findPresets() const {
    for (const SMIE_FrontItem& item : MItems) if (item.kind == SMIE_FRONT_PRESETS) return &item;
    return nullptr;
  }

  // the arrows at the ends are as wide as they are high

  static double getArrow(const SMIE_FrontItem& AItem) { return fmin(AItem.h,AItem.w * 0.25); }

  bool isMouseIn(double AX, double AY, double AWidth, double AHeight) const {
    return (MFrontX >= AX) && (MFrontY >= AY) && (MFrontX < AX + AWidth) && (MFrontY < AY + AHeight);
  }

  void stepPreset(int AStep) {
    int count = getNumPresets();
    int now = getPreset();
    if (count > 0) choosePreset((now < 0) ? ((AStep > 0) ? 0 : count - 1) : (now + AStep + count) % count);
  }

  // a knob with only some values can be a list with all of them

  bool hasList(const SMIE_FrontItem& AItem) {
    return (AItem.kind == SMIE_FRONT_KNOB) && (AItem.face == "list") && (getKnobStep(AItem.knob) > 0.005);      // not thousands of them
  }

  // what the open list belongs to

  const SMIE_FrontItem* findListItem() {
    if (MListKnob < 0) return findPresets();
    for (const SMIE_FrontItem& item : MItems) if ((item.knob == MListKnob) && hasList(item)) return &item;
    return nullptr;
  }

  int countValues(int AKnob) { return (int)floor(1.0 / getKnobStep(AKnob) + 1.5); }
  int countList() { return (MListKnob < 0) ? getNumPresets() : countValues(MListKnob); }
  int getChosen() { return (MListKnob < 0) ? getPreset() : (int)floor(getKnob(MListKnob) / getKnobStep(MListKnob) + 0.5); }
  std::string getListName(int ALine) { return (MListKnob < 0) ? getPresetName(ALine) : getKnobText(MListKnob,ALine * getKnobStep(MListKnob)); }

  void choose(int ALine) {
    if (MListKnob < 0) { choosePreset(ALine); return; }
    setKnob(MListKnob,fmin(ALine * getKnobStep(MListKnob),1.0));
    endKnob(MListKnob);
  }

  void openList(const SMIE_FrontItem& AItem, int AKnob) {
    SAT_Rect list;
    MListKnob = AKnob;
    MListFirst = getChosen() - getList(AItem,&list) / 2;          // so the one that is chosen can be seen
    MListOpen = true;
  }

  // below the name if there is room, else as close as it can be. returns how many can be seen

  int getList(const SMIE_FrontItem& AItem, SAT_Rect* ARect) {
    int count = countList();
    int visible = (int)fmin(count,fmax(floor((MFrontHeight - 12.0) / LINE),1.0));
    MListFirst = (int)fmax(fmin(MListFirst,count - visible),0.0);
    double width = fmin(fmax(AItem.w,140.0),MFrontWidth - 4.0);
    double height = visible * LINE + 8.0;
    double x = fmax(fmin(AItem.x,MFrontWidth - width - 2.0),2.0);
    double y = fmax(fmin(AItem.y + AItem.h + 2.0,MFrontHeight - height - 2.0),2.0);
    *ARect = SAT_Rect(x,y,width,height);
    return visible;
  }

  // the line under the mouse. returns -1 if there is nothing

  int findLine(const SMIE_FrontItem& AItem) {
    SAT_Rect list;
    int visible = getList(AItem,&list);
    double y = MFrontY - list.y - 4.0;
    if (!isMouseIn(list.x,list.y,list.w,list.h) || (y < 0.0) || (y >= visible * LINE)) return -1;
    return MListFirst + (int)(y / LINE);
  }

  // returns true if the click was for this. when the list is open, all of them are

  bool pressList() {
    if (MListOpen) {
      const SMIE_FrontItem* open = findListItem();
      if (!open) { MListOpen = false; return false; }
      int line = findLine(*open);
      SAT_Rect list;
      getList(*open,&list);
      if ((line < 0) && isMouseIn(list.x,list.y,list.w,list.h)) return true;    // the edge
      MListOpen = false;
      if (line >= 0) choose(line);
      return true;
    }
    const SMIE_FrontItem* item = findPresets();
    if (!item || !isOver(*item)) return false;
    double arrow = getArrow(*item);
    if (MFrontX < item->x + arrow) stepPreset(-1);
    else if (MFrontX >= item->x + item->w - arrow) stepPreset(1);
    else openList(*item,-1);
    return true;
  }

//------------------------------
protected: // drawing. in units
//------------------------------

  SAT_Painter* getFrontPainter() const { return MFrontPainter; }        // only while drawing

  bool isOver(const SMIE_FrontItem& AItem) const {
    return (MFrontX >= AItem.x) && (MFrontY >= AItem.y) && (MFrontX < AItem.x + AItem.w) && (MFrontY < AItem.y + AItem.h) && AItem.isInClip(MFrontX,MFrontY);
  }

  bool isBright(const SMIE_FrontItem& AItem) const {
    if (isTurning()) return (AItem.knob >= 0) && ((AItem.knob == MTurning) || (AItem.knob == MPushed));
    int index = findItem(true);
    return (index >= 0) && (&MItems[index] == &AItem);
  }

  //----------

  void fillPart(double AX, double AY, double AWidth, double AHeight, SAT_Color AColor, double ARadius=0.0) {
    if ((AWidth <= 0.0) || (AHeight <= 0.0)) return;
    SAT_Rect rect = getFrontRect(AX,AY,AWidth,AHeight);
    double radius = fmin(ARadius * MZoom,fmin(rect.w,rect.h) * 0.5);
    MFrontPainter->setFillColor(AColor);
    if (radius > 0.0) MFrontPainter->fillRoundedRect(rect.x,rect.y,rect.w,rect.h,radius);
    else MFrontPainter->fillRect(rect.x,rect.y,rect.w,rect.h);
  }

  void framePart(double AX, double AY, double AWidth, double AHeight, SAT_Color AColor, double ARadius) {
    SAT_Rect rect = getFrontRect(AX,AY,AWidth,AHeight);
    MFrontPainter->setDrawColor(AColor);
    MFrontPainter->setLineWidth(MZoom);
    MFrontPainter->drawRoundedRect(rect.x,rect.y,rect.w,rect.h,ARadius * MZoom);
  }

  // too long text gets smaller, and then it is cut off

  void drawLabel(double AX, double AY, double AWidth, double AHeight, const std::string& AText, double ASize, SAT_Color AColor, int AAlign) {
    if (AText.empty()) return;
    SAT_Rect rect = getFrontRect(AX,AY,AWidth,AHeight);
    double size = ASize * MZoom;
    double bounds[4];
    MFrontPainter->setTextSize(size);
    double width = MFrontPainter->getTextBounds(AText.c_str(),bounds);
    if (width > rect.w) {
      double smaller = fmax(rect.w / width,0.75);
      size *= smaller;
      width *= smaller;
      MFrontPainter->setTextSize(size);
    }
    double x = rect.x;
    if ((AAlign == 0) && (width < rect.w)) x += (rect.w - width) * 0.5;
    MFrontPainter->setTextColor(AColor);
    MFrontPainter->pushOverlappingClip(rect);
    MFrontPainter->drawText(x,rect.y + rect.h * 0.5 + size * 0.35,AText.c_str());
    MFrontPainter->popClip();
  }

  //----------

  void drawBox(const SMIE_FrontItem& AItem) {
    fillPart(AItem.x,AItem.y,AItem.w,AItem.h,MColors->box,6.0);
    framePart(AItem.x,AItem.y,AItem.w,AItem.h,MColors->line,6.0);
    if (AItem.tabs.empty()) drawLabel(AItem.x + 10.0,AItem.y + 3.0,AItem.w - 20.0,18.0,AItem.text,12.0,MColors->colors[SMIE_THEME_DIM],-1);
    else drawTabs(AItem);
  }

  void drawTabs(const SMIE_FrontItem& AItem) {
    double width = SMIE_FrontAreas::getTabWidth(AItem), height = SMIE_FrontAreas::getTabHeight();
    int now = MFrontAreas.getPage(AItem.owns);
    int over = (MListOpen || isTurning()) ? -1 : SMIE_FrontAreas::findTab(AItem,MFrontX,MFrontY);
    fillPart(AItem.x + 1.0,AItem.y + height - 2.0,AItem.w - 2.0,1.0,MColors->line);
    for (int i=0; i<(int)AItem.tabs.size(); i++) {
      double x = AItem.x + 4.0 + i * width;
      if (i == now) fillPart(x + 6.0,AItem.y + height - 3.0,width - 12.0,2.0,MColors->colors[SMIE_THEME_ACCENT],1.0);
      drawLabel(x + 4.0,AItem.y + 2.0,width - 8.0,height - 5.0,AItem.tabs[i],12.0,MColors->colors[((i == now) || (i == over)) ? SMIE_THEME_BRIGHT : SMIE_THEME_DIM],0);
    }
  }

  // a scroll bar, if there is more than there is room for

  void drawBar(const SMIE_FrontItem& AItem) {
    double x, y, w, h;
    if (!MFrontAreas.getBar(AItem,&x,&y,&w,&h)) return;
    MColors = getColors(AItem);
    if (AItem.is_clipped) MFrontPainter->pushOverlappingClip(getFrontRect(AItem.clip_x,AItem.clip_y,AItem.clip_w,AItem.clip_h));
    bool is_over = !MListOpen && isOver(AItem) && (MFrontX > x - 4.0);
    fillPart(x,y,w,h,is_over ? MColors->colors[SMIE_THEME_DIM] : MColors->line,2.5);
    if (AItem.is_clipped) MFrontPainter->popClip();
  }

  //----------

  // < the name >

  void drawPresets(const SMIE_FrontItem& AItem) {
    double arrow = getArrow(AItem);
    double r = fmin(arrow * 0.22,5.0);
    double y = AItem.y + AItem.h * 0.5;
    bool is_over = !MListOpen && !isTurning() && isOver(AItem);
    SAT_Color bright = MColors->colors[SMIE_THEME_BRIGHT];
    SAT_Color dim = MColors->colors[SMIE_THEME_DIM];
    fillPart(AItem.x,AItem.y,AItem.w,AItem.h,MColors->colors[SMIE_THEME_BACK],4.0);
    framePart(AItem.x,AItem.y,AItem.w,AItem.h,MColors->line,4.0);
    for (int side=0; side<2; side++) {
      double left = side ? AItem.x + AItem.w - arrow : AItem.x;
      double x = left + arrow * 0.5;
      double tip = side ? r * 0.6 : r * -0.6;
      bool is_here = is_over && isMouseIn(left,AItem.y,arrow,AItem.h);
      MFrontPainter->setDrawColor(is_here ? MColors->colors[SMIE_THEME_ACCENT] : dim);
      MFrontPainter->setLineWidth(1.5 * MZoom);
      for (double end : { -r, r }) MFrontPainter->drawLine(MLeft + (x - tip) * MZoom,MTop + (y + end) * MZoom,MLeft + (x + tip) * MZoom,MTop + y * MZoom);
    }
    int now = getPreset();
    std::string name = (now >= 0) ? getPresetName(now) + (isPresetChanged() ? " *" : "") : "Presets";
    drawLabel(AItem.x + arrow,AItem.y,AItem.w - arrow * 2.0,AItem.h,name,12.0,((now >= 0) || is_over || (MListOpen && (MListKnob < 0))) ? bright : dim,0);
  }

  // over everything else

  const SMIE_FrontTheme* getColors(const SMIE_FrontItem& AItem) const { return &MNow[((AItem.theme > 0) && (AItem.theme < (int)MNow.size())) ? AItem.theme : 0]; }

  //----------

  void drawList() {
    const SMIE_FrontItem* item = MListOpen ? findListItem() : nullptr;
    if (!item) MListOpen = false;
    if (!MListOpen) return;
    MColors = getColors(*item);
    SAT_Rect list;
    int visible = getList(*item,&list);
    int over = findLine(*item);
    int now = getChosen();
    fillPart(list.x,list.y,list.w,list.h,MColors->colors[SMIE_THEME_BACK],4.0);
    framePart(list.x,list.y,list.w,list.h,MColors->line,4.0);
    for (int i=0; i<visible; i++) {
      int preset = MListFirst + i;
      double y = list.y + 4.0 + i * LINE;
      if (preset == over) fillPart(list.x + 3.0,y,list.w - 6.0,LINE,MColors->dial,3.0);
      drawLabel(list.x + 12.0,y,list.w - 24.0,LINE,getListName(preset),12.0,MColors->colors[(preset == now) ? SMIE_THEME_ACCENT : SMIE_THEME_BRIGHT],-1);
    }
    int count = countList();
    if (visible < count) {
      double room = list.h - 8.0;
      fillPart(list.x + list.w - 6.0,list.y + 4.0 + room * MListFirst / count,3.0,room * visible / count,MColors->line,1.5);
    }
  }

  //----------

  void drawPicture(const SMIE_FrontItem& AItem) {
    SAT_Rect rect = getFrontRect(AItem.x,AItem.y,AItem.w,AItem.h);
    MFrontPainter->pushOverlappingClip(rect);
    {
      SMIE_PainterCanvas canvas(MFrontPainter,rect.x,rect.y,MZoom,*MColors,&MPictureDrawing,[this](int AWhich) { return getViewPicture(AWhich); });
      SMIE_Canvas functions = canvas.getCanvas();
      functions.mouse_x = (float)(MFrontX - AItem.x);
      functions.mouse_y = (float)(MFrontY - AItem.y);
      functions.mouse_over = !MListOpen && !isTurning() && isOver(AItem);
      functions.mouse_down = (getPicture() == &AItem);
      if (functions.mouse_down) memcpy(functions.mouse_keep,MPicture.keep,sizeof(functions.mouse_keep));
      drawView(AItem,&functions);
    }
    MFrontPainter->popClip();
  }

  //----------

  const SMIE_PicturePtr getFile(const SMIE_FrontItem& AItem) const {
    return ((AItem.picture >= 0) && (AItem.picture < (int)MPictures.size())) ? MPictures[AItem.picture] : nullptr;
  }

  void drawPictureFile(const SMIE_FrontItem& AItem) {
    SAT_Rect rect = getFrontRect(AItem.x,AItem.y,AItem.w,AItem.h);
    MPictureDrawing.draw(getFile(AItem),0,1,rect.x + rect.w * 0.5,rect.y + rect.h * 0.5,rect.w,rect.h);
  }

  // a slider with only one frame: the picture is what moves

  static bool isHandle(const SMIE_FrontItem& AItem, const SMIE_Picture& APicture) {
    if (AItem.face != "slider") return false;
    return (AItem.frames > 0) ? (AItem.frames == 1) : (APicture.countFrames(0) < 8);
  }

  // as large as there is room for across the slider. the length is along it

  static void getHandle(const SMIE_Picture& APicture, bool AIsWide, double AWidth, double AHeight, double* AThick, double* ALength) {
    double shape = AIsWide ? (double)APicture.width / APicture.height : (double)APicture.height / APicture.width;
    double room = AIsWide ? AWidth : AHeight;
    *AThick = AIsWide ? AHeight : AWidth;
    *ALength = *AThick * shape;
    if (*ALength <= room * 0.6) return;
    *ALength = room * 0.6;
    *AThick = *ALength / shape;
  }

  // where the knob itself is, below the title and above the value

  static bool hasValue(const SMIE_FrontItem& AItem) {
    return (AItem.h >= 70.0) && (AItem.face != "switch") && (AItem.face != "button") && (AItem.face != "order") && !isText(AItem);
  }

  // the value is what there is to see

  static bool isText(const SMIE_FrontItem& AItem) { return (AItem.face == "number") || (AItem.face == "list"); }

  static double getTitleHeight(const SMIE_FrontItem& AItem) { return (AItem.h >= 34.0) ? 16.0 : 0.0; }

  static SAT_Rect getKnobRect(const SMIE_FrontItem& AItem) {
    double title = getTitleHeight(AItem);
    return SAT_Rect(AItem.x + 4.0,AItem.y + title + 2.0,AItem.w - 8.0,AItem.h - title - (hasValue(AItem) ? 17.0 : 0.0) - 4.0);
  }

  // how far a slider goes from one end to the other

  double getTravel(const SMIE_FrontItem& AItem) const {
    bool is_wide = (AItem.w >= AItem.h);
    SMIE_PicturePtr picture = getFile(AItem);
    if (!picture) return is_wide ? AItem.w - 22.0 : AItem.h - 50.0;
    SAT_Rect rect = AItem.bare ? SAT_Rect(AItem.x,AItem.y,AItem.w,AItem.h) : getKnobRect(AItem);
    double thick = 0.0, length = 0.0;
    if (isHandle(AItem,*picture)) getHandle(*picture,is_wide,rect.w,rect.h,&thick,&length);
    return (is_wide ? rect.w : rect.h) - length;
  }

  // returns false if there is no picture, and then the ordinary knob is drawn

  bool drawKnobPicture(const SMIE_FrontItem& AItem, double AValue, double AX, double AY, double AWidth, double AHeight) {
    SMIE_PicturePtr picture = getFile(AItem);
    if (!picture) return false;
    double x = MLeft + (AX + AWidth * 0.5) * MZoom;
    double y = MTop + (AY + AHeight * 0.5) * MZoom;
    if (isHandle(AItem,*picture)) {
      bool is_wide = (AItem.w >= AItem.h);
      double thick, length;
      getHandle(*picture,is_wide,AWidth,AHeight,&thick,&length);
      double at = ((is_wide ? AWidth : AHeight) - length) * ((is_wide ? AValue : 1.0 - AValue) - 0.5) * MZoom;
      if (!AItem.bare) {
        SAT_Color dark = MColors->colors[SMIE_THEME_BACK];
        if (is_wide) fillPart(AX,AY + AHeight * 0.5 - 2.0,AWidth,4.0,dark,2.0);
        else fillPart(AX + AWidth * 0.5 - 2.0,AY,4.0,AHeight,dark,2.0);
      }
      if (is_wide) MPictureDrawing.draw(picture,0,1,x + at,y,length * MZoom,thick * MZoom);
      else MPictureDrawing.draw(picture,0,1,x,y + at,thick * MZoom,length * MZoom);
      return true;
    }
    bool is_on = (AItem.face == "switch") || (AItem.face == "button");
    int frames = picture->countFrames(AItem.frames);
    int fx, fy, fw, fh;
    picture->getFrame(0,frames,&fx,&fy,&fw,&fh);
    if ((fw < 1) || (fh < 1)) return true;
    double size = fmin(AWidth / fw,AHeight / fh) * MZoom;
    double angle = ((frames == 1) && (AItem.face == "knob")) ? M_PI * 1.5 * (AValue - 0.5) : 0.0;     // a knob that points up
    double alpha = ((frames == 1) && is_on && (AValue < 0.5)) ? 0.4 : 1.0;
    MPictureDrawing.draw(picture,(int)floor(AValue * (frames - 1) + 0.5),frames,x,y,fw * size,fh * size,angle,alpha);
    return true;
  }

  // the title above, and the value below if there is room. AItem.bare: only the picture, and the value while it is turned

  void drawKnob(const SMIE_FrontItem& AItem) {
    if (AItem.bare && drawKnobPicture(AItem,getKnob(AItem.knob),AItem.x,AItem.y,AItem.w,AItem.h)) {
      drawSign(AItem,0.0);
      if (isText(AItem) || (MTurning == AItem.knob)) {
        double height = fmin(AItem.h,16.0);
        double y = isText(AItem) ? AItem.y + (AItem.h - height) * 0.5 : AItem.y + AItem.h - height;
        if (!isText(AItem)) fillPart(AItem.x,y,AItem.w,height,MColors->colors[SMIE_THEME_BACK],3.0);
        drawLabel(AItem.x + 2.0,y,AItem.w - 4.0,height,getKnobText(AItem.knob,getKnob(AItem.knob)),isText(AItem) ? 12.0 : 10.0,MColors->colors[SMIE_THEME_BRIGHT],0);
      }
      return;
    }
    double value = getKnob(AItem.knob);
    bool bright = isBright(AItem);
    SAT_Color color = MColors->colors[bright ? SMIE_THEME_ACCENT : SMIE_THEME_SECOND];
    SAT_Color dark = MColors->colors[SMIE_THEME_BACK];
    SAT_Color text = MColors->colors[SMIE_THEME_BRIGHT];
    std::string number = getKnobText(AItem.knob,value);
    bool is_number = isText(AItem);
    bool is_list = hasList(AItem);
    bool is_wide = (AItem.face == "slider") && (AItem.w >= AItem.h);
    bool has_value = hasValue(AItem);
    bool in_title = !has_value && bright && ((AItem.face == "slider") || (AItem.face == "knob"));     // no room below: it is where the title was
    double title = getTitleHeight(AItem);
    drawSign(AItem,title);
    if (title > 0.0) drawLabel(AItem.x + 2.0,AItem.y + 1.0,AItem.w - 4.0,title,in_title ? number : AItem.text,11.0,text,0);
    if (has_value) drawLabel(AItem.x + 2.0,AItem.y + AItem.h - 17.0,AItem.w - 4.0,16.0,number,10.0,bright ? text : MColors->colors[SMIE_THEME_DIM],0);

    // what is left, for the knob itself

    SAT_Rect inside = getKnobRect(AItem);
    double x = inside.x, y = inside.y, w = inside.w, h = inside.h;
    double cx = x + w * 0.5;
    double cy = y + h * 0.5;
    if ((w < 4.0) || (h < 4.0)) return;
    SMIE_OrderBlocks blocks;
    int order[SMIE_MAX_ORDER];
    if (getBlocks(AItem,&blocks,order)) { drawBlocks(AItem,blocks,order); return; }

    bool has_picture = drawKnobPicture(AItem,value,x,y,w,h);
    if (is_number) {
      double height = fmin(h,20.0);
      if (!has_picture) fillPart(x,cy - height * 0.5,w,height,dark,3.0);
      double arrow = is_list ? 14.0 : 0.0;
      drawLabel(x + (is_list ? 6.0 : 2.0),cy - height * 0.5,w - (is_list ? 8.0 : 4.0) - arrow,height,number,12.0,bright ? color : text,is_list ? -1 : 0);
      if (is_list) drawArrowDown(x + w - 10.0,cy,3.5,color);
    }
    else if (has_picture) return;
    else if (AItem.face == "slider") {
      double thick = fmin(is_wide ? h : w,18.0);
      SAT_Color part = color;
      part.a = 0.3;
      if (is_wide) {
        double at = (w - 7.0) * value;
        fillPart(x,cy - thick * 0.5,w,thick,dark,3.0);
        fillPart(x,cy - thick * 0.5,at + 3.0,thick,part,3.0);
        fillPart(x + at,cy - thick * 0.5,7.0,thick,color,2.0);
      }
      else {
        double at = (h - 7.0) * (1.0 - value);
        fillPart(cx - thick * 0.5,y,thick,h,dark,3.0);
        fillPart(cx - thick * 0.5,y + at + 4.0,thick,h - at - 4.0,part,3.0);
        fillPart(cx - thick * 0.5,y + at,thick,7.0,color,2.0);
      }
    }
    else if (AItem.face == "switch") {
      bool on = (value > 0.5);
      double height = fmin(h,18.0);
      double width = fmin(w,height * 1.9);
      fillPart(cx - width * 0.5,cy - height * 0.5,width,height,on ? MColors->colors[SMIE_THEME_SECOND] : dark,height * 0.5);
      double r = height * 0.36;
      double left = on ? cx + width * 0.5 - height * 0.5 : cx - width * 0.5 + height * 0.5;
      fillPart(left - r,cy - r,r * 2.0,r * 2.0,bright ? text : (on ? dark : MColors->colors[SMIE_THEME_DIM]),r);
    }
    else if (AItem.face == "button") {
      double height = fmin(h,22.0);
      double width = fmin(w,fmax(height * 1.8,w * 0.6));
      fillPart(cx - width * 0.5,cy - height * 0.5,width,height,(MPushed == AItem.knob) ? MColors->colors[SMIE_THEME_ACCENT] : bright ? MColors->line : dark,4.0);
      framePart(cx - width * 0.5,cy - height * 0.5,width,height,MColors->line,4.0);
    }
    else drawDial(cx,cy,fmin(w,h) * 0.5,value,color);
  }

  //----------

  // below the title, beside the knob. the other kinds are wide, so there it is at the end of the title

  void drawSign(const SMIE_FrontItem& AItem, double ATitle) {
    if (!MSigns) return;
    SMIE_KnobSign sign = MSigns->get(AItem.knob);
    if (sign.isEmpty()) return;
    bool is_dial = (AItem.face != "slider") && !isText(AItem) && (AItem.face != "switch") && (AItem.face != "button") && (AItem.face != "order");
    SMIE_SignDrawing::draw(MFrontPainter,getFrontRect(AItem.x + 1.0,AItem.y + (is_dial ? ATitle + 1.0 : 1.0),AItem.w - 2.0,AItem.h),MZoom,sign);
  }

  //----------

  void drawArrowRight(double AX, double AY, double ASize, SAT_Color AColor) {
    MFrontPainter->setDrawColor(AColor);
    MFrontPainter->setLineWidth(1.5 * MZoom);
    for (double side : { -ASize, ASize }) {
      MFrontPainter->drawLine(MLeft + (AX - ASize * 0.5) * MZoom,MTop + (AY + side) * MZoom,MLeft + (AX + ASize * 0.5) * MZoom,MTop + AY * MZoom);
    }
  }

  void drawArrowDown(double AX, double AY, double ASize, SAT_Color AColor) {
    MFrontPainter->setDrawColor(AColor);
    MFrontPainter->setLineWidth(1.5 * MZoom);
    for (double side : { -ASize, ASize }) {
      MFrontPainter->drawLine(MLeft + (AX + side) * MZoom,MTop + (AY - ASize * 0.5) * MZoom,MLeft + AX * MZoom,MTop + (AY + ASize * 0.5) * MZoom);
    }
  }

  //----------

  void drawDial(double AX, double AY, double ARadius, double AValue, SAT_Color AColor) {
    double x = MLeft + AX * MZoom;
    double y = MTop + AY * MZoom;
    double r = ARadius * MZoom;
    double begin = M_PI * 0.75;                       // down to the left
    double end = begin + M_PI * 1.5 * AValue;
    MFrontPainter->setLineWidth(r * 0.15);
    MFrontPainter->setDrawColor(MColors->colors[SMIE_THEME_BACK]);
    MFrontPainter->drawArc(x,y,r * 0.9,begin,begin + M_PI * 1.5);
    MFrontPainter->setDrawColor(AColor);
    if (AValue > 0.001) MFrontPainter->drawArc(x,y,r * 0.9,begin,end);
    MFrontPainter->setFillColor(MColors->dial);
    MFrontPainter->fillCircle(x,y,r * 0.7);
    MFrontPainter->setDrawColor(MColors->colors[SMIE_THEME_BRIGHT]);
    MFrontPainter->setLineWidth(r * 0.1);
    MFrontPainter->drawLine(x + cos(end) * r * 0.3,y + sin(end) * r * 0.3,x + cos(end) * r * 0.62,y + sin(end) * r * 0.62);
  }

};

//----------------------------------------------------------------------
#endif
