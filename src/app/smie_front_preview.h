#ifndef smie_front_preview_included
#define smie_front_preview_included
//----------------------------------------------------------------------

/*
  draws the front of a graph that isn't open, for the panel under the list of files. nothing on it can be turned.
  the knobs are where they are in the file, and what modules draw is there when SMIE_Previews has compiled it
*/

#include "app/smie_picture_files.h"
#include "app/smie_preview.h"
#include "app/smie_panel.h"
#include "front/smie_front.h"

//----------------------------------------------------------------------

class SMIE_FrontPreview
: public SMIE_FrontDrawing {

private:

  SMIE_App*             MApp      = nullptr;
  SMIE_Document*        MDocument = nullptr;
  const SMIE_Preview*   MPreview  = nullptr;    // only while drawing
  SMIE_PictureFiles     MFiles    = {};         // not the ones of the app, because nobody should be told that one is missing here
  uint32_t              MWindow   = 0;          // see SMIE_App::window

public:

  SMIE_FrontPreview(SMIE_App* AApp) {
    MApp = AApp;
    MDocument = &AApp->document;
  }

  // each second. true if it must be drawn again

  bool timer() { return MFiles.timer(); }

  //----------

  void draw(SAT_Painter* APainter, SAT_Rect ARect, const SMIE_Preview& APreview) {
    if (MApp->window != MWindow) forgetPictures();
    MWindow = MApp->window;
    MPreview = &APreview;
    const SMIE_Front& front = APreview.front;
    MAllItems = front.items;
    MFrontWidth = front.width;
    MFrontHeight = front.height;
    MFrontAreas = SMIE_FrontAreas();            // the first page of each box
    MTheme = getTheme(APreview.graph.info.theme);
    MBoxThemes.clear();
    for (const std::string& name : front.themes) MBoxThemes.push_back(getTheme(name));
    MPictures.clear();
    for (const std::string& file : front.pictures) MPictures.push_back(readPicture(file));
    drawFront(APainter,ARect,MApp->scale);
    MPreview = nullptr;
  }

//------------------------------
private:
//------------------------------

  SMIE_FrontTheme getTheme(const std::string& AName) {
    std::error_code ec;
    bool is_there = std::filesystem::exists(MDocument->getFolders().find("themes",AName + ".cfg"),ec);
    return SMIE_GetFrontTheme(MDocument->getTheme(is_there ? AName : ""));
  }

  SMIE_PicturePtr readPicture(const std::string& AFile) {
    std::string error;
    return MFiles.get(MDocument->findPicture(AFile),&error);
  }

  // as it is shown on the knob. false if there is no such pin

  bool getPin(int AKnob, SMIE_Pin* APin) const {
    const SMIE_Graph& graph = MPreview->graph;
    const SMIE_Knob& knob = graph.knobs[AKnob];
    const SMIE_Pin* pin = SMIE_FrontLayout::findPin(graph,MDocument->library,knob);
    if (!pin) return false;
    *APin = *pin;
    knob.changePin(APin);
    return true;
  }

//------------------------------
public: // SMIE_FrontDrawing
//------------------------------

  double getKnob(int AKnob) override {
    SMIE_Pin pin;
    if (!getPin(AKnob,&pin)) return 0.0;
    const SMIE_Graph& graph = MPreview->graph;
    return SMIE_ValueToKnob(pin,SMIE_Graph::getValue(graph.nodes[graph.findNode(graph.knobs[AKnob].node)],pin));
  }

  double getKnobDefault(int AKnob) override {
    SMIE_Pin pin;
    return getPin(AKnob,&pin) ? SMIE_ValueToKnob(pin,pin.value) : 0.0;
  }

  double getKnobStep(int AKnob) override {
    SMIE_Pin pin;
    int steps = getPin(AKnob,&pin) ? SMIE_GetSteps(pin) : 0;
    return (steps > 0) ? 1.0 / steps : 0.0;
  }

  std::string getKnobText(int AKnob, double AValue) override {
    SMIE_Pin pin;
    if (!getPin(AKnob,&pin)) return "";
    return SMIE_ValuePanel::formatPin(pin,SMIE_KnobToValue(pin,AValue)) + (pin.unit.empty() ? "" : " " + pin.unit);
  }

  void setKnob(int AKnob, double AValue) override {}

  int         getNumPresets() override            { return MPreview->graph.presets.size(); }
  std::string getPresetName(int APreset) override { return (APreset < getNumPresets()) ? MPreview->graph.presets[APreset] : ""; }

  void drawView(const SMIE_FrontItem& AItem, const SMIE_Canvas* ACanvas) override {
    if (MPreview->program) MPreview->program->draw(AItem.text,ACanvas,AItem.w,AItem.h);
  }

  SMIE_PicturePtr getViewPicture(int AWhich) override {
    std::string file = MPreview->program ? MPreview->program->getPicture(AWhich) : "";
    return file.empty() ? nullptr : readPicture(file);
  }

};

//----------------------------------------------------------------------
#endif
