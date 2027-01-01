#ifndef smie_text_included
#define smie_text_included
//----------------------------------------------------------------------

/*
  small text helpers for the file formats and the code generator.

  numbers never go through printf/strtod: those follow the system locale,
  and with a norwegian one 0.5 would be written as 0,5. (for old compilers there is a way around it)
*/

#include <charconv>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>
#include "core/smie_read_file.h"

typedef std::vector<std::string> SMIE_Strings;

//----------------------------------------------------------------------

inline bool SMIE_IsNameStart(char c) { return ((c >= 'a') && (c <= 'z')) || ((c >= 'A') && (c <= 'Z')) || (c == '_'); }
inline bool SMIE_IsDigit(char c)     { return (c >= '0') && (c <= '9'); }
inline bool SMIE_IsNameChar(char c)  { return SMIE_IsNameStart(c) || SMIE_IsDigit(c); }

//----------

// true if AText can be used as a name in the generated c code
// (names starting with '_' are reserved for the compiler)

inline bool SMIE_IsName(const std::string& AText) {
  static const char* reserved[] = {
    "auto","break","case","char","const","continue","default","do","double","else","enum","extern","float",
    "for","goto","if","inline","int","long","register","restrict","return","short","signed","sizeof","static",
    "struct","switch","typedef","union","unsigned","void","volatile","while",
    // used by the generated code itself
    "s","self","sr","params","inputs","outputs","frame","frames","main",
    "main_in_left","main_in_right","main_side_left","main_side_right","main_out_left","main_out_right","more_out_left","more_out_right","more_out",
    "voice","voice_list","voice_values","voice_sum","voice_level","voice_busy","voice_count","note_data","note_channels","note_zones","note_state","note_ends","note_knobs","fast_filters","fast_step","knob_values","held_values","tail_values","shown_values","value_lists",
    "voice_mode","note_key","note_pitch","note_velocity","note_release","note_controls","midi_controls","note_send","note_send_bend","note_send_pressure","note_send_timbre","note_send_part","send_first","midi_send","note_sends","send_note","send_time","sent_notes","last_note_state","last_note_key","last_note_gate","last_note_velocity","last_note_bend","last_note_number","last_note_held","last_note_keys","last_note_velocities","note_gate","note_bend","note_pressure","note_timbre",
    "song_tempo","song_beat","song_playing","song_step",
    "copy_number","copy_count","copy_start","copy_seed"
  };
  if (AText.empty() || !SMIE_IsNameStart(AText[0]) || (AText[0] == '_')) return false;
  if ((AText == "gfx") || (AText.compare(0,4,"gfx_") == 0)) return false;     // for drawing
  if ((AText == "mouse") || (AText.compare(0,6,"mouse_") == 0)) return false;
  for (char c : AText) if (!SMIE_IsNameChar(c)) return false;
  for (const char* r : reserved) if (AText == r) return false;
  return true;
}

//----------

// what a file is about: the comment at the top, as one line

inline std::string SMIE_GetAbout(const std::string& AText) {
  std::string result;
  std::istringstream stream(AText);
  for (std::string line; std::getline(stream,line); ) {
    while (!line.empty() && ((line.back() == '\r') || (line.back() == ' '))) line.pop_back();
    if (!line.empty() && (line[0] == '#')) {
      size_t begin = line.find_first_not_of("# ");
      if (begin != std::string::npos) result += (result.empty() ? "" : " ") + line.substr(begin);
    }
    else if (!result.empty() || (!line.empty() && (line.compare(0,10,"smie-graph") != 0))) break;
  }
  return result;
}

//----------

#if defined(__cpp_lib_to_chars) && !defined(SMIE_OLD_NUMBERS)

inline bool SMIE_ParseFloat(const std::string& AText, float* AValue) {
  const char* begin = AText.data();
  const char* end   = begin + AText.size();
  float value = 0.0f;
  std::from_chars_result result = std::from_chars(begin,end,value);
  if ((result.ec != std::errc()) || (result.ptr != end) || !std::isfinite(value)) return false;
  *AValue = value;
  return true;
}

//----------

// shortest text that gives exactly the same float when it is read back

inline std::string SMIE_FloatToText(float AValue) {
  char buffer[64];
  std::to_chars_result result = std::to_chars(buffer,buffer+sizeof(buffer),AValue);
  return std::string(buffer,result.ptr);
}

#else

// gcc 9 and 10 don't have those for float. these do the same, and don't care which language the daw has chosen (1.5 or 1,5)

inline bool SMIE_ParseFloat(const std::string& AText, float* AValue) {
  static locale_t plain = newlocale(LC_ALL_MASK,"C",nullptr);
  if (AText.empty() || (AText.find_first_not_of("0123456789.-+eE") != std::string::npos) || (AText[0] == '+')) return false;
  char* end = nullptr;
  float value = strtof_l(AText.c_str(),&end,plain);
  if ((end != AText.c_str() + AText.size()) || !std::isfinite(value)) return false;
  *AValue = value;
  return true;
}

//----------

inline std::string SMIE_FloatToText(float AValue) {
  if (!std::isfinite(AValue)) return std::isnan(AValue) ? "nan" : (AValue < 0.0f) ? "-inf" : "inf";
  std::string sign = std::signbit(AValue) ? "-" : "";
  float value = std::fabs(AValue);
  if (value == 0.0f) return sign + "0";
  std::string digits, power;
  int exponent = 0;
  for (int count=0; count<9; count++) {                       // as few digits as possible
    char buffer[64];
    snprintf(buffer,sizeof(buffer),"%.*e",count,(double)value);
    const char* e = strchr(buffer,'e');
    exponent = atoi(e + 1);
    power = e;
    digits.clear();
    for (const char* c=buffer; c<e; c++) if ((*c >= '0') && (*c <= '9')) digits += *c;
    float same = 0.0f;
    if (SMIE_ParseFloat(digits.substr(0,1) + "." + digits.substr(1) + power,&same) && (same == value)) break;
  }
  std::string tiny = digits.substr(0,1) + ((digits.size() > 1) ? "." + digits.substr(1) : "") + power;
  std::string plain;
  int size = (int)digits.size();
  if (exponent < 0) plain = "0." + std::string(-exponent - 1,'0') + digits;
  else if (exponent + 1 < size) plain = digits.substr(0,exponent + 1) + "." + digits.substr(exponent + 1);
  else {
    char buffer[64];
    snprintf(buffer,sizeof(buffer),"%.0f",(double)value);
    plain = buffer;
  }
  return sign + ((plain.size() <= tiny.size()) ? plain : tiny);
}

#endif

//----------

// as a c constant: 1.0f, 1e-07f

inline std::string SMIE_FloatToCode(float AValue) {
  std::string text = SMIE_FloatToText(AValue);
  if (text.find_first_of(".e") == std::string::npos) text += ".0";
  return text + "f";
}

//----------

// quoted, for c strings and for our own files

inline std::string SMIE_Quote(const std::string& AText) {
  std::string result = "\"";
  for (char c : AText) {
    if ((unsigned char)c < 32) continue;
    if ((c == '"') || (c == '\\')) result += '\\';
    result += c;
  }
  return result + "\"";
}

//----------

// splits a line into words. "several words" is one word, # starts a comment.
// returns false if a quote is not closed

inline bool SMIE_SplitLine(const std::string& ALine, SMIE_Strings* AWords, std::string* AComment=nullptr) {
  AWords->clear();
  size_t i = 0;
  while (i < ALine.size()) {
    char c = ALine[i];
    if ((c == ' ') || (c == '\t') || (c == '\r')) { i++; continue; }
    if (c == '#') {
      size_t begin = ALine.find_first_not_of(" \t#",i);
      size_t end = ALine.find_last_not_of(" \t\r");
      if (AComment && (begin != std::string::npos)) *AComment = ALine.substr(begin,end + 1 - begin);
      break;
    }
    std::string word;
    if (c == '"') {
      i++;
      while ((i < ALine.size()) && (ALine[i] != '"')) {
        if ((ALine[i] == '\\') && (i + 1 < ALine.size())) i++;
        word += ALine[i++];
      }
      if (i >= ALine.size()) return false;
      i++;
    }
    else {
      while ((i < ALine.size()) && (ALine[i] != ' ') && (ALine[i] != '\t') && (ALine[i] != '\r')) word += ALine[i++];
    }
    AWords->push_back(word);
  }
  return true;
}

//----------

// "file:line: message", the format editors and compilers use

inline std::string SMIE_Error(const std::string& AFile, int ALine, const std::string& AText) {
  return AFile + ":" + std::to_string(ALine) + ": " + AText;
}

//----------------------------------------------------------------------
#endif
