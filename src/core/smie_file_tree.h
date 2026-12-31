#ifndef smie_file_tree_included
#define smie_file_tree_included
//----------------------------------------------------------------------

/*
  the files in a folder, and in the folders in it. names that begin with a dot are left out, so ".old" is a way
  to turn a folder off. links to folders are followed, but no folder is read twice.
*/

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#define SMIE_FILE_TREE_DEPTH 8

//----------------------------------------------------------------------

struct SMIE_TreeFile {
  std::string path   = "";
  std::string folder = "";        // "" is the folder itself, else "old" or "old/drums"
};

typedef std::vector<SMIE_TreeFile> SMIE_TreeFiles;

//----------

inline void SMIE_AddTree(const std::string& APath, const std::string& AFolder, int ADepth, std::set<std::string>* ASeen, SMIE_TreeFiles* AFiles) {
  std::error_code ec, other;
  std::string real = std::filesystem::canonical(APath,ec).string();
  if (ec || !ASeen->insert(real).second) return;
  std::vector<std::string> files, folders;
  std::filesystem::directory_iterator it(APath,ec);
  for (; !ec && (it != std::filesystem::directory_iterator()); it.increment(ec)) {
    std::string name = it->path().filename().string();
    if (name[0] == '.') continue;
    if (it->is_directory(other)) folders.push_back(name);
    else files.push_back(name);
  }
  std::sort(files.begin(),files.end());
  std::sort(folders.begin(),folders.end());
  for (const std::string& name : files) AFiles->push_back({ APath + "/" + name, AFolder });
  if (ADepth >= SMIE_FILE_TREE_DEPTH) return;
  for (const std::string& name : folders) SMIE_AddTree(APath + "/" + name,AFolder.empty() ? name : AFolder + "/" + name,ADepth + 1,ASeen,AFiles);
}

// sorted, and those in the folder itself are first

inline SMIE_TreeFiles SMIE_GetTree(const std::string& APath) {
  SMIE_TreeFiles files;
  std::set<std::string> seen;
  SMIE_AddTree(APath,"",0,&seen,&files);
  return files;
}

//----------------------------------------------------------------------
#endif
