#ifndef smie_read_file_included
#define smie_read_file_included
//----------------------------------------------------------------------

// whole files. exported plugins use this too, and they can be built with older compilers than smie itself

#include <fstream>
#include <sstream>
#include <string>

//----------------------------------------------------------------------

inline bool SMIE_ReadFile(const std::string& APath, std::string* AText) {
  std::ifstream file(APath,std::ios::binary);
  if (!file) return false;
  std::stringstream buffer;
  buffer << file.rdbuf();
  *AText = buffer.str();
  return !file.bad();
}

//----------

inline bool SMIE_WriteFile(const std::string& APath, const std::string& AText) {
  std::ofstream file(APath,std::ios::binary);
  file << AText;
  file.close();
  return !file.fail();
}

//----------------------------------------------------------------------
#endif
