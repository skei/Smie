#ifndef smie_sound_file_included
#define smie_sound_file_included
//----------------------------------------------------------------------

/*
  reads .wav and .aiff files: 8, 16, 24 and 32 bits, and 32 and 64 bits with floating point. and .flac, see smie_flac.h.
  only the first two channels. what is in the file decides what it is, not the name.
  a sound that is used in several places, or in several plugins, is in the memory only once
*/

#include <math.h>
#include <string.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "core/smie_flac.h"
#include "core/smie_image_file.h"
#include "core/smie_read_file.h"

//----------------------------------------------------------------------

struct SMIE_Sound {
  std::vector<float>  left    = {};
  std::vector<float>  right   = {};     // empty if there is only one channel
  float               rate    = 0.0f;
};

typedef std::shared_ptr<const SMIE_Sound> SMIE_SoundPtr;

enum { SMIE_MAX_SOUND = 100000000 };    // samples in one channel. so a broken file can't take all the memory

#define SMIE_SOUND_ENDINGS ".wav .flac .aiff .aif"

//----------------------------------------------------------------------

class SMIE_SoundFile {

public:

  // returns what is wrong, or an empty text

  static std::string parse(const std::string& AData, SMIE_Sound* ASound) {
    auto is = [&AData](const char* ABegin, const char* AKind) { return (AData.compare(0,4,ABegin) == 0) && (AData.compare(8,4,AKind) == 0); };
    if (AData.size() < 12) return "there is no sound in the file";
    if (is("RIFF","WAVE")) return parseWav(AData,ASound);
    if (is("FORM","AIFF") || is("FORM","AIFC")) return parseAiff(AData,ASound);
    if (!SMIE_Flac::isFlac(AData)) return "this is not a .wav, .flac or .aiff file";
    SMIE_Flac flac;
    std::string error = flac.parse(AData,SMIE_MAX_SOUND);
    ASound->left.swap(flac.left);
    ASound->right.swap(flac.right);
    ASound->rate = flac.rate;
    return error;
  }

  //----------

  // nullptr if it can't be read, and then AError says why. AIsImage: it is a picture, see SMIE_ReadImage

  static SMIE_SoundPtr load(const std::string& APath, std::string* AError, bool AIsImage=false) {
    static std::mutex mutex;
    static std::map<std::string,std::weak_ptr<const SMIE_Sound>> sounds;
    std::error_code ec;
    std::string key = APath + (AIsImage ? "\nimage\n" : "\n") + std::to_string(std::filesystem::last_write_time(APath,ec).time_since_epoch().count());
    std::lock_guard<std::mutex> lock(mutex);
    SMIE_SoundPtr found = sounds[key].lock();
    if (found) return found;
    sounds.erase(key);
    std::string text;
    if (!std::filesystem::is_regular_file(APath,ec) || !SMIE_ReadFile(APath,&text)) { *AError = APath + ": can't read file"; return nullptr; }
    std::shared_ptr<SMIE_Sound> sound = std::make_shared<SMIE_Sound>();
    int width = 0;
    std::string error = AIsImage ? SMIE_ReadImage(text,&sound->left,&width) : parse(text,sound.get());
    if (AIsImage) sound->rate = (float)width;
    if (!error.empty()) { *AError = APath + ": " + error; return nullptr; }
    sounds[key] = sound;
    return sound;
  }

//------------------------------
private:
//------------------------------

  static std::string parseWav(const std::string& AData, SMIE_Sound* ASound) {
    const unsigned char* data = (const unsigned char*)AData.data();
    size_t size = AData.size();
    int kind = 0, channels = 0, bits = 0;
    size_t pos = 12;
    while (pos + 8 <= size) {
      const unsigned char* chunk = data + pos + 8;
      size_t length = number(data + pos + 4,4);
      size_t left = size - pos - 8;
      if (!memcmp(data + pos,"fmt ",4) && (length >= 16) && (left >= length)) {
        kind          = (int)number(chunk,2);
        channels      = (int)number(chunk + 2,2);
        ASound->rate  = (float)number(chunk + 4,4);
        bits          = (int)number(chunk + 14,2);
        if ((kind == 0xfffe) && (length >= 26)) kind = (int)number(chunk + 24,2);     // the real one is further in
      }
      if (!memcmp(data + pos,"data",4)) {
        if (length > left) length = left;                                             // some programs never write how long it was
        bool ok = ((kind == 1) && ((bits == 8) || (bits == 16) || (bits == 24) || (bits == 32))) || ((kind == 3) && ((bits == 32) || (bits == 64)));
        if (!ok) return "this kind of .wav can't be read. use 16 or 24 bits, or 32 bits with floating point";
        if ((channels < 1) || (ASound->rate < 100.0f) || (ASound->rate > 10000000.0f)) return "the .wav file is broken";
        size_t step = (size_t)bits / 8;
        size_t count = length / (step * (size_t)channels);
        if (count < 1) return "there is no sound in the file";
        if (count > SMIE_MAX_SOUND) return "the sound is too long";
        ASound->left.resize(count);
        if (channels > 1) ASound->right.resize(count);
        for (size_t i=0; i<count; i++) {
          const unsigned char* sample = chunk + i * step * (size_t)channels;
          ASound->left[i] = getSample(sample,kind,bits);
          if (channels > 1) ASound->right[i] = getSample(sample + step,kind,bits);
        }
        return "";
      }
      if (length > left) break;
      pos += 8 + length + (length & 1);
    }
    return "the .wav file is broken";
  }

  //----------

  // the same, but the numbers have the largest byte first, and the rate is a long double

  static std::string parseAiff(const std::string& AData, SMIE_Sound* ASound) {
    const unsigned char* data = (const unsigned char*)AData.data();
    size_t size = AData.size();
    bool can_compress = (data[11] == 'C');
    const unsigned char* sound = nullptr;
    size_t sound_size = 0, count = 0;
    int kind = 1, channels = 0, bits = 0;
    bool is_known = false, is_little = false;
    for (size_t pos=12; pos+8<=size;) {
      const unsigned char* chunk = data + pos + 8;
      size_t length = bigNumber(data + pos + 4);
      size_t left = size - pos - 8;
      if (!memcmp(data + pos,"COMM",4) && (length >= (can_compress ? 22u : 18u)) && (left >= length)) {
        channels      = (chunk[0] << 8) | chunk[1];
        count         = bigNumber(chunk + 2);
        bits          = (((chunk[6] << 8) | chunk[7]) + 7) / 8 * 8;                   // 12 bits are the upper ones of 16
        int exponent  = (((chunk[8] & 0x7f) << 8) | chunk[9]) - 16383 - 31;
        ASound->rate  = (float)ldexp((double)bigNumber(chunk + 10),exponent);
        is_known      = true;
        if (can_compress) {
          auto is = [chunk](const char* AName) { return !memcmp(chunk + 18,AName,4); };
          is_little = is("sowt");
          if (is("fl32") || is("FL32")) { kind = 3; bits = 32; }
          else if (is("fl64") || is("FL64")) { kind = 3; bits = 64; }
          else if (is("in24")) bits = 24;
          else if (is("in32")) bits = 32;
          else if (!is_little && !is("NONE") && !is("twos")) return "this .aiff file is compressed, and can't be read";
        }
      }
      if (!memcmp(data + pos,"SSND",4) && (left >= 8)) {
        if (length > left) length = left;
        size_t skip = bigNumber(chunk);
        if (length < 8 + skip) return "the .aiff file is broken";
        sound = chunk + 8 + skip;
        sound_size = length - 8 - skip;
      }
      if (length > left) break;
      pos += 8 + length + (length & 1);
    }
    if (!is_known || (channels < 1) || !(ASound->rate >= 100.0f) || (ASound->rate > 10000000.0f)) return "the .aiff file is broken";
    if ((bits != 8) && (bits != 16) && (bits != 24) && (bits != 32) && (bits != 64)) return "this kind of .aiff can't be read. use 16 or 24 bits";
    if ((bits == 64) && (kind == 1)) return "this kind of .aiff can't be read. use 16 or 24 bits";
    size_t bytes = (size_t)bits / 8;
    count = std::min(count,sound_size / (bytes * (size_t)channels));
    if (count < 1) return "there is no sound in the file";
    if (count > SMIE_MAX_SOUND) return "the sound is too long";
    auto get = [&](size_t APlace) {
      unsigned char sample[8];
      for (size_t i=0; i<bytes; i++) sample[i] = sound[APlace * bytes + (is_little ? i : bytes - 1 - i)];
      if (bits == 8) sample[0] ^= 0x80;                                               // .wav has 128 in the middle
      return getSample(sample,kind,bits);
    };
    ASound->left.resize(count);
    if (channels > 1) ASound->right.resize(count);
    for (size_t i=0; i<count; i++) {
      ASound->left[i] = get(i * (size_t)channels);
      if (channels > 1) ASound->right[i] = get(i * (size_t)channels + 1);
    }
    return "";
  }

  //----------

  static uint32_t bigNumber(const unsigned char* AData) {
    return ((uint32_t)AData[0] << 24) | ((uint32_t)AData[1] << 16) | ((uint32_t)AData[2] << 8) | (uint32_t)AData[3];
  }

  static uint32_t number(const unsigned char* AData, int ABytes) {
    uint32_t result = 0;
    for (int i=0; i<ABytes; i++) result |= (uint32_t)AData[i] << (i * 8);
    return result;
  }

  static float getSample(const unsigned char* AData, int AKind, int ABits) {
    float result = 0.0f;
    if ((AKind == 3) && (ABits == 32)) memcpy(&result,AData,4);
    else if (AKind == 3) {
      double value;
      memcpy(&value,AData,8);
      result = (float)value;
    }
    else if (ABits == 8) return ((float)AData[0] - 128.0f) / 128.0f;
    else return (float)((double)(int32_t)(number(AData,ABits / 8) << (32 - ABits)) / 2147483648.0);
    return isfinite(result) ? result : 0.0f;
  }

};

//----------------------------------------------------------------------
#endif
