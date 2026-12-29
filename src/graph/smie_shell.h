#ifndef smie_shell_included
#define smie_shell_included
//----------------------------------------------------------------------

// running other programs (gcc, and the build script)

#include <cstdlib>
#include <string>

//----------------------------------------------------------------------

inline std::string SMIE_ShellQuote(const std::string& AText) {
  std::string result = "'";
  for (char c : AText) {
    if (c == '\'') result += "'\\''";
    else result += c;
  }
  return result + "'";
}

//----------

// the output goes to ALog. waits until it is done.
//
// nothing is returned, because the answer can't be trusted inside a host that also waits for its
// child processes. so check if the file you wanted is there.
// a host may also have its own library paths, which could make gcc load the wrong libraries

inline void SMIE_RunCommand(const std::string& ACommand, const std::string& ALog) {
  std::string command = "unset LD_LIBRARY_PATH LD_PRELOAD; export LC_ALL=C; { " + ACommand + "; } > " + SMIE_ShellQuote(ALog) + " 2>&1";
  int status = system(command.c_str());
  (void)status;
}

//----------------------------------------------------------------------
#endif
