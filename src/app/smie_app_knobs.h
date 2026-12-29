#ifndef smie_app_knobs_included
#define smie_app_knobs_included
//----------------------------------------------------------------------

/*
  the knobs on midi keyboards, in the window: which page they turn, the menu, and learning what they send.
  only when smie is a program of its own. see core/smie_hardware_knobs.h
*/

#include "app/smie_panel.h"
#include "graph/smie_front_layout.h"

//----------------------------------------------------------------------

// what is learned goes in the last one, which is the user's

inline SMIE_Strings SMIE_GetKeyboardFiles(SMIE_App* AApp) {
  SMIE_Strings files = { AApp->document.getHome() + "/configs/keyboards.cfg" };
  std::string own = SMIE_Folders::getUserConfigs();
  if (!own.empty()) files.push_back(own + "/keyboards.cfg");
  return files;
}

inline void SMIE_ReadKeyboards(SMIE_App* AApp) {
  AApp->own_host->keyboards = SMIE_Keyboards();
  for (const std::string& path : SMIE_GetKeyboardFiles(AApp)) {
    std::error_code ec;
    SMIE_Config config;
    if (!std::filesystem::exists(path,ec)) continue;
    std::string error = config.load(path);
    if (!error.empty()) AApp->document.fail(error);
    else for (const std::string& text : AApp->own_host->keyboards.read(config)) AApp->document.fail(text);
  }
  AApp->own_host->is_known_changed = true;
}

//----------

// what the file calls the keyboard, or what jack does

inline std::string SMIE_GetKeyboardName(SMIE_App* AApp, int APort) {
  const std::vector<SMIE_Strings>& ports = AApp->own_host->ports;
  if ((APort < 0) || (APort >= (int)ports.size()) || ports[APort].empty()) return "keyboard";
  const SMIE_KeyboardSet* set = AApp->own_host->keyboards.find(ports[APort]);
  return set ? set->name : SMIE_Keyboards::guessName(ports[APort][0]);
}

//----------------------------------------------------------------------

inline void SMIE_EndLearning(SMIE_App* AApp, bool AKeep) {
  std::shared_ptr<SMIE_KnobLearner> learner = AApp->learner;
  AApp->learner = nullptr;
  AApp->own_host->knobs.setLearning(false);
  if (!learner || !AKeep || !learner->isUseful()) return;
  SMIE_KeyboardSet set = learner->getSet(SMIE_GetKeyboardName(AApp,learner->getPort()));
  for (const SMIE_KeyboardSet& old : AApp->own_host->keyboards.getSets()) {                          // these aren't learned
    if (old.name != set.name) continue;
    set.buttons[SMIE_PLAY_BUTTON] = old.buttons[SMIE_PLAY_BUTTON];
    set.daw_on = old.daw_on;
    set.daw_off = old.daw_off;
    set.screen = old.screen;
    set.lights = old.lights;
  }
  std::string path = SMIE_GetKeyboardFiles(AApp).back(), text;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(),ec);
  SMIE_ReadFile(path,&text);
  if (text.empty()) text = "# what the knobs on your keyboards send. configs/keyboards.cfg, which comes with smie, says how to write it\n";
  if (!SMIE_WriteFile(path,SMIE_Keyboards::replace(text,set))) { AApp->document.fail(path + ": can't write file"); return; }
  SMIE_ReadKeyboards(AApp);
  AApp->document.say(std::to_string(set.knobs.size()) + " knobs on " + set.name + " are learned. they are in " + SMIE_Folders::shorten(path));
}

//----------

inline void SMIE_LearnKnobs(SMIE_App* AApp) {
  if (!AApp->own_host->knobs.hasKeyboards()) { AApp->document.fail("there is no midi keyboard. choose one in the menu Sound, MIDI in"); return; }
  std::shared_ptr<SMIE_KnobLearner> learner = std::make_shared<SMIE_KnobLearner>(AApp->actions.find("patch.next") != nullptr);
  AApp->learner = learner;
  AApp->own_host->knobs.setLearning(true);
  SMIE_App::Ask ask;
  ask.title = "Learn the knobs on your keyboard";
  ask.about = [AApp,learner](const std::string&) -> std::string {
    if (learner->getPort() < 0) return "sliders are fine too. if you have more than one keyboard, learn them one at a time";
    return SMIE_GetKeyboardName(AApp,learner->getPort()) + ": " + std::to_string(learner->getNumKnobs()) + " of 8 knobs found";
  };
  ask.instead = [learner]() { return learner->getText(); };
  ask.skip    = [learner]() { learner->skip(); };
  ask.skip_title = [learner]() -> std::string { return (learner->getStep() < SMIE_KNOBS_ON_PAGE) ? "No more knobs" : "No button"; };
  ask.button  = [learner](const std::string&) -> std::string { return learner->isUseful() ? "That's all" : ""; };
  ask.done    = [AApp](const std::string&) { SMIE_EndLearning(AApp,true); };
  AApp->askText(ask);
}

//----------------------------------------------------------------------

// the menu, with the pages

inline void SMIE_OpenKnobs(SMIE_App* AApp) {
  SMIE_HardwareKnobs* knobs = &AApp->own_host->knobs;
  SMIE_MenuItems items;
  SMIE_Strings known = knobs->getKnown();
  std::string names;
  for (const std::string& name : known) names += (names.empty() ? "" : ", ") + name;
  std::vector<SMIE_HardwarePage> pages = knobs->getPages();
  for (size_t i=0; i<pages.size(); i++) {
    SMIE_MenuItem item;
    item.title   = pages[i].name;
    item.about   = known.empty() ? "8 knobs, when smie knows your keyboard" : "8 knobs, for " + names;
    item.enabled = !known.empty();
    item.checked = !known.empty() && ((int)i == knobs->getPage());
    item.run     = [knobs,i]() { knobs->choosePage((int)i); };
    items.push_back(item);
  }
  SMIE_MenuItem learn;
  learn.title = "Learn the knobs...";
  learn.about = known.empty() ? "tell smie which knobs your keyboard has, by turning them" : names + " is known already. learn it again, or another one";
  learn.line  = !items.empty();
  learn.run   = [AApp]() { SMIE_LearnKnobs(AApp); };
  items.push_back(learn);
  AApp->openPopup(AApp->mouse_x,AApp->mouse_y,items);
}

//----------------------------------------------------------------------

// often, from the timer of the window

class SMIE_KnobUpdater {

private:

  uint32_t      MDocument = 0xffffffff;       // the revisions it was up to date with
  uint32_t      MKnobs    = 0xffffffff;
  int           MPage     = 0;
  int           MSteps    = -1;               // where the learning is
  std::set<int> MSigned   = {};               // the knobs that have a sign now
  int           MPatches  = 0;                // how many the buttons for the next and previous patch can go through
  SMIE_Strings  MTold     = {};               // the keyboards we have said something about

public:

  void update(SMIE_App* AApp) {
    if (!AApp->own_host) return;
    SMIE_HardwareKnobs* knobs = &AApp->own_host->knobs;
    if (AApp->own_host->is_known_changed.exchange(false)) {
      SMIE_Strings names;
      std::vector<SMIE_KeyboardSet> sets;
      for (const SMIE_Strings& port : AApp->own_host->ports) {
        const SMIE_KeyboardSet* set = AApp->own_host->keyboards.find(port);
        names.push_back(port.empty() ? "" : port[0]);
        sets.push_back(set ? *set : SMIE_KeyboardSet());
        sets.back().is_daw = !sets.back().daw_on.empty() && SMIE_Keyboards::isDawPort(port);
      }
      knobs->setKeyboards(names,sets);
    }
    if (MDocument != AApp->document.revision) {
      MDocument = AApp->document.revision;
      updateGraph(AApp);
    }
    if (MKnobs != knobs->getRevision()) {
      MKnobs = knobs->getRevision();
      updateSigns(AApp);
    }
    updateScreen(AApp);
    int steps = knobs->takePatchSteps();
    if ((steps != 0) && hasPatches(AApp)) AApp->actions.run((steps > 0) ? "patch.next" : "patch.previous");
    else if ((steps != 0) && !AApp->document.graph.presets.empty()) {
      AApp->document.stepPreset((steps > 0) ? 1 : -1);
      AApp->document.say("preset: " + AApp->document.graph.presets[std::max(AApp->document.getPreset(),0)]);
    }
    if (knobs->takePlay()) AApp->actions.run("song.play");
    int port = knobs->findUnknown();
    if (port >= 0) {
      std::string name = SMIE_GetKeyboardName(AApp,port);
      if (std::find(MTold.begin(),MTold.end(),name) == MTold.end()) AApp->document.say("the knobs on " + name + " can turn the ones here: Sound, Knobs on the keyboard, Learn");
      MTold.push_back(name);
    }
    if (AApp->learner) updateLearning(AApp);
  }

private:

  // in the player a patch is another graph. where the graph is made, that would close it, so there it is one of its presets

  static bool hasPatches(SMIE_App* AApp) { return AApp->actions.find("patch.next") != nullptr; }

  void updateGraph(SMIE_App* AApp) {
    SMIE_Document* document = &AApp->document;
    std::vector<SMIE_HardwarePage> pages;
    for (const auto& page : SMIE_FrontLayout::getPages(document->graph,document->library)) {
      SMIE_HardwarePage copy;
      copy.name = page.name;
      for (int i=0; i<SMIE_KNOBS_ON_PAGE; i++) copy.knobs[i] = (page.knobs[i] < SMIE_MAX_KNOBS) ? page.knobs[i] : -1;
      pages.push_back(copy);
    }
    AApp->own_host->knobs.setPages(pages);
    std::set<int> taken;                                    // the graph has a module for it
    for (const SMIE_Node& node : document->graph.nodes) {
      const SMIE_Module* module = document->findModule(node);
      if (!module) continue;
      for (const SMIE_Taken& what : module->takes) {
        int pin = (what.what == "controller") ? SMIE_Module::findPin(module->inputs,what.pin) : -1;
        if (pin >= 0) taken.insert((int)(SMIE_Graph::getValue(node,module->inputs[pin]) + 0.5f));
      }
    }
    AApp->own_host->knobs.setTaken(taken);
    MPatches = hasPatches(AApp) ? AApp->listGraphs().size() : document->graph.presets.size();
  }

  // which knobs in the window they turn now, the same way as a daw shows it

  void updateSigns(SMIE_App* AApp) {
    int num_pages = 0;
    SMIE_Strings known = AApp->own_host->knobs.getKnown(&num_pages);
    std::vector<SMIE_HardwarePage> pages = AApp->own_host->knobs.getPages();
    int page = AApp->own_host->knobs.getPage();
    std::set<int> signs;
    std::string names;
    for (const std::string& name : known) names += (names.empty() ? "" : ", ") + name;
    for (int i=0; i<num_pages*SMIE_KNOBS_ON_PAGE; i++) {
      size_t from = page + i / SMIE_KNOBS_ON_PAGE;
      int knob = (from < pages.size()) ? pages[from].knobs[i % SMIE_KNOBS_ON_PAGE] : -1;
      if (knob < 0) continue;
      std::string number = std::to_string(i + 1);
      AApp->document.signs.setMapping(knob,true,nullptr,number.c_str(),("knob " + number + " on " + names).c_str());
      signs.insert(knob);
    }
    for (int knob : MSigned) if (!signs.count(knob)) AApp->document.signs.setMapping(knob,false,nullptr,nullptr,nullptr);
    MSigned = signs;
    if ((page != MPage) && !known.empty() && (page < (int)pages.size())) AApp->document.say("the knobs on the keyboard: " + pages[page].name + ", " + std::to_string(page + 1) + " of " + std::to_string(pages.size()));
    MPage = page;
    AApp->num_inputs++;                                     // everything is drawn again
  }

  // the first page they turn, for the screen on the keyboard, and which of its buttons that do something

  void updateScreen(SMIE_App* AApp) {
    SMIE_HardwareKnobs* knobs = &AApp->own_host->knobs;
    if (!knobs->hasScreen()) return;
    SMIE_Document* document = &AApp->document;
    std::vector<SMIE_HardwarePage> pages = knobs->getPages();
    SMIE_ScreenText::Text text;
    text.title = document->graph.info.name;
    text.lights = { pages.size() > 1, pages.size() > 1, MPatches > 1, MPatches > 1 };        // both ways: after the last one comes the first
    int page = knobs->getPage();
    if (page < (int)pages.size()) {
      text.page = pages[page].name;
      for (int knob : pages[page].knobs) {
        SMIE_ScreenKnob shown;
        const SMIE_Pin* pin = (knob >= 0) ? document->getKnobPin(knob) : nullptr;
        if (pin) {
          float value = SMIE_KnobToValue(*pin,document->getKnobValue(knob));
          shown.name = document->graph.knobs[knob].title;
          shown.value = SMIE_ValuePanel::formatPin(*pin,value) + (pin->unit.empty() ? "" : " " + pin->unit);
        }
        text.knobs.push_back(shown);
      }
    }
    AApp->own_host->screen.set(text);
  }

  void updateLearning(SMIE_App* AApp) {
    if (!AApp->isAsking() || !AApp->ask.instead) { SMIE_EndLearning(AApp,false); return; }            // cancel
    std::shared_ptr<SMIE_KnobLearner> learner = AApp->learner;
    for (const SMIE_HeardMidi& midi : AApp->own_host->knobs.takeHeard()) learner->hear(midi);
    if (MSteps != learner->getStep()) AApp->num_inputs++;
    MSteps = learner->getStep();
    if (!learner->isDone()) return;
    AApp->ask = {};
    AApp->endTyping(false);
    SMIE_EndLearning(AApp,true);
  }

};

//----------------------------------------------------------------------

inline void SMIE_App::addKnobActions() {
  SMIE_ReadKeyboards(this);
  actions.add({ "sound.knobs", "Knobs on the keyboard...", "Sound", "", [this]() { SMIE_OpenKnobs(this); }, nullptr, nullptr, true });
  actions.add({ "knobs.next",     "The next 8 knobs",     "", "", [this]() { own_host->knobs.stepPage(1); } });
  actions.add({ "knobs.previous", "The previous 8 knobs", "", "", [this]() { own_host->knobs.stepPage(-1); } });
}

//----------------------------------------------------------------------
#endif
