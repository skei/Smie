#ifndef smie_text_edit_included
#define smie_text_edit_included
//----------------------------------------------------------------------

/*
  one line of text being edited: a cursor, and marked text. no drawing.

  the text is utf-8, so a letter can be more than one byte.
  positions are in bytes, but always between two letters
*/

#include <string>
#include "core/smie_clipboard.h"

//----------------------------------------------------------------------

class SMIE_TextEdit {

private:

  std::string MText     = "";
  size_t      MCursor   = 0;
  size_t      MAnchor   = 0;      // the other end of the marked text. the same as MCursor if nothing is marked
  size_t      MMaxSize  = 100;

public:

  // everything is marked, so typing replaces it

  void start(const std::string& AText) {
    MText = AText;
    MMaxSize = 100;
    selectAll();
  }

  void setMaxSize(size_t ASize) { MMaxSize = ASize; }       // after start

  //----------

  const std::string& getText()  const { return MText; }
  size_t getCursor()            const { return MCursor; }
  size_t getBegin()             const { return (MCursor < MAnchor) ? MCursor : MAnchor; }
  size_t getEnd()               const { return (MCursor < MAnchor) ? MAnchor : MCursor; }
  bool   hasSelection()         const { return MCursor != MAnchor; }

  //----------

  void selectAll() {
    MAnchor = 0;
    MCursor = MText.size();
  }

  void setCursor(size_t APos, bool ASelect) {
    MCursor = (APos > MText.size()) ? MText.size() : APos;
    while ((MCursor > 0) && isInside(MCursor)) MCursor--;
    if (!ASelect) MAnchor = MCursor;
  }

  //----------

  void insert(const std::string& AText) {
    remove();
    if (MText.size() + AText.size() > MMaxSize) return;
    MText.insert(MCursor,AText);
    MCursor += AText.size();
    MAnchor = MCursor;
  }

  //----------

  // AKey: "Left", "Right", "Home", "End", "Backspace", "Delete" or "A" to "Z".
  // ctrl: whole words, or select all, cut, copy and paste.
  // returns false if the key isn't used here

  bool keyPress(const std::string& AKey, bool ACtrl, bool AShift, SMIE_Clipboard* AClipboard) {
    if (AKey == "Left") {
      if (hasSelection() && !AShift && !ACtrl) setCursor(getBegin(),false);
      else setCursor(ACtrl ? previousWord() : previous(MCursor),AShift);
    }
    else if (AKey == "Right") {
      if (hasSelection() && !AShift && !ACtrl) setCursor(getEnd(),false);
      else setCursor(ACtrl ? nextWord() : next(MCursor),AShift);
    }
    else if (AKey == "Home") setCursor(0,AShift);
    else if (AKey == "End")  setCursor(MText.size(),AShift);
    else if (AKey == "Backspace") {
      if (!hasSelection()) MAnchor = ACtrl ? previousWord() : previous(MCursor);
      remove();
    }
    else if (AKey == "Delete") {
      if (!hasSelection()) MAnchor = ACtrl ? nextWord() : next(MCursor);
      remove();
    }
    else if (ACtrl && (AKey == "A")) selectAll();
    else if (ACtrl && (AKey == "V")) insert(getFirstLine(AClipboard->getText()));
    else if (ACtrl && ((AKey == "C") || (AKey == "X"))) {
      if (hasSelection()) AClipboard->setText(MText.substr(getBegin(),getEnd() - getBegin()));
      if (AKey == "X") remove();
    }
    else return false;
    return true;
  }

//------------------------------
private:
//------------------------------

  static std::string getFirstLine(const std::string& AText) {
    return AText.substr(0,AText.find_first_of("\r\n"));
  }

  //----------

  void remove() {
    size_t begin = getBegin();
    MText.erase(begin,getEnd() - begin);
    MCursor = MAnchor = begin;
  }

  //----------

  bool isInside(size_t APos) const { return (APos < MText.size()) && ((MText[APos] & 0xc0) == 0x80); }
  bool isSpace(size_t APos)  const { return (MText[APos] == ' ') || (MText[APos] == '_') || (MText[APos] == '-') || (MText[APos] == '.'); }

  size_t previous(size_t APos) const {
    if (APos > 0) APos--;
    while ((APos > 0) && isInside(APos)) APos--;
    return APos;
  }

  size_t next(size_t APos) const {
    if (APos < MText.size()) APos++;
    while (isInside(APos)) APos++;
    return APos;
  }

  size_t previousWord() const {
    size_t pos = MCursor;
    while ((pos > 0) && isSpace(pos - 1)) pos--;
    while ((pos > 0) && !isSpace(pos - 1)) pos--;
    return pos;
  }

  size_t nextWord() const {
    size_t pos = MCursor;
    while ((pos < MText.size()) && !isSpace(pos)) pos++;
    while ((pos < MText.size()) && isSpace(pos)) pos++;
    return pos;
  }

};

//----------------------------------------------------------------------
#endif
