#ifndef smie_file_list_included
#define smie_file_list_included
//----------------------------------------------------------------------

/*
  what can be chosen while somebody types where a file is: "~/samples/ki" gives the folders and files in ~/samples with ki in
  the name. no drawing. it only reads the folder again when another one is typed
*/

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

//----------------------------------------------------------------------

class SMIE_FileList {

public:

  struct Item {
    std::string title;
    std::string text;                 // what to type to get it. folders end with /
    bool        is_folder;
  };

private:

  std::string       MEndings  = "";   // ".wav", or several: ".wav .flac"
  std::string       MBase     = "";   // the folder for names without one
  std::string       MFolder   = "";   // as it was typed
  bool              MIsNew    = false; // for a file that is going to be written: the name can be anything
  bool              MIsRead   = false;
  bool              MCanRead  = false;
  std::vector<Item> MAll      = {};
  std::vector<Item> MItems    = {};

public:

  SMIE_FileList(const std::string& AEndings, const std::string& ABase, bool AIsNew=false) {
    MIsNew = AIsNew;
    MEndings = AEndings;
    MBase = ABase;
  }

  const std::vector<Item>& getItems() const { return MItems; }
  const std::string& getFolder() const { return MFolder; }
  bool canRead() const { return MCanRead; }
  bool isNew() const { return MIsNew; }

  int countFiles() const {
    int result = 0;
    for (const Item& item : MAll) if (!item.is_folder) result++;
    return result;
  }

  //----------

  void update(const std::string& AText) {
    size_t slash = AText.rfind('/');
    std::string folder = (slash == std::string::npos) ? "" : AText.substr(0,slash + 1);
    if (!MIsRead || (folder != MFolder)) read(folder);
    MItems.clear();
    std::string part = lower(AText.substr(folder.size()));
    bool is_whole = MIsNew || part.empty() || (findExact(MAll,AText) >= 0);       // one that is chosen: show the others too
    for (const Item& item : MAll) {
      if ((item.title[0] == '.') && (item.title != "..") && (part[0] != '.')) continue;
      if (is_whole || (lower(item.title).find(part) != std::string::npos)) MItems.push_back(item);
    }
  }

  //----------

  // the one that is typed, or -1

  int find(const std::string& AText) const { return findExact(MItems,AText); }

  // the text when an item is chosen. a new file keeps its name in another folder

  std::string getText(const Item& AItem, const std::string& AText) const {
    if (!MIsNew || !AItem.is_folder) return AItem.text;
    std::string name = AText.substr(AText.rfind('/') + 1);         // npos + 1 is 0
    return AItem.text + (isFile(name) ? "" : name);
  }

  bool isFolder(int AChosen) const { return (AChosen >= 0) && (AChosen < (int)MItems.size()) && MItems[AChosen].is_folder; }

  // has it the right ending?

  bool isFile(const std::string& AText) const {
    return hasEnding(AText,MEndings);
  }

  static bool hasEnding(const std::string& AText, const std::string& AEndings) {
    std::string name = AText.substr(AText.rfind('/') + 1);         // npos + 1 is 0
    size_t dot = name.rfind('.');
    if ((dot == std::string::npos) || (dot == 0)) return false;
    return (" " + AEndings + " ").find(" " + lower(name.substr(dot)) + " ") != std::string::npos;
  }

  // what enter means: the one that is marked, the one that is typed, or the only one there is. AChosen: -1 = nothing is marked

  std::string pick(const std::string& AText, int AChosen) const {
    if ((AChosen >= 0) && (AChosen < (int)MItems.size())) return getText(MItems[AChosen],AText);
    if (MIsNew) return AText;
    std::error_code ec;
    std::string path = getPath(AText);
    if (!AText.empty() && (AText.back() != '/') && std::filesystem::is_directory(path,ec)) return AText + "/";
    if (AText.empty() || (AText.back() == '/') || std::filesystem::exists(path,ec)) return AText;
    const Item* only = nullptr;
    for (const Item& item : MItems) {
      if (item.title == "..") continue;
      if (only) return AText;
      only = &item;
    }
    return only ? only->text : AText;
  }

  //----------

  // a whole path that was pasted after what was there already

  static std::string clean(const std::string& AText) {
    size_t begin = 0;
    for (const char* text : { "//", "/~/" }) {
      size_t pos = AText.rfind(text);
      if (pos != std::string::npos) begin = std::max(begin,pos + 1);
    }
    return AText.substr(begin);
  }

  //----------

  std::string getPath(const std::string& AText) const {
    const char* user = getenv("HOME");
    if (user && ((AText == "~") || (AText.compare(0,2,"~/") == 0))) return user + AText.substr(1);
    return (!AText.empty() && (AText[0] == '/')) ? AText : MBase + "/" + AText;
  }

//------------------------------
private:
//------------------------------

  static std::string lower(std::string AText) {
    for (char& c : AText) if ((c >= 'A') && (c <= 'Z')) c += 'a' - 'A';
    return AText;
  }

  static int findExact(const std::vector<Item>& AItems, const std::string& AText) {
    for (size_t i=0; i<AItems.size(); i++) if (!AItems[i].is_folder && (AItems[i].text == AText)) return (int)i;
    return -1;
  }

  //----------

  // a folder and the one above it, with ~ if it can be

  static std::string getParent(const std::string& APath) {
    std::string path = std::filesystem::path(APath).lexically_normal().string();
    while ((path.size() > 1) && (path.back() == '/')) path.pop_back();
    path = path.substr(0,path.rfind('/') + 1);
    const char* user = getenv("HOME");
    if (user && user[0] && (path.compare(0,strlen(user) + 1,std::string(user) + "/") == 0)) path = "~" + path.substr(strlen(user));
    return path;
  }

  //----------

  void read(const std::string& AFolder) {
    MFolder = AFolder;
    MIsRead = true;
    MAll.clear();
    std::error_code ec;
    std::string path = getPath(AFolder);
    std::filesystem::directory_iterator it(path,std::filesystem::directory_options::skip_permission_denied,ec);
    MCanRead = !ec;
    for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
      std::error_code wrong;                              // a broken link isn't a reason to stop
      std::string name = it->path().filename().string();
      if (it->is_directory(wrong)) MAll.push_back({ name, AFolder + name + "/", true });
      else if (isFile(name)) MAll.push_back({ name, AFolder + name, false });
    }
    std::sort(MAll.begin(),MAll.end(),[](const Item& A, const Item& B) {
      if (A.is_folder != B.is_folder) return A.is_folder;
      std::string a = lower(A.title), b = lower(B.title);
      int order = strverscmp(a.c_str(),b.c_str());         // 2 comes before 10
      return (order != 0) ? (order < 0) : (A.title < B.title);
    });
    if (path != "/") MAll.insert(MAll.begin(),{ "..", getParent(path), true });
  }

};

//----------------------------------------------------------------------
#endif
