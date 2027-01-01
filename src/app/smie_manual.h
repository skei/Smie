#ifndef smie_manual_included
#define smie_manual_included
//----------------------------------------------------------------------

/*
  where a module is in docs/smie-manual.pdf, and opening it there.
  docs/smie-manual.pages is made together with the pdf, and has a line for each module and container: the name and the page
*/

#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include "graph/smie_shell.h"
#include "graph/smie_text.h"

//----------------------------------------------------------------------

class SMIE_Manual {

private:

  std::map<std::string,int>       MPages  = {};
  std::filesystem::file_time_type MTime   = {};     // of the file it was read from
  std::string                     MHome   = "";

public:

  // each second, and the first time it is needed

  void read(const std::string& AHome) {
    std::error_code ec;
    std::filesystem::file_time_type time = std::filesystem::last_write_time(AHome + "/docs/smie-manual.pages",ec);
    if ((MHome == AHome) && (time == MTime)) return;
    MHome = AHome;
    MTime = time;
    MPages.clear();
    std::string text, name;
    int page = 0;
    if (!std::filesystem::exists(getFile(),ec) || !SMIE_ReadFile(AHome + "/docs/smie-manual.pages",&text)) return;
    std::istringstream stream(text);
    while (stream >> name >> page) MPages[name] = page;
  }

  // is there no manual?

  bool isEmpty() const { return MPages.empty(); }

  // 0 if it isn't there

  int getPage(const std::string& AModule) const {
    std::map<std::string,int>::const_iterator it = MPages.find(AModule);
    return (it != MPages.end()) ? it->second : 0;
  }

  // in the program that shows pdf files. the script knows how each of them is told about the page, and it isn't waited for

  void open(const std::string& AModule) const {
    SMIE_RunCommand("(bash " + SMIE_ShellQuote(MHome + "/tools/open_manual.sh") + " " + SMIE_ShellQuote(getFile()) + " " + std::to_string(getPage(AModule)) + " " + SMIE_ShellQuote("module-" + AModule) + " &)","/dev/null");
  }

private:

  std::string getFile() const { return MHome + "/docs/smie-manual.pdf"; }

};

//----------------------------------------------------------------------
#endif
