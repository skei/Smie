#ifndef smie_ext_shortcuts_included
#define smie_ext_shortcuts_included
//----------------------------------------------------------------------

/*
  extension "shortcuts": all the actions, and the keys that run them.
  click on one, and press the new keys. the changes are saved with the layout, not in the config
*/

#include "app/smie_panel.h"

//----------------------------------------------------------------------

class SMIE_ShortcutsPanel
: public SMIE_Panel {

private:

  std::string MWaiting  = "";       // the action that gets the next keys, or empty
  bool        MIsMore   = false;    // and keeps the ones it has
  std::string MHover    = "";       // the action under the mouse

public:

  SMIE_ShortcutsPanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

  //----------

  void draw() override {
    if (!hasFocus()) MWaiting = "";
    SAT_Rect rect = getRect();
    double top = beginScroll();
    double y = top + S(8);
    drawText(SAT_Rect(rect.x + S(10),y,rect.w - S(170),S(22)),"click on an action, and press the keys you want",SMIE_ColorDim);
    drawButton(SAT_Rect(rect.x + rect.w - S(150),y,S(130),S(22)),"All as they were",[this]() {
      MApp->actions.resetShortcuts();
      MApp->saveLayout();
    });
    y += S(30);
    MHover = "";
    SMIE_Strings menus = MApp->getMenus();
    menus.push_back("");
    for (const std::string& menu : menus) {
      bool first = true;
      for (const SMIE_Action& action : MApp->actions.getActions()) {
        if (action.menu != menu) continue;
        if (first) {
          drawText(SAT_Rect(rect.x + S(10),y,rect.w - S(20),S(20)),menu.empty() ? "Others" : menu,SMIE_ColorDim,-1,S(11));
          y += S(20);
          first = false;
        }
        drawAction(action,SAT_Rect(rect.x + S(10),y,rect.w - S(26),S(22)));
        y += S(22);
      }
      y += S(4);
    }
    MContentHeight = y - top + S(8);
  }

  //----------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (AButton == SAT_BUTTON_LEFT) return;
    MWaiting = "";
    if ((AButton != SAT_BUTTON_RIGHT) || MHover.empty()) return;
    std::string id = MHover;
    SMIE_MenuItem more, remove, reset;
    more.title = "Add more keys";
    more.about = "keep the ones it has, and press another";
    more.run = [this,id]() { MWaiting = id; MIsMore = true; };
    remove.title = "Remove";
    remove.about = "no keys for this";
    remove.enabled = !MApp->actions.getShortcuts(id).empty();
    remove.run = [this,id]() { MApp->actions.removeShortcuts(id); MApp->saveLayout(); };
    reset.title = "As it was";
    reset.about = "the keys it had in the config";
    reset.enabled = MApp->actions.isChanged(id);
    reset.run = [this,id]() { MApp->actions.resetShortcuts(id); MApp->saveLayout(); };
    MApp->openPopup(MMouse.x,MMouse.y,{ more, remove, reset });
  }

  //----------

  bool keyPress(const SMIE_Key& AKey) override {
    if (MWaiting.empty()) return false;
    if (AKey.name.empty() || isModifier(AKey.name)) return true;
    std::string id = MWaiting;
    MWaiting = "";
    std::string keys = AKey.getShortcut();
    if (keys == "Escape") return true;
    std::string other = MApp->actions.findShortcut(keys);
    if (!MIsMore) MApp->actions.removeShortcuts(id);
    MApp->actions.bind(keys,id);
    MApp->saveLayout();
    const SMIE_Action* action = MApp->actions.find(id);
    const SMIE_Action* loser = ((other != id) && !other.empty()) ? MApp->actions.find(other) : nullptr;
    MDocument->say(keys + " is " + action->title + " now" + (loser ? ". it was " + loser->title : ""));
    return true;
  }

//------------------------------
private:
//------------------------------

  void drawAction(const SMIE_Action& AAction, SAT_Rect ARect) {
    SAT_Rect rect = getRect();
    if ((ARect.y + ARect.h < rect.y) || (ARect.y > rect.y + rect.h)) return;
    std::string id = AAction.id;
    bool waiting = (id == MWaiting);
    bool hover = isHover(ARect);
    if (hover) MHover = id;
    if (hover || waiting) fill(ARect,waiting ? SMIE_ColorButton : SMIE_ColorHover,S(3));
    std::string keys;
    for (const std::string& key : MApp->actions.getShortcuts(id)) keys += (keys.empty() ? "" : ", ") + key;
    SAT_Rect left = SAT_Rect(ARect.x + S(10),ARect.y,ARect.w * 0.6 - S(10),ARect.h);
    SAT_Rect right = SAT_Rect(ARect.x + ARect.w * 0.6,ARect.y,ARect.w * 0.4 - S(8),ARect.h);
    drawText(left,AAction.title,SMIE_ColorText);
    drawText(right,waiting ? "press the keys" : keys,waiting ? SMIE_ColorSignal : MApp->actions.isChanged(id) ? SMIE_ColorParam : SMIE_ColorDim,1);
    hint(ARect,id + ": click, and press the new keys. right-click for more");
    addArea(ARect,[this,id]() { MWaiting = id; MIsMore = false; });
  }

  //----------

  static bool isModifier(const std::string& AName) {
    for (const char* name : { "Shift_", "Control_", "Alt_", "Meta_", "Super_", "Hyper_", "ISO_", "Caps_Lock", "Num_Lock", "Mode_switch" }) {
      if (AName.compare(0,strlen(name),name) == 0) return true;
    }
    return false;
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupShortcuts(SMIE_App* AApp) {
  AApp->addPanel("shortcuts","Shortcuts",new SMIE_ShortcutsPanel(AApp));
}

//----------------------------------------------------------------------
#endif
