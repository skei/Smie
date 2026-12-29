#ifndef smie_links_included
#define smie_links_included
//----------------------------------------------------------------------

/*
  libraries that modules use:

    link sndfile          the library itself: -lsndfile
    package cairo         a name that pkg-config knows. it says where the files are, and which libraries belong to it

  and folders with libraries that aren't in the usual places, from [libraries] in settings.cfg
*/

#include <ctype.h>
#include <string.h>
#include <filesystem>
#include <string>
#include <vector>
#include "graph/smie_shell.h"
#include "graph/smie_text.h"

//----------------------------------------------------------------------

// "sndfile", or ":libsndfile.a" for exactly that file

struct SMIE_Link {
  std::string name        = "";
  std::string file        = "";       // where it says so
  int         line        = 0;
  bool        is_package  = false;

  // a file that ends with .a becomes a part of the plugin, and isn't needed afterwards

  bool isInside() const { return !is_package && (name.size() > 2) && (name.compare(name.size() - 2,2,".a") == 0); }
};

typedef std::vector<SMIE_Link> SMIE_Links;

// AWords: link sndfile, or package cairo. the names end up in a command, so only what a library can be called

inline std::string SMIE_AddLinks(const SMIE_Strings& AWords, const std::string& AFile, int ALine, SMIE_Links* ALinks) {
  bool is_package = (AWords[0].compare(0,7,"package") == 0);
  if (AWords.size() < 2) return is_package ? "expected: package <a name that pkg-config knows, like cairo>" : "expected: link <name of a library, like sndfile>";
  for (size_t i=1; i<AWords.size(); i++) {
    std::string name = AWords[i];
    if (!is_package && (name.compare(0,2,"-l") == 0)) name = name.substr(2);
    size_t first = (!is_package && (name[0] == ':')) ? 1 : 0;
    bool ok = (name.size() > first) && (isalnum((unsigned char)name[first]) || (name[first] == '_'));
    for (size_t j=first; j<name.size(); j++) if (!isalnum((unsigned char)name[j]) && !strchr("_+-.",name[j])) ok = false;
    if (!ok) return "'" + AWords[i] + "' can't be the name of a " + (is_package ? "package. pkg-config --list-all shows them" : "library. libsndfile.so is called sndfile here");
    ALinks->push_back({ name, AFile, ALine, is_package });
  }
  return "";
}

//----------------------------------------------------------------------

class SMIE_LinkFlags {

public:

  // -lsndfile -lfftw3f

  static std::string getLibraries(const SMIE_Links& ALinks) { return join(ALinks,false,"-l"); }

  // cairo gtk+-3.0

  static std::string getPackages(const SMIE_Links& ALinks) { return join(ALinks,true,""); }

  // AFolders: each of them can have include/ and lib/, or the files can be there without. the program also finds the
  // libraries there when it is used, and that is only needed when there are some

  static std::string getFolders(const SMIE_Strings& AFolders, bool AHasLinks) {
    std::string result;
    for (const std::string& folder : AFolders) {
      for (const std::string& path : { folder + "/include", folder }) if (isFolder(path)) add(&result,"-I" + SMIE_ShellQuote(path));
      if (!AHasLinks) continue;
      for (const std::string& path : getLibraryFolders(folder)) add(&result,"-L" + SMIE_ShellQuote(path) + " -Xlinker -rpath -Xlinker " + SMIE_ShellQuote(path));
    }
    return result;
  }

  // where pkg-config looks before the usual places: /one/lib/pkgconfig:/two/share/pkgconfig

  static std::string getPackagePath(const SMIE_Strings& AFolders) {
    std::string result;
    for (const std::string& folder : AFolders) {
      SMIE_Strings places = getLibraryFolders(folder);
      places.push_back(folder + "/share");
      for (const std::string& path : places) if (isFolder(path + "/pkgconfig")) result += (result.empty() ? "" : ":") + path + "/pkgconfig";
    }
    return result;
  }

  // shell commands that put what pkg-config says in PACKAGE_FLAGS, or stop with what is wrong. empty if there are no packages.
  // a library in an unusual place must be found when it is used too, so its folder is added once more as -rpath

  static std::string getPackageCommand(const SMIE_Links& ALinks, const SMIE_Strings& AFolders) {
    std::string packages = getPackages(ALinks);
    if (packages.empty()) return "";
    std::string result;
    std::string path = getPackagePath(AFolders);
    if (!path.empty()) result = "export PKG_CONFIG_PATH=" + SMIE_ShellQuote(path) + "${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}; ";
    return result + "PACKAGE_FLAGS=$(pkg-config --cflags --libs " + packages + ") && PACKAGE_FLAGS=\"$PACKAGE_FLAGS $(pkg-config --libs-only-L " + packages + " | sed 's/-L/-Wl,-rpath,/g')\" && ";
  }

//------------------------------
private:
//------------------------------

  static bool isFolder(const std::string& APath) {
    std::error_code ec;
    return std::filesystem::is_directory(APath,ec);
  }

  static SMIE_Strings getLibraryFolders(const std::string& AFolder) {
    SMIE_Strings result;
    for (const std::string& path : { AFolder + "/lib", AFolder + "/lib64", AFolder }) if (isFolder(path)) result.push_back(path);
    return result;
  }

  static void add(std::string* AText, const std::string& AFlag) {
    *AText += (AText->empty() ? "" : " ") + AFlag;
  }

  static std::string join(const SMIE_Links& ALinks, bool AIsPackage, const std::string& ABefore) {
    std::string result;
    for (const SMIE_Link& link : ALinks) if (link.is_package == AIsPackage) add(&result,ABefore + link.name);
    return result;
  }

};

//----------------------------------------------------------------------
#endif
