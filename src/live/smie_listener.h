#ifndef smie_listener_included
#define smie_listener_included
//----------------------------------------------------------------------

/*
  plays a sound file beside the graph, so you can hear what it is before you choose it.

  the window leaves a new sound in MNext, and the audio thread fades the old one out, and puts it in MTrash.
  the audio thread never waits, allocates or deletes
*/

#include <atomic>
#include <cmath>
#include "core/smie_sound_file.h"

//----------------------------------------------------------------------

class SMIE_Listener {

private:

  struct Clip {
    SMIE_SoundPtr sound;            // none = only stop the one before
  };

  std::atomic<Clip*>  MNext       { nullptr };
  std::atomic<Clip*>  MTrash      { nullptr };
  std::atomic<bool>   MIsPlaying  { false };
  bool                MIsStarted  = false;    // window: something was sent, and not stopped

  // audio thread

  Clip*               MClip       = nullptr;
  double              MPos        = 0.0;
  float               MGain       = 1.0f;

public:

  ~SMIE_Listener() {
    delete MNext.load();
    delete MTrash.load();
    delete MClip;
  }

//------------------------------
public: // the window
//------------------------------

  void play(SMIE_SoundPtr ASound) {
    collect();
    MIsStarted = (ASound != nullptr);
    delete MNext.exchange(new Clip{ ASound });
  }

  void stop() { if (MIsStarted) play(nullptr); }

  void collect() { delete MTrash.exchange(nullptr); }

//------------------------------
public: // audio thread
//------------------------------

  bool isPlaying() const { return MIsPlaying.load(std::memory_order_relaxed); }

  // adds it to what is there

  void process(float* ALeft, float* ARight, int AFrames, float ASampleRate) {
    bool is_ending = (MNext.load(std::memory_order_relaxed) != nullptr);
    if (is_ending && (!MClip || (MGain <= 0.0f))) {
      if (!throwAway()) return;                                     // the window is slow. try again next time
      MClip = MNext.exchange(nullptr);
      MPos = 0.0;
      MGain = 1.0f;
      is_ending = false;
    }
    const SMIE_Sound* sound = MClip ? MClip->sound.get() : nullptr;
    size_t length = sound ? sound->left.size() : 0;
    if (MPos >= (double)length) {
      MIsPlaying.store(false,std::memory_order_relaxed);
      MGain = 0.0f;
      return;
    }
    MIsPlaying.store(true,std::memory_order_relaxed);
    const float* left = sound->left.data();
    const float* right = sound->right.empty() ? left : sound->right.data();
    const double step = sound->rate / ASampleRate;
    const float fade = 1.0f / (0.005f * ASampleRate);
    for (int i=0; (i<AFrames) && (MPos < (double)length); i++) {
      size_t pos = (size_t)MPos;
      size_t next = (pos + 1 < length) ? pos + 1 : pos;
      float part = (float)(MPos - (double)pos);
      ALeft[i]  += MGain * limit(left[pos] + part * (left[next] - left[pos]));
      ARight[i] += MGain * limit(right[pos] + part * (right[next] - right[pos]));
      MPos += step;
      if (is_ending) MGain = fmaxf(MGain - fade,0.0f);
    }
  }

//------------------------------
private:
//------------------------------

  bool throwAway() {
    if (!MClip) return true;
    Clip* expected = nullptr;
    if (!MTrash.compare_exchange_strong(expected,MClip)) return false;
    MClip = nullptr;
    return true;
  }

  static float limit(float AValue) { return fminf(fmaxf(AValue,-1.0f),1.0f); }

};

//----------------------------------------------------------------------
#endif
