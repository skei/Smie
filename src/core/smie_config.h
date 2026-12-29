#ifndef smie_config_included
#define smie_config_included
//----------------------------------------------------------------------

/*
  config files:

    # a comment
    [section]
    key = value
    key = "a value with # or spaces at the ends"

  the order is kept, and so are the line numbers, for error messages
*/

#include "graph/smie_text.h"

//----------------------------------------------------------------------

struct SMIE_ConfigItem {
  std::string section;
  std::string key;
  std::string value;
  int         line;
};

//----------------------------------------------------------------------

class SMIE_Config {

private:

  std::string                   MFile   = "";
  std::vector<SMIE_ConfigItem>  MItems  = {};

public:

  // returns what is wrong, or empty if ok

  std::string parse(const std::string& AFile, const std::string& AText) {
    MFile = AFile;
    MItems.clear();
    std::string section;
    std::stringstream stream(AText);
    std::string line;
    int number = 0;
    while (std::getline(stream,line)) {
      number++;
      line = trim(line);
      if (line.empty() || (line[0] == '#')) continue;
      if (line[0] == '[') {
        size_t end = line.find(']');
        if (end == std::string::npos) return SMIE_Error(MFile,number,"missing ]");
        section = trim(line.substr(1,end - 1));
        continue;
      }
      size_t equal = line.find('=');
      if (equal == std::string::npos) return SMIE_Error(MFile,number,"this should be: name = value");
      SMIE_ConfigItem item;
      item.section = section;
      item.key     = trim(line.substr(0,equal));
      item.line    = number;
      if (item.key.empty()) return SMIE_Error(MFile,number,"the name is missing");
      if (!parseValue(trim(line.substr(equal + 1)),&item.value)) return SMIE_Error(MFile,number,"missing \"");
      MItems.push_back(item);
    }
    return "";
  }

  //----------

  std::string load(const std::string& APath) {
    std::string text;
    if (!SMIE_ReadFile(APath,&text)) return APath + ": can't read file";
    size_t slash = APath.rfind('/');
    return parse((slash == std::string::npos) ? APath : APath.substr(slash + 1),text);
  }

  //----------

  // nullptr if it isn't there. if it is there twice, the last one counts

  const SMIE_ConfigItem* find(const std::string& ASection, const std::string& AKey) const {
    for (size_t i=MItems.size(); i-- > 0; ) {
      if ((MItems[i].section == ASection) && (MItems[i].key == AKey)) return &MItems[i];
    }
    return nullptr;
  }

  //----------

  std::string get(const std::string& ASection, const std::string& AKey, const std::string& ADefault="") const {
    const SMIE_ConfigItem* item = find(ASection,AKey);
    return item ? item->value : ADefault;
  }

  //----------

  bool getBool(const std::string& ASection, const std::string& AKey, bool ADefault) const {
    std::string value = get(ASection,AKey);
    if ((value == "yes") || (value == "true") || (value == "on")  || (value == "1")) return true;
    if ((value == "no") || (value == "false") || (value == "off") || (value == "0")) return false;
    return ADefault;
  }

  //----------

  float getFloat(const std::string& ASection, const std::string& AKey, float ADefault) const {
    float value = ADefault;
    SMIE_ParseFloat(get(ASection,AKey),&value);
    return value;
  }

  //----------

  std::vector<SMIE_ConfigItem> getSection(const std::string& ASection) const {
    std::vector<SMIE_ConfigItem> result;
    for (const SMIE_ConfigItem& item : MItems) if (item.section == ASection) result.push_back(item);
    return result;
  }

  //----------

  const std::vector<SMIE_ConfigItem>& getItems() const { return MItems; }

  //----------

  std::string error(const SMIE_ConfigItem& AItem, const std::string& AText) const {
    return SMIE_Error(MFile,AItem.line,AText);
  }

  //----------

  const std::string& getFile() const { return MFile; }

//------------------------------
public:
//------------------------------

  static std::string trim(const std::string& AText) {
    size_t begin = AText.find_first_not_of(" \t\r");
    if (begin == std::string::npos) return "";
    return AText.substr(begin,AText.find_last_not_of(" \t\r") - begin + 1);
  }

  //----------

  static SMIE_Strings splitWords(const std::string& AText) {
    SMIE_Strings result;
    std::stringstream stream(AText);
    std::string word;
    while (stream >> word) result.push_back(word);
    return result;
  }

private:

  // without quotes the value ends at " #"

  static bool parseValue(const std::string& AText, std::string* AValue) {
    if (AText.empty() || (AText[0] != '"')) {
      size_t comment = (!AText.empty() && (AText[0] == '#')) ? 0 : AText.find(" #");
      *AValue = trim(AText.substr(0,comment));
      return true;
    }
    for (size_t i=1; i<AText.size(); i++) {
      if (AText[i] == '"') return true;
      if ((AText[i] == '\\') && (i + 1 < AText.size())) i++;
      *AValue += AText[i];
    }
    return false;
  }

};

//----------------------------------------------------------------------
#endif
