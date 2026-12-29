#ifndef smie_own_host_included
#define smie_own_host_included
//----------------------------------------------------------------------

/*
  what a daw decides, when smie is a program of its own and there is no daw: the tempo, if the song plays, and
  what the sound is connected to. in a plugin there is none of these.
  for the song, the window sets what it wants, and the thread with the sound does it
*/

#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "core/smie_hardware_knobs.h"
#include "core/smie_knob_screen.h"

//----------------------------------------------------------------------

struct SMIE_OwnHost {

  enum Want { NOTHING, PLAY, STOP };

  static constexpr float MIN_TEMPO = 10.0f;
  static constexpr float MAX_TEMPO = 999.0f;

  std::atomic<float>  tempo       { 120.0f };     // ours
  std::atomic<float>  jack_tempo  { 0.0f };       // from another program, through jack. 0 = there is none
  std::atomic<bool>   is_playing  { false };
  std::atomic<bool>   follow_jack { false };      // play and stop together with the others in jack
  std::atomic<int>    want        { NOTHING };
  double              beat        = 0.0;          // in quarter notes. only for the thread with the sound

  SMIE_HardwareKnobs  knobs;                      // on the keyboards
  SMIE_ScreenText     screen;                     // what is on them now, for a keyboard with a screen
  std::atomic<bool>   is_known_changed { true };  // keyboards has been read again
  std::vector<SMIE_Strings> ports = {};           // the names of what each midi port is connected to
  SMIE_Keyboards      keyboards = {};             // from keyboards.cfg. lock the document, for this one and the one above

  // the same names as in [sound] in the settings

  std::map<std::string,std::string> options = {};           // from the command line, instead of the settings
  std::map<std::string,std::string> sound   = {};           // what is used now

  // what can be connected to "out", "in" and the others. nullptr without jack

  std::function<std::vector<std::string>(const std::string& AKind)> getPlaces = nullptr;
  std::function<void(const std::string& AKind, const std::string& APlace)> connect = nullptr;

  float getTempo() const {
    float other = jack_tempo;
    return (follow_jack && (other > 0.0f)) ? other : (float)tempo;
  }

};

//----------------------------------------------------------------------
#endif
