#ifndef smie_export_included
#define smie_export_included
//----------------------------------------------------------------------

/*
  writes the generated c code, and the files from a template, to a directory.
  words like @NAME@ in the template files are replaced
*/

#include "core/smie_sound_file.h"
#include "graph/smie_codegen.h"
#include "graph/smie_front_layout.h"
#include "graph/smie_shell.h"
#include "core/smie_theme.h"

//----------------------------------------------------------------------

enum { SMIE_MAX_EXPORTED_SOUND = 240 };   // seconds in one channel. gcc needs about 0.1 s for each second
enum { SMIE_MAX_EXPORTED_PICTURES = 16000000 };   // bytes, in all the files

struct SMIE_ExportOptions {
  std::string directory = "";
  std::string templates = "";       // the templates/clap directory. empty = only the c code
  std::string toolkit   = "";       // where SA_Toolkit2 is
  std::string optimize  = "-O2";    // for gcc
  SMIE_Theme  theme     = {};       // the colors of the front
  std::map<std::string,SMIE_Theme> box_themes = {};     // the ones that boxes have, see SMIE_Graph::getBoxThemes
};

//----------------------------------------------------------------------

class SMIE_Exporter {

public:

  // returns what went wrong, or empty if ok. ANeeds: the libraries that must be installed where it is used

  static SMIE_Strings write(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& APrefix, const SMIE_ExportOptions& AOptions, std::string* ANeeds=nullptr) {
    SMIE_Strings errors;
    bool is_plugin = !AOptions.templates.empty();
    if (is_plugin) errors = checkPlugin(AGraph);
    if (!errors.empty()) return errors;

    SMIE_CodeOptions code_options;
    code_options.prefix = APrefix;
    SMIE_CodeGenerator generator(AGraph,ALibrary,code_options);
    errors = generator.generate();
    if (!errors.empty()) return errors;
    const SMIE_Links links = generator.getLinks();
    if (ANeeds) *ANeeds = generator.getNeeded(links);

    std::error_code ec;
    std::filesystem::create_directories(AOptions.directory,ec);
    std::string path = AOptions.directory + "/";
    writeFile(path + APrefix + ".h",generator.getHeader(),&errors);
    writeFile(path + APrefix + ".c",generator.getSource(),&errors);
    if (generator.hasSounds()) writeFile(path + APrefix + "_sounds.h",getSounds(generator.getGraph(),ALibrary,&errors),&errors);
    if (!is_plugin) {
      copyPictures(generator.getPictures(),ALibrary,path + "pictures",&errors);
      return errors;
    }

    const SMIE_Strings pictures = getAllPictures(AGraph,ALibrary,generator);
    if (!pictures.empty()) writeFile(path + APrefix + "_pictures.h",getPictures(pictures,ALibrary,&errors),&errors);
    const char* files[] = { "plugin.cpp", "build.sh" };
    for (const char* file : files) {
      std::string text;
      if (!SMIE_ReadFile(AOptions.templates + "/" + file,&text)) {
        errors.push_back(AOptions.templates + "/" + file + ": can't read file");
        continue;
      }
      writeFile(path + file,fillTemplate(text,AGraph,ALibrary,APrefix,AOptions,generator,&errors),&errors);
    }
    std::filesystem::create_directories(path + "vst3",ec);
    for (const char* folder : { "front", "app", "core" }) std::filesystem::create_directories(path + folder,ec);
    const char* source_files[] = {
      "vst3/smie_vst3.h", "vst3/vst3_c_api.h", "vst3/LICENSE_vst3_c_api.txt",
      "front/smie_canvas.h", "front/smie_front.h", "front/smie_front_item.h", "front/smie_front_areas.h", "front/smie_front_widget.h",
      "front/smie_front_input.h", "front/smie_knob_sign.h", "front/smie_opengl.h", "front/smie_pictures.h",
      "app/smie_keyboard.h", "core/smie_clipboard.h", "core/smie_file_list.h", "core/smie_flac.h", "core/smie_image_file.h", "core/smie_read_file.h", "core/smie_sound_file.h", "core/smie_text_edit.h"
    };
    for (const char* file : source_files) {
      std::string source = AOptions.templates + "/../../src/" + file;
      std::filesystem::copy_file(source,path + file,std::filesystem::copy_options::overwrite_existing,ec);
      if (ec) errors.push_back(source + ": can't copy file");
    }
    std::string licenses = AOptions.templates + "/../../licenses.txt";
    std::filesystem::copy_file(licenses,path + "licenses.txt",std::filesystem::copy_options::overwrite_existing,ec);
    if (ec) errors.push_back(licenses + ": can't copy file");
    std::filesystem::permissions(path + "build.sh",std::filesystem::perms::owner_exec,std::filesystem::perm_options::add,ec);
    return errors;
  }

  // the pictures that can't be used

  static SMIE_Strings checkPictures(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const SMIE_CodeGenerator& AGenerator) {
    SMIE_Strings errors;
    std::string data;
    for (const std::string& file : getAllPictures(AGraph,ALibrary,AGenerator)) readPicture(file,ALibrary,&data,&errors);
    return errors;
  }

  // only the ones that are different from the ones in src/front/smie_front.h

  static std::string getColors(const SMIE_Theme& ATheme, const std::string& AVariable) {
    std::string result;
    int number = 0;
    for (int i=0; i<SMIE_NUM_THEME_ITEMS; i++) {
      const SMIE_ThemeItem& item = SMIE_THEME_ITEMS[i];
      if (std::string(item.section) != "front") continue;
      std::string name = (number < 5) ? "colors[" + std::to_string(number) + "]" : item.name;
      if (ATheme.isTrack(i)) result += "    " + AVariable + ".from_track.push_back(" + std::to_string(number) + ");  // " + item.name + "\n";
      number++;
      if (ATheme.getColor(i) == item.color) continue;
      char text[100];
      snprintf(text,sizeof(text),"    %s.%s = SMIE_FrontTheme::hex(0x%06x);",AVariable.c_str(),name.c_str(),ATheme.getColor(i));
      result += std::string(text) + ((number <= 5) ? std::string("  // ") + item.name : "") + "\n";
    }
    return result;
  }

private:

  static SMIE_Strings checkPlugin(const SMIE_Graph& AGraph) {
    SMIE_Strings errors;
    if (AGraph.info.name.empty()) errors.push_back("the plugin has no name");
    if (AGraph.info.id.empty()) errors.push_back("the plugin has no id (like: plugin id \"com.yourname.something\")");
    for (char c : AGraph.info.id) {
      if (!SMIE_IsNameChar(c) && (c != '.') && (c != '-')) { errors.push_back("the plugin id can only have letters, numbers, and . - _"); break; }
    }
    for (const SMIE_Knob& knob : AGraph.knobs) {
      if (knob.title.empty() || (knob.title.size() > 100)) errors.push_back("knob " + knob.node + "." + knob.pin + ": the title must be 1 to 100 characters");
    }
    if (AGraph.info.type == "generator") {
      for (const SMIE_Node& node : AGraph.nodes) {
        if (node.module == "audio_in") errors.push_back(node.name + ": a generator has no audio input");
      }
    }
    return errors;
  }

  //----------

  static void writeFile(const std::string& APath, const std::string& AText, SMIE_Strings* AErrors) {
    if (!SMIE_WriteFile(APath,AText)) AErrors->push_back(APath + ": can't write file");
  }

  //----------

  // the sound files, as c code. so the plugin is still only one file

  static std::string getSounds(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, SMIE_Strings* AErrors) {
    std::string result = "/* sound files */\n";
    double seconds = 0.0;
    for (const SMIE_Node& node : AGraph.nodes) {
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      for (const std::string& file : module->files) {
        std::string path = node.getFile(file), error;
        if (path.empty()) continue;
        SMIE_SoundPtr sound = SMIE_SoundFile::load(ALibrary.findModuleFile(*module,file,path),&error,module->isImageFile(file));
        if (!sound) { AErrors->push_back(error); continue; }
        size_t length = sound->left.size();
        seconds += (double)length * (sound->right.empty() ? 1.0 : 2.0) / 48000.0;
        if (seconds > SMIE_MAX_EXPORTED_SOUND) { AErrors->push_back(path + ": the sounds are too long to be in a plugin. there is room for " + std::to_string(SMIE_MAX_EXPORTED_SOUND / 60) + " minutes, or half of that in stereo"); return ""; }
        std::string name = "sound_" + node.name + "_" + file;
        result += "\nenum { " + name + "_length = " + std::to_string(length) + " };\nstatic const float " + name + "_rate = " + SMIE_FloatToCode(sound->rate) + ";\n";
        writeSamples(name + "_left",sound->left,&result);
        if (sound->right.empty()) result += "#define " + name + "_right " + name + "_left\n";
        else writeSamples(name + "_right",sound->right,&result);
      }
    }
    return result;
  }

  static void writeSamples(const std::string& AName, const std::vector<float>& ASamples, std::string* AResult) {
    *AResult += "static const float " + AName + "[" + std::to_string(ASamples.size()) + "] = {";
    for (size_t i=0; i<ASamples.size(); i++) *AResult += ((i % 12 == 0) ? "\n  " : "") + SMIE_FloatToCode(ASamples[i]) + ",";
    *AResult += "\n};\n";
  }

  //----------

  static void readPicture(const std::string& AFile, const SMIE_Library& ALibrary, std::string* AData, SMIE_Strings* AErrors) {
    std::string path = ALibrary.findPicture(AFile);
    if (!SMIE_ReadFile(path,AData)) AErrors->push_back(path + ": can't read file");
    else if ((AData->compare(0,8,"\x89PNG\r\n\x1a\n") != 0) && (AData->compare(0,3,"\xff\xd8\xff") != 0)) AErrors->push_back(path + ": this is not a .png or .jpg file");
  }

  // first the ones on the front, and then the ones that only the modules draw

  static SMIE_Strings getAllPictures(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const SMIE_CodeGenerator& AGenerator) {
    SMIE_Strings result = SMIE_FrontLayout::get(AGraph,ALibrary).pictures;
    for (const std::string& file : AGenerator.getPictures()) if (std::find(result.begin(),result.end(),file) == result.end()) result.push_back(file);
    return result;
  }

  // beside the c code, for the one who draws them. <prefix>_get_picture gives the names

  static void copyPictures(const SMIE_Strings& AFiles, const SMIE_Library& ALibrary, const std::string& ADirectory, SMIE_Strings* AErrors) {
    std::error_code ec;
    std::set<std::string> names;
    if (!AFiles.empty()) std::filesystem::create_directories(ADirectory,ec);
    for (const std::string& file : AFiles) {
      std::string data, name = std::filesystem::path(file).filename().string();
      if (!names.insert(name).second) { AErrors->push_back(file + ": there are two pictures with this name. give one of them another"); continue; }
      readPicture(file,ALibrary,&data,AErrors);
      if (!data.empty()) writeFile(ADirectory + "/" + name,data,AErrors);
    }
  }

  // the files, as they are

  static std::string getPictures(const SMIE_Strings& AFiles, const SMIE_Library& ALibrary, SMIE_Strings* AErrors) {
    std::string result = "// pictures\n";
    size_t size = 0;
    for (size_t i=0; i<AFiles.size(); i++) {
      std::string data;
      readPicture(AFiles[i],ALibrary,&data,AErrors);
      size += data.size();
      if (size > SMIE_MAX_EXPORTED_PICTURES) { AErrors->push_back(AFiles[i] + ": the pictures are too large to be in a plugin. there is room for " + std::to_string(SMIE_MAX_EXPORTED_PICTURES / 1000000) + " MB"); return ""; }
      result += "\nstatic const unsigned char picture_" + std::to_string(i) + "[] = {";
      for (size_t j=0; j<data.size(); j++) result += ((j % 32 == 0) ? "\n  " : "") + std::to_string((unsigned char)data[j]) + ",";
      result += "\n};\n";
    }
    return result;
  }

  //----------

  // one value for each knob. NAN = the preset doesn't change it

  static std::string getPresets(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary) {
    std::string result;
    for (size_t i=0; i<AGraph.presets.size(); i++) {
      result += "  { " + SMIE_Quote(AGraph.presets[i]) + ", {";
      for (size_t j=0; j<AGraph.knobs.size(); j++) {
        const SMIE_Pin* pin = SMIE_FrontLayout::findPin(AGraph,ALibrary,AGraph.knobs[j]);
        float value = AGraph.knobs[j].getPreset(i);
        bool is_known = pin && !std::isnan(value);
        if (is_known) value = SMIE_SnapValue(*pin,fminf(fmaxf(value,pin->min_value),pin->max_value));
        result += (j ? ", " : " ") + (is_known ? SMIE_FloatToCode(value) : "NAN");
      }
      result += " } },\n";
    }
    return result;
  }

  //----------

  //----------

  static std::string fillTemplate(const std::string& AText, const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const std::string& APrefix, const SMIE_ExportOptions& AOptions, const SMIE_CodeGenerator& AGenerator, SMIE_Strings* AErrors) {
    const SMIE_PluginInfo& info = AGraph.info;
    bool notes = AGraph.hasNotes(ALibrary);
    bool generator = (info.type == "generator") || AGraph.isSynth(ALibrary);
    std::string title;
    for (char c : info.name) if ((unsigned char)c >= 32) title += (c == '\\') ? '/' : c;
    std::map<std::string,std::string> words;
    words["@NAME@"]             = title;
    words["@PREFIX@"]           = APrefix;
    words["@ID_TEXT@"]          = SMIE_Quote(info.id);
    words["@NAME_TEXT@"]        = SMIE_Quote(info.name);
    words["@VENDOR_TEXT@"]      = SMIE_Quote(info.vendor);
    words["@URL_TEXT@"]         = SMIE_Quote(info.url);
    words["@VERSION_TEXT@"]     = SMIE_Quote(info.version);
    words["@DESCRIPTION_TEXT@"] = SMIE_Quote(info.description);
    bool only_notes = AGraph.isNoteEffect(ALibrary);
    words["@FEATURES@"]         = only_notes ? "CLAP_PLUGIN_FEATURE_NOTE_EFFECT" : generator ? "CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_STEREO" : "CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_STEREO";
    words["@HAS_INPUT@"]        = (generator || only_notes) ? "0" : "1";
    words["@HAS_OUTPUT@"]       = only_notes ? "0" : "1";
    words["@HAS_MIDI@"]         = AGraph.hasMidiIn(ALibrary) ? "1" : "0";
    words["@HAS_SEND@"]         = AGraph.hasMidiOut(ALibrary) ? "1" : "0";
    words["@HAS_SIDE@"]         = AGraph.hasSide(ALibrary) ? "1" : "0";
    words["@HAS_NOTES@"]        = notes ? "1" : "0";
    words["@LATENCY@"]          = SMIE_FloatToCode(AGraph.getLatency(ALibrary));
    words["@HAS_SONG@"]         = AGenerator.usesSong() ? "1" : "0";
    words["@HAS_LISTS@"]        = (AGenerator.countLists() > 0) ? "1" : "0";
    words["@HAS_MOUSE@"]        = AGenerator.hasMouse() ? "1" : "0";
    words["@HAS_FILES@"]        = AGenerator.hasFiles() ? "1" : "0";
    words["@HAS_CLOSE@"]        = AGenerator.hasClose() ? "1" : "0";
    const SMIE_Links links = AGenerator.getLinks();
    words["@LINKS@"]            = SMIE_LinkFlags::getLibraries(links);
    words["@PACKAGES@"]         = SMIE_LinkFlags::getPackages(links);
    words["@PACKAGE_PATH@"]     = SMIE_ShellQuote(SMIE_LinkFlags::getPackagePath(ALibrary.link_folders));
    words["@LIBRARY_FOLDERS@"]  = SMIE_LinkFlags::getFolders(ALibrary.link_folders,!links.empty());
    SMIE_Front front = SMIE_FrontLayout::get(AGraph,ALibrary);
    std::string items;
    bool views = false;
    static const char* kinds[] = { "SMIE_FRONT_BOX", "SMIE_FRONT_VIEW", "SMIE_FRONT_KNOB", "SMIE_FRONT_TEXT", "SMIE_FRONT_PRESETS", "SMIE_FRONT_PICTURE" };
    for (const SMIE_FrontItem& item : front.items) {
      items += std::string("  { ") + kinds[item.kind];
      for (float value : { item.x, item.y, item.w, item.h }) items += ", " + SMIE_FloatToCode(value);
      items += ", " + std::to_string(item.index) + ", " + std::to_string(item.knob) + ", " + SMIE_Quote(item.text) + ", " + SMIE_Quote(item.face) + ", " + SMIE_FloatToCode(item.size) + ", " + std::to_string(item.theme) + ", " + std::to_string(item.picture) + ", " + std::to_string(item.frames) + ", " + (item.bare ? "true" : "false");
      if ((item.area > 0) || (item.owns > 0)) {
        items += ", " + std::to_string(item.area) + ", " + std::to_string(item.page) + ", " + std::to_string(item.owns) + ", {";
        for (size_t i=0; i<item.tabs.size(); i++) items += (i ? ", " : " ") + SMIE_Quote(item.tabs[i]);
        items += " }";
      }
      items += " },\n";
      if (item.kind == SMIE_FRONT_VIEW) views = true;
    }
    std::string pages;
    for (const SMIE_KnobPage& page : SMIE_FrontLayout::getPages(AGraph,ALibrary)) {
      pages += "  { " + SMIE_Quote(page.name) + ", {";
      for (int i=0; i<8; i++) pages += (i ? ", " : " ") + std::to_string(page.knobs[i]);
      pages += " } },\n";
    }
    std::string key_names;
    std::vector<SMIE_KeyName> named = AGraph.getKeyNames(ALibrary,true);
    for (const SMIE_KeyName& item : named) key_names += "  { " + std::to_string(item.key) + ", " + SMIE_Quote(item.name) + " },\n";
    words["@HAS_KEY_NAMES@"]    = named.empty() ? "0" : "1";
    words["@KEY_NAMES@"]        = key_names;
    words["@KNOB_PAGES@"]       = pages;
    words["@HAS_PRESETS@"]      = (AGraph.presets.empty() || AGraph.knobs.empty()) ? "0" : "1";
    words["@PRESETS@"]          = getPresets(AGraph,ALibrary);
    std::string colors = getColors(AOptions.theme,"MTheme");
    if (!front.themes.empty()) colors += "    MBoxThemes.resize(" + std::to_string(front.themes.size()) + ");\n";
    for (size_t i=0; i<front.themes.size(); i++) {
      std::map<std::string,SMIE_Theme>::const_iterator it = AOptions.box_themes.find(front.themes[i]);
      if (it != AOptions.box_themes.end()) colors += getColors(it->second,"MBoxThemes[" + std::to_string(i) + "]");
    }
    std::string pictures;
    const SMIE_Strings all_pictures = getAllPictures(AGraph,ALibrary,AGenerator);
    for (size_t i=0; i<all_pictures.size(); i++) {
      std::string name = "picture_" + std::to_string(i);
      pictures += "    MPictures.push_back(SMIE_ReadPicture(" + name + ",sizeof(" + name + ")));\n";
    }
    for (const std::string& file : AGenerator.getPictures()) {
      size_t index = std::find(all_pictures.begin(),all_pictures.end(),file) - all_pictures.begin();
      pictures += "    MViewPictures.push_back(MPictures[" + std::to_string(index) + "]);\n";
    }
    words["@HAS_PICTURES@"]     = all_pictures.empty() ? "0" : "1";
    words["@FRONT_PICTURES@"]   = pictures;
    words["@FRONT_COLORS@"]     = colors;
    words["@FRONT_ITEMS@"]      = items;
    words["@FRONT_WIDTH@"]      = std::to_string((int)ceilf(front.width));
    words["@FRONT_HEIGHT@"]     = std::to_string((int)ceilf(front.height));
    words["@HAS_VIEWS@"]        = views ? "1" : "0";
    words["@OPTIMIZE@"]         = AOptions.optimize;
    words["@TOOLKIT@"]          = SMIE_ShellQuote(AOptions.toolkit);
    std::string result;
    size_t i = 0;
    while (i < AText.size()) {
      bool found = false;
      if (AText[i] == '@') {
        size_t end = AText.find('@',i+1);
        if (end != std::string::npos) {
          std::map<std::string,std::string>::iterator it = words.find(AText.substr(i,end-i+1));
          if (it != words.end()) {
            result += it->second;
            i = end + 1;
            found = true;
          }
          else if (end > i + 1 && (AText.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ_",i+1) == end)) {
            AErrors->push_back("the template has " + AText.substr(i,end-i+1) + ", and this smie doesn't know it. build smie again, and restart it");
            return "";
          }
        }
      }
      if (!found) result += AText[i++];
    }
    return result;
  }

};

//----------------------------------------------------------------------
#endif
