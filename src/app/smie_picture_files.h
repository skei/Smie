#ifndef smie_picture_files_included
#define smie_picture_files_included
//----------------------------------------------------------------------

/*
  the files with pictures that are shown, on the front and in what modules draw. each one is only read once,
  and again when it is saved in another program
*/

#include <filesystem>
#include <map>
#include <string>
#include "graph/smie_text.h"
#include "front/smie_pictures.h"

//----------------------------------------------------------------------

class SMIE_PictureFiles {

private:

  enum { KEEP = 60 };         // seconds after it was used the last time

  struct File {
    SMIE_PicturePtr                 picture = nullptr;    // nullptr if it can't be used
    std::filesystem::file_time_type time    = {};
    int                             unused  = 0;
  };

  std::map<std::string,File> MFiles = {};

public:

  // APath: the whole path. AError: why it can't be used. only the first time

  SMIE_PicturePtr get(const std::string& APath, std::string* AError) {
    std::map<std::string,File>::iterator it = MFiles.find(APath);
    if (it == MFiles.end()) {
      std::error_code ec;
      File file;
      std::string data;
      file.time = std::filesystem::last_write_time(APath,ec);
      bool is_read = SMIE_ReadFile(APath,&data);
      if (is_read) file.picture = SMIE_ReadPicture(data.data(),data.size());
      if (!file.picture) *AError = APath + (is_read ? ": this picture can't be used. it must be a .png or .jpg file" : ": can't read file");
      it = MFiles.insert({ APath, file }).first;
    }
    it->second.unused = 0;
    return it->second.picture;
  }

  // each second. returns true if one of them has changed, and then everything must be drawn again

  bool timer() {
    bool result = false;
    for (std::map<std::string,File>::iterator it = MFiles.begin(); it != MFiles.end(); ) {
      std::error_code ec;
      bool is_new = (std::filesystem::last_write_time(it->first,ec) != it->second.time);
      if (is_new) result = true;
      if (is_new || (++it->second.unused > KEEP)) it = MFiles.erase(it);
      else ++it;
    }
    return result;
  }

};

//----------------------------------------------------------------------
#endif
