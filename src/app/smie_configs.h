#ifndef smie_configs_included
#define smie_configs_included
//----------------------------------------------------------------------

/*
  finds the config files, and makes a plugin descriptor for each one with "plugin = yes".

  they are in configs/, and in ~/.config/smie/. if a file is in both, the last one is used.
  all of this happens when the host loads smie.clap, so a new config needs a new scan
*/

#include <filesystem>
#include <list>
#include "app/smie_folders.h"
#include "core/smie_config.h"
#include "core/smie_version.h"
#include "plugin/clap/sat_clap.h"

#ifndef SMIE_HOME_DIR
  #define SMIE_HOME_DIR ""
#endif

#ifndef SMIE_TOOLKIT_DIR
  #define SMIE_TOOLKIT_DIR ""
#endif

//----------------------------------------------------------------------

class SMIE_Configs {

public:

  struct Item {
    std::string               path;
    std::string               id;
    std::string               name;
    bool                      is_plugin   = false;
    bool                      is_instrument = false;
    bool                      is_notes    = false;      // a note effect, without sound
    clap_plugin_descriptor_t  descriptor  = {};
  };

private:

  std::list<Item> MItems = {};      // a list, so the descriptors never move

public:

  // the same for the whole process. made the first time, because the toolkit asks for the
  // descriptors before main() and before other global objects are made

  static SMIE_Configs* get() {
    static SMIE_Configs configs;
    return &configs;
  }

  //----------

  static std::string getHome()    { return SMIE_FindHome(SMIE_HOME_DIR); }
  static std::string getToolkit() { return SMIE_FindToolkit(getHome(),SMIE_TOOLKIT_DIR); }

  //----------

  std::list<Item>& getItems() { return MItems; }

  //----------

  Item* findId(const std::string& AId) {
    for (Item& item : MItems) if (item.id == AId) return &item;
    return nullptr;
  }

  //----------

  // AName: a path, or the name of one of the files that were found, with or without .cfg.
  // nullptr if there is no such file

  Item* use(const std::string& AName) {
    std::error_code ec;
    for (const std::string& name : { AName, AName + ".cfg" }) {
      for (Item& item : MItems) if (std::filesystem::path(item.path).filename() == name) return &item;
      if (std::filesystem::is_regular_file(name,ec)) return add(name);
    }
    return nullptr;
  }

//------------------------------
private:
//------------------------------

  SMIE_Configs() {
    std::map<std::string,std::string> files;
    addFiles(getHome() + "/configs",&files);
    std::string own = SMIE_Folders::getUserConfigs();
    if (!own.empty()) addFiles(own,&files);
    files.erase("settings.cfg");                  // not an app, see smie_folders.h
    files.erase("keyboards.cfg");                 // the same, see smie_keyboards.h

    // smie itself is always there and always first, even if the files are gone

    if (files.count("smie.cfg")) add(files["smie.cfg"]);
    if (!findId("audio.skei.smie")) add(getHome() + "/configs/smie.cfg");
    for (const auto& file : files) if (file.first != "smie.cfg") add(file.second);
  }

  //----------

  static void addFiles(const std::string& ADirectory, std::map<std::string,std::string>* AFiles) {
    std::error_code ec;
    std::filesystem::directory_iterator it(ADirectory,ec);
    if (ec) return;
    for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
      if (it->path().extension() == ".cfg") (*AFiles)[it->path().filename().string()] = it->path().string();
    }
  }

  //----------

  // files with mistakes are also used, as far as they can be read. the window shows the mistake

  Item* add(const std::string& APath) {
    SMIE_Config config;
    config.load(APath);
    bool is_smie = MItems.empty();
    std::string id = config.get("app","id",is_smie ? "audio.skei.smie" : "");
    Item* same = id.empty() ? nullptr : findId(id);
    if (same) return same;
    MItems.push_back({});
    Item* item = &MItems.back();
    item->path      = APath;
    item->id        = id;
    item->name      = config.get("app","name",is_smie ? "Smie" : std::filesystem::path(APath).stem().string());
    item->is_plugin = is_smie || (!id.empty() && config.getBool("app","plugin",false));
    item->is_instrument = (config.get("app","type") == "instrument");
    item->is_notes = (config.get("app","type") == "notes");
    static const char* instrument[] = { CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr };
    static const char* features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_STEREO, nullptr };
    static const char* notes[] = { CLAP_PLUGIN_FEATURE_NOTE_EFFECT, nullptr };
    clap_plugin_descriptor_t* d = &item->descriptor;
    d->clap_version = CLAP_VERSION;
    d->id           = item->id.c_str();
    d->name         = item->name.c_str();
    d->vendor       = SAT_VENDOR;
    d->url          = SAT_URL;
    d->manual_url   = "";
    d->support_url  = "";
    d->version      = SMIE_VERSION;
    d->description  = "Makes plugins from graphs";
    d->features     = item->is_notes ? notes : item->is_instrument ? instrument : features;
    return item;
  }

};

//----------------------------------------------------------------------
#endif
