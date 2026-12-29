#ifndef smie_knob_screen_included
#define smie_knob_screen_included
//----------------------------------------------------------------------

/*
  the little screen on a keyboard: what the knobs are called, and their values. only for the kind of screen that a
  launchkey mk4 has. from the programmer's reference guide that novation gives out:

    <begin> 04 <where> <what> f7            what: 02 = three lines, 01 = two lines, 7f = show it now, 00 = take it away.
                                            + 60 = show it by itself for a moment, when the knob is turned, or touched with shift
    <begin> 06 <where> <line> <text> f7
    where: 15 to 1c = the knobs, 20 = what is there all the time

  and the lights in its buttons, which are on when it is of any use to press them: <first byte> <number of the button> <7f or 00>

  only what has changed is sent. no midi here, and no threads, so it can be tested
*/

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

//----------------------------------------------------------------------

struct SMIE_ScreenKnob {
  std::string name  = "";       // empty: there is nothing on it
  std::string value = "";
  bool operator == (const SMIE_ScreenKnob& AOther) const { return (name == AOther.name) && (value == AOther.value); }
};

// the window writes, and the one that sends reads

class SMIE_ScreenText {

public:

  struct Text {
    std::string                   title = "";       // the plugin
    std::string                   page  = "";
    std::vector<SMIE_ScreenKnob>  knobs = {};
    std::vector<bool>             lights = {};         // for each of SMIE_KeyboardButtons: it does something
    bool operator == (const Text& AOther) const { return (lights == AOther.lights) && (title == AOther.title) && (page == AOther.page) && (knobs == AOther.knobs); }
  };

private:

  std::mutex  MMutex;
  Text        MText     = {};
  uint32_t    MRevision = 0;

public:

  void set(const Text& AText) {
    std::lock_guard<std::mutex> lock(MMutex);
    if (AText == MText) return;
    MText = AText;
    MRevision++;
  }

  // returns false if it is the same as last time

  bool get(uint32_t* ARevision, Text* AText) {
    std::lock_guard<std::mutex> lock(MMutex);
    if (*ARevision == MRevision) return false;
    *ARevision = MRevision;
    *AText = MText;
    return true;
  }

};

//----------------------------------------------------------------------

class SMIE_KnobScreen {

public:

  typedef std::vector<uint8_t> Message;

private:

  enum { KNOBS = 0x15, ALWAYS = 0x20, NUM_KNOBS = 8, MAX_TEXT = 24, LIGHTS = 1000 };
  enum { TWO_LINES = 1, THREE_LINES = 2, BY_ITSELF = 0x60, SHOW = 0x7f, NOTHING = 0 };

  std::map<int,std::string> MSent = {};         // where * 256 + line. line 255 is how it looks

public:

  // the keyboard can have lost it, so send it all again the next time

  void forget() { MSent.clear(); }

  std::vector<Message> update(const Message& ABegin, const SMIE_ScreenText::Text& AText) {
    std::vector<Message> result;
    for (int i=0; i<NUM_KNOBS; i++) {
      SMIE_ScreenKnob knob = (i < (int)AText.knobs.size()) ? AText.knobs[i] : SMIE_ScreenKnob();
      bool is_there = !knob.name.empty();
      look(ABegin,KNOBS + i,is_there ? THREE_LINES + BY_ITSELF : (int)THREE_LINES,&result);
      if (!is_there) continue;
      write(ABegin,KNOBS + i,0,AText.page,&result);
      write(ABegin,KNOBS + i,1,knob.name,&result);
      write(ABegin,KNOBS + i,2,knob.value,&result);
    }
    size_t before = result.size();
    look(ABegin,ALWAYS,TWO_LINES,&result);
    write(ABegin,ALWAYS,0,AText.title,&result);
    write(ABegin,ALWAYS,1,AText.page,&result);
    if (result.size() != before) result.push_back(make(ABegin,{ 0x04, ALWAYS, SHOW }));
    return result;
  }

  // ABegin: the first byte. ANumbers: the buttons, -1 = there is none. for the ones that aren't in ALights nothing is sent

  std::vector<Message> updateLights(int ABegin, const std::vector<int>& ANumbers, const std::vector<bool>& ALights) {
    std::vector<Message> result;
    for (size_t i=0; (i<ANumbers.size()) && (i<ALights.size()); i++) {
      if ((ANumbers[i] < 0) || !isNew(LIGHTS + ANumbers[i],0,ALights[i] ? "on" : "off")) continue;
      result.push_back({ (uint8_t)ABegin, (uint8_t)ANumbers[i], (uint8_t)(ALights[i] ? 0x7f : 0) });
    }
    return result;
  }

  // when smie stops

  static Message clear(const Message& ABegin) { return make(ABegin,{ 0x04, ALWAYS, NOTHING }); }

  //----------

  // the screen only has ordinary letters

  static std::string toPlain(const std::string& AText) {
    static const char* const others[][2] = {
      { "æ", "ae" }, { "ø", "o" }, { "å", "a" }, { "Æ", "AE" }, { "Ø", "O" }, { "Å", "A" }, { "ä", "a" }, { "ö", "o" }, { "ü", "u" },
      { "Ä", "A" }, { "Ö", "O" }, { "Ü", "U" }, { "é", "e" }, { "è", "e" }, { "ñ", "n" }, { "ß", "ss" }, { "µ", "u" }, { "μ", "u" }, { "°", "" }
    };
    std::string result;
    for (size_t i=0; i<AText.size(); ) {
      unsigned char c = AText[i];
      if (c < 0x80) { result += ((c >= 32) && (c < 127)) ? (char)c : ' '; i++; continue; }
      size_t length = 1;
      while ((i + length < AText.size()) && ((AText[i + length] & 0xc0) == 0x80)) length++;
      std::string letter = AText.substr(i,length), plain = "?";
      for (const auto& other : others) if (letter == other[0]) plain = other[1];
      result += plain;
      i += length;
    }
    return result.substr(0,MAX_TEXT);
  }

private:

  static Message make(const Message& ABegin, const std::vector<int>& ABytes, const std::string& AText="") {
    Message result = ABegin;
    for (int byte : ABytes) result.push_back((uint8_t)byte);
    result.insert(result.end(),AText.begin(),AText.end());
    result.push_back(0xf7);
    return result;
  }

  bool isNew(int AWhere, int ALine, const std::string& AText) {
    auto found = MSent.find(AWhere * 256 + ALine);
    if ((found != MSent.end()) && (found->second == AText)) return false;
    MSent[AWhere * 256 + ALine] = AText;
    return true;
  }

  void look(const Message& ABegin, int AWhere, int AWhat, std::vector<Message>* AResult) {
    if (isNew(AWhere,255,std::to_string(AWhat))) AResult->push_back(make(ABegin,{ 0x04, AWhere, AWhat }));
  }

  void write(const Message& ABegin, int AWhere, int ALine, const std::string& AText, std::vector<Message>* AResult) {
    std::string text = toPlain(AText);
    if (isNew(AWhere,ALine,text)) AResult->push_back(make(ABegin,{ 0x06, AWhere, ALine },text));
  }

};

//----------------------------------------------------------------------
#endif
