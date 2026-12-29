#ifndef smie_text_buffer_included
#define smie_text_buffer_included
//----------------------------------------------------------------------

/*
  a text with many lines being edited: cursor, marked text, undo. no drawing, and no files.

  positions are in bytes from the start of the text, but always between two letters.
  a column is what it looks like on the screen: a letter is one, and a tab goes to the next stop.

  everything that changes the text goes through replace()
*/

#include <string>
#include <vector>

#define SMIE_TAB_SIZE   4
#define SMIE_TEXT_UNDO  10000

//----------------------------------------------------------------------

// something about a line, like an error from the compiler. it follows the line when the text is edited

struct SMIE_TextMark {
  size_t      line;     // from 0
  std::string text;
};

//----------------------------------------------------------------------

class SMIE_TextBuffer {

private:

  enum Kind { SINGLE, TYPING, ERASING };

  struct Edit {
    size_t      pos;
    std::string removed;
    std::string inserted;
    size_t      cursor;       // before
    size_t      anchor;
    Kind        kind;
  };

  std::string         MText       = "";
  std::vector<size_t> MStarts     = {0};    // where the lines begin
  size_t              MCursor     = 0;
  size_t              MAnchor     = 0;      // the other end of the marked text
  size_t              MWantColumn = 0;      // up and down go back to this column after a short line
  bool                MKeepColumn = false;
  std::vector<Edit>   MEdits      = {};
  size_t              MDone       = 0;      // the edits after this one can be redone
  size_t              MSaved      = 0;      // MDone when it was saved. -1 = can't come back to that
  bool                MCanJoin    = false;  // the next letter can belong to the same undo step
  uint32_t            MVersion    = 0;

public:

  std::vector<SMIE_TextMark> marks = {};

public:

  // a new text. nothing to undo

  void setText(const std::string& AText) {
    MText = AText;
    MEdits.clear();
    MDone = MSaved = 0;
    MCursor = MAnchor = 0;
    MCanJoin = MKeepColumn = false;
    marks.clear();
    findLines();
  }

  //----------

  const std::string& getText()  const { return MText; }
  uint32_t getVersion()         const { return MVersion; }    // changes when the text does
  size_t getCursor()            const { return MCursor; }
  size_t getBegin()             const { return (MCursor < MAnchor) ? MCursor : MAnchor; }
  size_t getEnd()               const { return (MCursor < MAnchor) ? MAnchor : MCursor; }
  bool   hasSelection()         const { return MCursor != MAnchor; }
  std::string getSelected()     const { return MText.substr(getBegin(),getEnd() - getBegin()); }

  bool isModified()             const { return MDone != MSaved; }
  void forgetUndo() {
    MEdits.clear();
    MDone = MSaved = 0;
    MCanJoin = false;
  }

  void setSaved()                     { MSaved = MDone; MCanJoin = false; }

//------------------------------
public: // lines and columns
//------------------------------

  size_t getNumLines()                const { return MStarts.size(); }
  size_t getLineStart(size_t ALine)   const { return MStarts[ALine]; }

  size_t getLineEnd(size_t ALine) const {
    return (ALine + 1 < MStarts.size()) ? MStarts[ALine+1] - 1 : MText.size();
  }

  std::string getLine(size_t ALine) const {
    return MText.substr(getLineStart(ALine),getLineEnd(ALine) - getLineStart(ALine));
  }

  size_t findLine(size_t APos) const {
    size_t first = 0, last = MStarts.size();
    while (last - first > 1) {
      size_t middle = (first + last) / 2;
      if (MStarts[middle] <= APos) first = middle;
      else last = middle;
    }
    return first;
  }

  //----------

  size_t getColumn(size_t APos) const {
    size_t column = 0;
    for (size_t i=getLineStart(findLine(APos)); i<APos; i++) column = nextColumn(column,MText[i]);
    return column;
  }

  static size_t nextColumn(size_t AColumn, char AByte) {
    if (AByte == '\t') return AColumn + SMIE_TAB_SIZE - (AColumn % SMIE_TAB_SIZE);
    return isInside(AByte) ? AColumn : AColumn + 1;
  }

  // the nearest position. lines and columns that don't exist are moved inside.
  // AColumn has a fraction, so the right half of a letter means after it

  size_t findPos(size_t ALine, double AColumn) const {
    if (ALine >= MStarts.size()) ALine = MStarts.size() - 1;
    size_t end = getLineEnd(ALine);
    size_t column = 0;
    for (size_t i=getLineStart(ALine); i<end; ) {
      size_t after = nextColumn(column,MText[i]);
      if (AColumn < (column + after) * 0.5) return i;
      column = after;
      i = next(i);
    }
    return end;
  }

//------------------------------
public: // cursor
//------------------------------

  void setCursor(size_t APos, bool ASelect) {
    MCursor = (APos > MText.size()) ? MText.size() : APos;
    while ((MCursor > 0) && (MCursor < MText.size()) && isInside(MText[MCursor])) MCursor--;
    if (!ASelect) MAnchor = MCursor;
    MKeepColumn = false;
    MCanJoin = false;
  }

  void select(size_t ABegin, size_t AEnd) {
    setCursor(ABegin,false);
    setCursor(AEnd,true);
  }

  void selectAll() { select(0,MText.size()); }

  // the word at the cursor, or the spaces, or one other letter

  void selectWord() {
    size_t begin = MCursor;
    size_t line_end = getLineEnd(findLine(MCursor));
    size_t line_start = getLineStart(findLine(MCursor));
    if ((begin == line_end) && (begin > line_start)) begin = previous(begin);
    if (begin == line_end) return;
    int kind = getKind(MText[begin]);
    size_t end = next(begin);
    if (kind != 2) {
      while ((begin > line_start) && (getKind(MText[begin-1]) == kind)) begin--;
      while ((end < line_end) && (getKind(MText[end]) == kind)) end++;
    }
    select(begin,end);
  }

  // with the line break

  void selectLines(size_t AFirst, size_t ALast) {
    bool up = (ALast < AFirst);
    size_t first = up ? ALast : AFirst;
    size_t last  = up ? AFirst : ALast;
    size_t begin = getLineStart(first);
    size_t end = (last + 1 < MStarts.size()) ? MStarts[last+1] : MText.size();
    if (up) select(end,begin);
    else select(begin,end);
  }

  //----------

  // true if it was found. from the cursor, and then from the top. upper and lower case are the same

  bool find(const std::string& AText, bool ABackwards=false) {
    if (AText.empty()) return false;
    std::string text = lower(MText);
    std::string what = lower(AText);
    size_t pos;
    if (ABackwards) {
      pos = (getBegin() > 0) ? text.rfind(what,getBegin() - 1) : std::string::npos;
      if (pos == std::string::npos) pos = text.rfind(what);
    }
    else {
      pos = text.find(what,getEnd());
      if (pos == std::string::npos) pos = text.find(what);
    }
    if (pos == std::string::npos) return false;
    select(pos,pos + what.size());
    return true;
  }

  //----------

  // keys that only move the cursor. APage: lines on the screen. false if it isn't one of them

  bool moveKey(const std::string& AKey, bool ACtrl, bool AShift, size_t APage) {
    size_t line = findLine(MCursor);
    if (AKey == "Left") {
      if (hasSelection() && !AShift && !ACtrl) setCursor(getBegin(),false);
      else setCursor(ACtrl ? previousWord(MCursor) : previous(MCursor),AShift);
    }
    else if (AKey == "Right") {
      if (hasSelection() && !AShift && !ACtrl) setCursor(getEnd(),false);
      else setCursor(ACtrl ? nextWord(MCursor) : next(MCursor),AShift);
    }
    else if (AKey == "Home") {
      size_t start = getLineStart(line);
      size_t first = start + getIndent(line).size();    // first to the text, and then to the edge
      setCursor(ACtrl ? 0 : ((MCursor == first) ? start : first),AShift);
    }
    else if (AKey == "End")       setCursor(ACtrl ? MText.size() : getLineEnd(line),AShift);
    else if (AKey == "Up")        moveLines(-1,AShift);
    else if (AKey == "Down")      moveLines(1,AShift);
    else if (AKey == "Page_Up")   moveLines(-(long)APage,AShift);
    else if (AKey == "Page_Down") moveLines(APage,AShift);
    else return false;
    return true;
  }

//------------------------------
public: // changing the text
//------------------------------

  // AText replaces what is marked

  void insert(const std::string& AText) { replace(getBegin(),getEnd(),AText,SINGLE); }

  // one letter from the keyboard

  void type(const std::string& AText) { replace(getBegin(),getEnd(),AText,TYPING); }

  //----------

  // keys that change the text

  bool editKey(const std::string& AKey, bool ACtrl, bool AShift) {
    if (AKey == "Enter") {
      size_t begin = getBegin();
      std::string indent = getIndent(findLine(begin));
      size_t before = begin - getLineStart(findLine(begin));
      if (before < indent.size()) indent.resize(before);
      if ((begin > 0) && (MText[begin-1] == '{')) indent += "  ";
      replace(begin,getEnd(),"\n" + indent,SINGLE);
    }
    else if (AKey == "Tab") indentLines(AShift);
    else if (AKey == "Backspace") {
      if (hasSelection()) erase();
      else replace(ACtrl ? previousWord(MCursor) : previous(MCursor),MCursor,"",ERASING);
    }
    else if (AKey == "Delete") {
      if (hasSelection()) erase();
      else replace(MCursor,ACtrl ? nextWord(MCursor) : next(MCursor),"",SINGLE);
    }
    else return false;
    return true;
  }

  void erase() { replace(getBegin(),getEnd(),"",SINGLE); }

  // everything, as one undo step. the cursor stays about where it is

  void replaceAll(const std::string& AText) {
    size_t line = findLine(MCursor);
    size_t column = getColumn(MCursor);
    size_t same = 0;                                    // only the part that is different, so the marks stay
    size_t shortest = (AText.size() < MText.size()) ? AText.size() : MText.size();
    while ((same < shortest) && (AText[same] == MText[same])) same++;
    while ((same > 0) && (same < AText.size()) && isInside(AText[same])) same--;
    if ((same == AText.size()) && (same == MText.size())) return;
    size_t end = 0;
    while ((end < shortest - same) && (AText[AText.size()-1-end] == MText[MText.size()-1-end])) end++;
    while ((end > 0) && isInside(MText[MText.size()-end])) end--;
    replace(same,MText.size() - end,AText.substr(same,AText.size() - end - same),SINGLE);
    setCursor(findPos(line,column),false);
  }

//------------------------------
public: // undo
//------------------------------

  bool canUndo() const { return MDone > 0; }
  bool canRedo() const { return MDone < MEdits.size(); }

  void undo() {
    if (!canUndo()) return;
    const Edit& edit = MEdits[--MDone];
    change(edit.pos,edit.pos + edit.inserted.size(),edit.removed);
    size_t anchor = edit.anchor;
    setCursor(edit.cursor,false);
    MAnchor = anchor;
  }

  void redo() {
    if (!canRedo()) return;
    const Edit& edit = MEdits[MDone++];
    change(edit.pos,edit.pos + edit.removed.size(),edit.inserted);
    setCursor(edit.pos + edit.inserted.size(),false);
  }

//------------------------------
private:
//------------------------------

  void replace(size_t ABegin, size_t AEnd, const std::string& AText, Kind AKind) {
    if ((ABegin == AEnd) && AText.empty()) return;
    bool can_join = MCanJoin && (MDone > 0) && (MDone == MEdits.size()) && (MDone != MSaved);
    if (MDone < MEdits.size()) {
      MEdits.resize(MDone);
      if ((MSaved != (size_t)-1) && (MSaved > MDone)) MSaved = (size_t)-1;
    }
    Edit* last = can_join ? &MEdits.back() : nullptr;
    if (last && (last->kind != AKind)) last = nullptr;
    if (last && (AKind == TYPING) && ((ABegin != AEnd) || (ABegin != last->pos + last->inserted.size()))) last = nullptr;
    if (last && (AKind == TYPING) && (MText[ABegin-1] == ' ') && (AText != " ")) last = nullptr;    // one word at a time
    if (last && (AKind == ERASING) && (AEnd != last->pos)) last = nullptr;
    if (last && (AKind == TYPING)) last->inserted += AText;
    else if (last && (AKind == ERASING)) {
      last->removed = MText.substr(ABegin,AEnd - ABegin) + last->removed;
      last->pos = ABegin;
    }
    else {
      MEdits.push_back({ ABegin, MText.substr(ABegin,AEnd - ABegin), AText, MCursor, MAnchor, AKind });
      if (MEdits.size() > SMIE_TEXT_UNDO) {
        MEdits.erase(MEdits.begin());
        MSaved = ((MSaved == 0) || (MSaved == (size_t)-1)) ? (size_t)-1 : MSaved - 1;
      }
      MDone = MEdits.size();
    }
    change(ABegin,AEnd,AText);
    setCursor(ABegin + AText.size(),false);
    MCanJoin = (AKind != SINGLE);
  }

  //----------

  void change(size_t ABegin, size_t AEnd, const std::string& AText) {
    size_t line = findLine(ABegin);
    long lines = -(long)(findLine(AEnd) - line);
    for (char c : AText) if (c == '\n') lines++;
    bool from_start = (ABegin == getLineStart(line));   // then the line itself is moved too
    for (SMIE_TextMark& mark : marks) {
      if ((mark.line > line) || (from_start && (mark.line == line) && (lines > 0))) {
        long moved = (long)mark.line + lines;
        mark.line = (moved < (long)line) ? line : moved;
      }
    }
    MText.replace(ABegin,AEnd - ABegin,AText);
    findLines();
  }

  //----------

  void findLines() {
    MStarts.assign(1,0);
    for (size_t i=0; i<MText.size(); i++) if (MText[i] == '\n') MStarts.push_back(i + 1);
    MVersion++;
  }

  //----------

  void moveLines(long ALines, bool ASelect) {
    size_t column = MKeepColumn ? MWantColumn : getColumn(MCursor);
    long line = (long)findLine(MCursor) + ALines;
    if (line < 0) setCursor(0,ASelect);
    else if (line >= (long)MStarts.size()) setCursor(MText.size(),ASelect);
    else setCursor(findPos(line,column),ASelect);
    MWantColumn = column;
    MKeepColumn = true;
  }

  //----------

  // several lines: move them. else spaces to the next stop

  void indentLines(bool ABack) {
    size_t first = findLine(getBegin());
    size_t last = findLine(getEnd());
    if ((first == last) && !ABack) {
      size_t column = getColumn(getBegin());
      replace(getBegin(),getEnd(),std::string(SMIE_TAB_SIZE - (column % SMIE_TAB_SIZE),' '),SINGLE);
      return;
    }
    bool several = (last > first);
    if (several && (getEnd() == getLineStart(last))) last--;      // nothing is marked in that one
    size_t cursor = MCursor - getLineStart(first);
    size_t begin = getLineStart(first);
    size_t end = getLineEnd(last);
    std::string text;
    for (size_t i=first; i<=last; i++) {
      std::string line = getLine(i);
      if (!ABack) { if (!line.empty()) line.insert(0,SMIE_TAB_SIZE,' '); }
      else if (!line.empty() && (line[0] == '\t')) line.erase(0,1);
      else {
        size_t spaces = 0;
        while ((spaces < SMIE_TAB_SIZE) && (spaces < line.size()) && (line[spaces] == ' ')) spaces++;
        line.erase(0,spaces);
      }
      text += line + ((i < last) ? "\n" : "");
    }
    size_t removed = (end - begin) - ((text.size() < end - begin) ? text.size() : end - begin);
    if (text == MText.substr(begin,end - begin)) return;
    replace(begin,end,text,SINGLE);
    if (several) selectLines(first,last);
    else setCursor(begin + ((cursor > removed) ? cursor - removed : 0),false);
  }

  //----------

  std::string getIndent(size_t ALine) const {
    size_t start = getLineStart(ALine);
    size_t pos = start;
    while ((pos < getLineEnd(ALine)) && ((MText[pos] == ' ') || (MText[pos] == '\t'))) pos++;
    return MText.substr(start,pos - start);
  }

  //----------

  static bool isInside(char AByte) { return (AByte & 0xc0) == 0x80; }

  // 0 space, 1 word, 2 other

  static int getKind(char AByte) {
    unsigned char c = AByte;
    if ((c == ' ') || (c == '\t') || (c == '\n')) return 0;
    if ((c == '_') || (c >= 128) || ((c >= '0') && (c <= '9')) || ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z'))) return 1;
    return 2;
  }

  size_t previous(size_t APos) const {
    if (APos > 0) APos--;
    while ((APos > 0) && isInside(MText[APos])) APos--;
    return APos;
  }

  size_t next(size_t APos) const {
    if (APos < MText.size()) APos++;
    while ((APos < MText.size()) && isInside(MText[APos])) APos++;
    return APos;
  }

  size_t previousWord(size_t APos) const {
    while ((APos > 0) && (getKind(MText[APos-1]) == 0)) APos--;
    if (APos == 0) return 0;
    int kind = getKind(MText[APos-1]);
    while ((APos > 0) && (getKind(MText[APos-1]) == kind)) APos--;
    return APos;
  }

  size_t nextWord(size_t APos) const {
    if (APos >= MText.size()) return APos;
    int kind = getKind(MText[APos]);
    if (kind != 0) while ((APos < MText.size()) && (getKind(MText[APos]) == kind)) APos++;
    while ((APos < MText.size()) && (getKind(MText[APos]) == 0)) APos++;
    return APos;
  }

  static std::string lower(std::string AText) {
    for (char& c : AText) if ((c >= 'A') && (c <= 'Z')) c += 32;
    return AText;
  }

};

//----------------------------------------------------------------------
#endif
