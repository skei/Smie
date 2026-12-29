#ifndef smie_engine_included
#define smie_engine_included
//----------------------------------------------------------------------

/*
  plays a program, and changes to a new one without a click.

  - the gui thread leaves the new program in MNext
  - the audio thread picks it up at the start of a block, copies the states of the
    modules that are still there, and fades over from the old one
  - the old one is put in MTrash, and deleted by the gui thread

  the audio thread never waits, allocates or deletes
*/

#include "live/smie_listener.h"
#include "live/smie_program.h"

#define SMIE_ENGINE_FADE_MS   10
#define SMIE_ENGINE_CHUNK     64
#define SMIE_ENGINE_TRASH     16
#define SMIE_ENGINE_LIMIT     4.0f    // +12 dB
#define SMIE_ENGINE_SENT      4096    // notes and controllers that go out from one process(). there is always room for ending all notes
#define SMIE_ENGINE_NOTES     256     // notes from the window that can wait. a power of two

//----------------------------------------------------------------------

class SMIE_Engine {

private:

  SMIE_Listener               MListener                     = {};
  std::atomic<SMIE_Program*>  MNext                         { nullptr };
  std::atomic<SMIE_Program*>  MTrash[SMIE_ENGINE_TRASH]     = {};
  std::atomic<SMIE_Program*>  MSeen                         { nullptr };    // the same as MCurrent, for the window
  std::atomic<uint32_t>       MNumBroken                    { 0 };
  int                         MChosen[16]                   = { 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383, 16383 };
  int                         MRange[16]                    = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
  int                         MZone[2]                      = { -1, -1 };
  std::atomic<float>          MPeak                         { 0.0f };
  std::atomic<float>          MTail                         { 0.0f };
  float                       MSampleRate                   = 48000.0f;

  // notes from the window

  SMIE_NoteEvent              MNotes[SMIE_ENGINE_NOTES]     = {};
  std::atomic<uint32_t>       MNotesWritten                 { 0 };
  std::atomic<uint32_t>       MNotesRead                    { 0 };
  std::atomic<int>            MNumPlaying                   { 0 };
  std::atomic<uint32_t>       MNumNotes                     { 0 };
  std::atomic<uint32_t>       MKeys[4]                      = {};     // which keys are down, from everywhere

  // audio thread

  SMIE_Program*               MCurrent                      = nullptr;
  SMIE_Program*               MOld                          = nullptr;
  int                         MFadeLength                   = 480;
  int                         MFadeLeft                     = 0;
  float                       MTempo                        = 120.0f;   // of the song in the host
  double                      MBeat                         = 0.0;
  bool                        MIsPlaying                    = false;
  SMIE_MidiMessage            MSent[SMIE_ENGINE_SENT]       = {};       // what goes out
  int                         MNumSent                      = 0;
  bool                        MIsOn[16][128]                = {};       // the notes we have started somewhere else
  bool                        MWantEnd                      = false;    // the ones the new program doesn't know about
  float                       MNobody[SMIE_MAX_OUTPUTS * 2][SMIE_ENGINE_CHUNK] = {};     // outputs the host doesn't have

public:

  ~SMIE_Engine() {
    delete MNext.load();
    delete MCurrent;
    delete MOld;
    collect();
  }

//------------------------------
public: // gui or main thread, one at a time
//------------------------------

  float getSampleRate() const { return MSampleRate; }

  //----------

  // takes over the program

  void play(SMIE_Program* AProgram) {
    collect();
    delete MNext.exchange(AProgram);    // the one that was there was never heard
  }

  //----------

  // deletes what the audio thread is finished with

  void collect() {
    for (std::atomic<SMIE_Program*>& slot : MTrash) delete slot.exchange(nullptr);
    MListener.collect();
  }

  //----------

  // a sound file that is only heard, and isn't a part of the graph. nullptr = stop

  void listen(SMIE_SoundPtr ASound) {
    if (ASound) MListener.play(ASound);
    else MListener.stop();
  }

  //----------

  // only when process() isn't running

  void activate(float ASampleRate) {
    MSampleRate = ASampleRate;
    MFadeLength = (int)(ASampleRate * 0.001f * SMIE_ENGINE_FADE_MS) + 1;
    MFadeLeft = 0;
    delete MOld;
    MOld = nullptr;
    SMIE_Program* next = MNext.exchange(nullptr);
    if (next) {
      delete MCurrent;
      MCurrent = next;
      MSeen = next;
    }
    if (MCurrent) MCurrent->init(ASampleRate);
    memset(MIsOn,0,sizeof(MIsOn));
    MWantEnd = false;
    MNumSent = 0;
  }

  //----------

  // how many times the sound had to be stopped, because of infinite or invalid numbers

  uint32_t getNumBroken() const { return MNumBroken.load(); }

  // notes that are heard now, also the ones that are ending

  int getNumPlaying() const { return MNumPlaying.load(); }

  // changes when something has happened to the notes

  uint32_t getNumNotes() const { return MNumNotes.load(); }

  bool isKeyDown(int AKey) const { return (MKeys[(AKey >> 5) & 3].load() >> (AKey & 31)) & 1; }

  //----------

  // from the window. returns false if there are too many waiting

  bool sendNote(const SMIE_NoteEvent& AEvent) {
    uint32_t written = MNotesWritten.load(std::memory_order_relaxed);
    if (written - MNotesRead.load(std::memory_order_acquire) >= SMIE_ENGINE_NOTES) return false;
    MNotes[written % SMIE_ENGINE_NOTES] = AEvent;
    MNotesWritten.store(written + 1,std::memory_order_release);
    return true;
  }

  // what a module draws. the newest program, even if the sound isn't running.
  // it can't be deleted meanwhile, because only the thread that calls this does that

  bool draw(const std::string& ANode, const SMIE_Canvas* ACanvas, float AWidth, float AHeight) const {
    SMIE_Program* program = MNext.load();
    if (!program) program = MSeen.load();
    return program && program->draw(ANode,ACanvas,AWidth,AHeight);
  }

  std::string getPicture(int AWhich) const {
    SMIE_Program* program = MNext.load();
    if (!program) program = MSeen.load();
    return program ? program->getPicture(AWhich) : "";
  }

  bool mouse(const std::string& ANode, SMIE_Mouse* AMouse, float AWidth, float AHeight) const {
    SMIE_Program* program = MNext.load();
    if (!program) program = MSeen.load();
    return program && program->mouse(ANode,AMouse,AWidth,AHeight);
  }

  // the loudest since last time

  float getPeak() { return MPeak.exchange(0.0f); }

  // seconds, from any thread. 1e9 is forever

  float getTail() { return MTail.load(std::memory_order_relaxed); }

//------------------------------
public: // audio thread
//------------------------------

  // the host has stopped, or jumped somewhere else

  void reset() {
    if (MCurrent) MCurrent->reset();
    if (MOld) MOld->reset();
    for (std::atomic<uint32_t>& keys : MKeys) keys = 0;
  }

  //----------

  // where the song is, in quarter notes, before process(). it goes on by itself, also when nobody calls this.
  // when the song stands still, only the tempo is used, so things that follow it don't stop

  void setSong(float ATempo, double ABeat, bool AIsPlaying) {
    if ((ATempo > 1.0f) && (ATempo < 2000.0f)) MTempo = ATempo;
    if (AIsPlaying) MBeat = ABeat;
    MIsPlaying = AIsPlaying;
  }

  //----------

  // call this between two calls to process(), where the note is

  void note(const SMIE_NoteEvent& AEvent) {
    if (!MOld) startNext();
    if (AEvent.type == SMIE_NoteEvent::MIDI) rememberZones(AEvent.channel,AEvent.key,AEvent.what);
    if (MCurrent) MCurrent->note(AEvent);
    if (MOld) MOld->note(AEvent);
    MNumNotes += 1;
    int key = AEvent.key;
    bool on = (AEvent.type == SMIE_NoteEvent::ON);
    bool off = (AEvent.type == SMIE_NoteEvent::OFF);
    if (AEvent.type == SMIE_NoteEvent::MIDI) {
      int status = AEvent.channel & 0xf0;
      on = (status == 0x90) && (AEvent.what > 0);
      off = (status == 0x80) || ((status == 0x90) && !on);
      if ((status == 0xb0) && ((AEvent.key == 120) || (AEvent.key == 123))) { off = true; key = -1; }
    }
    if (on && (key >= 0) && (key < 128)) MKeys[key >> 5] |= 1u << (key & 31);
    if (off) for (int i=0; i<128; i++) if ((key < 0) || (i == key)) MKeys[i >> 5] &= ~(1u << (i & 31));
  }

  //----------

  // after process(). returns false when there are no more

  bool getEnded(SMIE_NoteEvent* AEvent) {
    return MCurrent && MCurrent->getEnded(AEvent);
  }

  // the notes and controllers that go out, after process()

  int getNumSent() const { return MNumSent; }
  const SMIE_MidiMessage& getSent(int AIndex) const { return MSent[AIndex]; }

  //----------

  // inputs: left, right, and the side input, left and right. inputs and outputs may be the same buffers.
  // outputs: left and right for each of them. nullptr if the host doesn't have it

  void process(const float* const* AInputs, float* const* AOutputs, int AFrames, const float* AKnobs, int ANumOutputs=1) {
    float peak = 0.0f;
    if (!MOld) startNext();
    readNotes();
    MNumSent = 0;
    if (MWantEnd) endSent();
    int channels = 2;                                             // the others are silent, and that is quick
    if (MCurrent) channels = MCurrent->getNumOutputs() * 2;
    if (MOld) channels = std::max(channels,MOld->getNumOutputs() * 2);
    for (int offset=0; offset<AFrames; ) {
      int length = AFrames - offset;
      if (length > SMIE_ENGINE_CHUNK) length = SMIE_ENGINE_CHUNK;
      const float* inputs[4] = { AInputs[0] + offset, AInputs[1] + offset, AInputs[2] + offset, AInputs[3] + offset };
      float* outputs[SMIE_MAX_OUTPUTS * 2];
      for (int i=0; i<SMIE_MAX_OUTPUTS*2; i++) outputs[i] = ((i < ANumOutputs * 2) && AOutputs[i]) ? AOutputs[i] + offset : MNobody[i];
      if (MCurrent) MCurrent->setSong(MTempo,MBeat,MIsPlaying);
      if (MOld) MOld->setSong(MTempo,MBeat,MIsPlaying);
      processChunk(inputs,outputs,channels,length,AKnobs);
      MListener.process(outputs[0],outputs[1],length,MSampleRate);
      readSent(offset,AFrames);
      MBeat += length * MTempo / (60.0 * MSampleRate);
      silence(outputs,channels,SMIE_MAX_OUTPUTS * 2,length);
      for (int channel=0; channel<channels; channel++) {
        for (int i=0; i<length; i++) peak = fmaxf(peak,fabsf(outputs[channel][i]));
      }
      offset += length;
    }
    if (peak > MPeak.load(std::memory_order_relaxed)) MPeak.store(peak,std::memory_order_relaxed);
    if (MOld && (MFadeLeft == 0)) throwAwayOld();
    MTail.store(MListener.isPlaying() ? 1e9f : MCurrent ? MCurrent->getTail() : 0.0f,std::memory_order_relaxed);
    MNumPlaying.store(MCurrent ? MCurrent->getNumPlaying() : 0,std::memory_order_relaxed);
  }

//------------------------------
private:
//------------------------------

  void readNotes() {
    uint32_t read = MNotesRead.load(std::memory_order_relaxed);
    uint32_t written = MNotesWritten.load(std::memory_order_acquire);
    for (; read != written; read++) note(MNotes[read % SMIE_ENGINE_NOTES]);
    MNotesRead.store(read,std::memory_order_release);
  }

  //----------

  // only from the newest program

  void readSent(int AOffset, int AFrames) {
    SMIE_MidiMessage message;
    while (MOld && MOld->getSent(&message)) {}
    while (MCurrent && MCurrent->getSent(&message)) {
      message.time = std::min(message.time + AOffset,AFrames - 1);
      int type = message.status & 0xf0;
      bool is_note = (type == 0x90) || (type == 0x80);
      bool is_on = (type == 0x90) && (message.data2 > 0);
      if (is_note) {
        bool& on = MIsOn[message.status & 15][message.data1 & 127];
        if (!is_on && !on) continue;
        if (is_on && (MNumSent >= SMIE_ENGINE_SENT / 4)) continue;
        on = is_on;
      }
      else if ((message.status >= 256) && !MIsOn[message.status & 15][message.data1 & 127]) continue;
      else if (MNumSent >= SMIE_ENGINE_SENT / 4) continue;
      if (MNumSent < SMIE_ENGINE_SENT) MSent[MNumSent++] = message;
    }
  }

  // ends all notes we have started

  void endSent() {
    MWantEnd = false;
    for (int channel=0; channel<16; channel++) {
      for (int key=0; key<128; key++) {
        if (MIsOn[channel][key] && (MNumSent < SMIE_ENGINE_SENT)) MSent[MNumSent++] = { 0, 0x80 + channel, key, 64 };
        MIsOn[channel][key] = false;
      }
    }
  }

  //----------

  // how far the bend goes, and which channels are for the fingers (mpe), is only told once. so a new graph must hear it too

  void rememberZones(int AStatus, int AController, int AValue) {
    if ((AStatus & 0xf0) != 0xb0) return;
    int channel = AStatus & 15;
    if ((AController == 98) || (AController == 99)) MChosen[channel] = 16383;
    if (AController == 101) MChosen[channel] = (MChosen[channel] & 127) | (AValue << 7);
    if (AController == 100) MChosen[channel] = (MChosen[channel] & ~127) | AValue;
    if (AController != 6) return;
    if (MChosen[channel] == 0) MRange[channel] = AValue;
    if ((MChosen[channel] == 6) && ((channel == 0) || (channel == 15))) {
      MZone[channel / 15] = AValue;
      for (int& range : MRange) range = -1;                       // it begins again with the usual ones
    }
  }

  void sendZones(SMIE_Program* AProgram) {
    auto send = [AProgram](int AChannel, int AWhat, int AValue) {
      SMIE_NoteEvent event;
      event.type = SMIE_NoteEvent::MIDI;
      event.channel = 0xb0 | AChannel;
      const int list[3][2] = { { 101, 0 }, { 100, AWhat }, { 6, AValue } };
      for (const auto& item : list) { event.key = item[0]; event.what = item[1]; AProgram->note(event); }
    };
    for (int i=0; i<2; i++) if (MZone[i] >= 0) send(i * 15,6,MZone[i]);
    for (int i=0; i<16; i++) if (MRange[i] >= 0) send(i,0,MRange[i]);
  }

  //----------

  void startNext() {
    SMIE_Program* next = MNext.exchange(nullptr);
    if (!next) return;
    if (MCurrent) next->copyStates(MCurrent);
    sendZones(next);
    if (MCurrent && !next->hasSameSends(MCurrent)) MWantEnd = true;
    MOld = MCurrent;
    MCurrent = next;
    MSeen = next;                       // before the old one is thrown away
    MFadeLeft = MFadeLength;
  }

  //----------

  // if all slots are full we keep it, and try again in the next block

  void throwAwayOld() {
    for (std::atomic<SMIE_Program*>& slot : MTrash) {
      SMIE_Program* expected = nullptr;
      if (slot.compare_exchange_strong(expected,MOld)) {
        MOld = nullptr;
        return;
      }
    }
  }

  //----------

  // AChannels: how many of the outputs that have sound

  void processChunk(const float* const* AInputs, float* const* AOutputs, int AChannels, int ALength, const float* AKnobs) {
    if (!MCurrent) {
      silence(AOutputs,0,AChannels,ALength);
      return;
    }
    if (MFadeLeft == 0) {
      run(MCurrent,AInputs,AOutputs,AChannels,ALength,AKnobs);
      return;
    }
    float old[SMIE_MAX_OUTPUTS * 2][SMIE_ENGINE_CHUNK];
    float* olds[SMIE_MAX_OUTPUTS * 2];
    for (int channel=0; channel<SMIE_MAX_OUTPUTS*2; channel++) olds[channel] = old[channel];
    if (MOld) run(MOld,AInputs,olds,AChannels,ALength,AKnobs);
    else silence(olds,0,AChannels,ALength);
    run(MCurrent,AInputs,AOutputs,AChannels,ALength,AKnobs);
    for (int i=0; i<ALength; i++) {
      float amount = (float)MFadeLeft / (float)MFadeLength;
      for (int channel=0; channel<AChannels; channel++) AOutputs[channel][i] += amount * (old[channel][i] - AOutputs[channel][i]);
      if (MFadeLeft > 0) MFadeLeft -= 1;
    }
  }

  //----------

  static void silence(float* const* AOutputs, int AFrom, int ATo, int ALength) {
    for (int channel=AFrom; channel<ATo; channel++) memset(AOutputs[channel],0,ALength * sizeof(float));
  }

  //----------

  // a module being edited can easily do something wrong. protect the ears, and the speakers

  void run(SMIE_Program* AProgram, const float* const* AInputs, float* const* AOutputs, int AChannels, int ALength, const float* AKnobs) {
    int channels = AProgram->getNumOutputs() * 2;
    AProgram->process(AInputs,AOutputs,ALength,AKnobs);
    silence(AOutputs,channels,AChannels,ALength);
    bool is_broken = false;
    for (int channel=0; channel<channels; channel++) {
      float* output = AOutputs[channel];
      for (int i=0; i<ALength; i++) {
        if (!(fabsf(output[i]) < 1e18f)) is_broken = true;            // not a number, or an echo that has grown for a long time
        else if (output[i] >  SMIE_ENGINE_LIMIT) output[i] =  SMIE_ENGINE_LIMIT;
        else if (output[i] < -SMIE_ENGINE_LIMIT) output[i] = -SMIE_ENGINE_LIMIT;
      }
    }
    if (!is_broken) return;
    MNumBroken += 1;
    AProgram->reset();
    silence(AOutputs,0,channels,ALength);
  }

};

//----------------------------------------------------------------------
#endif
