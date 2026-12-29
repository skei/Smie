#ifndef smie_flac_included
#define smie_flac_included
//----------------------------------------------------------------------

/*
  reads .flac files, as they are described in RFC 9639. all of them: 4 to 32 bits, 1 to 8 channels, and any size of blocks.
  every block has a checksum, so a broken file is found, and never becomes noise
*/

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

//----------------------------------------------------------------------

class SMIE_Flac {

public:

  float               rate    = 0.0f;
  std::vector<float>  left    = {};
  std::vector<float>  right   = {};     // empty if there is only one channel

private:

  const uint8_t*        MData     = nullptr;
  size_t                MSize     = 0;
  size_t                MPos      = 0;        // the next byte that isn't in MBits yet
  uint64_t              MBits     = 0;        // the ones that wait, from the top
  int                   MCount    = 0;        // how many they are
  bool                  MIsBad    = false;    // it wanted more than there is, or found something that can't be there
  int                   MChannels = 0;
  int                   MDepth    = 0;        // bits in a sample
  std::vector<int64_t>  MBlock[8] = {};

public:

  static bool isFlac(const std::string& AData) { return AData.compare(0,4,"fLaC") == 0; }

  //----------

  // returns what is wrong, or an empty text

  std::string parse(const std::string& AData, size_t AMaxLength) {
    const char* broken = "the .flac file is broken";
    MData = (const uint8_t*)AData.data();
    MSize = AData.size();
    MPos = 4;
    uint64_t length = 0;                      // 0 = nobody knows
    bool is_last = false;
    while (!is_last) {                        // what comes before the sound: names, pictures and so on
      is_last = getBits(1);
      int kind = (int)getBits(7);
      size_t size = (size_t)getBits(24);
      if (MIsBad) return broken;
      size_t next = getPlace() + size;
      if (next > MSize) return broken;
      if (kind == 0) {
        getBits(32);                          // the sizes of the blocks. each block says it too
        getBits(48);
        rate = (float)getBits(20);
        MChannels = (int)getBits(3) + 1;
        MDepth = (int)getBits(5) + 1;
        length = getBits(36);
      }
      goTo(next);
    }
    if ((MChannels < 1) || (MDepth < 4) || (rate < 100.0f)) return broken;
    if (length > AMaxLength) return "the sound is too long";
    while ((length == 0) || (left.size() < length)) {
      size_t begin = getPlace();
      bool is_block = (begin + 2 <= MSize) && (MData[begin] == 0xff) && ((MData[begin + 1] & 0xfe) == 0xf8);
      if (!is_block && (length == 0) && !left.empty()) break;
      if (!is_block || !readBlock(begin)) return broken;
      if (left.size() > AMaxLength) return "the sound is too long";
    }
    if ((length > 0) && (left.size() > length)) {
      left.resize(length);
      if (!right.empty()) right.resize(length);
    }
    return "";
  }

//------------------------------
private:
//------------------------------

  // bits, the largest first. after the end there are only zeros

  void fill() {
    while (MCount <= 56) {
      if (MPos < MSize) MBits |= (uint64_t)MData[MPos] << (56 - MCount);
      MPos++;
      MCount += 8;
    }
  }

  uint64_t getBits(int ACount) {
    if (ACount == 0) return 0;
    if (ACount > 32) { uint64_t high = getBits(ACount - 32); return (high << 32) | getBits(32); }
    if (MCount < ACount) fill();
    uint64_t result = MBits >> (64 - ACount);
    MBits <<= ACount;
    MCount -= ACount;
    if (getPlace() > MSize) MIsBad = true;
    return result;
  }

  int64_t getSigned(int ACount) {
    if (ACount == 0) return 0;
    uint64_t value = getBits(ACount);
    uint64_t sign = (uint64_t)1 << (ACount - 1);
    return (int64_t)(value ^ sign) - (int64_t)sign;
  }

  // how many zeros there are before the next one

  uint32_t getZeros() {
    uint32_t result = 0;
    while (true) {
      if (MCount == 0) fill();
      if (MBits != 0) {
        int zeros = __builtin_clzll(MBits);
        if (zeros < MCount) {
          MBits <<= zeros;                    // in two steps, because 64 at once isn't allowed
          MBits <<= 1;
          MCount -= zeros + 1;
          return result + (uint32_t)zeros;
        }
      }
      result += (uint32_t)MCount;
      MBits = 0;
      MCount = 0;
      if (MPos >= MSize) { MIsBad = true; return 0; }
    }
  }

  // the byte where the next bit is. in the middle of one, it is the one after

  size_t getPlace() const { return MPos - (size_t)(MCount / 8); }

  void goTo(size_t APlace) {
    MPos = APlace;
    MBits = 0;
    MCount = 0;
  }

  //----------

  bool readBlock(size_t ABegin) {
    getBits(16);
    int size_code = (int)getBits(4);
    int rate_code = (int)getBits(4);
    int channel_code = (int)getBits(4);
    int depth_code = (int)getBits(3);
    getBits(1);
    int first = (int)getBits(8);              // its number, written like a letter in utf-8. not needed
    for (int bit=0x40; (first & 0x80) && (first & bit); bit >>= 1) getBits(8);
    int size = 0;
    if (size_code == 0) return false;
    else if (size_code == 1) size = 192;
    else if (size_code <= 5) size = 144 << size_code;
    else if (size_code == 6) size = (int)getBits(8) + 1;
    else if (size_code == 7) size = (int)getBits(16) + 1;
    else size = 1 << size_code;
    if (rate_code == 12) getBits(8);          // the rate is the same in the whole file
    else if ((rate_code == 13) || (rate_code == 14)) getBits(16);
    getBits(8);                               // a checksum for this part. the one at the end has all of it
    static const int depths[8] = { 0,8,12,0,16,20,24,32 };
    int depth = (depth_code == 0) ? MDepth : depths[depth_code];
    int channels = (channel_code < 8) ? channel_code + 1 : 2;
    if (MIsBad || (channel_code > 10) || (channels != MChannels) || (depth != MDepth)) return false;
    for (int i=0; i<channels; i++) {
      bool is_side = ((channel_code == 8) && (i == 1)) || ((channel_code == 9) && (i == 0)) || ((channel_code == 10) && (i == 1));
      MBlock[i].resize((size_t)size);
      if (!readChannel(MBlock[i].data(),size,depth + (is_side ? 1 : 0))) return false;
    }
    goTo(getPlace());                         // the rest of the last byte is empty
    size_t end = getPlace();
    uint32_t sum = (uint32_t)getBits(16);
    if (MIsBad || (sum != getChecksum(ABegin,end))) return false;
    int64_t* a = MBlock[0].data();
    int64_t* b = MBlock[1].data();
    if (channel_code == 8) for (int i=0; i<size; i++) b[i] = a[i] - b[i];         // left, and the difference
    if (channel_code == 9) for (int i=0; i<size; i++) a[i] += b[i];               // the difference, and right
    if (channel_code == 10) {                                                     // the middle, and the difference
      for (int i=0; i<size; i++) {
        int64_t both = a[i] * 2 + (b[i] & 1);
        int64_t difference = b[i];
        a[i] = (both + difference) >> 1;
        b[i] = (both - difference) >> 1;
      }
    }
    double scale = 1.0 / (double)((int64_t)1 << (MDepth - 1));
    for (int i=0; i<size; i++) left.push_back((float)((double)a[i] * scale));
    if (channels > 1) for (int i=0; i<size; i++) right.push_back((float)((double)b[i] * scale));
    return true;
  }

  //----------

  // the first samples are written as they are, and the rest is a guess from the ones before, and how wrong it was

  bool readChannel(int64_t* ASamples, int ASize, int ADepth) {
    getBits(1);
    int kind = (int)getBits(6);
    uint32_t shift = getBits(1) ? getZeros() + 1 : 0;                             // low bits that are always 0
    if (MIsBad || (shift >= (uint32_t)ADepth)) return false;
    ADepth -= (int)shift;
    if (kind == 0) {
      int64_t value = getSigned(ADepth);
      for (int i=0; i<ASize; i++) ASamples[i] = value;
    }
    else if (kind == 1) {
      for (int i=0; i<ASize; i++) ASamples[i] = getSigned(ADepth);
    }
    else if (((kind >= 8) && (kind <= 12)) || (kind >= 32)) {
      static const int64_t fixed[5][4] = { { 0,0,0,0 }, { 1,0,0,0 }, { 2,-1,0,0 }, { 3,-3,1,0 }, { 4,-6,4,-1 } };
      int64_t weights[32] = {0};
      int order = (kind >= 32) ? kind - 31 : kind - 8;
      int down = 0;
      if (order > ASize) return false;
      for (int i=0; i<order; i++) ASamples[i] = getSigned(ADepth);
      if (kind >= 32) {
        int bits = (int)getBits(4) + 1;
        down = (int)getSigned(5);
        if ((bits == 16) || (down < 0)) return false;
        for (int i=0; i<order; i++) weights[i] = getSigned(bits);
      }
      else memcpy(weights,fixed[order],sizeof(fixed[order]));
      if (!readErrors(ASamples,ASize,order)) return false;
      int64_t limit = (int64_t)1 << ADepth;                                       // only a broken file goes past it
      for (int i=order; i<ASize; i++) {
        int64_t sum = 0;
        for (int j=0; j<order; j++) sum += weights[j] * ASamples[i - 1 - j];
        ASamples[i] += sum >> down;
        if ((ASamples[i] > limit) || (ASamples[i] < -limit)) return false;
      }
    }
    else return false;
    if (shift > 0) for (int i=0; i<ASize; i++) ASamples[i] *= (int64_t)1 << shift;
    return !MIsBad;
  }

  //----------

  // small numbers use few bits. how many it takes is chosen again for each part of the block

  bool readErrors(int64_t* ASamples, int ASize, int AOrder) {
    int method = (int)getBits(2);
    int parts = 1 << getBits(4);
    if ((method > 1) || (ASize % parts) || (ASize / parts < AOrder)) return false;
    int bits = (method == 0) ? 4 : 5;
    int pos = AOrder;
    for (int part=0; part<parts; part++) {
      int end = (ASize / parts) * (part + 1);
      int low = (int)getBits(bits);
      if (low == (1 << bits) - 1) {
        int plain = (int)getBits(5);
        for (; pos<end; pos++) ASamples[pos] = getSigned(plain);
      }
      else {
        for (; pos<end; pos++) {
          uint64_t value = (uint64_t)getZeros() << low;
          value |= getBits(low);
          ASamples[pos] = (int64_t)(value >> 1) ^ -(int64_t)(value & 1);          // 0, -1, 1, -2, 2 ...
        }
      }
      if (MIsBad) return false;
    }
    return true;
  }

  //----------

  uint32_t getChecksum(size_t ABegin, size_t AEnd) const {
    static const std::vector<uint16_t> table = makeTable();
    uint32_t sum = 0;
    for (size_t i=ABegin; i<AEnd; i++) sum = ((sum << 8) & 0xffff) ^ table[(sum >> 8) ^ MData[i]];
    return sum;
  }

  static std::vector<uint16_t> makeTable() {
    std::vector<uint16_t> table(256);
    for (uint32_t i=0; i<256; i++) {
      uint32_t value = i << 8;
      for (int bit=0; bit<8; bit++) value = (value & 0x8000) ? (value << 1) ^ 0x8005 : value << 1;
      table[i] = (uint16_t)value;
    }
    return table;
  }

};

//----------------------------------------------------------------------
#endif
