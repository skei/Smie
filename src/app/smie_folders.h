#ifndef smie_folders_included
#define smie_folders_included
//----------------------------------------------------------------------

/*
  where files are read from, and saved. from [folders] in settings.cfg:

    [folders]
    modules    = ~/smie/modules       # your own, and the ones you have edited
    containers = ~/smie/containers
    graphs     = ~/smie/graphs
    sounds     = ~/smie/sounds
    pictures   = ~/smie/pictures      # for the front
    themes     = ~/smie/themes
    export     = ~/smie/export        # the code that is made when you export
    clap       = ~/.clap              # where exported plugins are put
    vst3       = ~/.vst3

  and from [export], what is used when a plugin is exported:

    [export]
    optimize = -O3                    # for gcc
    vendor   = Your name              # for new graphs
    url      = https://yourname.com

  libraries for modules, that aren't in the usual places. there can be several lines:

    [libraries]
    folder = ~/libs/something         # with include/ and lib/ in it, or the files

  and from [look]:

    [look]
    theme = light                     # the colors, a file in themes/

  the ones that come with smie are always read too. if there is something with the same name in both
  places, yours is used. a path that doesn't begin with / or ~ is inside the smie folder.

  configs/settings.cfg is read first, then ~/.config/smie/settings.cfg, and then [folders] in the config of the app
*/

#include <dlfcn.h>
#include <string.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include "core/smie_file_tree.h"
#include "core/smie_own_host.h"
#include "core/smie_config.h"

//----------------------------------------------------------------------

// the smie folder, with modules/, configs/ and the others, from where this program or plugin is. a link is followed, so the
// plugin can be a link in ~/.clap. empty if it isn't inside such a folder, for example because it was copied out of it

inline std::string SMIE_FindOwnFolder() {
  Dl_info info;
  std::string places[2] = { dladdr((const void*)&SMIE_FindOwnFolder,&info) && info.dli_fname ? info.dli_fname : "", "/proc/self/exe" };
  for (const std::string& place : places) {
    std::error_code ec;
    std::filesystem::path path = place.empty() ? place : std::filesystem::canonical(place,ec).string();
    if (ec || (place.find('/') == std::string::npos)) continue;       // found through PATH. the other place knows better
    for (int i=0; (i<6) && path.has_relative_path(); i++) {
      path = path.parent_path();
      if (std::filesystem::is_regular_file(path / "configs/smie.cfg",ec) && std::filesystem::is_directory(path / "modules",ec)) return path.string();
    }
  }
  return "";
}

// ABuilt: where it was when it was built, or empty

inline std::string SMIE_FindHome(const std::string& ABuilt) {
  const char* home = getenv("SMIE_HOME");
  if (home && home[0]) return home;
  std::string own = SMIE_FindOwnFolder();
  return !own.empty() ? own : !ABuilt.empty() ? ABuilt : ".";
}

// SA_Toolkit2, for exporting plugins. toolkit/ in the smie folder is the one that comes with smie, when it is ready to use.
// -main is what github calls it in a zip

inline std::string SMIE_FindToolkit(const std::string& AHome, const std::string& ABuilt) {
  const char* toolkit = getenv("SA_TOOLKIT");
  if (toolkit && toolkit[0]) return toolkit;
  std::error_code ec;
  for (const std::string& path : { AHome + "/toolkit", ABuilt, AHome + "/../SA_Toolkit2", AHome + "/../SA_Toolkit2-main" }) if (!path.empty() && std::filesystem::is_regular_file(path + "/src/sat.h",ec)) return path;
  return AHome + "/../SA_Toolkit2";
}

//----------------------------------------------------------------------

class SMIE_Folders {

private:

  std::string                         MHome   = "";
  std::map<std::string,std::string>   MPaths  = {};
  std::map<std::string,std::string>   MExport = {{ "optimize", "-O2" }, { "vendor", "" }, { "url", "" }};
  std::string                         MTheme  = "dark";
  std::map<std::string,std::string>   MSound  = {{ "name", "" }, { "out", "auto" }, { "in", "none" }, { "side_in", "none" }, { "midi_in", "auto" }, { "midi_out", "none" }, { "tempo", "120" }, { "transport", "own" }, { "mpe", "auto" }};
  SMIE_Strings                        MLibraries = {};

public:

  SMIE_Folders(const std::string& AHome="") {
    MHome = AHome;
    for (const char* name : { "modules", "units", "containers", "graphs", "themes", "sounds", "pictures", "export" }) MPaths[name] = AHome + "/" + name;
    std::string user = getUserHome();
    MPaths["clap"] = user.empty() ? "" : user + "/.clap";      // empty: there is nowhere to put it
    MPaths["vst3"] = user.empty() ? "" : user + "/.vst3";
  }

  //----------

  const std::string& getHome() const { return MHome; }

  // where to save things. empty if there is no such folder

  std::string get(const std::string& AName) const {
    auto it = MPaths.find(AName);
    return (it != MPaths.end()) ? it->second : "";
  }

  // from [export]

  std::string getExport(const std::string& AName) const {
    auto it = MExport.find(AName);
    return (it != MExport.end()) ? it->second : "";
  }

  // from [libraries]

  const SMIE_Strings& getLibraries() const { return MLibraries; }

  // from [sound]. only for smie as a program of its own, see standalone/smie_jack.h

  std::string getSound(const std::string& AName) const {
    auto it = MSound.find(AName);
    return (it != MSound.end()) ? it->second : "";
  }

  const std::map<std::string,std::string>& getSound() const { return MSound; }

  // returns what is wrong, or empty. also for the options on the command line

  std::string setSound(const std::string& AName, const std::string& AValue) {
    if (!MSound.count(AName)) return "there is no option for the sound called '" + AName + "'";
    float tempo = 0.0f;
    if ((AName == "tempo") && (!SMIE_ParseFloat(AValue,&tempo) || !(tempo >= SMIE_OwnHost::MIN_TEMPO) || !(tempo <= SMIE_OwnHost::MAX_TEMPO))) return "the tempo is a number from 10 to 999";
    if ((AName == "mpe") && (AValue != "auto") && (AValue != "on") && (AValue != "off")) return "mpe is auto, on or off";
    if ((AName == "transport") && (AValue != "own") && (AValue != "jack")) return "transport is own or jack";
    MSound[AName] = AValue;
    return "";
  }

  // from [look]

  const std::string& getTheme() const { return MTheme; }

  // all the places to look, yours first. also for "examples" and "templates", which are only in the smie folder

  SMIE_Strings getAll(const std::string& AName) const {
    std::string included = MHome + "/" + AName;
    std::string own = get(AName);
    if (own.empty() || isSame(own,included)) return { included };
    return { own, included };
  }

  // "graphs/name.graph", the one that is used. if it isn't anywhere: where it would be saved

  std::string find(const std::string& AFolder, const std::string& AFile) const {
    SMIE_Strings all = getAll(AFolder);
    std::error_code ec;
    for (const std::string& path : all) if (std::filesystem::exists(path + "/" + AFile,ec)) return path + "/" + AFile;
    return all[0] + "/" + AFile;
  }

  // modules/ for a module, and units/ for a unit, if the file is in any of the places for them. else empty

  std::string findKind(const std::string& APath) const {
    std::string type = std::filesystem::path(APath).extension().string();
    if ((type != ".mod") && (type != ".h")) return "";
    if ((type == ".h") && (findPlace("units",APath,true) >= 0)) return "units";
    return (findPlace("modules",APath,true) >= 0) ? "modules" : "";
  }

  // is it in AFolder, in any of the places? returns the number of the place, 0 = yours, or -1.
  // AFoldersToo: also in a folder there, like examples/effects, or in a folder in that one

  int findPlace(const std::string& AFolder, const std::string& APath, bool AFoldersToo=false) const {
    SMIE_Strings all = getAll(AFolder);
    if (AFoldersToo) for (size_t i=0; i<all.size(); i++) if (APath.compare(0,all[i].size() + 1,all[i] + "/") == 0) return (int)i;     // no need to look at the disk
    for (size_t i=0; i<all.size(); i++) {
      std::filesystem::path parent = std::filesystem::path(APath).parent_path();
      for (int depth=0; !parent.empty(); depth++) {
        if (isSame(all[i],parent.string())) return (int)i;
        if (!AFoldersToo || (depth >= SMIE_FILE_TREE_DEPTH) || (parent == parent.parent_path())) break;
        parent = parent.parent_path();
      }
    }
    return -1;
  }

  //----------

  // returns what is wrong

  SMIE_Strings read(const SMIE_Config& AConfig) {
    SMIE_Strings errors;
    for (const SMIE_ConfigItem& item : AConfig.getSection("folders")) {
      if (!MPaths.count(item.key)) errors.push_back(AConfig.error(item,"there is no folder called '" + item.key + "'"));
      else if (!item.value.empty()) MPaths[item.key] = expand(item.value);
    }
    if (isSame(MPaths["units"],MHome + "/units")) MPaths["units"] = isSame(MPaths["modules"],MHome + "/modules") ? MHome + "/units" : MPaths["modules"];     // yours are beside your modules, unless you say something else
    for (const SMIE_ConfigItem& item : AConfig.getSection("export")) {
      if (!MExport.count(item.key)) errors.push_back(AConfig.error(item,"there is no option for the export called '" + item.key + "'"));
      else if ((item.key == "optimize") && !isFlags(item.value)) errors.push_back(AConfig.error(item,"optimize can be like: -O3 -march=x86-64-v3"));
      else MExport[item.key] = item.value;
    }
    for (const SMIE_ConfigItem& item : AConfig.getSection("libraries")) {
      std::error_code ec;
      std::string folder = expand(item.value);
      if (item.key != "folder") errors.push_back(AConfig.error(item,"there is only folder in [libraries], not '" + item.key + "'"));
      else if (!std::filesystem::is_directory(folder,ec)) errors.push_back(AConfig.error(item,"there is no folder " + folder));
      else if (std::find(MLibraries.begin(),MLibraries.end(),folder) == MLibraries.end()) MLibraries.push_back(folder);
    }
    for (const SMIE_ConfigItem& item : AConfig.getSection("sound")) {
      std::string error = setSound(item.key,item.value);
      if (!error.empty()) errors.push_back(AConfig.error(item,error));
    }
    for (const SMIE_ConfigItem& item : AConfig.getSection("look")) {
      if (item.key != "theme") errors.push_back(AConfig.error(item,"there is only theme in [look], not '" + item.key + "'"));
      else MTheme = item.value;
    }
    return errors;
  }

  // settings.cfg in both places. it is no problem if there are none

  SMIE_Strings readSettings() {
    SMIE_Strings errors;
    std::error_code ec;
    for (const std::string& path : { MHome + "/configs", getUserConfigs() }) {
      if (path.empty() || !std::filesystem::exists(path + "/settings.cfg",ec)) continue;
      SMIE_Config config;
      std::string error = config.load(path + "/settings.cfg");
      if (!error.empty()) errors.push_back(error);
      SMIE_Strings more = read(config);
      errors.insert(errors.end(),more.begin(),more.end());
    }
    return errors;
  }

  //----------

  // ~/.config/smie, or empty

  static std::string getUserConfigs() {
    const char* config = getenv("XDG_CONFIG_HOME");
    if (config && config[0]) return std::string(config) + "/smie";
    std::string user = getUserHome();
    return user.empty() ? "" : user + "/.config/smie";
  }

  // with ~ again, for messages

  static std::string shorten(const std::string& APath) {
    std::string user = getUserHome();
    if (user.empty() || (APath.compare(0,user.size() + 1,user + "/") != 0)) return APath;
    return "~" + APath.substr(user.size());
  }

//------------------------------
private:
//------------------------------

  // it ends up in a script, so only what is found in flags for gcc

  static bool isFlags(const std::string& AText) {
    bool is_start = true;
    for (char c : AText) {
      if (is_start && (c != '-') && (c != ' ')) return false;
      if (!SMIE_IsNameChar(c) && !strchr("-=+., ",c)) return false;
      is_start = (c == ' ');
    }
    return true;
  }

  static std::string getUserHome() {
    const char* home = getenv("HOME");
    return home ? home : "";
  }

  static bool isSame(const std::string& AOne, const std::string& ATwo) {
    std::error_code ec;
    return (AOne == ATwo) || std::filesystem::equivalent(AOne,ATwo,ec);
  }

  std::string expand(const std::string& APath) const {
    std::string path = APath;
    if ((path == "~") || (path.compare(0,2,"~/") == 0)) path = getUserHome() + path.substr(1);
    if (path[0] != '/') path = MHome + "/" + path;
    path = std::filesystem::path(path).lexically_normal().string();
    while ((path.size() > 1) && (path.back() == '/')) path.pop_back();
    return path;
  }

};

//----------------------------------------------------------------------
#endif
