/*
  a very small vst3 host, for testing src/vst3/smie_vst3.h

    smie_vst3_host <file.vst3> sound <file.wav>       plays the same as smie_host, which wrote the .wav. it must sound the same
    smie_vst3_host <file.vst3> window <ms> [number]   shows the window of plugin <number>, and prints what is done there
*/

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#include <dlfcn.h>
#include <X11/Xlib.h>
#include "vst3/vst3_c_api.h"

static const int RATE  = 48000;
static const int BLOCK = 480;

static int failed = 0;
static void check(bool AOk, const char* AText) { if (!AOk) { printf("FAILED: %s\n",AText); failed++; } }

//----------------------------------------------------------------------
// what the plugin wants from a host. nothing here is deleted
//----------------------------------------------------------------------

typedef Steinberg_tresult Result;
typedef Steinberg_uint32 Count;

static int references = 0;      // must be 0 at the end

static Result noInterface(void*, const Steinberg_TUID, void** AResult) { *AResult = nullptr; return Steinberg_kNoInterface; }
static Count addRef(void*) { return ++references + 1; }
static Count release(void*) { return --references + 1; }

// parameter changes: one parameter, one point

struct Change { uint32_t id; int time; double value; };
static std::vector<Change> changes;

struct Queue { const void* vtbl; int index; };

static const Steinberg_Vst_IParamValueQueueVtbl queue_vtbl = {
  noInterface, addRef, release,
  [](void* q) { return (Steinberg_Vst_ParamID)changes[((Queue*)q)->index].id; },
  [](void*) { return (Steinberg_int32)1; },
  [](void* q, Steinberg_int32, Steinberg_int32* time, double* value) { *time = changes[((Queue*)q)->index].time; *value = changes[((Queue*)q)->index].value; return (Result)0; },
  [](void*, Steinberg_int32, double, Steinberg_int32*) { return (Result)1; }
};

static const Steinberg_Vst_IParameterChangesVtbl changes_vtbl = {
  noInterface, addRef, release,
  [](void*) { return (Steinberg_int32)changes.size(); },
  [](void*, Steinberg_int32 index) { static Queue queue; queue = { &queue_vtbl, index }; return (Steinberg_Vst_IParamValueQueue*)&queue; },
  [](void*, const Steinberg_Vst_ParamID*, Steinberg_int32*) { return (Steinberg_Vst_IParamValueQueue*)nullptr; }
};

// notes

static std::vector<Steinberg_Vst_Event> events;

static const Steinberg_Vst_IEventListVtbl events_vtbl = {
  noInterface, addRef, release,
  [](void*) { return (Steinberg_int32)events.size(); },
  [](void*, Steinberg_int32 index, Steinberg_Vst_Event* event) { *event = events[index]; return (Result)0; },
  [](void*, Steinberg_Vst_Event*) { return (Result)1; }
};

// a stream that reads and writes only a little at a time

struct Stream { const void* vtbl; std::string text; size_t pos; };

static const Steinberg_IBStreamVtbl stream_vtbl = {
  noInterface, addRef, release,
  [](void* s, void* data, Steinberg_int32 size, Steinberg_int32* done) {
    Stream* stream = (Stream*)s;
    int count = std::min(std::min((size_t)size,(size_t)100),stream->text.size() - stream->pos);
    memcpy(data,stream->text.data() + stream->pos,count);
    stream->pos += count;
    if (done) *done = count;
    return (Result)0;
  },
  [](void* s, void* data, Steinberg_int32 size, Steinberg_int32* done) {
    int count = std::min(size,100);
    ((Stream*)s)->text.append((const char*)data,count);
    if (done) *done = count;
    return (Result)0;
  },
  [](void*, Steinberg_int64, Steinberg_int32, Steinberg_int64*) { return (Result)1; },
  [](void*, Steinberg_int64*) { return (Result)1; }
};

// the handler gets the knobs that are moved in the window

static int num_begin = 0, num_edit = 0, num_end = 0, restart_flags = 0;
static uint32_t edit_id = 0;
static double edit_value = 0.0;
static std::thread::id main_thread;

// it can also be told that there is something new to save

static int num_dirty = 0;

static const Steinberg_Vst_IComponentHandler2Vtbl handler2_vtbl = {
  noInterface, addRef, release,
  [](void*, Steinberg_TBool state) {
    check(std::this_thread::get_id() == main_thread,"setDirty must come from the main thread");
    num_dirty += state;
    return (Result)0;
  },
  [](void*, Steinberg_FIDString) { return (Result)0; },
  [](void*) { return (Result)0; },
  [](void*) { return (Result)0; }
};

static const void* component_handler2 = &handler2_vtbl;

static Result findHandler2(void* AThis, const Steinberg_TUID AId, void** AObject) {
  if (memcmp(AId,Steinberg_Vst_IComponentHandler2_iid,16) != 0) return noInterface(AThis,AId,AObject);
  *AObject = &component_handler2;
  addRef(AThis);
  return (Result)0;
}

static const Steinberg_Vst_IComponentHandlerVtbl handler_vtbl = {
  findHandler2, addRef, release,
  [](void*, Steinberg_Vst_ParamID) { num_begin++; return (Result)0; },
  [](void*, Steinberg_Vst_ParamID id, double value) {
    check(std::this_thread::get_id() == main_thread,"edits must come from the main thread");
    check(num_begin == num_end + 1,"an edit must be between begin and end");
    num_edit++;
    edit_id = id;
    edit_value = value;
    return (Result)0;
  },
  [](void*, Steinberg_Vst_ParamID) { num_end++; return (Result)0; },
  [](void*, Steinberg_int32 flags) { restart_flags |= flags; return (Result)0; }
};

// the frame around the window has the timer

static Steinberg_Linux_ITimerHandler* timer = nullptr;

static const Steinberg_Linux_IRunLoopVtbl loop_vtbl = {
  noInterface, addRef, release,
  [](void*, Steinberg_Linux_IEventHandler*, int) { return (Result)0; },
  [](void*, Steinberg_Linux_IEventHandler*) { return (Result)0; },
  [](void*, Steinberg_Linux_ITimerHandler* handler, Steinberg_uint64) { timer = handler; return (Result)0; },
  [](void*, Steinberg_Linux_ITimerHandler*) { timer = nullptr; return (Result)0; }
};

static const void* run_loop = &loop_vtbl;

static const Steinberg_IPlugFrameVtbl frame_vtbl = {
  [](void*, const Steinberg_TUID id, void** result) {
    bool ok = (memcmp(id,Steinberg_Linux_IRunLoop_iid,16) == 0);
    *result = ok ? &run_loop : nullptr;
    if (ok) references++;
    return (Result)(ok ? Steinberg_kResultOk : Steinberg_kNoInterface);
  },
  addRef, release,
  [](void*, Steinberg_IPlugView*, Steinberg_ViewRect*) { return (Result)0; }
};

static const void* parameter_changes  = &changes_vtbl;
static std::vector<Steinberg_Vst_Event> sent;       // what comes out

static const Steinberg_Vst_IEventListVtbl sent_vtbl = {
  noInterface, addRef, release,
  [](void*) { return (Steinberg_int32)sent.size(); },
  [](void*, Steinberg_int32 index, Steinberg_Vst_Event* event) { *event = sent[index]; return (Result)0; },
  [](void*, Steinberg_Vst_Event* event) { sent.push_back(*event); return (Result)0; }
};

static const void* event_list         = &events_vtbl;
static const void* sent_list          = &sent_vtbl;
static const void* component_handler  = &handler_vtbl;
static const void* plug_frame         = &frame_vtbl;

//----------------------------------------------------------------------
// one plugin
//----------------------------------------------------------------------

struct Plugin {

  Steinberg_Vst_IComponent*       component   = nullptr;
  Steinberg_Vst_IAudioProcessor*  processor   = nullptr;
  Steinberg_Vst_IEditController*  controller  = nullptr;
  int                             num_inputs  = 0;
  bool                            has_notes   = false;
  std::vector<float>              sound       = {};       // left only
  int                             num_outputs = 1;        // how many we take
  float                           loudest[8]  = {0};      // in each of them

  template <class T> void query(const Steinberg_TUID AId, T** AResult) { component->lpVtbl->queryInterface(component,AId,(void**)AResult); }

  bool create(Steinberg_IPluginFactory* AFactory, int AIndex, int ABlock) {
    Steinberg_PClassInfo info;
    if (AFactory->lpVtbl->getClassInfo(AFactory,AIndex,&info) != 0) return false;
    if (AFactory->lpVtbl->createInstance(AFactory,info.cid,Steinberg_Vst_IComponent_iid,(void**)&component) != 0) return false;
    if (component->lpVtbl->initialize(component,nullptr) != 0) return false;
    query(Steinberg_Vst_IAudioProcessor_iid,&processor);
    query(Steinberg_Vst_IEditController_iid,&controller);
    if (!processor || !controller) return false;
    controller->lpVtbl->setComponentHandler(controller,(Steinberg_Vst_IComponentHandler*)&component_handler);
    num_inputs = component->lpVtbl->getBusCount(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kInput);
    has_notes = component->lpVtbl->getBusCount(component,Steinberg_Vst_MediaTypes_kEvent,Steinberg_Vst_BusDirections_kInput) > 0;
    Steinberg_Vst_ProcessSetup setup = { Steinberg_Vst_ProcessModes_kRealtime, Steinberg_Vst_SymbolicSampleSizes_kSample32, ABlock, (double)RATE };
    if (processor->lpVtbl->setupProcessing(processor,&setup) != 0) return false;
    if (component->lpVtbl->setActive(component,1) != 0) return false;
    processor->lpVtbl->setProcessing(processor,1);
    return true;
  }

  // the in and out buffers are the same, as in some hosts

  void process(int AFrames, float AInput = 0.0f, float ASide = 0.0f) {
    std::vector<float> left(AFrames,0.0f), right(AFrames,0.0f);
    left[0] = right[0] = AInput;
    float* channels[2] = { left.data(), right.data() };
    Steinberg_Vst_AudioBusBuffers buffers = {};
    buffers.numChannels = 2;
    buffers.Steinberg_Vst_AudioBusBuffers_channelBuffers32 = channels;
    std::vector<float> side(AFrames,ASide);
    float* side_channels[2] = { side.data(), side.data() };
    Steinberg_Vst_AudioBusBuffers inputs[2] = { buffers, buffers };
    inputs[1].Steinberg_Vst_AudioBusBuffers_channelBuffers32 = side_channels;
    std::vector<float> others(AFrames * 14,0.0f);
    float* other_channels[14];
    for (int i=0; i<14; i++) other_channels[i] = &others[i * AFrames];
    Steinberg_Vst_AudioBusBuffers outputs[8] = { buffers };
    for (int i=1; i<8; i++) {
      outputs[i].numChannels = 2;
      outputs[i].Steinberg_Vst_AudioBusBuffers_channelBuffers32 = other_channels + (i - 1) * 2;
    }
    Steinberg_Vst_ProcessData data = {};
    data.numSamples = AFrames;
    data.numInputs = num_inputs;
    data.numOutputs = num_outputs;
    data.inputs = num_inputs ? inputs : nullptr;
    data.outputs = outputs;
    data.inputParameterChanges = (Steinberg_Vst_IParameterChanges*)&parameter_changes;
    data.inputEvents = (Steinberg_Vst_IEventList*)&event_list;
    data.outputEvents = (Steinberg_Vst_IEventList*)&sent_list;
    check(processor->lpVtbl->process(processor,&data) == 0,"process");
    for (int i=0; i<8; i++) for (int j=0; j<AFrames; j++) loudest[i] = fmaxf(loudest[i],fabsf((i == 0) ? left[j] : others[(i - 1) * 2 * AFrames + j]));
    changes.clear();
    events.clear();
    sound.insert(sound.end(),left.begin(),left.end());
  }

  void destroy() {
    processor->lpVtbl->setProcessing(processor,0);
    component->lpVtbl->setActive(component,0);
    component->lpVtbl->terminate(component);
    controller->lpVtbl->release(controller);
    processor->lpVtbl->release(processor);
    check(component->lpVtbl->release(component) == 0,"nobody should have the plugin any more");
  }

};

//----------

static void note(bool AIsOn, int AKey, int AId) {
  Steinberg_Vst_Event event = {};
  event.type = AIsOn ? Steinberg_Vst_Event_EventTypes_kNoteOnEvent : Steinberg_Vst_Event_EventTypes_kNoteOffEvent;
  if (AIsOn) { event.Steinberg_Vst_Event_noteOn.pitch = AKey; event.Steinberg_Vst_Event_noteOn.velocity = 1.0f; event.Steinberg_Vst_Event_noteOn.noteId = AId; }
  else { event.Steinberg_Vst_Event_noteOff.pitch = AKey; event.Steinberg_Vst_Event_noteOff.noteId = AId; }
  events.push_back(event);
}

static void expression(int AType, int AId, double AValue) {
  Steinberg_Vst_Event event = {};
  event.type = Steinberg_Vst_Event_EventTypes_kNoteExpressionValueEvent;
  event.Steinberg_Vst_Event_noteExpressionValue.typeId = AType;
  event.Steinberg_Vst_Event_noteExpressionValue.noteId = AId;
  event.Steinberg_Vst_Event_noteExpressionValue.value = AValue;
  events.push_back(event);
}

// roughly the pitch, from how much the sound looks like itself a bit later

static double findPitch(const std::vector<float>& ASound, int AFrom, int ASize) {
  double best = 0.0;
  int best_lag = 0;
  for (int lag=RATE/1000; lag<RATE/60; lag++) {
    double same = 0.0, a = 1e-9, b = 1e-9;
    for (int i=0; i<ASize; i++) {
      double x = ASound[AFrom + i], y = ASound[AFrom + i + lag];
      same += x * y;
      a += x * x;
      b += y * y;
    }
    same /= sqrt(a * b);
    if (same > best + 0.02) { best = same; best_lag = lag; }
  }
  return best_lag ? (double)RATE / best_lag : 0.0;
}

//----------------------------------------------------------------------

static void testTail(Steinberg_IPluginFactory* AFactory) {
  Plugin plugin;
  if (!plugin.create(AFactory,0,BLOCK)) { check(false,"create"); return; }
  plugin.process(BLOCK);
  printf("tail %u\n",plugin.processor->lpVtbl->getTailSamples(plugin.processor));
  plugin.destroy();
}

//----------

// the second input should turn the first one down, and it is off until the host turns it on

static void testSide(Steinberg_IPluginFactory* AFactory) {
  Plugin plugin;
  if (!plugin.create(AFactory,0,BLOCK)) { check(false,"create"); return; }
  check(plugin.num_inputs == 2,"two inputs");
  Steinberg_Vst_BusInfo info = {};
  Steinberg_Vst_IComponent* component = plugin.component;
  check(component->lpVtbl->getBusInfo(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kInput,0,&info) == 0,"the first input");
  check((info.busType == Steinberg_Vst_BusTypes_kMain) && (info.flags & Steinberg_Vst_BusInfo_BusFlags_kDefaultActive),"the first is the main one");
  check(component->lpVtbl->getBusInfo(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kInput,1,&info) == 0,"the second input");
  check((info.busType == Steinberg_Vst_BusTypes_kAux) && !(info.flags & Steinberg_Vst_BusInfo_BusFlags_kDefaultActive) && (info.name[0] == 'S'),"the second is a sidechain");
  check(component->lpVtbl->activateBus(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kInput,1,1) == 0,"turning it on");
  float loud[3] = {0};
  for (int i=0; i<3; i++) {                                       // silent, loud, and not there
    if (i == 2) plugin.num_inputs = 1;
    for (int block=0; block<RATE/BLOCK; block++) plugin.process(BLOCK,0.01f,(i == 0) ? 0.0f : 1.0f);
    for (int j=RATE/2; j<RATE/BLOCK*BLOCK; j++) loud[i] = fmaxf(loud[i],fabsf(plugin.sound[j]));
    plugin.sound.clear();
  }
  printf("vst3 sidechain: silent %.4f, loud %.4f, not there %.4f\n",loud[0],loud[1],loud[2]);
  check(fabsf(loud[0] - 0.01f) < 0.0005f,"it should do nothing when the sidechain is silent");
  check(loud[1] < 0.002f,"it doesn't listen to the sidechain");
  check(fabsf(loud[2] - 0.01f) < 0.0005f,"it should work without a sidechain");
  plugin.destroy();
}

//----------

// the drums: one key each, and one output each

static void testOutputs(Steinberg_IPluginFactory* AFactory) {
  const int keys[3] = { 36, 38, 42 };
  for (int given : { 3, 1 }) {
    for (int drum=0; drum<3; drum++) {
      Plugin plugin;
      if (!plugin.create(AFactory,0,BLOCK)) { check(false,"create"); return; }
      Steinberg_Vst_IComponent* component = plugin.component;
      check(component->lpVtbl->getBusCount(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kOutput) == 3,"three outputs");
      for (int i=0; i<3; i++) {
        Steinberg_Vst_BusInfo info = {};
        check(component->lpVtbl->getBusInfo(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kOutput,i,&info) == 0,"an output");
        check((info.busType == ((i == 0) ? Steinberg_Vst_BusTypes_kMain : Steinberg_Vst_BusTypes_kAux)) && (info.channelCount == 2),"only the first is the main one");
        if ((i > 0) && (i < given)) check(component->lpVtbl->activateBus(component,Steinberg_Vst_MediaTypes_kAudio,Steinberg_Vst_BusDirections_kOutput,i,1) == 0,"turning it on");
      }
      plugin.num_outputs = given;
      note(true,keys[drum],1);
      for (int i=0; i<50; i++) plugin.process(BLOCK);
      printf("vst3, %i outputs, key %i: %.3f %.3f %.3f\n",given,keys[drum],plugin.loudest[0],plugin.loudest[1],plugin.loudest[2]);
      for (int i=0; i<8; i++) check(((i == drum) && (i < given)) ? (plugin.loudest[i] > 0.05f) : (plugin.loudest[i] == 0.0f),"each drum should be in its own output");
      plugin.destroy();
    }
  }
}

//----------

// each key should be a chord

static void testSends(Steinberg_IPluginFactory* AFactory) {
  Plugin plugin;
  if (!plugin.create(AFactory,0,BLOCK)) { check(false,"create"); return; }
  Steinberg_Vst_IComponent* component = plugin.component;
  check(component->lpVtbl->getBusCount(component,Steinberg_Vst_MediaTypes_kEvent,Steinberg_Vst_BusDirections_kOutput) == 1,"notes should go out");
  plugin.num_outputs = 0;
  for (int part=0; part<2; part++) {
    note(part == 0,60,1);
    if (part == 0) expression(Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID,1,0.5 + 0.25 / 240.0);
    sent.clear();
    int num_bends = 0;
    std::vector<int> ids;                         // of the notes that have begun
    for (int i=0; i<20; i++) plugin.process(BLOCK);
    std::string found;
    for (const Steinberg_Vst_Event& event : sent) {
      if (event.type == Steinberg_Vst_Event_EventTypes_kNoteOnEvent) found += "on " + std::to_string(event.Steinberg_Vst_Event_noteOn.pitch) + " ";
      if (event.type == Steinberg_Vst_Event_EventTypes_kNoteOnEvent) ids.push_back(event.Steinberg_Vst_Event_noteOn.noteId);
      if (event.type == Steinberg_Vst_Event_EventTypes_kNoteExpressionValueEvent) {
        const Steinberg_Vst_NoteExpressionValueEvent& change = event.Steinberg_Vst_Event_noteExpressionValue;
        check(std::find(ids.begin(),ids.end(),change.noteId) != ids.end(),"a bend should belong to a note");
        if ((change.typeId == Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID) && (fabs(change.value - 0.5 - 0.25 / 240.0) < 1e-5)) num_bends++;
      }
      if (event.type == Steinberg_Vst_Event_EventTypes_kNoteOffEvent) found += "off " + std::to_string(event.Steinberg_Vst_Event_noteOff.pitch) + " ";
      if (event.type == Steinberg_Vst_Event_EventTypes_kLegacyMIDICCOutEvent) found += "cc " + std::to_string(event.Steinberg_Vst_Event_midiCCOut.controlNumber) + " " + std::to_string(event.Steinberg_Vst_Event_midiCCOut.value) + " ";
    }
    printf("vst3 sent: %s\n",found.c_str());
    for (const char* key : { "60 ", "64 ", "67 " }) check(found.find(std::string(part ? "off " : "on ") + key) != std::string::npos,"the notes of the chord");
    if (part == 0) check(num_bends == 3,"bend for each note");
    if (part == 0) check(found.find("cc 1 0 ") != std::string::npos,"where the wheel is");
  }
  plugin.destroy();
}

//----------

static void testSound(Steinberg_IPluginFactory* AFactory, const char* AWav) {
  Plugin plugin;
  if (!plugin.create(AFactory,0,BLOCK)) { check(false,"create"); return; }
  bool is_effect = (plugin.num_inputs > 0);
  Steinberg_Vst_ParameterInfo info;
  Steinberg_Vst_IEditController* controller = plugin.controller;
  check(controller->lpVtbl->getParameterInfo(controller,0,&info) == 0,"the first parameter");

  // like smie_host

  int num_blocks = 2 * RATE / BLOCK;
  double normal = 0.0;
  Steinberg_char16 text[8] = {0};
  for (int i=0; i<3; i++) text[i] = (is_effect ? "0.1" : "440")[i];
  check(controller->lpVtbl->getParamValueByString(controller,info.id,text,&normal) == 0,"a value from text");
  for (int block=0; block<num_blocks; block++) {
    if (block == num_blocks / 2) changes.push_back({ info.id, 100, normal });
    if (!is_effect && plugin.has_notes && (block == 0)) note(true,57,1);
    if (!is_effect && plugin.has_notes && (block == num_blocks * 3 / 4)) note(false,57,1);
    plugin.process(BLOCK,(block % (num_blocks / 2)) == 0 ? 1.0f : 0.0f);
  }
  std::vector<float> wav(plugin.sound.size() * 2);
  FILE* file = fopen(AWav,"rb");
  size_t count = 0;
  if (file) { fseek(file,44,SEEK_SET); count = fread(wav.data(),4,wav.size(),file); fclose(file); }
  check(count == wav.size(),"the wav file from smie_host");
  float worst = 0.0f;
  for (size_t i=0; i<plugin.sound.size(); i++) worst = std::max(worst,fabsf(plugin.sound[i] - wav[i * 2]));
  check(worst < 1e-4f,"it should sound the same as the clap plugin");

  // the state goes to another one

  Stream stream = { &stream_vtbl, "", 0 };
  check(plugin.component->lpVtbl->getState(plugin.component,(Steinberg_IBStream*)&stream) == 0,"getState");
  Plugin other;
  check(other.create(AFactory,0,BLOCK),"create another one");
  check(fabs(other.controller->lpVtbl->getParamNormalized(other.controller,info.id) - normal) > 0.01,"it should begin with the default value");
  check(other.component->lpVtbl->setState(other.component,(Steinberg_IBStream*)&stream) == 0,"setState");
  check(fabs(other.controller->lpVtbl->getParamNormalized(other.controller,info.id) - normal) < 1e-6,"the state should have the value");
  Stream bad = { &stream_vtbl, "not a state", 0 };
  other.component->lpVtbl->setState(other.component,(Steinberg_IBStream*)&bad);
  other.destroy();

  // the name and the color of the track

  Steinberg_Vst_ChannelContext_IInfoListener* channel = nullptr;
  plugin.query(Steinberg_Vst_ChannelContext_IInfoListener_iid,&channel);
  check(channel != nullptr,"channel info");
  if (channel) {
    static int num_read = 0;
    static Steinberg_Vst_IAttributeListVtbl list = {};
    list.getInt = [](void*, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_int64* value) { if (strcmp(id,"channel color")) return (Steinberg_tresult)1; *value = 0xff12ef34; num_read++; return (Steinberg_tresult)0; };
    list.getString = [](void*, Steinberg_Vst_IAttributeList_AttrID id, Steinberg_Vst_TChar* text, Steinberg_uint32) { if (strcmp(id,"channel name")) return (Steinberg_tresult)1; text[0] = 'A'; text[1] = 0xe5; text[2] = 0; num_read++; return (Steinberg_tresult)0; };
    Steinberg_Vst_IAttributeList attributes = { &list };
    check((channel->lpVtbl->setChannelContextInfos(channel,&attributes) == 0) && (num_read == 2),"track name and color");
    check(channel->lpVtbl->setChannelContextInfos(channel,nullptr) != 0,"no track info");
    channel->lpVtbl->release(channel);
  }

  // the pitch bend, for the whole channel and for one note

  Steinberg_Vst_IMidiMapping* mapping = nullptr;
  plugin.query(Steinberg_Vst_IMidiMapping_iid,&mapping);
  Steinberg_Vst_ParamID bend = 0;
  check(mapping != nullptr,"midi mapping");
  bool has_bend = mapping && (mapping->lpVtbl->getMidiControllerAssignment(mapping,0,0,Steinberg_Vst_ControllerNumbers_kPitchBend,&bend) == 0);
  check(has_bend == plugin.has_notes,"pitch bend");
  Steinberg_Vst_ParamID volume = 0;
  bool has_volume = mapping && (mapping->lpVtbl->getMidiControllerAssignment(mapping,0,2,7,&volume) == 0);
  check((has_volume == plugin.has_notes) && (!has_volume || (volume != bend)),"midi controller 7");
  if (mapping) mapping->lpVtbl->release(mapping);
  bool is_synth = strstr(AWav,"synth") || strstr(AWav,"lead");
  if (is_synth) {
    double pitch[4];
    for (int i=0; i<4; i++) {
      size_t begin = plugin.sound.size();
      for (int block=0; block<100; block++) {
        if (block == 0) note(true,57,10 + i);
        if ((block == 0) && (i == 1)) changes.push_back({ bend, 0, 1.0 });
        if ((block == 0) && (i == 2)) { changes.push_back({ bend, 0, 0.5 }); expression(Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID,10 + i,0.5 + 7.0 / 240.0); }
        if (block == 60) note(false,57,10 + i);
        plugin.process(BLOCK);
      }
      pitch[i] = findPitch(plugin.sound,begin + RATE / 3,2048);
    }
    printf("pitch %.1f, bend %.1f, one note %.1f, after %.1f\n",pitch[0],pitch[1],pitch[2],pitch[3]);
    check(fabs(pitch[1] / pitch[0] - pow(2.0,2.0 / 12.0)) < 0.02,"the pitch bend should be two semitones");
    check(fabs(pitch[2] / pitch[0] - pow(2.0,7.0 / 12.0)) < 0.02,"the note should be bent seven semitones");
    check(fabs(pitch[3] / pitch[0] - 1.0) < 0.01,"the next note should not be bent");
  }
  plugin.destroy();
}

//----------------------------------------------------------------------

static void testWindow(Steinberg_IPluginFactory* AFactory, int AMs, int ANumber) {
  Plugin plugin;
  if (!plugin.create(AFactory,ANumber,BLOCK)) { check(false,"create"); return; }
  Steinberg_IPlugView* view = plugin.controller->lpVtbl->createView(plugin.controller,"editor");
  if (!view) { check(false,"there is no window"); return; }
  Display* display = XOpenDisplay(nullptr);
  Steinberg_ViewRect rect = {};
  check(view->lpVtbl->getSize(view,&rect) == 0,"the size");
  Window window = XCreateSimpleWindow(display,DefaultRootWindow(display),0,0,rect.right,rect.bottom,0,0,0);
  XStoreName(display,window,"smie_vst3_host");
  XMapWindow(display,window);
  XSync(display,False);
  view->lpVtbl->setFrame(view,(Steinberg_IPlugFrame*)&plug_frame);
  check(view->lpVtbl->attached(view,(void*)window,Steinberg_kPlatformTypeX11EmbedWindowID) == 0,"attached");
  check(timer != nullptr,"it should want a timer");
  printf("window %i x %i\n",rect.right,rect.bottom);
  fflush(stdout);
  std::atomic<bool> quit { false };
  std::thread audio([&]() {
    while (!quit) { plugin.process(BLOCK); plugin.sound.clear(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  });
  for (int i=0; i<AMs; i+=20) {
    if (timer) timer->lpVtbl->onTimer(timer);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  printf("edits %i, last: parameter %u = %.3f, now %.3f, restart flags %i, dirty %i\n",num_edit,edit_id,edit_value,
    plugin.controller->lpVtbl->getParamNormalized(plugin.controller,edit_id),restart_flags,num_dirty);
  check(num_begin == num_end,"every begin needs an end");
  Steinberg_ViewRect size = { 0, 0, rect.right + 100, rect.bottom + 50 };
  if (view->lpVtbl->canResize(view) == 0) {
    check(view->lpVtbl->checkSizeConstraint(view,&size) == 0,"checkSizeConstraint");
    XResizeWindow(display,window,size.right,size.bottom);
    XSync(display,False);
    check(view->lpVtbl->onSize(view,&size) == 0,"onSize");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    Steinberg_ViewRect now = {};
    view->lpVtbl->getSize(view,&now);
    check((now.right == size.right) && (now.bottom == size.bottom),"the new size");
  }
  quit = true;
  audio.join();
  view->lpVtbl->removed(view);
  check(timer == nullptr,"the timer should be gone");
  check(view->lpVtbl->release(view) == 0,"nobody should have the window any more");
  XDestroyWindow(display,window);
  XCloseDisplay(display);
  plugin.destroy();
}

//----------------------------------------------------------------------

// the presets are a list of programs, and a parameter that chooses one

static void testPresets(Steinberg_IPluginFactory* AFactory) {
  Plugin plugin, other;
  if (!plugin.create(AFactory,0,BLOCK) || !other.create(AFactory,0,BLOCK)) { check(false,"create"); return; }
  auto get = [](Plugin& APlugin, uint32_t AId) { return APlugin.controller->lpVtbl->getParamNormalized(APlugin.controller,AId); };
  auto set = [](Plugin& APlugin, uint32_t AId, double AValue) { APlugin.controller->lpVtbl->setParamNormalized(APlugin.controller,AId,AValue); };
  auto read = [](Steinberg_char16* AText) { std::string text; for (; *AText; AText++) text += (char)*AText; return text; };
  Steinberg_Vst_IUnitInfo* units = nullptr;
  plugin.query(Steinberg_Vst_IUnitInfo_iid,&units);
  if (!units) { check(false,"there should be a list of programs"); return; }
  Steinberg_Vst_ProgramListInfo list = {};
  check(units->lpVtbl->getProgramListInfo(units,0,&list) == 0,"the list");
  for (int i=0; i<list.programCount; i++) {
    Steinberg_Vst_String128 name = {0};
    check(units->lpVtbl->getProgramName(units,list.id,i,name) == 0,"the name of a program");
    printf("%s, ",read(name).c_str());
  }
  printf("\n");
  units->lpVtbl->release(units);
  Steinberg_Vst_ParameterInfo program = {}, first = {};
  int count = plugin.controller->lpVtbl->getParameterCount(plugin.controller);
  plugin.controller->lpVtbl->getParameterInfo(plugin.controller,0,&first);
  for (int i=0; (i<count) && !(program.flags & Steinberg_Vst_ParameterInfo_ParameterFlags_kIsProgramChange); i++) plugin.controller->lpVtbl->getParameterInfo(plugin.controller,i,&program);
  check((program.stepCount == list.programCount - 1) && (get(plugin,program.id) == 0.0),"the parameter for it");
  double before = get(plugin,first.id);
  restart_flags = 0;
  set(plugin,program.id,1.0);
  double after = get(plugin,first.id);
  check((after != before) && (get(plugin,program.id) == 1.0),"the last preset");
  check(restart_flags & Steinberg_Vst_RestartFlags_kParamValuesChanged,"the host should be told");
  printf("%.4f, then %.4f\n",before,after);

  // a knob is changed after that, and the project is saved. when it is loaded, the host can send the program again

  changes.push_back({ first.id, 0, 0.9 });
  set(plugin,first.id,0.9);
  plugin.process(BLOCK);
  Stream stream = { &stream_vtbl, "", 0 };
  plugin.component->lpVtbl->getState(plugin.component,(Steinberg_IBStream*)&stream);
  check(other.component->lpVtbl->setState(other.component,(Steinberg_IBStream*)&stream) == 0,"setState");
  check((get(other,program.id) == 1.0) && (fabs(get(other,first.id) - 0.9) < 1e-6),"the program and the knob");
  changes.push_back({ program.id, 0, 1.0 });
  other.process(BLOCK);
  set(other,program.id,1.0);
  check(fabs(get(other,first.id) - 0.9) < 1e-6,"the same program again doesn't change anything");
  changes.push_back({ program.id, 0, 1.0 / program.stepCount });
  other.process(BLOCK);
  set(other,0x7fffffff,0.0);                       // nothing
  set(other,program.id,1.0 / program.stepCount);
  check(fabs(get(other,first.id) - before) < 1e-6,"the first preset");
  plugin.destroy();
  other.destroy();
}

//----------------------------------------------------------------------

int main(int argc, char** argv) {
  if (argc < 3) return 1;
  main_thread = std::this_thread::get_id();
  std::string path;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(argv[1])) if (entry.path().extension() == ".so") path = entry.path().string();
  void* lib = dlopen(path.c_str(),RTLD_NOW | RTLD_LOCAL);
  if (!lib) { printf("%s\n",dlerror()); return 1; }
  bool (*enter)(void*) = (bool (*)(void*))dlsym(lib,"ModuleEntry");
  bool (*leave)() = (bool (*)())dlsym(lib,"ModuleExit");
  Steinberg_IPluginFactory* (*getFactory)() = (Steinberg_IPluginFactory* (*)())dlsym(lib,"GetPluginFactory");
  if (!enter || !leave || !getFactory || !enter(lib)) { printf("not a vst3 plugin\n"); return 1; }
  if (strcmp(argv[2],"sound") == 0) testSound(getFactory(),argv[3]);
  if (strcmp(argv[2],"tail") == 0) testTail(getFactory());
  if (strcmp(argv[2],"presets") == 0) testPresets(getFactory());
  if (strcmp(argv[2],"side") == 0) testSide(getFactory());
  if (strcmp(argv[2],"sends") == 0) testSends(getFactory());
  if (strcmp(argv[2],"outputs") == 0) testOutputs(getFactory());
  if (strcmp(argv[2],"window") == 0) testWindow(getFactory(),atoi(argv[3]),(argc > 4) ? atoi(argv[4]) : 0);
  check(leave(),"ModuleExit");
  check(references == 0,"the plugin should have released everything");
  if (!failed) printf("vst3 %s: ok\n",argv[2]);
  return failed ? 1 : 0;
}
