#ifndef smie_module_list_included
#define smie_module_list_included
//----------------------------------------------------------------------

/*
  a list of all modules, as markdown. docs/module-list.md is made with it:

    build/smie-cli module-list > docs/module-list.md
*/

#include <cstdio>
#include "app/smie_folders.h"
#include "graph/smie_graph.h"

//----------------------------------------------------------------------

inline std::string SMIE_ListNumber(float AValue) {
  char text[32];
  snprintf(text,sizeof(text),"%g",AValue);
  return text;
}

// "**cutoff** 1000 Hz (20 to 18000)"

inline std::string SMIE_DescribePin(const SMIE_Pin& APin, bool AIsInput) {
  if (APin.type == SMIE_PIN_SPECTRUM) return "*" + APin.name + "*";
  if (APin.type != SMIE_PIN_PARAM) return APin.name;
  std::string text = "**" + APin.name + "**";
  if (!AIsInput) return text;
  if (!APin.same_as.empty()) return text + " (as " + APin.same_as + ")";
  if (SMIE_HasNames(APin)) return text + " " + SMIE_ShowValue(APin,APin.value) + " (" + SMIE_GetShow(APin) + ")";
  text += " " + SMIE_ListNumber(APin.value) + (APin.unit.empty() ? "" : " " + APin.unit);
  return text + " (" + SMIE_ListNumber(APin.min_value) + " to " + SMIE_ListNumber(APin.max_value) + ")";
}

inline std::string SMIE_DescribePins(const SMIE_Pins& APins, bool AIsInput) {
  std::string text;
  for (const SMIE_Pin& pin : APins) text += (text.empty() ? "" : ", ") + SMIE_DescribePin(pin,AIsInput);
  return text;
}

//----------

inline void SMIE_PrintListTitle(const std::string& ATitle) {
  printf("\n## %s\n\n| module | what it does | in | out |\n|---|---|---|---|\n",ATitle.c_str());
}

// always on one line, so test/run.sh can compare them

inline void SMIE_PrintListLine(const std::string& AName, std::string AAbout, const SMIE_Module& APins) {
  for (size_t i=0; (i = AAbout.find('|',i)) != std::string::npos; i+=2) AAbout.insert(i,"\\");
  printf("| `%s` | %s | %s | %s |\n",AName.c_str(),AAbout.c_str(),SMIE_DescribePins(APins.inputs,true).c_str(),SMIE_DescribePins(APins.outputs,false).c_str());
}

//----------

inline void SMIE_PrintModuleList(const SMIE_Library& ALibrary, const SMIE_Folders& AFolders) {
  printf(
    "# All modules\n\n"
    "Made by `build/smie-cli module-list`, from the files in `modules/` and `containers/`. Change those, and not this file.\n"
    "How to use them is in [guide.md](guide.md), and how to make your own in [modules.md](modules.md).\n\n"
    "A **param** is in bold: the value it has to begin with, and the lowest and highest one. The others are signals, and a *spectrum* is in italics.\n"
    "In Smie, the line at the bottom says more about a pin when the mouse is over it.\n"
  );
  for (const std::string& group : SMIE_GetGroups(ALibrary)) {
    bool first = true;
    for (const auto& item : ALibrary.getModules()) {
      if (item.second.group != group) continue;
      if (first) SMIE_PrintListTitle(group.empty() ? "other modules" : group);
      first = false;
      SMIE_PrintListLine(item.first,item.second.about,item.second);
    }
  }
  bool first = true;
  std::map<std::string,std::string> files;                  // yours replace the ones with the same names
  for (const std::string& folder : AFolders.getAll("containers")) {
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(folder,ec)) {
      if (entry.path().extension() == ".graph") files.insert({ entry.path().stem().string(), entry.path().string() });
    }
  }
  for (const auto& file : files) {
    std::string text;
    SMIE_Graph graph;
    if (!SMIE_ReadFile(file.second,&text) || !graph.parse(file.second,text).empty()) continue;
    for (const SMIE_Node& node : graph.nodes) {
      if ((node.module != "container") || !node.parent.empty()) continue;
      if (first) SMIE_PrintListTitle("containers");
      first = false;
      SMIE_PrintListLine(file.first,SMIE_GetAbout(text),node.box);
      break;
    }
  }
}

//----------------------------------------------------------------------
#endif
