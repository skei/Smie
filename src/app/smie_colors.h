#ifndef smie_colors_included
#define smie_colors_included
//----------------------------------------------------------------------

/*
  the colors everything in the window is drawn with. they are from the theme, see core/smie_theme.h.
  SMIE_UseTheme is called each time before something is drawn
*/

#include "sat.h"
#include "core/smie_theme.h"
#include "front/smie_front.h"

//----------------------------------------------------------------------

static SAT_Color SMIE_ColorBack     = {};
static SAT_Color SMIE_ColorPanel    = {};
static SAT_Color SMIE_ColorBar      = {};
static SAT_Color SMIE_ColorButton   = {};
static SAT_Color SMIE_ColorHover    = {};
static SAT_Color SMIE_ColorNode     = {};
static SAT_Color SMIE_ColorLine     = {};
static SAT_Color SMIE_ColorText     = {};
static SAT_Color SMIE_ColorDim      = {};
static SAT_Color SMIE_ColorSignal   = {};
static SAT_Color SMIE_ColorParam    = {};
static SAT_Color SMIE_ColorSpectrum = {};
static SAT_Color SMIE_ColorPicture  = {};
static SAT_Color SMIE_ColorValues   = {};
static SAT_Color SMIE_ColorError    = {};
static SAT_Color SMIE_ColorWord     = {};   // the rest are for code
static SAT_Color SMIE_ColorNumber   = {};
static SAT_Color SMIE_ColorString   = {};
static SAT_Color SMIE_ColorSection  = {};
static SAT_Color SMIE_ColorComment  = {};
static SAT_Color SMIE_ColorMarked   = {};
static SAT_Color SMIE_ColorWrong    = {};   // behind a line with a mistake

static SMIE_FrontTheme SMIE_GraphTheme = {};  // for the pictures in the graph, and in panels from extensions

//----------------------------------------------------------------------

inline SMIE_FrontTheme SMIE_GetGraphTheme(SMIE_KnobSigns* ASigns) {
  uint32_t track = 0;
  return SMIE_GraphTheme.withTrack(ASigns->getTrackColor(&track) ? &track : nullptr);
}

//----------

inline SMIE_FrontTheme SMIE_GetFrontTheme(const SMIE_Theme& ATheme) {
  SMIE_FrontTheme result;
  static const char* names[] = { "back", "dim", "bright", "accent", "second" };
  for (int i=0; i<5; i++) result.colors[i] = SMIE_FrontTheme::hex(ATheme.getColor("front",names[i]));
  for (int i=0; i<9; i++) if (ATheme.isTrack(i)) result.from_track.push_back(i);
  result.panel = SMIE_FrontTheme::hex(ATheme.getColor("front","panel"));
  result.box   = SMIE_FrontTheme::hex(ATheme.getColor("front","box"));
  result.line  = SMIE_FrontTheme::hex(ATheme.getColor("front","line"));
  result.dial  = SMIE_FrontTheme::hex(ATheme.getColor("front","dial"));
  return result;
}

//----------

inline void SMIE_UseTheme(const SMIE_Theme& ATheme) {
  static const struct { const char* name; SAT_Color* color; } items[] = {
    { "back", &SMIE_ColorBack }, { "panel", &SMIE_ColorPanel }, { "bar", &SMIE_ColorBar }, { "button", &SMIE_ColorButton },
    { "hover", &SMIE_ColorHover }, { "node", &SMIE_ColorNode }, { "line", &SMIE_ColorLine }, { "text", &SMIE_ColorText },
    { "dim", &SMIE_ColorDim }, { "signal", &SMIE_ColorSignal }, { "param", &SMIE_ColorParam }, { "spectrum", &SMIE_ColorSpectrum }, { "picture", &SMIE_ColorPicture }, { "values", &SMIE_ColorValues }, { "error", &SMIE_ColorError },
    { "word", &SMIE_ColorWord }, { "number", &SMIE_ColorNumber }, { "string", &SMIE_ColorString }, { "section", &SMIE_ColorSection },
    { "comment", &SMIE_ColorComment }, { "marked", &SMIE_ColorMarked }, { "wrong", &SMIE_ColorWrong }
  };
  for (const auto& item : items) *item.color = SMIE_FrontTheme::hex(ATheme.getColor("editor",item.name));
  SMIE_GraphTheme = SMIE_GetFrontTheme(ATheme);
}

//----------------------------------------------------------------------
#endif
