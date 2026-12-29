#ifndef smie_ext_front_included
#define smie_ext_front_included
//----------------------------------------------------------------------

/*
  extension "front": the front of the plugin, as the one who uses it will see it.

  to begin with it is made automatically from the knobs, and the modules that draw. when Edit is on:

  drag                  move. a box takes with it what is inside. hold ctrl to not follow the grid
  drag the lower right corner   change the size. the front itself has one too
  shift + click         select several. or drag a frame around them
  arrows, Delete        move, and take away. what is taken away is still a knob on the plugin
  double-click          write another text
  Colors                for a box, and all that is inside it
  Picture               a file for the knobs that are selected. + Picture is for one behind everything

  when Edit is off, the knobs can be turned. the right button on a knob is for typing a value, and on a picture of
  a sound for another file
*/

#include "app/smie_panel.h"
#include "extensions/smie_ext_pictures.h"
#include "extensions/smie_ext_sounds.h"
#include "front/smie_front.h"
#include "graph/smie_front_layout.h"

//----------------------------------------------------------------------

class SMIE_FrontPanel
: public SMIE_Panel
, public SMIE_FrontDrawing {

private:

  enum Action { NOTHING, MOVE, RESIZE, RESIZE_FRONT, SELECT };

  typedef std::pair<int,int> Item;          // kind and index

  bool              MCanEdit    = true;     // not in a program that is only for playing
  bool              MEdit       = false;
  std::vector<Item> MSelected   = {};
  Action            MAction     = NOTHING;
  bool              MHasMoved   = false;
  double            MStartX     = 0.0;      // where the mouse was, on the front
  double            MStartY     = 0.0;
  double            MStartW     = 0.0;      // the size of the front, or of what is resized
  double            MStartH     = 0.0;
  std::vector<std::pair<Item,SMIE_FrontPlace>> MMoving = {};      // where they were
  uint32_t          MNumViews   = 0;
  int               MTypedKnob  = -1;       // which one a value is typed for
  uint32_t          MWindow     = 0;        // see SMIE_App::window

public:

  SMIE_FrontPanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
    MSigns = &MDocument->signs;
  }

//------------------------------
public: // drawing
//------------------------------

  void draw() override {
    MCanEdit = MApp->findPanel("graph");
    readItems();
    SAT_Rect rect = getRect();
    SAT_Rect bar = SAT_Rect(rect.x,rect.y,rect.w,getBarHeight());
    SAT_Rect front = SAT_Rect(rect.x + S(10),rect.y + bar.h + S(6),rect.w - S(20),rect.h - bar.h - S(16));
    fill(rect,SMIE_ColorBack);
    MTheme = SMIE_GetFrontTheme(MDocument->getTheme(MDocument->graph.info.theme));
    MBoxThemes.clear();
    for (const std::string& name : MDocument->graph.getBoxThemes()) MBoxThemes.push_back(SMIE_GetFrontTheme(MDocument->getTheme(name)));
    if (MApp->window != MWindow) forgetPictures();
    MWindow = MApp->window;
    drawFront(MPainter,front,MApp->scale * 2.0);
    if (MItems.size() <= 1) {
      SAT_Rect middle = getFrontRect(0,0,MFrontWidth,MFrontHeight);
      drawText(middle,MCanEdit ? "put knobs on the plugin, or use modules that draw something" : "this one has nothing to turn",SMIE_ColorDim,0);
    }
    if (MEdit) drawEditing();
    else drawTypedValue();
    drawBar(bar);
    tellChosen();
    if (!MEdit && isHover(front)) describe();
  }

  bool isMoving() override { return MNumViews > 0; }

//------------------------------
public: // SMIE_FrontDrawing
//------------------------------

  double getKnob(int AKnob) override { return MDocument->getKnobValue(AKnob); }

  double getKnobDefault(int AKnob) override {
    const SMIE_Pin* pin = MDocument->getKnobPin(AKnob);
    return pin ? SMIE_ValueToKnob(*pin,pin->value) : 0.0;
  }

  void setKnob(int AKnob, double AValue) override {
    const SMIE_Pin* pin = MDocument->getKnobPin(AKnob);
    if (pin) MDocument->setValue(MDocument->graph.knobs[AKnob].node,*pin,SMIE_KnobToValue(*pin,AValue));
  }

  double getKnobStep(int AKnob) override {
    const SMIE_Pin* pin = MDocument->getKnobPin(AKnob);
    int steps = pin ? SMIE_GetSteps(*pin) : 0;
    return (steps > 0) ? 1.0 / steps : 0.0;
  }

  void endKnob(int AKnob) override { MDocument->endEdit(); }

  std::string getKnobText(int AKnob, double AValue) override {
    const SMIE_Pin* pin = MDocument->getKnobPin(AKnob);
    if (!pin) return "";
    return SMIE_ValuePanel::formatPin(*pin,SMIE_KnobToValue(*pin,AValue)) + (pin->unit.empty() ? "" : " " + pin->unit);
  }

  int         getNumPresets() override           { return MDocument->graph.presets.size(); }
  std::string getPresetName(int APreset) override { return (APreset < getNumPresets()) ? MDocument->graph.presets[APreset] : ""; }
  int         getPreset() override               { return MDocument->getPreset(); }
  bool        isPresetChanged() override         { return !MDocument->isPreset(MDocument->getPreset()); }
  void        choosePreset(int APreset) override { MDocument->choosePreset(APreset); }

  void drawView(const SMIE_FrontItem& AItem, const SMIE_Canvas* ACanvas) override {
    MDocument->engine.draw(AItem.text,ACanvas,AItem.w,AItem.h);
  }

  SMIE_PicturePtr getViewPicture(int AWhich) override { return MApp->getViewPicture(AWhich); }

  void mouseView(const SMIE_FrontItem& AItem, SMIE_PictureMouse* AMouse) override {
    MDocument->sendMouse(AItem.text,AMouse,AItem.w,AItem.h,true);
  }

  void endView(const SMIE_FrontItem& AItem) override { MDocument->endEdit(); }

//------------------------------
public: // mouse
//------------------------------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if ((AButton == SAT_BUTTON_RIGHT) && !MEdit && (MMouse.y >= getRect().y + getBarHeight())) {
      setFrontMouse(MMouse.x,MMouse.y);
      openItemMenu();
      return;
    }
    if ((AButton != SAT_BUTTON_LEFT) || (MMouse.y < getRect().y + getBarHeight())) return;
    setFrontMouse(MMouse.x,MMouse.y);
    setFrontKeys(AState & SAT_STATE_SHIFT,AState & SAT_STATE_CTRL);
    if (!MEdit) { pressFront(); return; }
    MStartX = getFrontX();
    MStartY = getFrontY();
    MHasMoved = false;
    if (isOnCorner(MFrontWidth,MFrontHeight)) {
      startFront();
      MAction = RESIZE_FRONT;
      MStartW = MFrontWidth;
      MStartH = MFrontHeight;
      return;
    }
    const SMIE_FrontItem* one = (MSelected.size() == 1) ? find(MSelected[0]) : nullptr;
    if (one && isOnCorner(one->x + one->w,one->y + one->h)) {
      MAction = RESIZE;
      MStartW = one->w;
      MStartH = one->h;
      return;
    }
    int index = findItem();
    bool shift = (AState & SAT_STATE_SHIFT);
    if ((index >= 0) && isBehindAll(MItems[index])) {           // it can be selected, but not moved
      if (!shift) MSelected = { { MItems[index].kind, MItems[index].index } };
      MAction = SELECT;
      return;
    }
    if (index < 0) {
      if (!shift) MSelected.clear();
      MAction = SELECT;
      return;
    }
    Item item = { MItems[index].kind, MItems[index].index };
    std::vector<Item>::iterator it = std::find(MSelected.begin(),MSelected.end(),item);
    if (shift && (it != MSelected.end())) { MSelected.erase(it); return; }
    if (it == MSelected.end()) {
      if (!shift) MSelected.clear();
      MSelected.push_back(item);
    }
    MAction = MOVE;
    MMoving.clear();
    for (const SMIE_FrontItem& other : MItems) if (isMoved(other)) MMoving.push_back({ { other.kind, other.index }, { true, other.x, other.y, other.w, other.h } });
  }

  //----------

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    setFrontMouse(MMouse.x,MMouse.y);
    setFrontKeys(AState & SAT_STATE_SHIFT,AState & SAT_STATE_CTRL);
    if (!MEdit) { moveFront(ADeltaX,ADeltaY,AState & SAT_STATE_SHIFT); return; }
    if ((MAction == NOTHING) || (MAction == SELECT)) return;
    double dx = getFrontX() - MStartX;
    double dy = getFrontY() - MStartY;
    if (!MHasMoved && (fabs(dx) < 3.0) && (fabs(dy) < 3.0)) return;
    MHasMoved = true;
    double grid = (AState & SAT_STATE_CTRL) ? 1.0 : 5.0;
    if (MAction == RESIZE_FRONT) {
      setFrontSize((float)limit(toGrid(MStartW + dx,grid),50.0,4000.0),(float)limit(toGrid(MStartH + dy,grid),50.0,4000.0));
    }
    if (MAction == RESIZE) {
      startFront();
      SMIE_FrontPlace* place = findPlace(MSelected[0]);
      if (!place) return;
      place->w = (float)fmax(toGrid(place->x + MStartW + dx,grid) - place->x,10.0);
      place->h = (float)fmax(toGrid(place->y + MStartH + dy,grid) - place->y,10.0);
    }
    if (MAction == MOVE) {
      startFront();
      const SMIE_FrontPlace* first = nullptr;                   // the one the mouse holds follows the grid, and the others follow it
      for (const auto& moving : MMoving) if (moving.first == MSelected.back()) first = &moving.second;
      if (!first) return;
      dx = toGrid(first->x + dx,grid) - first->x;
      dy = toGrid(first->y + dy,grid) - first->y;
      for (const auto& moving : MMoving) {
        SMIE_FrontPlace* place = findPlace(moving.first);
        if (!place) continue;
        place->x = moving.second.x + (float)dx;
        place->y = moving.second.y + (float)dy;
      }
    }
    MDocument->changed("front",false);
  }

  //----------

  void mouseRelease(uint32_t AButton) override {
    setFrontMouse(MMouse.x,MMouse.y);
    if (!MEdit) { releaseFront(); return; }
    if (MAction == SELECT) {
      SAT_Rect frame = getSelectFrame();
      if ((frame.w > 3.0) || (frame.h > 3.0)) {
        if (MSelected.size() == 1 && find(MSelected[0]) && isBehindAll(*find(MSelected[0]))) MSelected.clear();
        for (const SMIE_FrontItem& item : MItems) {
          if ((item.x < frame.x) || (item.y < frame.y) || (item.x + item.w > frame.x + frame.w) || (item.y + item.h > frame.y + frame.h)) continue;
          if (!isSelected(item)) MSelected.push_back({ item.kind, item.index });
        }
      }
    }
    MAction = NOTHING;
    MDocument->endEdit();
  }

  //----------

  void mouseDoubleClick() override {
    if (!MEdit) { doubleClickFront(); return; }
    MAction = NOTHING;
    MDocument->endEdit();
    if (MSelected.size() == 1) typeTitle(MSelected[0]);
  }

  void mouseWheel(double ASteps) override {
    setFrontMouse(MMouse.x,MMouse.y);
    if (!MEdit) turnWheel(ASteps,false);
  }

  int32_t getCursorShape() override {
    setFrontMouse(MMouse.x,MMouse.y);
    if (!MEdit) return wantsHand() ? SAT_CURSOR_FINGER : SAT_CURSOR_DEFAULT;
    const SMIE_FrontItem* one = (MSelected.size() == 1) ? find(MSelected[0]) : nullptr;
    bool corner = isOnCorner(MFrontWidth,MFrontHeight) || (one && isOnCorner(one->x + one->w,one->y + one->h));
    return corner ? SAT_CURSOR_ARROW_BOTTOM_RIGHT : SAT_CURSOR_DEFAULT;
  }

//------------------------------
public: // keys
//------------------------------

  bool wantsKeys() override { return true; }

  bool keyPress(const SMIE_Key& AKey) override {
    if (!MEdit || MSelected.empty() || AKey.alt) return false;
    float step = AKey.ctrl ? 1.0f : 5.0f;
    float dx = (AKey.name == "Left") ? -step : (AKey.name == "Right") ? step : 0.0f;
    float dy = (AKey.name == "Up") ? -step : (AKey.name == "Down") ? step : 0.0f;
    if ((dx == 0.0f) && (dy == 0.0f)) return false;
    readItems();
    startFront();
    for (const SMIE_FrontItem& item : MItems) {
      SMIE_FrontPlace* place = isMoved(item) ? findPlace({ item.kind, item.index }) : nullptr;
      if (!place) continue;
      place->x += dx;
      place->y += dy;
    }
    MDocument->changed("front keys",false);
    return true;
  }

  // these must not do something to the graph, when this is where the keys go

  bool getAction(const std::string& AId, std::function<void()>* ARun) override {
    if ((AId == "edit.cut") || (AId == "edit.copy") || (AId == "edit.duplicate")) return true;
    if (AId == "edit.delete") {
      if (MEdit && !MSelected.empty()) *ARun = [this]() { removeSelected(); };
      return true;
    }
    if (AId == "edit.select_all") {
      if (MEdit) *ARun = [this]() {
        readItems();
        MSelected.clear();
        for (const SMIE_FrontItem& item : MItems) if (!isBehindAll(item)) MSelected.push_back({ item.kind, item.index });
      };
      return true;
    }
    return false;
  }

//------------------------------
private: // what is on it
//------------------------------

  void readItems() {
    SMIE_Front front = SMIE_FrontLayout::get(MDocument->graph,MDocument->library);
    MItems = front.items;
    MFrontWidth = front.width;
    MFrontHeight = front.height;
    MPictures.clear();
    for (const std::string& file : front.pictures) MPictures.push_back(readPicture(file));
    MNumViews = 0;
    for (const SMIE_FrontItem& item : MItems) if (item.kind == SMIE_FRONT_VIEW) MNumViews++;
    for (size_t i=MSelected.size(); i-- > 0; ) if (!find(MSelected[i])) MSelected.erase(MSelected.begin() + i);
  }

  SMIE_PicturePtr readPicture(const std::string& AFile) { return MApp->getPicture(AFile); }

  // a picture as large as the front

  bool isBehindAll(const SMIE_FrontItem& AItem) const {
    return (AItem.kind == SMIE_FRONT_PICTURE) && (AItem.x <= 0.0f) && (AItem.y <= 0.0f) && (AItem.x + AItem.w >= MFrontWidth) && (AItem.y + AItem.h >= MFrontHeight);
  }

  // a picture that is as large as the front follows it

  void setFrontSize(float AWidth, float AHeight) {
    SMIE_Graph* graph = &MDocument->graph;
    for (SMIE_FrontPicture& picture : graph->front_pictures) {
      SMIE_FrontPlace* place = &picture.place;
      if ((place->x != 0.0f) || (place->y != 0.0f) || (place->w != graph->front_width) || (place->h != graph->front_height)) continue;
      place->w = AWidth;
      place->h = AHeight;
    }
    graph->front_width = AWidth;
    graph->front_height = AHeight;
  }

  const SMIE_FrontItem* find(const Item& AItem) const {
    for (const SMIE_FrontItem& item : MItems) if ((item.kind == AItem.first) && (item.index == AItem.second)) return &item;
    return nullptr;
  }

  bool isSelected(const SMIE_FrontItem& AItem) const {
    return std::find(MSelected.begin(),MSelected.end(),Item(AItem.kind,AItem.index)) != MSelected.end();
  }

  // selected, or inside a box that is

  bool isMoved(const SMIE_FrontItem& AItem) const {
    if (isSelected(AItem)) return true;
    double x = AItem.x + AItem.w * 0.5;
    double y = AItem.y + AItem.h * 0.5;
    for (const Item& item : MSelected) {
      const SMIE_FrontItem* box = (item.first == SMIE_FRONT_BOX) ? find(item) : nullptr;
      if (box && (x > box->x) && (y > box->y) && (x < box->x + box->w) && (y < box->y + box->h) && (box->w * box->h > AItem.w * AItem.h)) return true;
    }
    return false;
  }

  //----------

  // the automatic one becomes a real one, the first time something is changed

  void startFront() {
    if (MDocument->graph.front_width <= 0.0f) SMIE_FrontLayout::arrange(&MDocument->graph,MDocument->library);
  }

  // in the graph, where it is saved. nullptr if it isn't there

  SMIE_FrontPlace* findPlace(const Item& AItem) {
    SMIE_Graph* graph = &MDocument->graph;
    size_t index = AItem.second;
    if (AItem.first == SMIE_FRONT_KNOB) return (index < graph->knobs.size()) ? &graph->knobs[index].front : nullptr;
    if (AItem.first == SMIE_FRONT_VIEW) {
      const SMIE_FrontItem* item = find(AItem);
      int node = item ? graph->findNode(item->text) : -1;
      return (node >= 0) ? &graph->nodes[node].front : nullptr;
    }
    if (AItem.first == SMIE_FRONT_PRESETS) return &graph->front_presets;
    if (AItem.first == SMIE_FRONT_PICTURE) return (index < graph->front_pictures.size()) ? &graph->front_pictures[index].place : nullptr;
    return (index < graph->front_texts.size()) ? &graph->front_texts[index].place : nullptr;
  }

  // something that can be written

  static bool hasTitle(int AKind) { return (AKind != SMIE_FRONT_VIEW) && (AKind != SMIE_FRONT_PRESETS) && (AKind != SMIE_FRONT_PICTURE); }

  //----------

  void removeSelected() {
    readItems();
    startFront();
    std::vector<int> texts, pictures;
    for (const Item& item : MSelected) {
      if ((item.first == SMIE_FRONT_BOX) || (item.first == SMIE_FRONT_TEXT)) texts.push_back(item.second);
      else if (item.first == SMIE_FRONT_PICTURE) pictures.push_back(item.second);
      else if (findPlace(item)) findPlace(item)->used = false;
    }
    std::sort(texts.begin(),texts.end());
    std::vector<SMIE_FrontText>* list = &MDocument->graph.front_texts;
    for (size_t i=texts.size(); i-- > 0; ) if (texts[i] < (int)list->size()) list->erase(list->begin() + texts[i]);
    std::sort(pictures.begin(),pictures.end());
    std::vector<SMIE_FrontPicture>* files = &MDocument->graph.front_pictures;
    for (size_t i=pictures.size(); i-- > 0; ) if (pictures[i] < (int)files->size()) files->erase(files->begin() + pictures[i]);
    MSelected.clear();
    MDocument->changed("",false);
  }

  //----------

  void addText(bool AIsBox) {
    startFront();
    SMIE_FrontText text;
    text.is_box = AIsBox;
    text.text = AIsBox ? "Box" : "Text";
    text.place = { true, 0.0f, 0.0f, AIsBox ? 150.0f : 100.0f, AIsBox ? 110.0f : 20.0f };
    findRoom(&text.place);
    MDocument->graph.front_texts.push_back(text);
    MSelected = { { AIsBox ? SMIE_FRONT_BOX : SMIE_FRONT_TEXT, (int)MDocument->graph.front_texts.size() - 1 } };
    MDocument->changed("",false);
  }

  //----------

  // the knobs and pictures that aren't there, and the presets

  SMIE_MenuItems getMissing() {
    SMIE_MenuItems result;
    if (MDocument->graph.front_width <= 0.0f) return result;
    if (!MDocument->graph.front_presets.used && !MDocument->graph.presets.empty()) {
      SMIE_MenuItem item;
      item.title = "Presets";
      item.about = "where a preset can be chosen, in the window of the plugin";
      item.run = [this]() {
        SMIE_FrontPlace place = { true, 0.0f, 0.0f, 180.0f, 22.0f };
        findRoom(&place);
        MDocument->graph.front_presets = place;
        MSelected = { { SMIE_FRONT_PRESETS, 0 } };
        MDocument->changed("",false);
      };
      result.push_back(item);
    }
    for (size_t i=0; i<MDocument->graph.knobs.size(); i++) {
      if (MDocument->graph.knobs[i].front.used) continue;
      SMIE_MenuItem item;
      item.title = MDocument->graph.knobs[i].title;
      item.about = "put this knob on the front";
      item.run = [this,i]() {
        const SMIE_Pin* pin = MDocument->getKnobPin(i);
        if (!pin) return;
        SMIE_FrontPlace place = { true, 0.0f, 0.0f, 0.0f, 0.0f };
        SMIE_FrontLayout::getSize(SMIE_FrontLayout::getFace(MDocument->graph.knobs[i],*pin),&place.w,&place.h);
        findRoom(&place);
        MDocument->graph.knobs[i].front = place;
        MSelected = { { SMIE_FRONT_KNOB, (int)i } };
        MDocument->changed("",false);
      };
      result.push_back(item);
    }
    for (const SMIE_Node& node : MDocument->graph.nodes) {
      const SMIE_Module* module = MDocument->findModule(node);
      if (!module || !module->hasView() || node.front.used) continue;
      SMIE_MenuItem item;
      std::string name = node.name;
      float w = module->width;
      float h = module->height;
      item.title = name + " (picture)";
      item.about = "put what this module draws on the front";
      item.run = [this,name,w,h]() {
        int index = MDocument->graph.findNode(name);
        if (index < 0) return;
        SMIE_FrontPlace place = { true, 0.0f, 0.0f, w, h };
        findRoom(&place);
        MDocument->graph.nodes[index].front = place;
        MSelected.clear();
        MDocument->changed("",false);
      };
      result.push_back(item);
    }
    return result;
  }

  // a place where nothing else is, or the front gets higher

  void findRoom(SMIE_FrontPlace* APlace) {
    readItems();
    for (float y=10.0f; ; y+=5.0f) {
      for (float x=10.0f; x + APlace->w + 10.0f <= fmax(MFrontWidth,APlace->w + 20.0f); x+=5.0f) {
        bool free = true;
        for (const SMIE_FrontItem& item : MItems) {
          if (item.kind == SMIE_FRONT_PICTURE) continue;
          if ((x < item.x + item.w) && (x + APlace->w > item.x) && (y < item.y + item.h) && (y + APlace->h > item.y)) { free = false; break; }
        }
        if (!free) continue;
        APlace->x = x;
        APlace->y = y;
        const SMIE_Graph& graph = MDocument->graph;
        setFrontSize(fmaxf(graph.front_width,x + APlace->w + 10.0f),fminf(fmaxf(graph.front_height,y + APlace->h + 10.0f),4000.0f));
        return;
      }
    }
  }

  //----------

  void openPictures(const std::string& ANow, bool ACanRemove, std::function<void(const std::string&)> AThen) {
    MApp->openPopup(MApp->mouse_x,MApp->mouse_y,SMIE_MakePictureMenu(MApp,ANow,ACanRemove ? "None" : "",AThen));
  }

  // behind everything. a small one gets its own size, and a large one is as large as the front

  void addPicture(const std::string& AFile) {
    startFront();
    readItems();
    SMIE_PicturePtr picture = readPicture(AFile);
    if (!picture) return;
    SMIE_FrontPlace place = { true, 0.0f, 0.0f, (float)MFrontWidth, (float)MFrontHeight };
    if ((picture->width < MFrontWidth * 0.7) && (picture->height < MFrontHeight * 0.7)) place = { true, 10.0f, 10.0f, (float)picture->width, (float)picture->height };
    MDocument->graph.front_pictures.push_back({ AFile, place });
    MSelected = { { SMIE_FRONT_PICTURE, (int)MDocument->graph.front_pictures.size() - 1 } };
    MDocument->changed("",false);
  }

  void changePicture(size_t AIndex, const std::string& AFile) {
    if (AIndex < MDocument->graph.front_pictures.size()) MDocument->graph.front_pictures[AIndex].file = AFile;
    MDocument->changed("",false);
  }

  // for all the knobs that are selected

  void changeKnobs(std::function<void(SMIE_Knob*)> AChange) {
    startFront();
    for (const Item& item : MSelected) {
      if ((item.first == SMIE_FRONT_KNOB) && (item.second < (int)MDocument->graph.knobs.size())) AChange(&MDocument->graph.knobs[item.second]);
    }
    MDocument->changed("",false);
  }

  void setKnobPicture(const std::string& AFile) {
    changeKnobs([&AFile](SMIE_Knob* AKnob) {
      if (AKnob->picture != AFile) AKnob->frames = 0;
      if (AFile.empty()) AKnob->bare = false;
      AKnob->picture = AFile;
    });
  }

  //----------

  void setTitle(const Item& AItem, const std::string& AText) {
    size_t index = AItem.second;
    if (!hasTitle(AItem.first)) return;
    if (AItem.first == SMIE_FRONT_KNOB) {
      if (AText.empty() || (index >= MDocument->graph.knobs.size())) return;
      MDocument->graph.knobs[index].title = AText;
      MDocument->changeKnobs();
      return;
    }
    startFront();
    if (index < MDocument->graph.front_texts.size()) MDocument->graph.front_texts[index].text = AText;
    MDocument->changed("",false);
  }

  // the right button

  void openItemMenu() {
    if (isListOpen()) return;
    SMIE_MenuItems items;
    for (size_t i=MItems.size(); i-- > 0; ) {
      const SMIE_FrontItem& item = MItems[i];
      if ((getFrontX() < item.x) || (getFrontY() < item.y) || (getFrontX() >= item.x + item.w) || (getFrontY() >= item.y + item.h)) continue;
      if (item.kind == SMIE_FRONT_VIEW) addFiles(item.text,&items);
      if ((item.knob >= 0) && MDocument->getKnobPin(item.knob)) addValues(item.knob,&items);
      if (!items.empty()) break;
    }
    if (!items.empty()) MApp->openPopup(MApp->mouse_x,MApp->mouse_y,items);
  }

  // the sound files and pictures of the module that draws

  void addFiles(const std::string& ANode, SMIE_MenuItems* AItems) {
    int node = MDocument->graph.findNode(ANode);
    const SMIE_Module* module = (node >= 0) ? MDocument->findModule(MDocument->graph.nodes[node]) : nullptr;
    if (!module) return;
    if ((module->files.size() == 1) && module->pictures.empty()) { *AItems = SMIE_MakeSoundMenu(MApp,ANode,module->files[0]); return; }
    if ((module->pictures.size() == 1) && module->files.empty()) { *AItems = SMIE_MakeModulePictureMenu(MApp,ANode,module->pictures[0]); return; }
    for (const std::string& file : module->files) {
      SMIE_MenuItem item;
      item.title = file;
      item.more = SMIE_MakeSoundMenu(MApp,ANode,file);
      AItems->push_back(item);
    }
    for (const SMIE_ModulePicture& picture : module->pictures) {
      SMIE_MenuItem item;
      item.title = "Picture: " + picture.name;
      item.more = SMIE_MakeModulePictureMenu(MApp,ANode,picture);
      AItems->push_back(item);
    }
  }

  void addValues(int AKnob, SMIE_MenuItems* AItems) {
    SMIE_MenuItem type;
    type.title = "Type a value";
    type.about = "now " + getKnobText(AKnob,getKnob(AKnob));
    type.run = [this,AKnob]() { typeKnob(AKnob); };
    AItems->push_back(type);
    SMIE_MenuItem usual;
    usual.title = "Back to " + getKnobText(AKnob,getKnobDefault(AKnob));
    usual.about = "what the module begins with. double-click does the same";
    usual.run = [this,AKnob]() { setKnob(AKnob,getKnobDefault(AKnob)); endKnob(AKnob); };
    AItems->push_back(usual);
  }

  void typeKnob(int AKnob) {
    const SMIE_Pin* pin = MDocument->getKnobPin(AKnob);
    if (!pin) return;
    float value = SMIE_Graph::getValue(MDocument->graph.nodes[MDocument->graph.findNode(MDocument->graph.knobs[AKnob].node)],*pin);
    std::string now = SMIE_HasNames(*pin) ? SMIE_ShowValue(*pin,value) : SMIE_FloatToText(value);
    MTypedKnob = AKnob;
    startTyping(getTypingName("value"),now,[this,AKnob](const std::string& AText) {
      const SMIE_Pin* pin = MDocument->getKnobPin(AKnob);
      if (pin) MDocument->typeValue(MDocument->graph.knobs[AKnob].node,*pin,AText);
    });
  }

  // where the value is, below the knob

  void drawTypedValue() {
    if (MApp->typing.name != getTypingName("value")) return;
    for (const SMIE_FrontItem& item : MItems) {
      if (item.knob != MTypedKnob) continue;
      SAT_Rect rect = getFrontRect(item.x,item.y,item.w,item.h);
      double width = fmax(rect.w,S(70));
      double height = fmax(getFrontZoom() * 20.0,S(20));
      drawTyping(SAT_Rect(rect.x + (rect.w - width) * 0.5,fmax(rect.y,rect.y2() - height),width,height));
      return;
    }
  }

  void typeTitle(const Item& AItem) {
    const SMIE_FrontItem* item = find(AItem);
    if (item && hasTitle(item->kind)) startTyping(getTypingName("title"),item->text,[this,AItem](const std::string& AText) { setTitle(AItem,AText); });
  }

//------------------------------
private: // drawing
//------------------------------

  static double limit(double AValue, double AMin, double AMax) { return fmin(fmax(AValue,AMin),AMax); }
  static double toGrid(double AValue, double AGrid) { return round(AValue / AGrid) * AGrid; }

  // the handle at a lower right corner

  bool isOnCorner(double AX, double AY) const {
    double size = 10.0 / fmax(getFrontZoom(),0.1) * MApp->scale;
    double x = AX - getFrontX();
    double y = AY - getFrontY();
    return (x < size) && (y < size) && (x > size * -0.4) && (y > size * -0.4);
  }

  SAT_Rect getSelectFrame() const {
    return SAT_Rect(fmin(MStartX,getFrontX()),fmin(MStartY,getFrontY()),fabs(getFrontX() - MStartX),fabs(getFrontY() - MStartY));
  }

  // the panel with the knobs shows them too

  void tellChosen() {
    std::vector<size_t> chosen;
    for (const Item& item : MSelected) if (item.first == SMIE_FRONT_KNOB) chosen.push_back(item.second);
    if (chosen == MApp->chosen_knobs) return;
    MApp->chosen_knobs = chosen;
    MApp->num_inputs++;                             // everything is drawn again
  }

  //----------

  void drawCorner(SAT_Rect ARect, SAT_Color AColor) {
    MPainter->setDrawColor(AColor);
    MPainter->setLineWidth(S(1.5));
    double x = ARect.x + ARect.w;
    double y = ARect.y + ARect.h;
    MPainter->drawLine(x - S(9),y - S(1),x - S(1),y - S(9));
    MPainter->drawLine(x - S(5),y - S(1),x - S(1),y - S(5));
  }

  //----------

  void drawEditing() {
    SAT_Rect all = getFrontRect(0,0,MFrontWidth,MFrontHeight);
    double grid = 20.0 * getFrontZoom();
    SAT_Color dots = SMIE_ColorLine;
    dots.a = 0.25;
    if (grid > 6.0) {
      MPainter->setDrawColor(dots);
      MPainter->setLineWidth(1.0);
      for (double x=grid; x<all.w; x+=grid) MPainter->drawLine(all.x + x,all.y,all.x + x,all.y + all.h);
      for (double y=grid; y<all.h; y+=grid) MPainter->drawLine(all.x,all.y + y,all.x + all.w,all.y + y);
    }
    frame(all,SMIE_ColorLine,S(1));
    drawCorner(all,SMIE_ColorDim);
    setFrontMouse(MMouse.x,MMouse.y);
    int hover = (MAction == NOTHING) ? findItem() : -1;
    for (size_t i=0; i<MItems.size(); i++) {
      const SMIE_FrontItem& item = MItems[i];
      bool selected = isSelected(item);
      if (!selected && ((int)i != hover)) continue;
      SAT_Rect rect = getFrontRect(item.x,item.y,item.w,item.h);
      frame(rect,selected ? SMIE_ColorSignal : SMIE_ColorDim,S(1));
      if (selected && (MSelected.size() == 1)) drawCorner(rect,SMIE_ColorSignal);
    }
    if (MAction == SELECT) {
      SAT_Rect select = getSelectFrame();
      frame(getFrontRect(select.x,select.y,select.w,select.h),SMIE_ColorParam,S(1));
    }
    if (hover >= 0) MApp->hint = "drag to move it, drag the corner to change the size, double-click to change the text";
    else if (isHover(all)) MApp->hint = "drag a frame to select several things. the corner changes the size of the front";
  }

  //----------

  void describe() {
    setFrontMouse(MMouse.x,MMouse.y);
    int index = findItem(true);
    if (index < 0) return;
    int knob = MItems[index].knob;
    if (knob < 0) { MApp->hint = MItems[index].text + ": click and drag in the picture"; return; }
    MApp->hint = MDocument->graph.knobs[knob].title + ": " + getKnobText(knob,getKnob(knob)) + ", " + MDocument->graph.knobs[knob].node + "." + MDocument->graph.knobs[knob].pin;
    std::string sign = MDocument->signs.get(knob).getText();
    if (!sign.empty()) MApp->hint += ". in the host: " + sign;
  }

  //----------

  // what can be done with the one that is selected is on a line of its own

  double getBarHeight() const { return MCanEdit ? S(MEdit ? 62 : 34) : 0.0; }

  void drawBar(SAT_Rect ARect) {
    if (!MCanEdit) return;
    fill(ARect,SMIE_ColorPanel);
    double x = ARect.x + S(8);
    double y = ARect.y + S(6);
    auto button = [&](const std::string& ATitle, const std::string& AHint, std::function<void()> AClick, bool AIsOn=false, bool AIsEnabled=true) {
      SAT_Rect rect = SAT_Rect(x,y,textWidth(ATitle,S(12)) + S(20),S(22));
      drawButton(rect,ATitle,AClick,AIsOn,0,AIsEnabled);
      hint(rect,AHint);
      x += rect.w + S(5);
    };
    button("Edit","change where things are. when it is off, the knobs can be turned",[this]() {
      releaseFront();
      closeList();
      MEdit = !MEdit;
      MSelected.clear();
    },MEdit);
    if (!MEdit) return;
    bool automatic = (MDocument->graph.front_width <= 0.0f);
    button("Automatic","forget the changes, and let smie make the front from the knobs",[this]() {
      SMIE_FrontLayout::clear(&MDocument->graph);
      for (SMIE_Knob& knob : MDocument->graph.knobs) {
        knob.face = knob.picture = "";
        knob.frames = 0;
        knob.bare = false;
      }
      MSelected.clear();
      MDocument->changed("",false);
    },automatic);
    SMIE_MenuItems missing = getMissing();
    if (missing.empty()) missing.push_back({ MDocument->graph.knobs.empty() ? "There are no knobs yet: right-click a param in the inspector" : "All the knobs and pictures are on the front" });
    if (MDocument->graph.presets.empty()) {
      missing.push_back({ "Presets: save one in the panel Knobs first" });
      missing.back().line = true;
    }
    button("+ Text","a new text",[this]() { addText(false); });
    button("+ Box","a frame around some knobs",[this]() { addText(true); });
    SMIE_App* app = MApp;
    button("+ Knob","knobs, pictures and presets that aren't on the front",[app,missing]() { app->openPopup(app->mouse_x,app->mouse_y,missing); });
    button("+ Picture","a .png or .jpg file, behind everything else. the menu has what is in pictures/",[this]() { openPictures("",false,[this](const std::string& AFile) { addPicture(AFile); }); });
    x = ARect.x + S(8);
    y += S(28);
    if (MSelected.empty()) {
      drawText(SAT_Rect(x,y,ARect.w - S(16),S(22)),"select something on the front to change it",SMIE_ColorDim);
      return;
    }
    const SMIE_Knob* knob = nullptr;                          // the first one that is selected
    int num_knobs = 0;
    for (const Item& chosen : MSelected) {
      if ((chosen.first != SMIE_FRONT_KNOB) || (chosen.second >= (int)MDocument->graph.knobs.size())) continue;
      if (num_knobs++ == 0) knob = &MDocument->graph.knobs[chosen.second];
    }
    std::string picture = knob ? knob->picture : "";
    auto drawKnobButtons = [&]() {
      if (!knob) return;
      button("Picture" + (picture.empty() ? "" : ": " + std::filesystem::path(picture).filename().string()),"a .png or .jpg file with this knob in it, once or in many frames. all the knobs that are selected get it",[this,picture]() {
        openPictures(picture,true,[this](const std::string& AFile) { setKnobPicture(AFile); });
      },!picture.empty());
      if (picture.empty()) return;
      SMIE_PicturePtr file = readPicture(picture);
      SAT_Rect rect = SAT_Rect(x,y,S(40),S(22));
      drawEdit(rect,"frames",std::to_string(file ? file->countFrames(knob->frames) : knob->frames),[this](const std::string& AText) {
        float frames = 0.0f;
        if (!SMIE_ParseFloat(AText,&frames) || !(frames >= 0.0f) || !(frames <= 10000.0f)) { MDocument->fail("a picture has from 1 to 10000 frames, or 0 when its shape says it"); return; }
        changeKnobs([frames](SMIE_Knob* AKnob) { AKnob->frames = (int)frames; });
      });
      hint(rect,"how many frames there are in the picture, above or beside each other. 0 = its shape says it, when they are square");
      drawText(SAT_Rect(rect.x + rect.w + S(5),y,S(45),S(22)),"frames",SMIE_ColorDim);
      x += S(95);
      bool bare = knob->bare;
      button("Text","the title and the value around the picture",[this,bare]() { changeKnobs([bare](SMIE_Knob* AKnob) { AKnob->bare = !bare; }); },!bare);
    };
    if (MSelected.size() > 1) {
      drawKnobButtons();
      button("Remove","take them away from the front. the plugin still has the knobs",[this]() { removeSelected(); });
      return;
    }
    Item selected = MSelected[0];
    const SMIE_FrontItem* item = find(selected);
    if (!item) return;
    if (hasTitle(item->kind)) {
      double width = fmin(S(130),ARect.x + ARect.w - x - S(8));
      if (width < S(30)) return;
      drawEdit(SAT_Rect(x,y,width,S(22)),"title",item->text,[this,selected](const std::string& AText) { setTitle(selected,AText); });
      x += width + S(5);
    }
    if (item->kind == SMIE_FRONT_KNOB) {
      std::string face = item->face;
      button(face,"how it looks: knob, slider, number, switch or button",[this,selected,face]() { changeFace(selected,face); });
      drawKnobButtons();
    }
    if (item->kind == SMIE_FRONT_PICTURE) {
      size_t index = selected.second;
      std::string file = (index < MDocument->graph.front_pictures.size()) ? MDocument->graph.front_pictures[index].file : "";
      button("Picture: " + std::filesystem::path(file).filename().string(),"choose another file",[this,index,file]() {
        openPictures(file,false,[this,index](const std::string& AFile) { changePicture(index,AFile); });
      });
      button("Fill","as large as the front",[this,index]() {
        SMIE_Graph* graph = &MDocument->graph;
        if (index < graph->front_pictures.size()) graph->front_pictures[index].place = { true, 0.0f, 0.0f, graph->front_width, graph->front_height };
        MDocument->changed("",false);
      },isBehindAll(*item));
    }
    if (item->kind == SMIE_FRONT_TEXT) {
      button("A-","smaller letters",[this,selected]() { changeSize(selected,1.0f / 1.2f); });
      button("A+","larger letters",[this,selected]() { changeSize(selected,1.2f); });
    }
    if (item->kind == SMIE_FRONT_BOX) {
      size_t index = selected.second;
      std::string theme = (index < MDocument->graph.front_texts.size()) ? MDocument->graph.front_texts[index].theme : "";
      button("Colors" + (theme.empty() ? "" : ": " + theme),"other colors for this box, and all that is in it",[this,index,theme]() {
        MApp->openThemes(theme,[this,index](const std::string& AName) { setBoxTheme(index,AName); },"as around it");
      },!theme.empty());
    }
    button("Remove","take it away from the front. the plugin still has the knob",[this]() { removeSelected(); });
  }

  //----------

  // the next kind

  void changeFace(const Item& AItem, const std::string& AFace) {
    const SMIE_Strings& faces = SMIE_FrontLayout::getFaces();
    size_t index = std::find(faces.begin(),faces.end(),AFace) - faces.begin();
    SMIE_FrontLayout::setFace(&MDocument->graph,MDocument->library,AItem.second,faces[(index + 1) % faces.size()]);
    MDocument->changed("",false);
  }

  void setBoxTheme(size_t AIndex, const std::string& ATheme) {
    startFront();
    if ((AIndex >= MDocument->graph.front_texts.size()) || !MDocument->graph.front_texts[AIndex].is_box) return;
    MDocument->graph.front_texts[AIndex].theme = ATheme;
    MDocument->changed("",false);
  }

  void changeSize(const Item& AItem, float AFactor) {
    startFront();
    if (AItem.second >= (int)MDocument->graph.front_texts.size()) return;
    SMIE_FrontText* text = &MDocument->graph.front_texts[AItem.second];
    text->size = roundf((float)limit(text->size * AFactor,6.0,150.0));
    text->place.h = fmaxf(text->place.h,ceilf(text->size * 1.4f));
    MDocument->changed("",false);
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupFront(SMIE_App* AApp) {
  AApp->addPanel("front","Front",new SMIE_FrontPanel(AApp));
}

//----------------------------------------------------------------------
#endif
