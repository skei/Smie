#ifndef smie_mpe_included
#define smie_mpe_included
//----------------------------------------------------------------------

/*
  keyboards where each finger has its own channel (mpe), like push 3, seaboard and linnstrument. the bend goes much further on
  them, 48 semitones and not 2, so smie must know. some of them say so when they are connected, but then smie may not have been
  started yet. so this listens to what they play:

    - bend and slide on a channel above the first, right before the note, as the rules for mpe say, or
    - two keys down at the same time, on two channels above the first

  then smie tells the plugin, in the same way as the keyboard would have done
*/

#include <cstdint>

//----------------------------------------------------------------------

class SMIE_MpeListener {

private:

  bool  MIsKnown        = false;        // nothing more to find out
  int   MNumDown[16]    = {0};
  bool  MHasBend[16]    = {0};          // since the last note there
  bool  MHasSlide[16]   = {0};

public:

  void stop() { MIsKnown = true; }

  // true once, right before the first note that shows it

  bool isFound(const uint8_t* AData) {
    if (MIsKnown) return false;
    int channel = AData[0] & 15;
    int type = AData[0] & 0xf0;
    if ((type == 0xb0) && (AData[1] == 100) && (AData[2] == 6)) { MIsKnown = true; return false; }       // it says it itself
    if (type == 0xe0) MHasBend[channel] = true;
    if ((type == 0xb0) && (AData[1] == 74)) MHasSlide[channel] = true;
    bool is_on = (type == 0x90) && (AData[2] > 0);
    if ((type == 0x80) || ((type == 0x90) && !is_on)) { if (MNumDown[channel] > 0) MNumDown[channel] -= 1; }
    if (!is_on) return false;
    bool is_found = (channel > 0) && MHasBend[channel] && MHasSlide[channel];
    for (int i=1; i<16; i++) if ((channel > 0) && (i != channel) && (MNumDown[i] > 0)) is_found = true;
    MNumDown[channel] += 1;
    MHasBend[channel] = MHasSlide[channel] = false;
    MIsKnown = is_found;
    return is_found;
  }

};

//----------------------------------------------------------------------
#endif
