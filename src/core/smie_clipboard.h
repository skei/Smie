#ifndef smie_clipboard_included
#define smie_clipboard_included
//----------------------------------------------------------------------

// text that was copied. this one is only for the smies in the same process. with a window
// open, src/app/smie_x_clipboard.h shares it with all other programs

#include <mutex>
#include <string>

//----------------------------------------------------------------------

class SMIE_Clipboard {

public:

  virtual ~SMIE_Clipboard() {}

  virtual void setText(const std::string& AText) {
    std::lock_guard<std::mutex> lock(getMutex());       // each window has its own thread
    getShared() = AText;
  }

  virtual std::string getText() {
    std::lock_guard<std::mutex> lock(getMutex());
    return getShared();
  }

private:

  static std::mutex&  getMutex()  { static std::mutex mutex; return mutex; }
  static std::string& getShared() { static std::string text; return text; }

};

//----------------------------------------------------------------------
#endif
