#ifndef smie_loader_included
#define smie_loader_included
//----------------------------------------------------------------------

/*
  finds an extension, compiles it if it has changed, and loads it. no gui.

  they are in extensions/<name>/, and in ~/.config/smie/extensions/<name>/. if it is in both, the last one
  is used. what has been compiled is in ~/.cache/smie/extensions/, with a number in its name that
  depends on everything it was made from. so a file there is never written over while someone uses it
*/

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <dlfcn.h>
#include <unistd.h>
#include "api/smie_api.h"
#include "graph/smie_shell.h"
#include "graph/smie_text.h"
#include "live/smie_c_headers.h"

//----------------------------------------------------------------------

class SMIE_Loader {

private:

  void*                 MLib        = nullptr;
  const smie_extension* MExtension  = nullptr;
  SMIE_Strings          MErrors     = {};

public:

  SMIE_Loader() {}
  ~SMIE_Loader() { if (MLib) dlclose(MLib); }

  SMIE_Loader(const SMIE_Loader&) = delete;
  SMIE_Loader& operator = (const SMIE_Loader&) = delete;

  //----------

  const smie_extension* getExtension() const { return MExtension; }
  const SMIE_Strings&   getErrors() const { return MErrors; }

  //----------

  // where the extension is, or empty

  static std::string find(const std::string& AHome, const std::string& AName) {
    if (AName.empty()) return "";
    for (char c : AName) if (!SMIE_IsNameChar(c) && (c != '-')) return "";    // not a path to somewhere else
    std::error_code ec;
    std::string own = getDirectory("XDG_CONFIG_HOME",".config");
    if (!own.empty() && std::filesystem::is_directory(own + "/extensions/" + AName,ec)) return own + "/extensions/" + AName;
    if (std::filesystem::is_directory(AHome + "/extensions/" + AName,ec)) return AHome + "/extensions/" + AName;
    return "";
  }

  //----------

  // ADirectory: from find(). returns false if it didn't work, see getErrors()

  bool load(const std::string& AHome, const std::string& AName, const std::string& ADirectory) {
    std::string path = build(AHome,AName,ADirectory);
    if (path.empty()) return false;
    MLib = dlopen(path.c_str(),RTLD_NOW | RTLD_LOCAL);
    if (!MLib) return fail(ADirectory + ": " + dlerror());
    typedef const smie_extension* (*GetFunc)(void);
    GetFunc get = (GetFunc)dlsym(MLib,"smie_get_extension");
    const smie_extension* extension = get ? get() : nullptr;
    if (!extension || !extension->start) return fail(ADirectory + ": there is no SMIE_EXTENSION(..) in it");
    if (extension->version > SMIE_API_VERSION) return fail(ADirectory + ": it is made for a newer version of smie");
    MExtension = extension;
    return true;
  }

//------------------------------
private:
//------------------------------

  bool fail(const std::string& AText) {
    MErrors.push_back(AText);
    return false;
  }

  //----------

  // $AVariable/smie, or ~/ADefault/smie, or empty

  static std::string getDirectory(const char* AVariable, const char* ADefault) {
    const char* directory = getenv(AVariable);
    if (directory && directory[0]) return std::string(directory) + "/smie";
    const char* home = getenv("HOME");
    return (home && home[0]) ? std::string(home) + "/" + ADefault + "/smie" : "";
  }

  //----------

  static void addHash(uint64_t* AHash, const std::string& AText) {    // fnv-1a
    for (char c : AText + '\0') *AHash = (*AHash ^ (unsigned char)c) * 1099511628211ull;
  }

  //----------

  // returns the library, or empty

  std::string build(const std::string& AHome, const std::string& AName, const std::string& ADirectory) {
    std::error_code ec;
    SMIE_Strings files;
    std::filesystem::directory_iterator it(ADirectory,ec);
    for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
      std::error_code file_ec;
      if (it->is_regular_file(file_ec)) files.push_back(it->path().filename().string());
    }
    std::sort(files.begin(),files.end());

    std::string api = AHome + "/src/api";
    std::string text;
    std::string sources;
    std::string flags;
    bool is_cpp = false;
    uint64_t hash = 14695981039346656037ull;
    if (!SMIE_ReadFile(api + "/smie_api.h",&text)) { fail(api + "/smie_api.h: can't read file"); return ""; }
    addHash(&hash,text);
    addHash(&hash,ADirectory);
    for (const std::string& file : files) {
      std::string type = std::filesystem::path(file).extension().string();
      bool is_source = (type == ".c") || (type == ".cpp");
      if (!is_source && (type != ".h") && (file != "flags")) continue;
      if (!SMIE_ReadFile(ADirectory + "/" + file,&text)) { fail(ADirectory + "/" + file + ": can't read file"); return ""; }
      addHash(&hash,file);
      addHash(&hash,text);
      if (is_source) sources += " " + SMIE_ShellQuote(ADirectory + "/" + file);
      if (type == ".cpp") is_cpp = true;
      if (file == "flags") {                                  // more for gcc, like -lcurl
        std::stringstream words(text);
        std::string word;
        while (words >> word) flags += " " + SMIE_ShellQuote(word);
      }
    }
    if (sources.empty()) {                                    // somebody else has compiled it
      std::string ready = ADirectory + "/" + AName + ".so";
      if (std::filesystem::exists(ready,ec)) return ready;
      fail(ADirectory + ": there are no .c or .cpp files in it");
      return "";
    }

    std::string cache = getDirectory("XDG_CACHE_HOME",".cache");
    if (cache.empty()) { fail("there is no home directory to put extensions in"); return ""; }
    cache += "/extensions";
    char number[32];
    snprintf(number,sizeof(number),"%016llx",(unsigned long long)hash);
    std::string path = cache + "/" + AName + "-" + number + ".so";
    if (std::filesystem::exists(path,ec)) return path;

    // to another name first, because another program can be doing the same

    std::filesystem::create_directories(cache,ec);
    std::string temp = cache + "/" + AName + "-" + number + "." + std::to_string(getpid());
    SMIE_RunCommand("gcc -O2 -g -fPIC -shared -fvisibility=hidden -Wl,-Bsymbolic -Wl,-z,defs -fno-diagnostics-show-caret -I" + SMIE_ShellQuote(api)
      + sources + " -o " + SMIE_ShellQuote(temp + ".so") + flags + (is_cpp ? " -lstdc++" : "") + " -lm -ldl -pthread",temp + ".txt");
    SMIE_ReadFile(temp + ".txt",&text);
    std::filesystem::remove(temp + ".txt",ec);
    if (!std::filesystem::exists(temp + ".so",ec)) {
      explain(text,ADirectory);
      return "";
    }
    std::filesystem::rename(temp + ".so",path,ec);
    if (ec) { fail(path + ": can't write file"); return ""; }
    removeOld(cache,AName,path);
    return path;
  }

  //----------

  // the lines from gcc that say what is wrong. the first ones are usually enough

  void explain(const std::string& AText, const std::string& ADirectory) {
    std::string why = SMIE_Gcc::explain(AText);
    if (!why.empty()) { fail(ADirectory + ": " + why); return; }
    std::stringstream lines(AText);
    std::string line;
    while (std::getline(lines,line) && (MErrors.size() < 5)) {
      if ((line.find("error: ") != std::string::npos) && (line.compare(0,8,"collect2") != 0)) fail(line);
      else if (line.find("undefined reference") != std::string::npos) fail(line);
    }
    if (MErrors.empty()) fail(ADirectory + ": " + (AText.empty() ? "can't run gcc" : AText.substr(0,AText.find('\n'))));
  }

  //----------

  // a program that uses an old one still can, also when the file is gone

  static void removeOld(const std::string& ACache, const std::string& AName, const std::string& AKeep) {
    std::error_code ec;
    std::string begin = AName + "-";
    SMIE_Strings old;
    std::filesystem::directory_iterator it(ACache,ec);
    for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
      std::string file = it->path().filename().string();
      bool is_same = (file.compare(0,begin.size(),begin) == 0) && (file.size() == begin.size() + 16 + 3) && (it->path().extension() == ".so");
      if (is_same && (it->path().string() != AKeep)) old.push_back(it->path().string());
    }
    for (const std::string& path : old) std::filesystem::remove(path,ec);
  }

};

//----------------------------------------------------------------------
#endif
