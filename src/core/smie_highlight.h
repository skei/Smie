#ifndef smie_highlight_included
#define smie_highlight_included
//----------------------------------------------------------------------

/*
  finds out which parts of a text are comments, words the language knows, numbers and so on.
  not exact, it only has to look right
*/

#include <cstring>
#include <string>
#include <vector>

//----------------------------------------------------------------------

enum SMIE_TextColor {
  SMIE_TEXT_NORMAL = 0,
  SMIE_TEXT_COMMENT,
  SMIE_TEXT_WORD,         // if, float, ...
  SMIE_TEXT_NUMBER,
  SMIE_TEXT_STRING,
  SMIE_TEXT_SECTION       // sample: and [layout], and # lines in c
};

struct SMIE_TextSpan {
  size_t          begin;  // in the line
  size_t          end;
  SMIE_TextColor  color;
};

typedef std::vector<SMIE_TextSpan> SMIE_TextSpans;

//----------------------------------------------------------------------

class SMIE_Highlighter {

public:

  enum Language { PLAIN, C, MODULE, CONFIG };

private:

  Language  MLanguage = PLAIN;
  bool      MComment  = false;    // inside of /* */
  bool      MHeader   = true;     // the part of a .mod file before the first section

public:

  SMIE_Highlighter(Language ALanguage) { MLanguage = ALanguage; }

  //----------

  // from the end of the file name

  static Language findLanguage(const std::string& APath) {
    size_t dot = APath.rfind('.');
    if (dot == std::string::npos) return PLAIN;
    std::string name = " " + APath.substr(dot + 1) + " ";
    if (strstr(" c h cc cpp hpp cxx ",name.c_str())) return C;
    if (name == " mod ") return MODULE;
    if (strstr(" cfg graph ini conf sh ",name.c_str())) return CONFIG;
    return PLAIN;
  }

  //----------

  // call this for all lines, from the first one. only what isn't normal is returned

  SMIE_TextSpans nextLine(const std::string& ALine) {
    if (MLanguage == PLAIN) return {};
    if (MLanguage == CONFIG) return simpleLine(ALine);
    if (MLanguage == MODULE) {
      const char* sections[] = { "include:", "state:", "tables:", "prepare:", "close:", "init:", "block:", "early:", "sample:", "gfx:", "mouse:" };
      for (const char* section : sections) if (ALine == section) {
        MHeader = false;
        MComment = false;
        return {{ 0, ALine.size(), SMIE_TEXT_SECTION }};
      }
      if (MHeader) return simpleLine(ALine);
    }
    return codeLine(ALine);
  }

//------------------------------
private:
//------------------------------

  static bool isLetter(char c) { return (c == '_') || ((c >= 'a') && (c <= 'z')) || ((c >= 'A') && (c <= 'Z')); }
  static bool isDigit(char c)  { return (c >= '0') && (c <= '9'); }

  static bool isIn(const char* AList, const std::string& AWord) {
    return strstr(AList,(" " + AWord + " ").c_str()) != nullptr;
  }

  //----------

  static size_t skipString(const std::string& ALine, size_t APos) {
    char quote = ALine[APos++];
    while ((APos < ALine.size()) && (ALine[APos] != quote)) APos += (ALine[APos] == '\\') ? 2 : 1;
    return (APos < ALine.size()) ? APos + 1 : ALine.size();
  }

  static size_t skipNumber(const std::string& ALine, size_t APos) {
    while (APos < ALine.size()) {
      char c = ALine[APos];
      bool sign = ((c == '+') || (c == '-')) && ((ALine[APos-1] == 'e') || (ALine[APos-1] == 'E'));
      if (!isDigit(c) && !isLetter(c) && (c != '.') && !sign) break;
      APos++;
    }
    return APos;
  }

  static size_t skipWord(const std::string& ALine, size_t APos) {
    while ((APos < ALine.size()) && (isLetter(ALine[APos]) || isDigit(ALine[APos]))) APos++;
    return APos;
  }

  //----------

  // # is a comment

  SMIE_TextSpans simpleLine(const std::string& ALine) {
    const char* words = " module version group in out signal param spectrum picture min max unit scale log linear smooth show face or voices meter uses link package file "
      "latency takes key_names tail size smie-graph plugin node set wire knob preset ";
    SMIE_TextSpans result;
    if (!ALine.empty() && (ALine[0] == '[')) return {{ 0, ALine.size(), SMIE_TEXT_SECTION }};
    for (size_t i=0; i<ALine.size(); ) {
      size_t begin = i;
      bool after_space = (i == 0) || (ALine[i-1] == ' ') || (ALine[i-1] == '\t');
      if ((ALine[i] == '#') && after_space) { result.push_back({ i, ALine.size(), SMIE_TEXT_COMMENT }); break; }
      if (ALine[i] == '"') { i = skipString(ALine,i); result.push_back({ begin, i, SMIE_TEXT_STRING }); }
      else if (isDigit(ALine[i]) && (after_space || (ALine[i-1] == '-'))) { i = skipNumber(ALine,i); result.push_back({ begin, i, SMIE_TEXT_NUMBER }); }
      else if (isLetter(ALine[i])) {
        i = skipWord(ALine,i);
        if ((MLanguage == MODULE) && isIn(words,ALine.substr(begin,i - begin))) result.push_back({ begin, i, SMIE_TEXT_WORD });
      }
      else i++;
    }
    return result;
  }

  //----------

  SMIE_TextSpans codeLine(const std::string& ALine) {
    const char* words = " auto break case char const continue default do double else enum extern float for goto if inline int long "
      "register restrict return short signed sizeof static struct switch typedef union unsigned void volatile while "
      "bool class delete explicit false final friend namespace new nullptr operator override private protected public "
      "template this true typename using virtual int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t size_t ";
    SMIE_TextSpans result;
    size_t first = ALine.find_first_not_of(" \t");
    for (size_t i=0; i<ALine.size(); ) {
      size_t begin = i;
      if (MComment || (ALine.compare(i,2,"/*") == 0)) {
        size_t end = ALine.find("*/",MComment ? i : i + 2);
        MComment = (end == std::string::npos);
        i = MComment ? ALine.size() : end + 2;
        result.push_back({ begin, i, SMIE_TEXT_COMMENT });
      }
      else if (ALine.compare(i,2,"//") == 0) { result.push_back({ i, ALine.size(), SMIE_TEXT_COMMENT }); break; }
      else if ((ALine[i] == '#') && (i == first)) {
        i = skipWord(ALine,i + 1);
        result.push_back({ begin, i, SMIE_TEXT_SECTION });
      }
      else if ((ALine[i] == '"') || (ALine[i] == '\'')) { i = skipString(ALine,i); result.push_back({ begin, i, SMIE_TEXT_STRING }); }
      else if (isDigit(ALine[i]) || ((ALine[i] == '.') && (i + 1 < ALine.size()) && isDigit(ALine[i+1]))) {
        i = skipNumber(ALine,i + 1);
        result.push_back({ begin, i, SMIE_TEXT_NUMBER });
      }
      else if (isLetter(ALine[i])) {
        i = skipWord(ALine,i);
        if (isIn(words,ALine.substr(begin,i - begin))) result.push_back({ begin, i, SMIE_TEXT_WORD });
      }
      else i++;
    }
    return result;
  }

};

//----------------------------------------------------------------------
#endif
