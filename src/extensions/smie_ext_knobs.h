#ifndef smie_ext_knobs_included
#define smie_ext_knobs_included
//----------------------------------------------------------------------

/*
  extension "knobs": the knobs of the plugin. how large they can be is chosen in the menu on the right button.
  drag up and down. shift is slower, double-click gives the default.
  above them are the presets: the knobs saved under a name. they are a part of the graph.
  the ones that are selected on the front, or in the graph, have a frame
*/

#include "app/smie_panel.h"
#include "graph/smie_front_layout.h"

//----------------------------------------------------------------------

class SMIE_KnobsPanel
: public SMIE_ValuePanel {

public:

  SMIE_KnobsPanel(SMIE_App* AApp)
  : SMIE_ValuePanel(AApp) {
  }

  //----------

  void draw() override {
    MKnobs.clear();
    SAT_Rect rect = getRect();
    size_t count = MDocument->graph.knobs.size();
    if (count == 0) {
      drawText(rect,"this graph has no knobs",SMIE_ColorDim,0);
      return;
    }

    // the number of columns that gives the largest knobs. when several do, the one with the fewest rows

    const Size& largest = getSizes()[getSize()];
    double bar = S(32);
    double least = S(84);
    size_t columns = 1;
    double best = 0.0;
    for (size_t c=1; c<=count; c++) {
      size_t rows = (count + c - 1) / c;
      double size = getDial(fmin(rect.w / c,S(largest.width)),fmin(fmax((rect.h - bar) / rows,least),S(largest.height)));
      if (size >= best - 0.01) { best = fmax(size,best); columns = c; }
    }
    size_t rows = (count + columns - 1) / columns;
    double width = fmin(rect.w / columns,S(largest.width));
    double height = fmin(fmax((rect.h - bar) / rows,least),S(largest.height));
    double left = rect.x + (rect.w - width * columns) * 0.5;
    double top = beginScroll() + bar;
    MContentHeight = height * rows + bar;
    if (MContentHeight < rect.h) top += (rect.h - MContentHeight) * 0.5;
    for (size_t i=0; i<count; i++) {
      drawKnob(i,SAT_Rect(left + (i % columns) * width,top + (i / columns) * height,width,height));
    }
    drawPresets(SAT_Rect(rect.x,rect.y,rect.w,bar));
  }

private:

  struct Size {
    const char* name;
    double      width;        // of one knob, with its name and value
    double      height;
  };

  std::vector<std::pair<SAT_Rect,size_t>> MKnobs = {};       // where they are, and which ones
  SAT_Rect    MBar        = {};                               // the presets. it is over the knobs, when they are scrolled

  //----------

  static const std::vector<Size>& getSizes() {
    static const std::vector<Size> sizes = { { "small", 86, 104 }, { "medium", 104, 136 }, { "large", 170, 190 }, { "as large as there is room for", 1e6, 1e6 } };
    return sizes;
  }

  size_t getSize() const { return std::min((size_t)MApp->knob_size,getSizes().size() - 1); }

  // the dial, between the name and the value

  double getDial(double AWidth, double AHeight) const { return fmin(AWidth,AHeight - S(48)) * 0.8; }

  //----------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (AButton != SAT_BUTTON_RIGHT) return;
    if (isHover(MBar)) { openPresets(); return; }
    for (const auto& knob : MKnobs) if (isHover(knob.first)) { openMenu(knob.second); return; }
    if (!MKnobs.empty()) MApp->openPopup(MMouse.x,MMouse.y,makeSizeMenu());
  }

  void mouseWheel(double ASteps) override {
    if (isHover(MBar)) MDocument->stepPreset((ASteps > 0.0) ? -1 : 1);
    else SMIE_ValuePanel::mouseWheel(ASteps);
  }

  void mouseDoubleClick() override {
    if (isHover(MBar)) return;
    for (const auto& knob : MKnobs) if (isHover(SAT_Rect(knob.first.x,knob.first.y,knob.first.w,S(24)))) { typeTitle(knob.second); return; }
    SMIE_ValuePanel::mouseDoubleClick();
  }

  //----------

  // < the name >

  void drawPresets(SAT_Rect ARect) {
    MBar = ARect;
    fill(ARect,SMIE_ColorPanel);
    double width = fmin(ARect.w - S(12),S(320));
    SAT_Rect name = SAT_Rect(ARect.x + (ARect.w - width) * 0.5 + S(24),ARect.y + S(6),width - S(48),S(20));
    addArea(ARect,[]() {});                                   // not the knobs behind it
    if (MApp->typing.name == getTypingName("preset")) { drawTyping(name); return; }
    int now = MDocument->getPreset();
    bool is_changed = (now >= 0) && !MDocument->isPreset(now);
    bool has_presets = !MDocument->graph.presets.empty();
    std::string text = (now >= 0) ? MDocument->graph.presets[now] + (is_changed ? " (changed)" : "") : has_presets ? "presets" : "no presets";
    drawButton(SAT_Rect(name.x - S(24),name.y,S(20),name.h),"<",[this]() { MDocument->stepPreset(-1); },false,0,has_presets);
    drawButton(name,text,[this]() { openPresets(); });
    drawButton(SAT_Rect(name.x + name.w + S(4),name.y,S(20),name.h),">",[this]() { MDocument->stepPreset(1); },false,0,has_presets);
    hint(name,"presets: the knobs under a name. they are in the graph, and in the plugin you export");
  }

  //----------

  void openPresets() {
    int now = MDocument->getPreset();
    std::string name = (now >= 0) ? MDocument->graph.presets[now] : "";
    SMIE_MenuItems items;
    for (size_t i=0; i<MDocument->graph.presets.size(); i++) {
      SMIE_MenuItem item;
      item.title = MDocument->graph.presets[i];
      item.checked = ((int)i == now);
      item.run = [this,i]() { MDocument->choosePreset(i); };
      items.push_back(item);
    }
    SMIE_MenuItem add;
    add.title = "Save as new";
    add.about = "a new preset with the knobs as they are now";
    add.line = !items.empty();
    add.run = [this]() { typePreset(""); };
    items.push_back(add);
    if (now >= 0) {
      SMIE_MenuItem save;
      save.title = "Save";
      save.about = "the knobs as they are now, in '" + name + "'";
      save.enabled = !MDocument->isPreset(now);
      save.run = [this,name]() { MDocument->savePreset(name); };
      items.push_back(save);
      SMIE_MenuItem rename;
      rename.title = "Rename";
      rename.about = "another name for '" + name + "'";
      rename.run = [this,name]() { typePreset(name); };
      items.push_back(rename);
      SMIE_MenuItem remove;
      remove.title = "Delete";
      remove.about = "'" + name + "' is removed from the graph. the knobs stay as they are";
      remove.run = [this,name]() { int index = MDocument->graph.findPreset(name); if (index >= 0) MDocument->removePreset(index); };
      items.push_back(remove);
    }
    MApp->openPopup(MMouse.x,MMouse.y,items);
  }

  // AOld: gets a new name. empty = a new preset

  void typePreset(const std::string& AOld) {
    startTyping(getTypingName("preset"),AOld,[this,AOld](const std::string& AText) {
      if (AText.empty()) return;
      if (AOld.empty() && (MDocument->graph.findPreset(AText) >= 0)) { MDocument->fail("there is already a preset called '" + AText + "'"); return; }
      int index = MDocument->graph.findPreset(AOld);
      if (AOld.empty()) MDocument->savePreset(AText);
      else if (index >= 0) MDocument->renamePreset(index,AText);
    });
  }

  //----------

  SMIE_MenuItems makeSizeMenu() {
    SMIE_MenuItems items;
    for (size_t i=0; i<getSizes().size(); i++) {
      SMIE_MenuItem item;
      item.title = getSizes()[i].name;
      item.about = "how large the knobs in this panel can be. they are smaller when there isn't room for all of them";
      item.checked = (i == getSize());
      item.run = [this,i]() { MApp->knob_size = (int)i; MApp->saveLayout(); };
      items.push_back(item);
    }
    return items;
  }

  void openMenu(size_t AIndex) {
    if (AIndex >= MDocument->graph.knobs.size()) return;
    std::string node = MDocument->graph.knobs[AIndex].node;
    std::string pin_name = MDocument->graph.knobs[AIndex].pin;
    const SMIE_Pin* pin = MDocument->getKnobPin(AIndex);
    if (!pin) return;
    SMIE_MenuItem find;
    find.title = "Find in the graph";
    find.about = "this knob belongs to " + node;
    find.run = [this,node]() { MApp->showPanel("graph"); MDocument->showNode(node); };
    SMIE_MenuItem name;
    name.title = "Rename";
    name.about = "the name in the DAW too. double-click on the name does the same";
    name.run = [this,AIndex]() { typeTitle(AIndex); };
    SMIE_MenuItem look;
    look.title = "On the front it is a";
    look.about = "how it looks in the plugin you export";
    std::string now = SMIE_FrontLayout::getFace(MDocument->graph.knobs[AIndex],*pin);
    for (const std::string& face : SMIE_FrontLayout::getFaces()) {
      SMIE_MenuItem item;
      item.title = face;
      item.checked = (face == now);
      item.run = [this,AIndex,face]() {
        SMIE_FrontLayout::setFace(&MDocument->graph,MDocument->library,AIndex,face);
        MDocument->changed("",false);
      };
      look.more.push_back(item);
    }
    SMIE_MenuItem show;
    show.title = "The values are";
    show.about = "whole numbers snap, rounded only changes the text";
    std::string chosen = MDocument->graph.knobs[AIndex].show;
    bool can_be_whole = (pin->min_value == floorf(pin->min_value)) && (pin->max_value == floorf(pin->max_value));
    std::vector<std::pair<std::string,std::string>> ways = { { "as the module says", "" } };
    if (can_be_whole) ways.push_back({ "whole numbers", "whole" });
    ways.push_back({ "rounded", "rounded" });
    if (!pin->is_log) for (const char* names : { "off/on", "false/true" }) ways.push_back({ names, names });
    bool found = false;
    for (const auto& way : ways) found |= (way.second == chosen);
    if (!found) ways.push_back({ chosen, chosen });               // written in the file
    for (const auto& way : ways) {
      SMIE_MenuItem item;
      std::string value = way.second;
      item.title = way.first;
      item.checked = (value == chosen);
      item.run = [this,AIndex,value]() { MDocument->setKnobShow(AIndex,value); };
      show.more.push_back(item);
    }
    SMIE_MenuItem range;
    range.title = "From and to";
    range.about = "now " + getRange(*pin) + ". type two numbers, or nothing for all that the module allows";
    range.run = [this,AIndex]() { typeRange(AIndex); };
    SMIE_MenuItem remove;
    remove.title = "Not a knob any more";
    remove.about = "the module keeps the value it has";
    remove.line = true;
    remove.run = [this,node,pin_name]() { if (MDocument->findKnob(node,pin_name) >= 0) MDocument->toggleKnob(node,pin_name); };
    SMIE_MenuItem size;
    size.title = "Size in this panel";
    size.more = makeSizeMenu();
    MApp->openPopup(MMouse.x,MMouse.y,{ find, name, range, show, look, size, remove });
  }

  //----------

  void typeTitle(size_t AIndex) {
    if (AIndex >= MDocument->graph.knobs.size()) return;
    startTyping(getTypingName("title" + std::to_string(AIndex)),MDocument->graph.knobs[AIndex].title,[this,AIndex](const std::string& AText) {
      if (AText.empty() || (AIndex >= MDocument->graph.knobs.size())) return;
      MDocument->graph.knobs[AIndex].title = AText;
      MDocument->changeKnobs();
    });
  }

  //----------

  static std::string getRange(const SMIE_Pin& APin) { return SMIE_FloatToText(APin.min_value) + " to " + SMIE_FloatToText(APin.max_value); }

  // where the title is

  void typeRange(size_t AIndex) {
    const SMIE_Pin* pin = MDocument->getKnobPin(AIndex);
    if (pin) startTyping(getTypingName("title" + std::to_string(AIndex)),getRange(*pin),[this,AIndex](const std::string& AText) { MDocument->setKnobRange(AIndex,AText); });
  }

  //----------

  // on the front, or the module is selected in the graph

  bool isChosen(size_t AIndex) {
    const std::vector<size_t>& chosen = MApp->chosen_knobs;
    if (MApp->isPanelVisible("front")) return std::find(chosen.begin(),chosen.end(),AIndex) != chosen.end();
    return MApp->isPanelVisible("graph") && MDocument->isSelected(MDocument->graph.knobs[AIndex].node);
  }

  //----------

  void drawKnob(size_t AIndex, SAT_Rect ARect) {
    const SMIE_Pin* pin = MDocument->getKnobPin(AIndex);
    if (!pin) return;
    const SMIE_Knob& knob = MDocument->graph.knobs[AIndex];
    MKnobs.push_back({ ARect, AIndex });
    if (isChosen(AIndex)) frame(SAT_Rect(ARect.x + S(3),ARect.y + S(2),ARect.w - S(6),ARect.h - S(4)),SMIE_ColorSignal,S(1),S(4));
    const SMIE_Node& node = MDocument->graph.nodes[MDocument->graph.findNode(knob.node)];
    float value = SMIE_Graph::getValue(node,*pin);
    double amount = SMIE_ValueToKnob(*pin,value);
    SAT_Rect title = SAT_Rect(ARect.x + S(6),ARect.y + S(6),ARect.w - S(12),S(18));
    if (MApp->typing.name == getTypingName("title" + std::to_string(AIndex))) drawTyping(title);
    else drawText(title,knob.title,SMIE_ColorText,0);
    drawValue(SAT_Rect(ARect.x + S(8),ARect.y + ARect.h - S(24),ARect.w - S(16),S(18)),knob.node,*pin,value,0);
    double size = getDial(ARect.w,ARect.h);
    double cx = ARect.x + ARect.w * 0.5;
    double cy = ARect.y + S(24) + (ARect.h - S(48)) * 0.5;
    double r = size * 0.5;
    if (r < S(4)) return;
    SAT_Rect area = SAT_Rect(cx - r,cy - r,size,size);
    bool active = (MDragNode == knob.node) && (MDragPin == pin->name);
    drawDial(cx,cy,r,amount,active || isHover(area));
    SMIE_KnobSign sign = MDocument->signs.get(AIndex);
    if (!sign.isEmpty()) {
      SMIE_SignDrawing::draw(MPainter,SAT_Rect(ARect.x + S(8),ARect.y + S(25),ARect.w - S(16),S(12)),S(1),sign);
      hint(ARect,knob.title + ", in the host: " + sign.getText());
    }
    std::string name = knob.node;
    SMIE_Pin copy = *pin;
    addArea(area,[this,name,copy,value]() { startDrag(name,copy,value,S(200),true); });
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupKnobs(SMIE_App* AApp) {
  AApp->addPanel("knobs","Knobs",new SMIE_KnobsPanel(AApp));
}

//----------------------------------------------------------------------
#endif
