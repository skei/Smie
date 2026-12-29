/*
  smie as a program of its own: a small clap host for one plugin, with a window and jack.
  smie [options] [file], see smie_help.h

  the plugin is linked in from smie_plugin.cpp, which is compiled separately
*/

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <poll.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include "core/smie_own_host.h"
#include "core/smie_version.h"
#include "standalone/smie_help.h"
#include "clap/clap.h"
#include "standalone/smie_daw_mode.h"
#include "standalone/smie_mpe.h"

void SMIE_PrintOpenGl();      // in smie_plugin.cpp, because the toolkit is there

// in smie_plugin.cpp

const clap_plugin_t* SMIE_CreatePlugin(const char* AConfig, const clap_host_t* AHost, SMIE_OwnHost* AOwnHost);
bool SMIE_OpenFile(const clap_plugin_t* APlugin, const char* APath);
bool SMIE_HasSound(const clap_plugin_t* APlugin);
void SMIE_Say(const clap_plugin_t* APlugin, const char* AText, bool AIsError);
void SMIE_SetKeyboards(const clap_plugin_t* APlugin, const std::vector<std::vector<std::string>>& APorts);
SMIE_Keyboards SMIE_GetKnownKeyboards(const clap_plugin_t* APlugin);
std::string SMIE_GetSessionPath(const clap_plugin_t* APlugin);

#define SMIE_MAX_FRAMES 8192

//----------------------------------------------------------------------
// host
//----------------------------------------------------------------------

static std::atomic<bool> want_callback { false };

static void hostRescan(const clap_host_t*, clap_param_rescan_flags) {}
static void hostClear(const clap_host_t*, clap_id, clap_param_clear_flags) {}
static void hostNothing(const clap_host_t*) {}
static void hostCallback(const clap_host_t*) { want_callback = true; }

static const clap_host_params_t host_params = { hostRescan, hostClear, hostNothing };

static const void* getExtension(const clap_host_t*, const char* AId) {
  return (strcmp(AId,CLAP_EXT_PARAMS) == 0) ? &host_params : nullptr;
}

static const clap_host_t host = { CLAP_VERSION, nullptr, "Smie", "", "", "1", getExtension, hostNothing, hostNothing, hostCallback };

//----------------------------------------------------------------------
// audio
//----------------------------------------------------------------------

union Event {
  clap_event_header_t       header;
  clap_event_midi_t         midi;
  clap_event_param_value_t  param;
};

struct Events {
  Event     items[SMIE_MAX_MIDI + 8];       // and some of our own
  uint32_t  count = 0;

  void addMidi(uint32_t ATime, uint8_t AStatus, uint8_t AData1, uint8_t AData2) {
    clap_event_midi_t* event = &items[count++].midi;
    *event = {};
    event->header.size = sizeof(*event);
    event->header.time = ATime;
    event->header.type = CLAP_EVENT_MIDI;
    event->data[0] = AStatus;
    event->data[1] = AData1;
    event->data[2] = AData2;
  }
};

static uint32_t eventCount(const clap_input_events_t* AList) { return ((Events*)AList->ctx)->count; }
static const clap_event_header_t* getEvent(const clap_input_events_t* AList, uint32_t AIndex) { return &((Events*)AList->ctx)->items[AIndex].header; }

// what the plugin sends. out is nullptr when nobody listens

struct Sent {
  SMIE_MidiOut* out;
  uint32_t      start;
};

static bool pushEvent(const clap_output_events_t* AList, const clap_event_header_t* AEvent) {
  Sent* sent = (Sent*)AList->ctx;
  if (!sent->out || (AEvent->space_id != CLAP_CORE_EVENT_SPACE_ID)) return true;
  uint8_t data[3];
  if ((AEvent->type == CLAP_EVENT_NOTE_ON) || (AEvent->type == CLAP_EVENT_NOTE_OFF)) {
    const clap_event_note_t* note = (const clap_event_note_t*)AEvent;
    data[0] = ((AEvent->type == CLAP_EVENT_NOTE_ON) ? 0x90 : 0x80) | (note->channel & 15);
    data[1] = note->key & 127;
    data[2] = (uint8_t)(note->velocity * 127.0 + 0.5);
  }
  else if (AEvent->type == CLAP_EVENT_NOTE_EXPRESSION) {          // midi has only pressure for one note. the others are for the channel
    const clap_event_note_expression_t* change = (const clap_event_note_expression_t*)AEvent;
    double value = change->value;
    int bend = (int)fmin(fmax(value * 4096.0 + 8192.0,0.0),16383.0);                       // 2 semitones each way
    int small = (int)(fmin(fmax(value,0.0),1.0) * 127.0 + 0.5);
    data[0] = data[1] = data[2] = 0;
    if (change->expression_id == CLAP_NOTE_EXPRESSION_TUNING)     { data[0] = 0xe0; data[1] = bend & 127; data[2] = bend >> 7; }
    if (change->expression_id == CLAP_NOTE_EXPRESSION_PRESSURE)   { data[0] = 0xa0; data[1] = change->key & 127; data[2] = small; }
    if (change->expression_id == CLAP_NOTE_EXPRESSION_BRIGHTNESS) { data[0] = 0xb0; data[1] = 74; data[2] = small; }
    if (data[0] == 0) return true;
    data[0] |= change->channel & 15;
  }
  else if (AEvent->type == CLAP_EVENT_MIDI) memcpy(data,((const clap_event_midi_t*)AEvent)->data,3);
  else return true;
  if (sent->out->count >= SMIE_MAX_MIDI) return false;
  SMIE_MidiEvent* event = &sent->out->list[sent->out->count++];
  event->time = sent->start + AEvent->time;
  memcpy(event->data,data,3);
  return true;
}

struct Audio {
  const clap_plugin_t*  plugin      = nullptr;
  const clap_plugin_params_t* params = nullptr;
  uint64_t              time        = 0;
  uint32_t              num_inputs  = 0;
  uint32_t              num_outputs = 1;
  bool                  is_started  = false;
  double                sample_rate = 48000.0;
  SMIE_OwnHost*         own_host    = nullptr;
  SMIE_MpeListener      mpe;
  std::atomic<bool>     is_mpe      { false };      // tell the plugin
  std::atomic<bool>     has_found   { false };      // and the user
  SMIE_Jack*            jack        = nullptr;      // or nullptr, when it isn't used
};

// where the song is now, and what the window wants it to do

static void updateSong(Audio* AAudio) {
  SMIE_OwnHost* song = AAudio->own_host;
  int want = song->want.exchange(SMIE_OwnHost::NOTHING);
  bool is_playing = false;
  double beat = 0.0;
  float tempo = 0.0f;
  if (song->follow_jack && AAudio->jack && AAudio->jack->getTransport(&is_playing,&beat,&tempo,song->tempo)) {
    if (want != SMIE_OwnHost::NOTHING) AAudio->jack->play(want == SMIE_OwnHost::PLAY);    // it is seen here when jack has done it
    song->is_playing = is_playing;
    song->jack_tempo = tempo;
    song->beat = beat;
    return;
  }
  if (want == SMIE_OwnHost::PLAY) { song->beat = 0.0; song->is_playing = true; }
  if (want == SMIE_OwnHost::STOP) song->is_playing = false;
}

// 15 channels for fingers, as a keyboard with mpe says it

static void addZone(Events* AEvents, uint32_t ATime) {
  AEvents->addMidi(ATime,0xb0,101,0);
  AEvents->addMidi(ATime,0xb0,100,6);
  AEvents->addMidi(ATime,0xb0,6,15);
}

static void audioCallback(void* AUser, const float* const* AInputs, float* const* AOutputs, uint32_t AFrames, const SMIE_MidiEvent* AEvents, uint32_t ANumEvents, SMIE_MidiOut* AOut) {
  Audio* audio = (Audio*)AUser;
  if (!audio->is_started) audio->is_started = audio->plugin->start_processing(audio->plugin);
  static float silence[2][SMIE_MAX_FRAMES];           // not const, but nobody writes to it
  static Events events;
  uint32_t next_event = 0;
  updateSong(audio);
  SMIE_OwnHost* song = audio->own_host;
  float tempo = song->getTempo();
  bool is_playing = song->is_playing;
  for (uint32_t done=0; done<AFrames; ) {
    uint32_t frames = AFrames - done;
    if (frames > SMIE_MAX_FRAMES) frames = SMIE_MAX_FRAMES;
    float* in[4];                                     // the input, and the side input
    for (int i=0; i<4; i++) in[i] = AInputs ? (float*)AInputs[i] + done : silence[i % 2];
    float* out[SMIE_JACK_OUTPUTS * 2];
    clap_audio_buffer_t inputs[2] = {}, outputs[SMIE_JACK_OUTPUTS] = {};
    for (int i=0; i<SMIE_JACK_OUTPUTS*2; i++) out[i] = AOutputs[i] + done;
    for (int i=0; i<SMIE_JACK_OUTPUTS; i++) { outputs[i].data32 = out + i * 2; outputs[i].channel_count = 2; }
    for (int i=0; i<2; i++) { inputs[i].data32 = in + i * 2; inputs[i].channel_count = 2; }
    events.count = 0;
    if (audio->is_mpe.exchange(false)) addZone(&events,0);
    for (; (next_event < ANumEvents) && (AEvents[next_event].time < done + frames); next_event++) {
      const SMIE_MidiEvent& from = AEvents[next_event];
      int knob = -1;
      double value = 0.0;
      auto get = [&](int AKnob) {                     // it may have been turned already, in this block
        for (uint32_t i=events.count; i-- > 0; ) if ((events.items[i].header.type == CLAP_EVENT_PARAM_VALUE) && ((int)events.items[i].param.param_id == AKnob)) return events.items[i].param.value;
        double now = 0.0;
        if (audio->params) audio->params->get_value(audio->plugin,AKnob,&now);
        return now;
      };
      if (song->knobs.use(from.port,from.data,get,&knob,&value)) {
        if (knob < 0) continue;
        clap_event_param_value_t* event = &events.items[events.count++].param;
        *event = {};
        event->header.size = sizeof(*event);
        event->header.time = from.time - done;
        event->header.type = CLAP_EVENT_PARAM_VALUE;
        event->param_id = knob;
        event->note_id = event->port_index = event->channel = event->key = -1;
        event->value = value;
        continue;
      }
      if (audio->mpe.isFound(from.data)) { addZone(&events,from.time - done); audio->has_found = true; }
      events.addMidi(from.time - done,from.data[0],from.data[1],from.data[2]);
    }
    clap_input_events_t in_events = { &events, eventCount, getEvent };
    Sent sent = { AOut, done };
    clap_output_events_t out_events = { &sent, pushEvent };
    clap_process_t process = {};
    clap_event_transport_t transport = {};
    transport.header.size = sizeof(transport);
    transport.header.type = CLAP_EVENT_TRANSPORT;
    transport.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | (is_playing ? CLAP_TRANSPORT_IS_PLAYING : 0);
    transport.tempo = tempo;
    transport.song_pos_beats = (clap_beattime)llround(song->beat * CLAP_BEATTIME_FACTOR);
    process.transport = &transport;
    process.steady_time = audio->time;
    process.frames_count = frames;
    process.audio_inputs = inputs + 2 - audio->num_inputs;      // an instrument has only the side input
    process.audio_outputs = outputs;
    process.audio_inputs_count = audio->num_inputs;
    process.audio_outputs_count = audio->num_outputs;
    process.in_events = &in_events;
    process.out_events = &out_events;
    audio->plugin->process(audio->plugin,&process);
    audio->time += frames;
    if (is_playing) song->beat += frames * tempo / (60.0 * audio->sample_rate);
    done += frames;
  }
}

//----------------------------------------------------------------------
// what was open last time
//----------------------------------------------------------------------

static std::string session_file;         // from the command line, or empty

static std::string getSessionPath(const clap_plugin_t* APlugin) { return session_file.empty() ? SMIE_GetSessionPath(APlugin) : session_file; }

static int64_t streamWrite(const clap_ostream_t* AStream, const void* AData, uint64_t ASize) {
  ((std::string*)AStream->ctx)->append((const char*)AData,ASize);
  return ASize;
}

struct Reader { std::string text; size_t pos; };

static int64_t streamRead(const clap_istream_t* AStream, void* AData, uint64_t ASize) {
  Reader* reader = (Reader*)AStream->ctx;
  size_t size = reader->text.size() - reader->pos;
  if (size > ASize) size = ASize;
  memcpy(AData,reader->text.data() + reader->pos,size);
  reader->pos += size;
  return size;
}

static void saveSession(const clap_plugin_t* APlugin) {
  const clap_plugin_state_t* state = (const clap_plugin_state_t*)APlugin->get_extension(APlugin,CLAP_EXT_STATE);
  std::string path = getSessionPath(APlugin);
  if (!state || path.empty()) return;
  std::string text;
  clap_ostream_t stream = { &text, streamWrite };
  if (!state->save(APlugin,&stream)) return;
  std::error_code ec;
  std::string folder = std::filesystem::path(path).parent_path().string();
  if (!folder.empty()) std::filesystem::create_directories(folder,ec);
  std::ofstream(path + ".new",std::ios::binary) << text;
  std::filesystem::rename(path + ".new",path,ec);       // so a crash while writing can't ruin the old one
}

static void loadSession(const clap_plugin_t* APlugin) {
  const clap_plugin_state_t* state = (const clap_plugin_state_t*)APlugin->get_extension(APlugin,CLAP_EXT_STATE);
  std::ifstream file(getSessionPath(APlugin),std::ios::binary);
  if (!state || !file) return;
  Reader reader = { std::string(std::istreambuf_iterator<char>(file),{}), 0 };
  clap_istream_t stream = { &reader, streamRead };
  state->load(APlugin,&stream);
}

//----------------------------------------------------------------------
// window
//----------------------------------------------------------------------

// from a session manager, or ctrl+c

static std::atomic<bool> want_quit { false };
static std::atomic<bool> want_save { false };

static void onSignal(int ASignal) {
  if (ASignal == SIGUSR1) want_save = true;
  else want_quit = true;
}

// ACheck is called all the time

static void runWindow(const clap_plugin_t* APlugin, Display* ADisplay, std::function<void()> ACheck) {
  const clap_plugin_gui_t* gui = (const clap_plugin_gui_t*)APlugin->get_extension(APlugin,CLAP_EXT_GUI);
  uint32_t width = 800, height = 600;
  if (!gui->create(APlugin,CLAP_WINDOW_API_X11,false)) return;      // it has said why
  gui->get_size(APlugin,&width,&height);
  Window window = XCreateSimpleWindow(ADisplay,DefaultRootWindow(ADisplay),0,0,width,height,0,0,0);
  Atom close = XInternAtom(ADisplay,"WM_DELETE_WINDOW",False);
  XSetWMProtocols(ADisplay,window,&close,1);
  const char* name = APlugin->desc->name;
  XStoreName(ADisplay,window,name);
  XChangeProperty(ADisplay,window,XInternAtom(ADisplay,"_NET_WM_NAME",False),XInternAtom(ADisplay,"UTF8_STRING",False),8,PropModeReplace,(const unsigned char*)name,strlen(name));
  XSelectInput(ADisplay,window,StructureNotifyMask | FocusChangeMask);
  XMapWindow(ADisplay,window);
  XSync(ADisplay,False);
  clap_window_t parent = {};
  parent.api = CLAP_WINDOW_API_X11;
  parent.x11 = window;
  gui->set_parent(APlugin,&parent);
  gui->show(APlugin);
  bool running = true;
  std::chrono::steady_clock::time_point saved = std::chrono::steady_clock::now();
  while (running) {
    XFlush(ADisplay);
    pollfd fd = { ConnectionNumber(ADisplay), POLLIN, 0 };
    if (!XPending(ADisplay)) poll(&fd,1,10);
    while (XPending(ADisplay)) {
      XEvent event;
      XNextEvent(ADisplay,&event);
      if ((event.type == ClientMessage) && ((Atom)event.xclient.data.l[0] == close)) running = false;
      if (event.type == ConfigureNotify) {
        uint32_t w = event.xconfigure.width, h = event.xconfigure.height;
        if ((w != width) || (h != height)) gui->set_size(APlugin,w,h);
        width = w;
        height = h;
      }
      if ((event.type == FocusIn) && (event.xfocus.detail != NotifyInferior)) {      // pass the keyboard on
        Window root, above, *children = nullptr;
        unsigned int count = 0;
        if (XQueryTree(ADisplay,window,&root,&above,&children,&count) && (count > 0)) XSetInputFocus(ADisplay,children[0],RevertToParent,CurrentTime);
        if (children) XFree(children);
      }
    }
    if (want_callback.exchange(false)) APlugin->on_main_thread(APlugin);
    ACheck();
    if (want_quit) running = false;
    if (want_save.exchange(false) || (std::chrono::steady_clock::now() - saved > std::chrono::seconds(10))) {
      saveSession(APlugin);                             // modules can crash
      saved = std::chrono::steady_clock::now();
    }
  }
  gui->hide(APlugin);
  gui->destroy(APlugin);
  XDestroyWindow(ADisplay,window);
}

//----------------------------------------------------------------------
// main
//----------------------------------------------------------------------

static int ignoreError(Display*, XErrorEvent*) { return 0; }    // like giving the keyboard to a window that isn't there any more

int main(int argc, char** argv) {
  std::string config = "smie.cfg";
  std::string file;
  SMIE_OwnHost own_host;
  static const char* const sound_options[] = { "name", "out", "in", "side-in", "midi-in", "midi-out", "tempo", "transport", "mpe" };
  for (int i=1; i<argc; i++) {
    std::string arg = argv[i];
    const char* sound_option = nullptr;                 // the same as in [sound] in the settings
    for (const char* option : sound_options) if (arg == std::string("--") + option) sound_option = option;
    if (sound_option) {
      if (i + 1 >= argc) { fprintf(stderr,"smie: something is missing after %s\n",arg.c_str()); return 1; }
      std::string key = sound_option;
      std::replace(key.begin(),key.end(),'-','_');
      own_host.options[key] = argv[++i];
    }
    else if (arg == "--no-connect") for (const char* key : { "out", "in", "side_in", "midi_in", "midi_out" }) own_host.options.insert({ key, "none" });
    else if ((arg == "--session") && (i + 1 < argc)) session_file = argv[++i];
    else if (arg == "--ports") {
      SMIE_Jack jack;
      if (!jack.open("smie_ports")) { fprintf(stderr,"smie: jack or pipewire isn't running\n"); return 1; }
      jack.printPorts();
      return 0;
    }
    else if ((arg == "--config") && (i + 1 < argc)) config = argv[++i];
    else if ((arg == "--help") || (arg == "-h") || (arg == "-?") || ((arg == "help") && (i == 1))) return SMIE_PrintHelp((i + 1 < argc) ? argv[i+1] : "") ? 0 : 1;
    else if (arg == "--version") { printf("smie %s\n",SMIE_VERSION); return 0; }
    else if (arg == "--info") {
      printf("smie:     %s\n",SMIE_VERSION);
      fflush(stdout);
      SMIE_PrintOpenGl();
      return 0;
    }
    else if (arg[0] != '-') file = arg;
    else {
      fprintf(stderr,"smie: there is no option called %s\n\n",arg.c_str());
      SMIE_PrintHelp();
      return 1;
    }
  }

  XInitThreads();
  Display* display = XOpenDisplay(nullptr);
  if (!display) { fprintf(stderr,"smie: can't open a window, there is no x server\n"); return 1; }
  XSetErrorHandler(ignoreError);
  clap_entry.init("");
  const clap_plugin_t* plugin = SMIE_CreatePlugin(config.c_str(),&host,&own_host);
  if (!plugin) { fprintf(stderr,"smie: there is no config called %s\n",config.c_str()); return 1; }
  if (!plugin->init(plugin)) { fprintf(stderr,"smie: can't start\n"); return 1; }
  loadSession(plugin);
  if (!file.empty() && !SMIE_OpenFile(plugin,file.c_str())) fprintf(stderr,"smie: can't open %s\n",file.c_str());

  // without jack it still runs, but nobody can hear it

  Audio audio;
  audio.plugin = plugin;
  const clap_plugin_audio_ports_t* ports = (const clap_plugin_audio_ports_t*)plugin->get_extension(plugin,CLAP_EXT_AUDIO_PORTS);
  if (ports) audio.num_inputs = std::min(ports->count(plugin,true),2u);
  if (ports) audio.num_outputs = std::min(ports->count(plugin,false),(uint32_t)SMIE_JACK_OUTPUTS);
  audio.own_host = &own_host;
  audio.is_mpe = (own_host.sound["mpe"] == "on");
  if (own_host.sound["mpe"] != "auto") audio.mpe.stop();
  audio.params = (const clap_plugin_params_t*)plugin->get_extension(plugin,CLAP_EXT_PARAMS);
  SMIE_Jack jack;
  SMIE_DawMode daw_mode(&jack,&own_host.screen);
  std::atomic<bool> quit { false };
  std::thread silent;
  bool has_sound = SMIE_HasSound(plugin);             // a config can be only a text editor
  bool has_jack = has_sound && jack.open(own_host.sound["name"].empty() ? plugin->desc->name : own_host.sound["name"].c_str());
  if (has_jack) {
    audio.sample_rate = jack.getSampleRate();
    audio.jack = &jack;
    for (const char* kind : { "out", "in", "side_in", "midi_in", "midi_out" }) jack.want(kind,own_host.sound[kind]);
  }
  plugin->activate(plugin,has_jack ? jack.getSampleRate() : 48000.0,1,SMIE_MAX_FRAMES);
  if (has_jack && jack.start(audioCallback,&audio)) {
    std::string text = "sound through jack, " + std::to_string(jack.getSampleRate()) + " Hz";
    for (const std::string& name : jack.connectAll()) text += ". '" + name + "' isn't there, and is connected when it comes";
    SMIE_Say(plugin,text.c_str(),false);
    own_host.getPlaces = [&jack](const std::string& AKind) { return jack.getPlaces(AKind); };
    own_host.connect = [&jack](const std::string& AKind, const std::string& APlace) { jack.change(AKind,APlace); };
  }
  else if (has_sound) {
    has_jack = false;
    jack.close();
    audio.jack = nullptr;
    audio.sample_rate = 48000.0;
    SMIE_Say(plugin,"no sound: jack or pipewire isn't running",true);
    silent = std::thread([&]() {
      static float buffer[480];                         // nobody listens
      float* out[SMIE_JACK_OUTPUTS * 2];
      for (float*& o : out) o = buffer;
      while (!quit) {
        audioCallback(&audio,nullptr,out,480,nullptr,0,nullptr);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
    });
  }

  signal(SIGTERM,onSignal);
  signal(SIGINT,onSignal);
  signal(SIGUSR1,onSignal);
  runWindow(plugin,display,[&]() {
    if (!has_jack) return;
    if (jack.hasStopped()) {
      has_jack = false;
      SMIE_Say(plugin,"no sound: jack has stopped. start smie again when it is back",true);
    }
    else {
      if (jack.havePortsChanged()) jack.connectAll();
      if (jack.haveConnectionsChanged()) {
        SMIE_SetKeyboards(plugin,jack.getKeyboards());
        std::string text = daw_mode.update(SMIE_GetKnownKeyboards(plugin));
        if (!text.empty()) SMIE_Say(plugin,text.c_str(),false);
      }
      daw_mode.tick();
      if (audio.has_found.exchange(false)) SMIE_Say(plugin,"this keyboard has its own bend, pressure and slide for each finger (mpe)",false);
    }
  });

  // jackd can hang when several programs stop at the same time, and then jack.close() never returns.
  // everything is saved before it, so there is no need to wait for long

  saveSession(plugin);
  if (has_jack) std::thread([]() { std::this_thread::sleep_for(std::chrono::seconds(3)); _exit(0); }).detach();
  if (has_jack) daw_mode.stop();
  quit = true;
  if (silent.joinable()) silent.join();
  jack.close();
  if (audio.is_started) plugin->stop_processing(plugin);
  plugin->deactivate(plugin);
  plugin->destroy(plugin);
  clap_entry.deinit();
  XCloseDisplay(display);
  return 0;
}
