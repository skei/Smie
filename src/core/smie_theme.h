#ifndef smie_theme_included
#define smie_theme_included
//----------------------------------------------------------------------

/*
  a theme is a file in themes/, with colors as red, green and blue from 00 to ff:

    [front]                   # the front of a plugin, and what modules draw with gfx_theme
    back   = 21242a
    accent = faa640

    [editor]                  # the windows of smie
    back   = 21242a

    [groups]                  # in the list of modules. groups of your own can be here too
    filters = 66b8fa

  in [front] a color can also be "track": the one the track has in the daw. if nobody knows it, it is as below.

  what isn't in the file is as in the ones below. themes/dark.cfg has all the names, with
  a few words about each. there is no gui code here
*/

#include <map>
#include "core/smie_config.h"

//----------------------------------------------------------------------

struct SMIE_ThemeItem {
  const char* section;
  const char* name;
  uint32_t    color;      // 0xrrggbb
};

static const SMIE_ThemeItem SMIE_THEME_ITEMS[] = {
  { "front",  "back",     0x21242a },   // the first five are what gfx_theme can use
  { "front",  "dim",      0x99a1ad },
  { "front",  "bright",   0xe6e8ed },
  { "front",  "accent",   0xfaa640 },
  { "front",  "second",   0x66b8fa },
  { "front",  "panel",    0x2e3038 },
  { "front",  "box",      0x363842 },
  { "front",  "line",     0x525763 },
  { "front",  "dial",     0x4a4f5c },
  { "editor", "back",     0x212429 },
  { "editor", "panel",    0x2e3038 },
  { "editor", "bar",      0x1a1c1f },
  { "editor", "button",   0x424752 },
  { "editor", "hover",    0x575e6b },
  { "editor", "node",     0x3d424d },
  { "editor", "line",     0x616975 },
  { "editor", "text",     0xe6e8ed },
  { "editor", "dim",      0x99a1ad },
  { "editor", "signal",   0xfaa640 },
  { "editor", "param",    0x66b8fa },
  { "editor", "spectrum", 0x9ad17f },
  { "editor", "picture",  0xe58ac0 },
  { "editor", "values",   0xe8d85c },
  { "editor", "error",    0xfa6b61 },
  { "editor", "word",     0x78bdfa },
  { "editor", "number",   0xedb87a },
  { "editor", "string",   0xa3d48c },
  { "editor", "section",  0xd99ee6 },
  { "editor", "comment",  0x859199 },
  { "editor", "marked",   0x3d5473 },
  { "editor", "wrong",    0x5c2b2b }
};

enum { SMIE_NUM_THEME_ITEMS = sizeof(SMIE_THEME_ITEMS) / sizeof(SMIE_THEME_ITEMS[0]) };

// the groups of modules. on a light background they are darker

static const struct { const char* name; uint32_t color; } SMIE_GROUP_COLORS[] = {
  { "in and out",      0xd5dae3 },
  { "midi",            0xf08fb0 },
  { "sources",         0xfaa640 },
  { "physical",        0xd98f5f },
  { "phase",           0xf2d35b },
  { "building blocks", 0xc2b280 },
  { "filters",         0x66b8fa },
  { "effects",         0x929cff },
  { "partials",        0xb99cf2 },
  { "pictures",        0xe58ac0 },
  { "values",          0xe8d85c },
  { "mixing",          0x58c7bf },
  { "modulation",      0xc58af0 },
  { "tempo",           0xf27a68 },
  { "analysis",        0x7fd8a6 },
  { "math",            0x9fb0c8 },
  { "controls",        0xe6a3e0 },
  { "look",            0x8fd6f2 },
  { "containers",      0xb89f8c }
};

//----------------------------------------------------------------------

class SMIE_Theme {

private:

  uint32_t MColors[SMIE_NUM_THEME_ITEMS];     // the same order as above
  bool     MIsTrack[SMIE_NUM_THEME_ITEMS] = {};   // the color of the track
  std::map<std::string,uint32_t> MGroups = {};    // the ones in the file

public:

  SMIE_Theme() {
    for (int i=0; i<SMIE_NUM_THEME_ITEMS; i++) MColors[i] = SMIE_THEME_ITEMS[i].color;
  }

  uint32_t getColor(int AIndex) const { return MColors[AIndex]; }
  bool isTrack(int AIndex) const { return MIsTrack[AIndex]; }

  // black if there is no such color

  uint32_t getColor(const std::string& ASection, const std::string& AName) const {
    int index = find(ASection,AName);
    return (index >= 0) ? MColors[index] : 0;
  }

  // a group nobody has chosen a color for gets one of the others, always the same. effects/old has the color of effects

  uint32_t getGroupColor(const std::string& AGroup) const {
    std::map<std::string,uint32_t>::const_iterator it = MGroups.find(AGroup);
    if (it != MGroups.end()) return it->second;
    size_t slash = AGroup.find('/');
    if (slash != std::string::npos) return getGroupColor(AGroup.substr(0,slash));
    if (AGroup == "spectrum") return getColor("editor","spectrum");       // like the wires
    uint32_t number = 0;
    for (char c : AGroup) number = number * 31 + (unsigned char)c;
    uint32_t color = SMIE_GROUP_COLORS[number % (sizeof(SMIE_GROUP_COLORS) / sizeof(SMIE_GROUP_COLORS[0]))].color;
    for (const auto& group : SMIE_GROUP_COLORS) if (AGroup == group.name) color = group.color;
    return fit(color);
  }

  // a wire from a unit. AColor: what the unit says, or -1. a theme can say something else, in [groups]

  uint32_t getWireColor(const std::string& AName, int AColor) const {
    return ((AColor < 0) || MGroups.count(AName)) ? getGroupColor(AName) : fit((uint32_t)AColor);
  }

  // darker, if the theme is light

  uint32_t fit(uint32_t color) const {
    uint32_t back = getColor("editor","panel");
    if ((back >> 16) + ((back >> 8) & 255) + (back & 255) < 384) return color;
    uint32_t result = 0;
    for (int i=0; i<3; i++) result |= ((color >> (i * 8)) & 255) * 9 / 16 << (i * 8);
    return result;
  }

  static int find(const std::string& ASection, const std::string& AName) {
    for (int i=0; i<SMIE_NUM_THEME_ITEMS; i++) if ((ASection == SMIE_THEME_ITEMS[i].section) && (AName == SMIE_THEME_ITEMS[i].name)) return i;
    return -1;
  }

  //----------

  // returns what is wrong. the rest of the file is used

  SMIE_Strings load(const std::string& APath) {
    SMIE_Config config;
    std::string error = config.load(APath);
    SMIE_Strings errors;
    if (!error.empty()) errors.push_back(error);
    for (const char* section : { "front", "editor" }) {
      for (const SMIE_ConfigItem& item : config.getSection(section)) {
        int index = find(section,item.key);
        uint32_t color = 0;
        if (index < 0) errors.push_back(config.error(item,"there is no color called '" + item.key + "' in [" + section + "]"));
        else if ((item.value == "track") && (std::string(section) == "front")) MIsTrack[index] = true;
        else if (!parseColor(item.value,&color)) errors.push_back(config.error(item,"a color is like 21242a: red, green and blue, from 00 to ff"));
        else { MColors[index] = color; MIsTrack[index] = false; }
      }
    }
    for (const SMIE_ConfigItem& item : config.getSection("groups")) {
      uint32_t color = 0;
      if (parseColor(item.value,&color)) MGroups[item.key] = color;
      else errors.push_back(config.error(item,"a color is like 21242a: red, green and blue, from 00 to ff"));
    }
    return errors;
  }

  //----------

  static bool parseColor(const std::string& AText, uint32_t* AColor) {
    if ((AText.size() != 6) || (AText.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)) return false;
    *AColor = (uint32_t)strtoul(AText.c_str(),nullptr,16);
    return true;
  }

};

//----------------------------------------------------------------------
#endif
