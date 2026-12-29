#ifndef smie_jack_included
#define smie_jack_included
//----------------------------------------------------------------------

/*
  sound in and out through jack, or pipewire, which can pretend to be jack.

  the library is loaded when the program runs, so nothing extra is needed to build smie,
  and it also starts on machines without jack.

  what each kind of port is connected to is a text:
    auto            the first two speakers, or all midi keyboards
    none            nothing, so the user or a session manager does it
    a name          one port, or all ports with this in their names. "Scarlett" can be enough
    name, name      several of them
  if it isn't there, it is connected when it comes.

  each keyboard gets a port of its own: midi_in, midi_in2 and so on. they are made when they are needed. that way we know
  which keyboard something comes from
*/

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <atomic>
#include <dlfcn.h>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "core/smie_keyboards.h"

//----------------------------------------------------------------------

struct SMIE_MidiEvent {
  uint32_t  time;         // in samples, from the start of the block
  uint8_t   data[3];
  uint8_t   port;         // which keyboard it came from, see getKeyboards()
};

#define SMIE_MAX_MIDI 512
#define SMIE_JACK_KEYBOARDS 8
#define SMIE_JACK_CONTROLS  4

struct SMIE_MidiOut {
  SMIE_MidiEvent  list[SMIE_MAX_MIDI];
  uint32_t        count = 0;
};

typedef void (*SMIE_AudioCallback)(void* AUser, const float* const* AInputs, float* const* AOutputs, uint32_t AFrames, const SMIE_MidiEvent* AEvents, uint32_t ANumEvents, SMIE_MidiOut* AOut);

#define SMIE_JACK_OUTPUTS 8     // in stereo
#define SMIE_JACK_PORTS (4 + SMIE_JACK_OUTPUTS * 2)

//----------------------------------------------------------------------

class SMIE_Jack {

private:

  // from jack.h

  typedef struct _jack_client jack_client_t;
  typedef struct _jack_port jack_port_t;
  typedef int (*ProcessFunc)(uint32_t frames, void* arg);
  typedef void (*PortFunc)(uint32_t port, int is_new, void* arg);
  typedef void (*ConnectFunc)(uint32_t from, uint32_t to, int is_on, void* arg);
  typedef void (*ShutdownFunc)(void* arg);

  struct Position {                   // the first part of jack_position_t
    uint64_t  unique, usecs;
    uint32_t  frame_rate, frame;
    uint32_t  valid;
    int32_t   bar, beat, tick;        // from 1, 1 and 0
    double    bar_start_tick;
    float     beats_per_bar, beat_type;
    double    ticks_per_beat, beats_per_minute;
    double    frame_time, next_time;
    uint32_t  bbt_offset;
    uint8_t   rest[256];              // more than there is in any version
  };

  enum { HAS_BBT = 0x10, HAS_BBT_OFFSET = 0x40, IS_ROLLING = 1 };

  struct MidiEvent {
    uint32_t  time;
    size_t    size;
    uint8_t*  data;
  };

  enum { NO_START_SERVER = 1, IS_INPUT = 1, IS_OUTPUT = 2, IS_PHYSICAL = 4 };

  jack_client_t*  (*client_open)(const char* name, int options, int* status, ...) = nullptr;
  int             (*client_close)(jack_client_t*) = nullptr;
  int             (*activate)(jack_client_t*) = nullptr;
  uint32_t        (*get_sample_rate)(jack_client_t*) = nullptr;
  uint32_t        (*get_buffer_size)(jack_client_t*) = nullptr;
  int             (*set_process_callback)(jack_client_t*, ProcessFunc, void*) = nullptr;
  jack_port_t*    (*port_register)(jack_client_t*, const char* name, const char* type, unsigned long flags, unsigned long size) = nullptr;
  void*           (*port_get_buffer)(jack_port_t*, uint32_t frames) = nullptr;
  const char*     (*port_name)(const jack_port_t*) = nullptr;
  const char**    (*get_ports)(jack_client_t*, const char* name, const char* type, unsigned long flags) = nullptr;
  int             (*connect_ports)(jack_client_t*, const char* from, const char* to) = nullptr;
  void            (*free_memory)(void*) = nullptr;
  uint32_t        (*midi_get_event_count)(void* buffer) = nullptr;
  int             (*midi_event_get)(MidiEvent* event, void* buffer, uint32_t index) = nullptr;

  void            (*midi_clear_buffer)(void* buffer) = nullptr;
  int             (*midi_event_write)(void* buffer, uint32_t time, const uint8_t* data, size_t size) = nullptr;

  // these can be missing

  int             (*port_disconnect)(jack_client_t*, jack_port_t*) = nullptr;
  int             (*port_is_mine)(const jack_client_t*, const jack_port_t*) = nullptr;
  jack_port_t*    (*port_by_name)(jack_client_t*, const char* name) = nullptr;
  int             (*port_get_aliases)(const jack_port_t*, char* const aliases[2]) = nullptr;
  int             (*port_name_size)() = nullptr;
  int             (*set_port_callback)(jack_client_t*, PortFunc, void*) = nullptr;
  int             (*set_connect_callback)(jack_client_t*, ConnectFunc, void*) = nullptr;
  const char**    (*port_get_connections)(const jack_client_t*, const jack_port_t*) = nullptr;
  void            (*on_shutdown)(jack_client_t*, ShutdownFunc, void*) = nullptr;
  int             (*transport_query)(const jack_client_t*, Position*) = nullptr;
  void            (*transport_start)(jack_client_t*) = nullptr;
  void            (*transport_stop)(jack_client_t*) = nullptr;

  // a port with messages to a keyboard, like: send me your knobs. the window writes, and the thread with the sound sends

  struct Control {
    std::atomic<jack_port_t*> port    { nullptr };
    uint8_t                   list[256][64];        // goes round
    uint8_t                   sizes[256];
    std::atomic<uint32_t>     written { 0 };
    std::atomic<uint32_t>     sent    { 0 };
  };

  void*               MLib        = nullptr;
  jack_client_t*      MClient     = nullptr;
  jack_port_t*        MPorts[SMIE_JACK_PORTS] = {0};   // in, in, side, side, and then the outputs
  jack_port_t*        MMidiPorts[SMIE_JACK_KEYBOARDS] = {0};
  std::atomic<int>    MNumMidiPorts { 0 };
  jack_port_t*        MMidiOutPort = nullptr;
  SMIE_MidiOut        MOut;
  Control             MControls[SMIE_JACK_CONTROLS];
  SMIE_MidiEvent      MEvents[SMIE_MAX_MIDI];
  SMIE_AudioCallback  MCallback   = nullptr;
  void*               MUser       = nullptr;
  std::atomic<bool>   MPortsChanged { false };
  std::atomic<bool>   MConnectionsChanged { true };
  std::atomic<bool>   MHasStopped { false };
  std::mutex          MMutex;                                 // for the two below. the window may have a thread of its own
  std::map<std::string,std::string> MWanted = {{ "out", "auto" }, { "in", "none" }, { "side_in", "none" }, { "midi_in", "auto" }, { "midi_out", "none" }};
  std::set<std::pair<std::string,std::string>> MDone = {};    // what we have connected, from and to. only once, so the user can take it away

  struct Kind {
    const char* name;
    int         first;        // of our ports. MIDI: not in the list
    int         count;
    bool        is_input;     // of ours
    bool        is_midi;
  };

  static const Kind* findKind(const std::string& AName) {
    static const Kind kinds[] = {
      { "out",      4, SMIE_JACK_OUTPUTS * 2, false, false },
      { "in",       0, 2, true,  false },
      { "side_in",  2, 2, true,  false },
      { "midi_in",  0, 1, true,  true  },
      { "midi_out", 0, 1, false, true  }
    };
    for (const Kind& kind : kinds) if (AName == kind.name) return &kind;
    return nullptr;
  }

public:

  ~SMIE_Jack() { close(); }

  //----------

  // returns false if there is no jack, or it isn't running

  bool open(const char* AName) {
    const char* files[] = {
      "libjack.so.0",
      "/usr/lib/x86_64-linux-gnu/pipewire-0.3/jack/libjack.so.0",     // when pipewire doesn't replace jack for all programs
      "/usr/lib64/pipewire-0.3/jack/libjack.so.0",
      "/usr/lib/pipewire-0.3/jack/libjack.so.0"
    };
    for (const char* file : files) {
      MLib = dlopen(file,RTLD_NOW | RTLD_LOCAL);
      if (!MLib) continue;
      int status = 0;
      if (loadFunctions()) MClient = client_open(AName,NO_START_SERVER,&status);
      if (MClient) return true;
      dlclose(MLib);
      MLib = nullptr;
    }
    return false;
  }

  //----------

  uint32_t getSampleRate() { return get_sample_rate(MClient); }
  uint32_t getBufferSize() { return get_buffer_size(MClient); }

  //----------

  // the first output is connected to the speakers. the inputs are not connected to anything if nobody asks for it,
  // because a microphone and speakers could begin to howl

  bool start(SMIE_AudioCallback ACallback, void* AUser) {
    MCallback = ACallback;
    MUser = AUser;
    const char* names[6] = { "in_left", "in_right", "side_left", "side_right", "out_left", "out_right" };
    for (int i=0; i<SMIE_JACK_PORTS; i++) {
      std::string name = (i < 6) ? names[i] : "out" + std::to_string(i / 2 - 1) + ((i % 2) ? "_right" : "_left");
      MPorts[i] = port_register(MClient,name.c_str(),AUDIO,(i < 4) ? IS_INPUT : IS_OUTPUT,0);
      if (!MPorts[i]) return false;
    }
    MMidiOutPort = port_register(MClient,"midi_out",MIDI,IS_OUTPUT,0);
    if (!addMidiPort() || !MMidiOutPort) return false;
    set_process_callback(MClient,process,this);
    if (set_port_callback) set_port_callback(MClient,[](uint32_t, int, void* arg) { ((SMIE_Jack*)arg)->MPortsChanged = true; },this);
    if (set_connect_callback) set_connect_callback(MClient,[](uint32_t, uint32_t, int, void* arg) { ((SMIE_Jack*)arg)->MConnectionsChanged = true; },this);
    if (on_shutdown) on_shutdown(MClient,[](void* arg) { ((SMIE_Jack*)arg)->MHasStopped = true; },this);
    if (activate(MClient) != 0) return false;
    connectAll();
    return true;
  }

  //----------

  // the server is gone. true only once

  bool hasStopped() { return MHasStopped.exchange(false); }

  // are there new ports, or have some gone away?

  bool havePortsChanged() { return MPortsChanged.exchange(false); }

  // has something been connected, or the opposite? also by somebody else

  bool haveConnectionsChanged() { return MConnectionsChanged.exchange(false); }

//------------------------------
public: // connections. not in the thread with the sound
//------------------------------

  // before start(). see the top of the file

  void want(const std::string& AKind, const std::string& AText) {
    std::lock_guard<std::mutex> lock(MMutex);
    MWanted[AKind] = AText;
  }

  // the same, when it runs. what was connected there is taken away

  void change(const std::string& AKind, const std::string& AText) {
    const Kind* kind = findKind(AKind);
    if (!kind || !MClient) return;
    std::lock_guard<std::mutex> lock(MMutex);
    MWanted[AKind] = AText;
    for (int i=0; i<getCount(*kind); i++) {
      jack_port_t* port = getPort(*kind,i);
      std::string name = port_name(port);
      if (port_disconnect) port_disconnect(MClient,port);
      for (auto it = MDone.begin(); it != MDone.end(); ) {
        if ((kind->is_input ? it->second : it->first) == name) it = MDone.erase(it);
        else ++it;
      }
    }
    connect(*kind,AText,nullptr);
  }

  // call it again when ports have changed. returns the names that weren't found

  std::vector<std::string> connectAll() {
    std::lock_guard<std::mutex> lock(MMutex);
    std::vector<std::string> missing;
    std::set<std::string> all;
    for (const char* type : { AUDIO, MIDI }) for (const std::string& name : listPorts(type,0)) all.insert(name);
    for (auto it = MDone.begin(); it != MDone.end(); ) {      // something that was unplugged may come back
      if (!all.count(it->first) || !all.count(it->second)) it = MDone.erase(it);
      else ++it;
    }
    for (const auto& wanted : MWanted) connect(*findKind(wanted.first),wanted.second,&missing);
    return missing;
  }

  // what each of our midi ports is connected to, with all the names it has

  std::vector<std::vector<std::string>> getKeyboards() {
    std::vector<std::vector<std::string>> result(MNumMidiPorts);
    for (size_t i=0; port_get_connections && (i < result.size()); i++) {
      const char** names = port_get_connections(MClient,MMidiPorts[i]);
      for (int j=0; names && names[j]; j++) for (const std::string& name : getNames(names[j])) result[i].push_back(name);
      if (names) free_memory(names);
    }
    return result;
  }

  // all midi ports of the others, that we can get something from (AIsInput) or send to. the first name is the real one

  std::vector<std::vector<std::string>> listMidiPorts(bool AIsInput) {
    std::vector<std::vector<std::string>> result;
    for (const std::string& port : listPorts(MIDI,AIsInput ? IS_OUTPUT : IS_INPUT)) if (!isMine(port)) result.push_back(getNames(port));
    return result;
  }

  // one more keyboard port to midi_in, if it isn't connected already, or was taken away by the user

  void listenTo(const std::string& APort) {
    std::lock_guard<std::mutex> lock(MMutex);
    for (const auto& done : MDone) if (done.first == APort) return;
    connectPort(*findKind("midi_in"),findMidiPort(APort),APort);
  }

  // a port of ours that only sends messages to a keyboard. it isn't connected to anything else

  bool connectControl(int AIndex, const std::string& APort) {
    Control* control = &MControls[AIndex];
    if (!control->port) control->port = port_register(MClient,(AIndex == 0) ? "control" : ("control" + std::to_string(AIndex + 1)).c_str(),MIDI,IS_OUTPUT,0);
    if (!control->port) return false;
    if (port_disconnect) port_disconnect(MClient,control->port);
    return connect_ports(MClient,port_name(control->port),APort.c_str()) == 0;
  }

  void sendControl(int AIndex, const SMIE_MidiMessages& AMessages) {
    for (const auto& message : AMessages) sendControl(AIndex,message.data(),message.size());
  }

  // returns false if there is no room now

  bool sendControl(int AIndex, const uint8_t* AData, size_t ASize) {
    Control* control = &MControls[AIndex];
    if ((control->written - control->sent >= 256) || (ASize > 64)) return false;
    uint32_t place = control->written % 256;
    memcpy(control->list[place],AData,ASize);
    control->sizes[place] = (uint8_t)ASize;
    control->written++;
    return true;
  }

  bool hasSentControls() const {
    for (const Control& control : MControls) if (control.written != control.sent) return false;
    return true;
  }

  // what this kind can be connected to, sound cards and keyboards first.
  // for sound the names are without the ports, like "Built-in Audio Analog Stereo"

  std::vector<std::string> getPlaces(const std::string& AKind) {
    std::vector<std::string> result;
    const Kind* kind = findKind(AKind);
    if (!kind || !MClient) return result;
    const char* type = kind->is_midi ? MIDI : AUDIO;
    int direction = kind->is_input ? IS_OUTPUT : IS_INPUT;
    std::vector<std::string> names = listPorts(type,direction | IS_PHYSICAL);
    for (const std::string& name : listPorts(type,direction)) names.push_back(name);
    for (const std::string& name : names) {
      if (isMine(name)) continue;
      std::string place = kind->is_midi ? name : name.substr(0,name.find(':'));
      if (std::find(result.begin(),result.end(),place) == result.end()) result.push_back(place);
    }
    return result;
  }

  // for smie --ports

  void printPorts() {
    for (const char* name : { "out", "in", "midi_in", "midi_out" }) {
      const Kind* kind = findKind(name);
      printf("%s:\n",name);
      for (const std::string& port : listPorts(kind->is_midi ? MIDI : AUDIO,kind->is_input ? IS_OUTPUT : IS_INPUT)) printf("  %s\n",port.c_str());
    }
  }

//------------------------------
public: // the song. only in the thread with the sound
//------------------------------

  // returns false if there is nothing to follow. ATempo is 0 if no other program decides it

  bool getTransport(bool* AIsPlaying, double* ABeat, float* ATempo, float AOwnTempo) {
    if (!transport_query || !MClient) return false;
    Position position;
    memset(&position,0,sizeof(position));
    *AIsPlaying = (transport_query(MClient,&position) == IS_ROLLING);
    *ATempo = 0.0f;
    double rate = position.frame_rate ? position.frame_rate : getSampleRate();
    *ABeat = position.frame / rate * AOwnTempo / 60.0;
    if (!(position.valid & HAS_BBT) || !(position.beats_per_minute > 0.0)) return true;
    double unit = (position.beat_type > 0.0f) ? 4.0 / position.beat_type : 1.0;     // how long a beat is, in quarter notes
    double beat = (position.bar - 1) * (double)position.beats_per_bar + (position.beat - 1);
    if (position.ticks_per_beat > 0.0) beat += position.tick / position.ticks_per_beat;
    if (position.valid & HAS_BBT_OFFSET) beat += position.bbt_offset / rate * position.beats_per_minute / 60.0;
    *ATempo = position.beats_per_minute * unit;
    *ABeat = beat * unit;
    return true;
  }

  void play(bool AIsOn) {
    if (AIsOn && transport_start) transport_start(MClient);
    if (!AIsOn && transport_stop) transport_stop(MClient);
  }

  //----------

  void close() {
    if (MClient) client_close(MClient);
    MClient = nullptr;
    // the library stays: it may have threads that are still ending
  }

private:

  static constexpr const char* AUDIO = "32 bit float mono audio";
  static constexpr const char* MIDI  = "8 bit raw midi";

  jack_port_t* getPort(const Kind& AKind, int AIndex) const {
    if (AKind.is_midi) return AKind.is_input ? MMidiPorts[AIndex] : MMidiOutPort;
    return MPorts[AKind.first + AIndex];
  }

  int getCount(const Kind& AKind) const { return (AKind.is_midi && AKind.is_input) ? (int)MNumMidiPorts : AKind.count; }

  // one more for a keyboard. returns false if there isn't room

  bool addMidiPort() {
    int count = MNumMidiPorts;
    if (count >= SMIE_JACK_KEYBOARDS) return false;
    MMidiPorts[count] = port_register(MClient,(count == 0) ? "midi_in" : ("midi_in" + std::to_string(count + 1)).c_str(),MIDI,IS_INPUT,0);
    if (!MMidiPorts[count]) return false;
    MNumMidiPorts = count + 1;
    return true;
  }

  // the first one that isn't connected to anything

  int findMidiPort(const std::string& AOther) {
    for (const auto& done : MDone) if (done.first == AOther) for (int i=0; i<MNumMidiPorts; i++) if (done.second == port_name(MMidiPorts[i])) return i;
    for (int i=0; ; i++) {
      if ((i >= MNumMidiPorts) && !addMidiPort()) return 0;
      bool is_used = false;
      for (const auto& done : MDone) if (done.second == port_name(MMidiPorts[i])) is_used = true;
      if (!is_used) return i;
    }
  }

  std::vector<std::string> listPorts(const char* AType, int AFlags) {
    std::vector<std::string> result;
    const char** ports = get_ports(MClient,nullptr,AType,AFlags);
    for (int i=0; ports && ports[i]; i++) result.push_back(ports[i]);
    if (ports) free_memory(ports);
    return result;
  }

  bool isMine(const std::string& AName) {
    jack_port_t* port = port_by_name ? port_by_name(MClient,AName.c_str()) : nullptr;
    return port && port_is_mine && port_is_mine(MClient,port);
  }

  //----------

  // the port has up to two other names, often with more about what it is

  bool contains(const std::string& APort, const std::string& AText) {
    for (const std::string& name : getNames(APort)) if (containsText(name,AText)) return true;
    return false;
  }

  std::vector<std::string> getNames(const std::string& APort) {
    std::vector<std::string> result = { APort };
    jack_port_t* port = (port_by_name && port_get_aliases && port_name_size) ? port_by_name(MClient,APort.c_str()) : nullptr;
    if (!port) return result;
    std::vector<char> names[2] = { std::vector<char>(port_name_size() + 1), std::vector<char>(port_name_size() + 1) };
    char* const pointers[2] = { names[0].data(), names[1].data() };
    int count = port_get_aliases(port,pointers);
    for (int i=0; (i<count) && (i<2); i++) result.push_back(pointers[i]);
    return result;
  }

  static bool containsText(const std::string& AText, const std::string& APart) {
    auto same = [](char a, char b) { return tolower((unsigned char)a) == tolower((unsigned char)b); };
    return std::search(AText.begin(),AText.end(),APart.begin(),APart.end(),same) != AText.end();
  }

  //----------

  // a whole name counts first, then the name of a program or a sound card, and then any part of a name

  std::vector<std::string> findPorts(const std::vector<std::string>& APorts, const std::string& AText) {
    std::vector<std::string> result;
    if (std::find(APorts.begin(),APorts.end(),AText) != APorts.end()) return { AText };
    for (const std::string& port : APorts) if ((port.compare(0,AText.size() + 1,AText + ":") == 0) && !isMine(port)) result.push_back(port);
    if (!result.empty()) return result;
    for (const std::string& port : APorts) if (contains(port,AText) && !isMine(port)) result.push_back(port);
    return result;
  }

  //----------

  void connect(const Kind& AKind, const std::string& AText, std::vector<std::string>* AMissing) {
    if (AText.empty() || (AText == "none")) return;
    const char* type = AKind.is_midi ? MIDI : AUDIO;
    int direction = AKind.is_input ? IS_OUTPUT : IS_INPUT;
    std::vector<std::string> found;
    if (AText == "auto") {
      found = listPorts(type,direction | IS_PHYSICAL);
      if (!AKind.is_midi) {
        if (found.size() > 2) found.resize(2);
        for (const auto& done : MDone) if ((AKind.is_input ? done.second : done.first) == port_name(getPort(AKind,0))) return;    // a new sound card can be first in the list
      }
    }
    else {
      std::vector<std::string> ports = listPorts(type,direction);
      for (size_t begin=0; begin<=AText.size(); ) {
        size_t end = std::min(AText.find(',',begin),AText.size());
        std::string name = AText.substr(begin,end - begin);
        begin = end + 1;
        name.erase(0,name.find_first_not_of(" \t"));
        name.erase(name.find_last_not_of(" \t") + 1);
        if (name.empty()) continue;
        std::vector<std::string> more = findPorts(ports,name);
        found.insert(found.end(),more.begin(),more.end());
        if (more.empty() && AMissing) AMissing->push_back(name);
      }
    }
    if (AKind.is_midi) for (const std::string& name : found) connectPort(AKind,AKind.is_input ? findMidiPort(name) : 0,name);
    else if (found.size() == 1) for (int i=0; i<2; i++) connectPort(AKind,i,found[0]);       // mono
    else for (int i=0; (i < AKind.count) && (i < (int)found.size()); i++) connectPort(AKind,i,found[i]);
  }

  void connectPort(const Kind& AKind, int AIndex, const std::string& AOther) {
    std::string own = port_name(getPort(AKind,AIndex));
    std::pair<std::string,std::string> both = AKind.is_input ? std::make_pair(AOther,own) : std::make_pair(own,AOther);
    if (MDone.insert(both).second) connect_ports(MClient,both.first.c_str(),both.second.c_str());
  }

  //----------

  static int process(uint32_t AFrames, void* AArg) {
    SMIE_Jack* self = (SMIE_Jack*)AArg;
    float* buffers[SMIE_JACK_PORTS];
    for (int i=0; i<SMIE_JACK_PORTS; i++) buffers[i] = (float*)self->port_get_buffer(self->MPorts[i],AFrames);
    uint32_t count = 0;
    for (int p=0; p<self->MNumMidiPorts; p++) {
      void* midi = self->port_get_buffer(self->MMidiPorts[p],AFrames);
      for (uint32_t i=0; (i < self->midi_get_event_count(midi)) && (count < SMIE_MAX_MIDI); i++) {
        MidiEvent event;
        if ((self->midi_event_get(&event,midi,i) != 0) || (event.size < 1) || (event.size > 3)) continue;     // not sysex
        uint32_t at = count++;
        for (; (at > 0) && (self->MEvents[at-1].time > event.time); at--) self->MEvents[at] = self->MEvents[at-1];    // in order, also from two keyboards
        SMIE_MidiEvent* to = &self->MEvents[at];
        to->time = event.time;
        to->port = p;
        for (size_t j=0; j<3; j++) to->data[j] = (j < event.size) ? event.data[j] : 0;
      }
    }
    self->MOut.count = 0;
    self->MCallback(self->MUser,buffers,buffers + 4,AFrames,self->MEvents,count,&self->MOut);
    void* midi_out = self->port_get_buffer(self->MMidiOutPort,AFrames);
    self->midi_clear_buffer(midi_out);
    for (uint32_t i=0; i<self->MOut.count; i++) {
      const SMIE_MidiEvent& event = self->MOut.list[i];
      int type = event.data[0] & 0xf0;
      self->midi_event_write(midi_out,event.time,event.data,((type == 0xc0) || (type == 0xd0)) ? 2 : 3);
    }
    for (Control& control : self->MControls) {
      jack_port_t* port = control.port;
      if (!port) continue;
      void* buffer = self->port_get_buffer(port,AFrames);
      self->midi_clear_buffer(buffer);
      for (uint32_t i=0; (control.sent != control.written) && (i < AFrames); i++) {
        uint32_t place = control.sent % 256;
        if (self->midi_event_write(buffer,i,control.list[place],control.sizes[place]) != 0) break;       // the rest the next time
        control.sent++;
      }
    }
    return 0;
  }

  //----------

  template <class T>
  bool load(T* AFunction, const char* AName) {
    *AFunction = (T)dlsym(MLib,AName);
    return *AFunction != nullptr;
  }

  bool loadFunctions() {
    load(&port_disconnect,"jack_port_disconnect");
    load(&port_is_mine,"jack_port_is_mine");
    load(&port_by_name,"jack_port_by_name");
    load(&port_get_aliases,"jack_port_get_aliases");
    load(&port_name_size,"jack_port_name_size");
    load(&set_port_callback,"jack_set_port_registration_callback");
    load(&set_connect_callback,"jack_set_port_connect_callback");
    load(&port_get_connections,"jack_port_get_all_connections");
    load(&on_shutdown,"jack_on_shutdown");
    load(&transport_query,"jack_transport_query");
    load(&transport_start,"jack_transport_start");
    load(&transport_stop,"jack_transport_stop");
    return load(&client_open,"jack_client_open")
      && load(&client_close,"jack_client_close")
      && load(&activate,"jack_activate")
      && load(&get_sample_rate,"jack_get_sample_rate")
      && load(&get_buffer_size,"jack_get_buffer_size")
      && load(&set_process_callback,"jack_set_process_callback")
      && load(&port_register,"jack_port_register")
      && load(&port_get_buffer,"jack_port_get_buffer")
      && load(&port_name,"jack_port_name")
      && load(&get_ports,"jack_get_ports")
      && load(&connect_ports,"jack_connect")
      && load(&free_memory,"jack_free")
      && load(&midi_get_event_count,"jack_midi_get_event_count")
      && load(&midi_event_get,"jack_midi_event_get")
      && load(&midi_clear_buffer,"jack_midi_clear_buffer")
      && load(&midi_event_write,"jack_midi_event_write");
  }

};

//----------------------------------------------------------------------
#endif
