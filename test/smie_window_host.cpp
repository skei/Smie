/*
  a small host with a window, for testing smie itself. smie_window_host <file.clap> [plugin id]

  sound runs in its own thread, and what to do is read from the keyboard:

    show, hide          the window
    close <number>      like clicking the x of another window
    wait <ms>
    save, load <file>   the state
    param <i> <value>   like automation from the host
    params <n>          prints the first n parameters
    restarts            how many times the plugin has asked to be started again
    dirty               how many times it has said that there is something new to save
    peak                loudest sound since last time
    input <level>       a sine to the plugin
    hits <level>        the same, but as hits that ring out, two each second. every second one is weaker
    note <key> <velocity>   0 = off
    quit
*/

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include "clap/clap.h"

#define BLOCK 256
#define RATE  48000

static std::atomic<bool>  want_callback { false };
static std::atomic<bool>  want_quit     { false };
static std::atomic<float> peak          { 0.0f };
static std::atomic<float> level         { 0.0f };
static std::atomic<bool>  is_hits       { false };
static std::atomic<int>   num_rescans   { 0 };
static std::atomic<int>   num_restarts  { 0 };
static std::atomic<int>   num_dirty     { 0 };
static std::atomic<int>   num_changes   { 0 };      // values changed by the plugin
static std::atomic<int>   num_bad       { 0 };
static std::mutex         event_mutex;
union Event { clap_event_header_t header; clap_event_param_value_t param; clap_event_note_t note; };
static std::vector<Event> waiting, current;

static double getHit(double ATime) {
  if (!is_hits) return 1.0;
  double beat = ATime / (RATE * 0.5);
  double where = beat - floor(beat);
  return exp(-where * 5.0) * ((fmod(floor(beat),2.0) == 0.0) ? 1.0 : 0.35);
}

static void hostRescan(const clap_host_t*, clap_param_rescan_flags) { num_rescans++; }
static void hostClear(const clap_host_t*, clap_id, clap_param_clear_flags) {}
static void hostRestart(const clap_host_t* AHost) { num_restarts++; }
static void hostNothing(const clap_host_t*) {}
static void hostCallback(const clap_host_t*) { want_callback = true; }
static bool hostResize(const clap_host_t*, uint32_t, uint32_t) { return true; }
static bool hostYes(const clap_host_t*) { return true; }
static void hostClosed(const clap_host_t*, bool) {}

static const clap_host_params_t host_params = { hostRescan, hostClear, hostNothing };
static const clap_host_state_t host_state = { [](const clap_host_t*) { num_dirty++; } };
static const clap_host_gui_t host_gui = { hostNothing, hostResize, hostYes, hostYes, hostClosed };

static clap_track_info_t track = {};        // nothing is known until the word "track" comes

static const clap_host_track_info_t host_track = { [](const clap_host_t*, clap_track_info_t* AInfo) { *AInfo = track; return track.flags != 0; } };

static const void* getExtension(const clap_host_t*, const char* AId) {
  if (strcmp(AId,CLAP_EXT_PARAMS) == 0) return &host_params;
  if (strcmp(AId,CLAP_EXT_GUI) == 0) return &host_gui;
  if (strcmp(AId,CLAP_EXT_STATE) == 0) return &host_state;
  if (strcmp(AId,CLAP_EXT_TRACK_INFO) == 0) return &host_track;
  return nullptr;
}

static uint32_t eventCount(const clap_input_events_t*) { return current.size(); }
static const clap_event_header_t* getEvent(const clap_input_events_t*, uint32_t AIndex) { return &current[AIndex].header; }
static bool pushEvent(const clap_output_events_t*, const clap_event_header_t* AEvent) {
  if (AEvent->type == CLAP_EVENT_PARAM_VALUE) num_changes++;
  return true;
}

//----------

static void audioThread(const clap_plugin_t* APlugin) {
  static float buffer[4][BLOCK];
  float* in[2] = { buffer[0], buffer[1] };
  float* out[2] = { buffer[2], buffer[3] };
  clap_audio_buffer_t input = {}, output = {};
  input.data32 = in;    input.channel_count = 2;
  output.data32 = out;  output.channel_count = 2;
  clap_input_events_t in_events = { nullptr, eventCount, getEvent };
  clap_output_events_t out_events = { nullptr, pushEvent };
  std::chrono::steady_clock::time_point next = std::chrono::steady_clock::now();
  uint64_t time = 0;
  APlugin->start_processing(APlugin);
  while (!want_quit) {
    for (int i=0; i<BLOCK; i++) in[0][i] = in[1][i] = level * getHit(time + i) * sin((time + i) * 220.0 * 2.0 * M_PI / RATE);
    { std::lock_guard<std::mutex> lock(event_mutex); current.swap(waiting); waiting.clear(); }
    clap_process_t process = {};
    process.steady_time = time;
    process.frames_count = BLOCK;
    process.audio_inputs = &input;
    process.audio_outputs = &output;
    process.audio_inputs_count = process.audio_outputs_count = 1;
    process.in_events = &in_events;
    process.out_events = &out_events;
    APlugin->process(APlugin,&process);
    float loudest = peak;
    for (int i=0; i<BLOCK; i++) {
      for (int c=0; c<2; c++) {
        if (!std::isfinite(out[c][i])) num_bad++;
        else if (fabsf(out[c][i]) > loudest) loudest = fabsf(out[c][i]);
      }
    }
    peak = loudest;
    time += BLOCK;
    next += std::chrono::microseconds(1000000ll * BLOCK / RATE);
    std::this_thread::sleep_until(next);
  }
  APlugin->stop_processing(APlugin);
}

//----------

static int64_t streamWrite(const clap_ostream_t* AStream, const void* AData, uint64_t ASize) {
  uint64_t size = (ASize < 100) ? ASize : 100;            // in small pieces, as hosts are allowed to
  ((std::string*)AStream->ctx)->append((const char*)AData,size);
  return size;
}

struct Reader { std::string text; size_t pos; };

static int64_t streamRead(const clap_istream_t* AStream, void* AData, uint64_t ASize) {
  Reader* reader = (Reader*)AStream->ctx;
  size_t size = reader->text.size() - reader->pos;
  if (size > ASize) size = ASize;
  if (size > 100) size = 100;
  memcpy(AData,reader->text.data() + reader->pos,size);
  reader->pos += size;
  return size;
}

//----------

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  void* lib = dlopen(argv[1],RTLD_NOW | RTLD_LOCAL);
  if (!lib) { printf("%s\n",dlerror()); return 1; }
  const clap_plugin_entry_t* entry = (const clap_plugin_entry_t*)dlsym(lib,"clap_entry");
  if (!entry || !entry->init(argv[1])) { printf("no clap entry\n"); return 1; }
  const clap_plugin_factory_t* factory = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  clap_host_t host = { CLAP_VERSION, nullptr, "smie_window_host", "", "", "1", getExtension, hostRestart, hostNothing, hostCallback };
  const clap_plugin_t* plugin = factory->create_plugin(factory,&host,(argc > 2) ? argv[2] : factory->get_plugin_descriptor(factory,0)->id);
  if (!plugin || !plugin->init(plugin)) { printf("can't create plugin\n"); return 1; }
  const clap_plugin_params_t* params = (const clap_plugin_params_t*)plugin->get_extension(plugin,CLAP_EXT_PARAMS);
  const clap_plugin_state_t* state = (const clap_plugin_state_t*)plugin->get_extension(plugin,CLAP_EXT_STATE);
  const clap_plugin_gui_t* gui = (const clap_plugin_gui_t*)plugin->get_extension(plugin,CLAP_EXT_GUI);
  plugin->activate(plugin,RATE,1,BLOCK);
  std::thread audio(audioThread,plugin);

  Display* display = XOpenDisplay(nullptr);
  Window window = 0;
  auto pump = [&](int AMs) {
    for (int i=0; i<=AMs; i+=5) {
      if (want_callback.exchange(false)) plugin->on_main_thread(plugin);
      if (AMs) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  };

  std::string word;
  while (!want_quit && (std::cin >> word)) {
    if (word == "quit") break;
    else if ((word == "show") && !window) {
      uint32_t w = 0, h = 0;
      gui->create(plugin,CLAP_WINDOW_API_X11,false);
      gui->get_size(plugin,&w,&h);
      window = XCreateSimpleWindow(display,DefaultRootWindow(display),0,0,w,h,0,0,0);
      XStoreName(display,window,"smie_window_host");
      XMapWindow(display,window);
      XSync(display,False);
      clap_window_t parent = {};
      parent.api = CLAP_WINDOW_API_X11;
      parent.x11 = window;
      gui->set_parent(plugin,&parent);
      gui->show(plugin);
      printf("window %u x %u\n",w,h);
    }
    else if ((word == "hide") && window) {
      gui->hide(plugin);
      gui->destroy(plugin);
      XDestroyWindow(display,window);
      XSync(display,False);
      window = 0;
    }
    else if (word == "close") {
      XEvent event = {};
      std::cin >> event.xclient.window;
      event.xclient.type = ClientMessage;
      event.xclient.message_type = XInternAtom(display,"WM_PROTOCOLS",False);
      event.xclient.format = 32;
      event.xclient.data.l[0] = XInternAtom(display,"WM_DELETE_WINDOW",False);
      XSendEvent(display,event.xclient.window,False,0,&event);
      XSync(display,False);
    }
    else if (word == "size") {
      uint32_t w, h;
      std::cin >> w >> h;
      gui->adjust_size(plugin,&w,&h);
      XResizeWindow(display,window,w,h);
      XSync(display,False);
      gui->set_size(plugin,w,h);
      printf("size %u x %u\n",w,h);
    }
    else if (word == "wait")  { int ms; std::cin >> ms; pump(ms); }
    else if (word == "input") { float x; std::cin >> x; level = x; is_hits = false; }
    else if (word == "hits")  { float x; std::cin >> x; level = x; is_hits = true; }
    else if (word == "restarts") { printf("restarts %i\n",num_restarts.load()); }
    else if (word == "dirty") { printf("dirty %i\n",num_dirty.load()); }
    else if (word == "peak")  { printf("peak %.3f\n",peak.exchange(0.0f)); }
    else if (word == "save") {
      std::string path, text;
      std::cin >> path;
      clap_ostream_t stream = { &text, streamWrite };
      bool ok = state->save(plugin,&stream);
      std::ofstream(path,std::ios::binary) << text;
      printf("save %s, %i bytes\n",ok ? "ok" : "failed",(int)text.size());
    }
    else if (word == "load") {
      std::string path;
      std::cin >> path;
      std::ifstream file(path,std::ios::binary);
      Reader reader = { std::string(std::istreambuf_iterator<char>(file),{}), 0 };
      clap_istream_t stream = { &reader, streamRead };
      printf("load %s\n",state->load(plugin,&stream) ? "ok" : "failed");
    }
    else if (word == "param") {
      clap_event_param_value_t event = {};
      uint32_t index;
      std::cin >> index >> event.value;
      clap_param_info_t info;
      params->get_info(plugin,index,&info);
      event.header.size = sizeof(event);
      event.header.type = CLAP_EVENT_PARAM_VALUE;
      event.param_id = info.id;
      event.cookie = info.cookie;
      event.note_id = event.port_index = event.channel = event.key = -1;
      std::lock_guard<std::mutex> lock(event_mutex);
      Event item;
      item.param = event;
      waiting.push_back(item);
    }
    else if ((word == "mapping") || (word == "automation")) {      // the number of a param, what, and a color or "-"
      const clap_plugin_param_indication_t* signs = (const clap_plugin_param_indication_t*)plugin->get_extension(plugin,CLAP_EXT_PARAM_INDICATION);
      uint32_t id;
      std::string what, text;
      std::cin >> id >> what >> text;
      uint32_t number = strtoul(text.c_str(),nullptr,16);
      clap_color_t color = { 255, (uint8_t)(number >> 16), (uint8_t)(number >> 8), (uint8_t)number };
      const clap_color_t* used = (text == "-") ? nullptr : &color;
      const char* label = (what == "?") ? nullptr : what.c_str();        // a controller without a name
      if (!signs) printf("no signs\n");
      else if (word == "automation") signs->set_automation(plugin,id,atoi(what.c_str()),used);
      else signs->set_mapping(plugin,id,what != "off",used,label,label ? "Encoder 1 on the desk" : nullptr);
    }
    else if (word == "track") {                       // a name and a color, or "-"
      std::string name, text;
      std::cin >> name >> text;
      uint32_t number = strtoul(text.c_str(),nullptr,16);
      snprintf(track.name,sizeof(track.name),"%s",name.c_str());
      track.color = { 255, (uint8_t)(number >> 16), (uint8_t)(number >> 8), (uint8_t)number };
      track.flags = CLAP_TRACK_INFO_HAS_TRACK_NAME | ((text == "-") ? 0 : CLAP_TRACK_INFO_HAS_TRACK_COLOR);
      const clap_plugin_track_info_t* info = (const clap_plugin_track_info_t*)plugin->get_extension(plugin,CLAP_EXT_TRACK_INFO);
      if (info) info->changed(plugin);
      else printf("no track info\n");
    }
    else if (word == "pixels") {                      // how many there are of a color
      std::string text;
      std::cin >> text;
      XWindowAttributes size;
      XGetWindowAttributes(display,window,&size);
      XImage* image = XGetImage(display,window,0,0,size.width,size.height,AllPlanes,ZPixmap);
      int count = 0;
      for (int y=0; image && (y<size.height); y++) {
        for (int x=0; x<size.width; x++) if ((XGetPixel(image,x,y) & 0xffffff) == strtoul(text.c_str(),nullptr,16)) count++;
      }
      if (image) XDestroyImage(image);
      printf("pixels %s: %i\n",text.c_str(),count);
    }
    else if (word == "note") {
      Event item = {};
      item.note.header.size = sizeof(item.note);
      item.note.note_id = -1;
      std::cin >> item.note.key >> item.note.velocity;
      item.note.header.type = (item.note.velocity > 0.0) ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
      std::lock_guard<std::mutex> lock(event_mutex);
      waiting.push_back(item);
    }
    else if (word == "params") {
      int count;
      std::cin >> count;
      for (int i=0; i<count; i++) {
        clap_param_info_t info;
        double value = 0.0;
        char text[64] = "";
        params->get_info(plugin,i,&info);
        params->get_value(plugin,info.id,&value);
        params->value_to_text(plugin,info.id,value,text,sizeof(text));
        printf("param %i: %s = %.4f (%s)\n",i,info.name,value,text);
      }
      printf("rescans %i, changes %i\n",num_rescans.load(),num_changes.load());
    }
    else printf("unknown: %s\n",word.c_str());
    fflush(stdout);
    pump(0);
  }

  want_quit = true;
  audio.join();
  if (window) { gui->hide(plugin); gui->destroy(plugin); }
  plugin->deactivate(plugin);
  plugin->destroy(plugin);
  entry->deinit();
  printf("bye, %i bad samples\n",num_bad.load());
  return (num_bad > 0) ? 1 : 0;
}
