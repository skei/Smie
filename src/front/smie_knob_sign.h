#ifndef smie_knob_sign_included
#define smie_knob_sign_included
//----------------------------------------------------------------------

/*
  what the host says about the knobs: which ones a controller turns, and which ones have automation.
  in clap it is called param indication. and about the track we are on: its name and color. used by smie, and by the exported plugins. it is never saved
*/

#include <cstdint>
#include <map>
#include <mutex>
#include <string>

//----------------------------------------------------------------------

struct SMIE_KnobSign {

  // the same numbers as clap has
  enum Automation { NONE = 0, PRESENT, PLAYING, RECORDING, OVERRIDING };

  bool        is_mapped         = false;      // a controller turns it
  uint32_t    mapped_color      = 0;          // 0xrrggbb
  std::string label             = "";         // a few letters, like "K1"
  std::string about             = "";
  uint32_t    automation        = NONE;
  uint32_t    automation_color  = 0;

  bool isEmpty() const { return !is_mapped && (automation == NONE); }

  // for people

  std::string getText() const {
    std::string text;
    if (is_mapped) text = !about.empty() ? about : "connected to " + (label.empty() ? std::string("a controller") : label);
    const char* texts[] = { "", "has automation", "automation is playing", "automation is being recorded", "you have taken over from the automation" };
    if ((automation > NONE) && (automation <= OVERRIDING)) text += (text.empty() ? "" : ", ") + std::string(texts[automation]);
    return text;
  }

};

//----------------------------------------------------------------------

// the host calls from its main thread, and the window has its own

class SMIE_KnobSigns {

private:

  std::mutex                  MMutex;
  std::map<int,SMIE_KnobSign> MSigns    = {};     // only the knobs that have one
  uint32_t                    MRevision = 0;
  std::string                 MTrack    = "";     // empty = nobody knows
  uint32_t                    MTrackColor = 0;    // 0xaarrggbb. 0 = nobody knows

public:

  // the host doesn't have to choose a color. AColor: 0xaarrggbb, or nullptr. texts can be nullptr too

  void setMapping(int AKnob, bool AIsMapped, const uint32_t* AColor, const char* ALabel, const char* AAbout) {
    std::lock_guard<std::mutex> lock(MMutex);
    SMIE_KnobSign& sign = MSigns[AKnob];
    sign.is_mapped = AIsMapped;
    sign.mapped_color = getColor(AColor,0xf08030);
    sign.label = (AIsMapped && ALabel) ? ALabel : "";
    sign.about = (AIsMapped && AAbout) ? AAbout : "";
    changed(AKnob);
  }

  void setAutomation(int AKnob, uint32_t AState, const uint32_t* AColor) {
    std::lock_guard<std::mutex> lock(MMutex);
    SMIE_KnobSign& sign = MSigns[AKnob];
    sign.automation = AState;
    sign.automation_color = getColor(AColor,0xe04848);
    changed(AKnob);
  }

  //----------

  SMIE_KnobSign get(int AKnob) {
    std::lock_guard<std::mutex> lock(MMutex);
    std::map<int,SMIE_KnobSign>::iterator it = MSigns.find(AKnob);
    return (it != MSigns.end()) ? it->second : SMIE_KnobSign();
  }

  // AColor: 0xaarrggbb, or nullptr if the host doesn't say

  void setTrack(const std::string& AName, const uint32_t* AColor) {
    std::lock_guard<std::mutex> lock(MMutex);
    uint32_t color = (AColor && (*AColor >> 24)) ? *AColor : 0;
    if ((MTrack == AName) && (MTrackColor == color)) return;
    MTrack = AName;
    MTrackColor = color;
    MRevision++;
  }

  std::string getTrack() {
    std::lock_guard<std::mutex> lock(MMutex);
    return MTrack;
  }

  // 0xrrggbb. false if nobody knows

  bool getTrackColor(uint32_t* AColor) {
    std::lock_guard<std::mutex> lock(MMutex);
    *AColor = MTrackColor & 0xffffff;
    return MTrackColor != 0;
  }

  // is different when something should be drawn again

  uint32_t getRevision() {
    std::lock_guard<std::mutex> lock(MMutex);
    return MRevision;
  }

private:

  static uint32_t getColor(const uint32_t* AColor, uint32_t ADefault) {
    return (AColor && (*AColor >> 24)) ? (*AColor & 0xffffff) : ADefault;
  }

  void changed(int AKnob) {
    if (MSigns[AKnob].isEmpty()) MSigns.erase(AKnob);
    MRevision++;
  }

};

//----------------------------------------------------------------------
#endif
