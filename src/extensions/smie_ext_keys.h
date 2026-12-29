#ifndef smie_ext_keys_included
#define smie_ext_keys_included
//----------------------------------------------------------------------

/*
  extension "keys": a piano. play it with the mouse, or with the computer keyboard when this panel
  was clicked last. it also shows the notes that come from somewhere else.

  Z S X D C V G B H N J M is one octave, and Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P is the next one
*/

#include "app/smie_panel.h"

//----------------------------------------------------------------------

class SMIE_KeysPanel
: public SMIE_Panel {

private:

  struct Down {
    uint32_t  code;
    int       key;
  };

  int               MOctave   = 3;        // the first key is C in this octave
  int               MMouseKey = -1;       // the one played with the mouse
  std::vector<Down> MDown     = {};       // the ones played with the computer keyboard
  double            MWhite    = 0.0;      // the width of a white key
  int               MNumWhite = 0;
  SAT_Rect          MPiano    = {};

public:

  SMIE_KeysPanel(SMIE_App* AApp)
  : SMIE_Panel(AApp) {
  }

  //----------

  void draw() override {
    SAT_Rect rect = getRect();
    SAT_Rect bar = SAT_Rect(rect.x + S(8),rect.y + S(4),rect.w - S(16),S(18));
    drawButton(SAT_Rect(bar.x,bar.y,S(20),bar.h),"<",[this]() { moveOctave(-1); });
    drawButton(SAT_Rect(bar.x + S(24),bar.y,S(20),bar.h),">",[this]() { moveOctave(1); });
    bool has_notes = MDocument->graph.hasNotes(MDocument->library);
    bool has_midi = MDocument->graph.hasMidiIn(MDocument->library);
    std::string text = "click here, and play with the keys Z to M and Q to P";
    if (!has_midi) text = "nothing in the graph uses notes. add the module 'notes', or 'last_note' in an effect";
    int over = findKey();
    for (const SMIE_KeyName& name : MDocument->graph.getKeyNames(MDocument->library)) if (name.key == over) text = "key " + std::to_string(over) + ": " + name.name;
    std::string voices = std::to_string(MDocument->engine.getNumPlaying()) + " playing";
    double width = has_notes ? S(70) : 0.0;
    drawText(SAT_Rect(bar.x + S(54),bar.y,bar.w - S(54) - width,bar.h),text,SMIE_ColorDim,-1,S(11));
    if (has_notes) drawText(bar,voices,SMIE_ColorDim,1,S(11));

    MPiano = SAT_Rect(rect.x + S(8),bar.y + bar.h + S(4),rect.w - S(16),rect.y + rect.h - S(4) - (bar.y + bar.h + S(4)));
    if ((MPiano.w < S(10)) || (MPiano.h < S(8))) { MPiano = {}; return; }
    MNumWhite = (int)round(MPiano.w / S(18));
    int most = 75 - MOctave * 7;                      // the last one is the g at 127
    if (MNumWhite > most) MNumWhite = most;
    if (MNumWhite < 1) MNumWhite = 1;
    MWhite = MPiano.w / MNumWhite;
    for (int i=0; i<MNumWhite; i++) {
      int key = getWhiteKey(i);
      SAT_Rect r = SAT_Rect(MPiano.x + i * MWhite,MPiano.y,MWhite - S(1),MPiano.h);
      fill(r,isDown(key) ? SMIE_ColorSignal : SMIE_ColorText,S(2));
      if ((key % 12) == 0) drawText(SAT_Rect(r.x,r.y + r.h - S(15),r.w,S(14)),"C" + std::to_string(key / 12 - 1),SMIE_ColorBack,0,S(9));
    }
    for (int i=0; i<MNumWhite; i++) {
      if (!hasBlackBefore(i)) continue;
      SAT_Rect r = getBlackRect(i);
      fill(r,isDown(getWhiteKey(i) - 1) ? SMIE_ColorSignal : SMIE_ColorBar,S(2));
    }
  }

//------------------------------
public: // mouse. near the bottom is louder
//------------------------------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (AButton == SAT_BUTTON_LEFT) playMouse(findKey());
  }

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    if ((MMouseKey >= 0) && (findKey() >= 0) && (findKey() != MMouseKey)) playMouse(findKey());
  }

  void mouseRelease(uint32_t AButton) override {
    if (AButton == SAT_BUTTON_LEFT) playMouse(-1);
  }

//------------------------------
public: // the computer keyboard
//------------------------------

  bool wantsKeys() override { return true; }

  //----------

  bool keyPress(const SMIE_Key& AKey) override {
    if (AKey.ctrl || AKey.alt) return false;
    int key = findNote(AKey.name);
    if (key < 0) return false;
    for (const Down& down : MDown) if (down.code == AKey.code) return true;     // it repeats
    key += (MOctave + 1) * 12;
    if (key > 127) return true;
    MDown.push_back({ AKey.code, key });
    send(key,0.8f);
    return true;
  }

  //----------

  void keyRelease(uint32_t ACode) override {
    for (size_t i=MDown.size(); i-- > 0; ) {
      if (MDown[i].code != ACode) continue;
      send(MDown[i].key,0.0f);
      MDown.erase(MDown.begin() + i);
    }
  }

//------------------------------
private:
//------------------------------

  // 0 = the first c. -1 if it isn't one of them

  static int findNote(const std::string& AName) {
    static const char* names[] = {
      "Z","S","X","D","C","V","G","B","H","N","J","M",
      "Q","2","W","3","E","R","5","T","6","Y","7","U","I","9","O","0","P"
    };
    for (int i=0; i<(int)(sizeof(names) / sizeof(names[0])); i++) if (AName == names[i]) return i;
    if (AName == "comma") return 12;
    if (AName == "period") return 14;
    return -1;
  }

  //----------

  void moveOctave(int ASteps) {
    MOctave += ASteps;
    if (MOctave < -1) MOctave = -1;
    if (MOctave > 7) MOctave = 7;
  }

  //----------

  // velocity 0 = off

  void send(int AKey, float AVelocity) {
    SMIE_NoteEvent event;
    event.type  = (AVelocity > 0.0f) ? SMIE_NoteEvent::ON : SMIE_NoteEvent::OFF;
    event.id    = SMIE_NOTE_FROM_WINDOW;
    event.key   = AKey;
    event.value = (AVelocity > 0.0f) ? AVelocity : 0.5f;
    MDocument->engine.sendNote(event);
  }

  //----------

  void playMouse(int AKey) {
    if (MMouseKey >= 0) send(MMouseKey,0.0f);
    MMouseKey = AKey;
    if (AKey >= 0) send(AKey,0.2f + 0.8f * (MMouse.y - MPiano.y) / MPiano.h);
  }

  //----------

  bool isDown(int AKey) const { return MDocument->engine.isKeyDown(AKey); }

  //----------

  int getWhiteKey(int AIndex) const {
    static const int steps[7] = { 0, 2, 4, 5, 7, 9, 11 };
    return (MOctave + 1 + AIndex / 7) * 12 + steps[AIndex % 7];
  }

  static bool hasBlackBefore(int AIndex) {
    int step = AIndex % 7;
    return (AIndex > 0) && (step != 0) && (step != 3);
  }

  SAT_Rect getBlackRect(int AIndex) const {
    return SAT_Rect(MPiano.x + (AIndex - 0.3) * MWhite,MPiano.y,MWhite * 0.6,MPiano.h * 0.6);
  }

  // under the mouse, or -1

  int findKey() const {
    if ((MPiano.h <= 0.0) || !isHover(MPiano)) return -1;
    for (int i=0; i<MNumWhite; i++) if (hasBlackBefore(i) && isHover(getBlackRect(i))) return getWhiteKey(i) - 1;
    int index = (int)((MMouse.x - MPiano.x) / MWhite);
    if (index >= MNumWhite) index = MNumWhite - 1;
    return getWhiteKey(index);
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupKeys(SMIE_App* AApp) {
  AApp->addPanel("keys","Keys",new SMIE_KeysPanel(AApp));
}

//----------------------------------------------------------------------
#endif
