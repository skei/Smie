#ifndef smie_vst3_included
#define smie_vst3_included
//----------------------------------------------------------------------

/*
  makes a clap plugin into a vst3 plugin too (linux).

  include this in one .cpp file of a library that already is a clap plugin, and it is both:
    name.clap                                        the library
    name.vst3/Contents/x86_64-linux/name.so          the same library

  - the clap plugin is found through clap_entry, so it doesn't matter how it is made
  - vst3 wants an object with many interfaces. here each interface is a small struct (SMIE_Vst3Face)
    with a table of functions, and a pointer back to the plugin
  - vst3 has no midi input. the few midi controllers we want are hidden parameters
  - the presets that the clap plugin tells about (preset discovery, inside the plugin) are a list of
    programs in vst3, with a hidden parameter that chooses one. they are loaded in the main thread
  - vst3_c_api.h is from steinberg (see LICENSE_vst3_c_api.txt)
*/

#include <algorithm>
#include <atomic>
#include <math.h>
#include <new>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <dlfcn.h>

#ifndef CLAP_VERSION_MAJOR        // it is normally included already, and from somewhere else
  #include "clap/clap.h"
#endif
#include "vst3_c_api.h"

#define SMIE_VST3_MAX_EVENTS    4096          // in one block
#define SMIE_VST3_MAX_NOTES     256           // note ids we remember, for the note expressions
#define SMIE_VST3_TIMER_MS      20
#define SMIE_VST3_MIDI_PARAMS   0x40000000    // + channel * 256 + controller
#define SMIE_VST3_PROGRAM_PARAM 0x50000000    // which preset
#define SMIE_VST3_PROGRAM_LIST  1
#define SMIE_VST3_MAX_CHANNELS  16

typedef Steinberg_tresult SMIE_Vst3Result;

static const SMIE_Vst3Result SMIE_VST3_OK     = Steinberg_kResultOk;
static const SMIE_Vst3Result SMIE_VST3_NO     = Steinberg_kResultFalse;
static const SMIE_Vst3Result SMIE_VST3_BAD    = Steinberg_kInvalidArgument;

// 128 is pressure for the whole channel, 129 is the pitch bend

static const int SMIE_VST3_CONTROLLERS[] = {
  1, 2, 4, 5, 7, 8, 10, 11, 12, 13, 16, 17, 18, 19, 64, 65, 66, 67, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
  80, 81, 82, 83, 91, 92, 93, 94, 95, 120, 123, 128, 129
};
#define SMIE_VST3_NUM_CONTROLLERS ((int)(sizeof(SMIE_VST3_CONTROLLERS) / sizeof(int)))

//----------------------------------------------------------------------
// text
//----------------------------------------------------------------------

// ASize = room in ADst, with the 0 at the end

static void SMIE_Vst3FromUtf8(Steinberg_char16* ADst, const char* AText, int ASize) {
  const uint8_t* text = (const uint8_t*)(AText ? AText : "");
  int pos = 0;
  while (*text) {
    uint32_t c = *text++;
    int more = (c >= 0xf0) ? 3 : (c >= 0xe0) ? 2 : (c >= 0xc0) ? 1 : 0;
    if (more) c &= (0x3f >> more);
    for (; more && ((*text & 0xc0) == 0x80); more--) c = (c << 6) | (*text++ & 0x3f);
    if (pos + (c > 0xffff ? 2 : 1) >= ASize) break;
    if (c > 0xffff) {
      ADst[pos++] = 0xd800 + ((c - 0x10000) >> 10);
      ADst[pos++] = 0xdc00 + ((c - 0x10000) & 0x3ff);
    }
    else ADst[pos++] = c;
  }
  ADst[pos] = 0;
}

//----------

static void SMIE_Vst3ToUtf8(char* ADst, const Steinberg_char16* AText, int ASize) {
  int pos = 0;
  while (*AText) {
    uint32_t c = (uint16_t)*AText++;
    uint32_t next = (uint16_t)*AText;
    if ((c >= 0xd800) && (c < 0xdc00) && (next >= 0xdc00) && (next < 0xe000)) {
      c = 0x10000 + ((c - 0xd800) << 10) + (next - 0xdc00);
      AText++;
    }
    int more = (c > 0xffff) ? 3 : (c > 0x7ff) ? 2 : (c > 0x7f) ? 1 : 0;
    if (pos + more + 1 >= ASize) break;
    static const uint8_t first[] = { 0, 0xc0, 0xe0, 0xf0 };
    ADst[pos++] = first[more] | (c >> (6 * more));
    while (more--) ADst[pos++] = 0x80 | ((c >> (6 * more)) & 0x3f);
  }
  ADst[pos] = 0;
}

//----------

static bool SMIE_Vst3IsId(const char* AId, const Steinberg_TUID AOther) { return memcmp(AId,AOther,sizeof(Steinberg_TUID)) == 0; }

// all interfaces begin with these three

struct SMIE_Vst3Unknown { Steinberg_FUnknownVtbl* vtbl; };

template <class T>
static void SMIE_Vst3Release(T** AObject) {
  if (*AObject) ((SMIE_Vst3Unknown*)*AObject)->vtbl->release(*AObject);
  *AObject = nullptr;
}

template <class T>
static void SMIE_Vst3Query(void* AObject, const Steinberg_TUID AId, T** AResult) {
  *AResult = nullptr;
  if (!AObject) return;
  void* result = nullptr;
  if (((SMIE_Vst3Unknown*)AObject)->vtbl->queryInterface(AObject,AId,&result) == SMIE_VST3_OK) *AResult = (T*)result;
}

//----------------------------------------------------------------------
// plugin
//----------------------------------------------------------------------

class SMIE_Vst3Plugin;
class SMIE_Vst3View;

struct SMIE_Vst3Face {
  const void*       vtbl;
  SMIE_Vst3Plugin*  plugin;
};

//----------

union SMIE_Vst3Event {
  clap_event_header_t           header;
  clap_event_note_t             note;
  clap_event_note_expression_t  expression;
  clap_event_param_value_t      param;
  clap_event_midi_t             midi;
};

struct SMIE_Vst3Note {
  int32_t id      = -1;
  int16_t channel = -1;
  int16_t key     = -1;
};

// from the plugin to the host. set in the audio thread, read in the main thread

struct SMIE_Vst3Edit {
  std::atomic<double> value     { 0.0 };
  std::atomic<bool>   changed   { false };
  std::atomic<bool>   begin     { false };
  std::atomic<bool>   end       { false };
  bool                is_open   = false;    // main thread only
};

//----------

class SMIE_Vst3Plugin {

friend class SMIE_Vst3View;

private:

  std::atomic<int>                  MRefCount     { 1 };
  const clap_plugin_factory_t*      MFactory      = nullptr;
  const clap_plugin_descriptor_t*   MDescriptor   = nullptr;

  const clap_plugin_t*              MPlugin       = nullptr;    // from initialize to terminate
  const clap_plugin_params_t*       MParams       = nullptr;
  const clap_plugin_state_t*        MState        = nullptr;
  const clap_plugin_gui_t*          MGui          = nullptr;
  const clap_plugin_latency_t*      MLatency      = nullptr;
  const clap_plugin_tail_t*         MTail         = nullptr;

  std::vector<clap_param_info_t>    MInfos        = {};
  std::vector<double>               MValues       = {};         // 0..1, what the host sees
  std::vector<double>               MMidiValues   = {};
  SMIE_Vst3Edit*                    MEdits        = nullptr;    // one for each parameter
  std::vector<int>                  MPorts[2]     = {};         // number of channels. 0 = inputs, 1 = outputs
  std::vector<std::string>          MPortNames[2] = {};
  std::vector<bool>                 MIsMain[2]    = {};         // the others are sidechains and such
  bool                              MHasNotes     = false;
  bool                              MSendsNotes   = false;
  Steinberg_Vst_IEventList*         MOutEvents    = nullptr;    // only during process

  Steinberg_Vst_IComponentHandler*  MHandler      = nullptr;
  Steinberg_Linux_IRunLoop*         MRunLoop      = nullptr;
  SMIE_Vst3View*                    MView         = nullptr;

  double                            MSampleRate   = 44100.0;
  uint32_t                          MMaxFrames    = 1024;
  int64_t                           MTime         = 0;
  std::atomic<bool>                 MIsActive     { false };
  std::atomic<bool>                 MIsStarted    { false };
  std::atomic<bool>                 MIsBusy       { false };    // someone is in process or flush

  std::atomic<bool>                 MWantCallback { false };
  std::atomic<bool>                 MWantFlush    { false };
  std::atomic<bool>                 MWantDirty    { false };     // more to save than the params
  std::atomic<int>                  MWantRestart  { 0 };        // RestartFlags
  std::atomic<uint32_t>             MWantWidth    { 0 };
  std::atomic<uint32_t>             MWantHeight   { 0 };

  SMIE_Vst3Event                    MEvents[SMIE_VST3_MAX_EVENTS];
  uint64_t                          MOrder[SMIE_VST3_MAX_EVENTS];   // time, and then number
  uint32_t                          MNumEvents    = 0;
  SMIE_Vst3Note                     MNotes[SMIE_VST3_MAX_NOTES];
  uint32_t                          MNextNote     = 0;

  std::vector<float>                MScratch      = {};         // one buffer for each channel, in and out
  std::vector<float*>               MChannels     = {};
  std::vector<clap_audio_buffer_t>  MBuffers[2]   = {};

  std::vector<std::string>          MPresetNames  = {};         // the first one is not a preset, but what you have made yourself
  std::vector<std::string>          MPresetKeys   = {};
  int                               MPreset       = 0;          // main thread only
  std::atomic<int>                  MWantPreset   { -1 };       // from the audio thread

  clap_host_t                       MHost         = {};

  SMIE_Vst3Face                     MComponent, MProcessor, MController, MMidiMapping, MExpression, MPhysical, MRequirements, MTimer, MUnits, MChannel;

  clap_track_info_t                 MTrack        = {};         // what the host has said about the track

//------------------------------
public:
//------------------------------

  SMIE_Vst3Plugin(const clap_plugin_factory_t* AFactory, const clap_plugin_descriptor_t* ADescriptor) {
    MFactory = AFactory;
    MDescriptor = ADescriptor;
    MHost.clap_version = CLAP_VERSION;
    MHost.host_data = this;
    MHost.name = "VST3 host";
    MHost.vendor = "";
    MHost.url = "";
    MHost.version = "1";
    MHost.get_extension = host_get_extension;
    MHost.request_restart = [](const clap_host_t* host) { fromHost(host)->MWantRestart |= Steinberg_Vst_RestartFlags_kLatencyChanged; };
    MHost.request_process = [](const clap_host_t*) {};
    MHost.request_callback = [](const clap_host_t* host) { fromHost(host)->MWantCallback = true; };
    setupFaces();
  }

  //----------

  ~SMIE_Vst3Plugin() {
    if (MPlugin) terminate();
    SMIE_Vst3Release(&MHandler);
  }

  //----------

  uint32_t addRef() { return ++MRefCount; }

  uint32_t release() {
    int count = --MRefCount;
    if (count == 0) delete this;
    return count;
  }

  //----------

  SMIE_Vst3Result query(const char* AId, void** AResult) {
    SMIE_Vst3Face* face = nullptr;
    if (SMIE_Vst3IsId(AId,Steinberg_FUnknown_iid))                                    face = &MComponent;
    if (SMIE_Vst3IsId(AId,Steinberg_IPluginBase_iid))                                 face = &MComponent;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_IComponent_iid))                              face = &MComponent;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_IAudioProcessor_iid))                         face = &MProcessor;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_IEditController_iid))                         face = &MController;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_IMidiMapping_iid))                            face = &MMidiMapping;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_INoteExpressionController_iid))               face = &MExpression;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_INoteExpressionPhysicalUIMapping_iid))        face = &MPhysical;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_IProcessContextRequirements_iid))             face = &MRequirements;
    if (SMIE_Vst3IsId(AId,Steinberg_Linux_ITimerHandler_iid))                         face = &MTimer;
    if (SMIE_Vst3IsId(AId,Steinberg_Vst_ChannelContext_IInfoListener_iid))            face = &MChannel;
    if (!MPresetNames.empty() && SMIE_Vst3IsId(AId,Steinberg_Vst_IUnitInfo_iid))      face = &MUnits;
    *AResult = face;
    if (!face) return Steinberg_kNoInterface;
    addRef();
    return SMIE_VST3_OK;
  }

//------------------------------
private: // the clap host
//------------------------------

  static SMIE_Vst3Plugin* fromHost(const clap_host_t* AHost) { return (SMIE_Vst3Plugin*)AHost->host_data; }

  //----------

  static const void* host_get_extension(const clap_host_t*, const char* AId) {
    static const clap_host_params_t params = {
      [](const clap_host_t* host, clap_param_rescan_flags flags) {
        int restart = 0;
        if (flags & (CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_ALL)) restart |= Steinberg_Vst_RestartFlags_kParamValuesChanged;
        if (flags & ~CLAP_PARAM_RESCAN_VALUES) restart |= Steinberg_Vst_RestartFlags_kParamTitlesChanged;
        fromHost(host)->MWantRestart |= restart;
      },
      [](const clap_host_t*, clap_id, clap_param_clear_flags) {},
      [](const clap_host_t* host) { fromHost(host)->MWantFlush = true; }
    };
    static const clap_host_latency_t latency = {
      [](const clap_host_t* host) { fromHost(host)->MWantRestart |= Steinberg_Vst_RestartFlags_kLatencyChanged; }
    };
    static const clap_host_state_t state = {
      [](const clap_host_t* host) { fromHost(host)->MWantDirty = true; }
    };
    static const clap_host_gui_t gui = {
      [](const clap_host_t*) {},
      [](const clap_host_t* host, uint32_t width, uint32_t height) {
        fromHost(host)->MWantWidth = width;
        fromHost(host)->MWantHeight = height;
        return true;
      },
      [](const clap_host_t*) { return false; },
      [](const clap_host_t*) { return false; },
      [](const clap_host_t*, bool) {}
    };
    static const clap_host_track_info_t track = {
      [](const clap_host_t* host, clap_track_info_t* info) {
        *info = fromHost(host)->MTrack;
        return info->flags != 0;
      }
    };
    if (strcmp(AId,CLAP_EXT_TRACK_INFO) == 0) return &track;
    if (strcmp(AId,CLAP_EXT_PARAMS) == 0)   return &params;
    if (strcmp(AId,CLAP_EXT_LATENCY) == 0)  return &latency;
    if (strcmp(AId,CLAP_EXT_STATE) == 0)    return &state;
    if (strcmp(AId,CLAP_EXT_GUI) == 0)      return &gui;
    return nullptr;
  }

  //----------

  // the host tells about the track. it can be only a part of it, and it can come before the plugin has started

  SMIE_Vst3Result setChannel(Steinberg_Vst_IAttributeList* AList) {
    if (!AList) return SMIE_VST3_BAD;
    Steinberg_Vst_TChar name[256] = {};
    if (AList->lpVtbl->getString(AList,"channel name",name,sizeof(name)) == SMIE_VST3_OK) {
      name[255] = 0;
      SMIE_Vst3ToUtf8(MTrack.name,name,sizeof(MTrack.name));
      MTrack.flags |= CLAP_TRACK_INFO_HAS_TRACK_NAME;
    }
    Steinberg_int64 color = 0;                                  // 0xaarrggbb
    if (AList->lpVtbl->getInt(AList,"channel color",&color) == SMIE_VST3_OK) {
      MTrack.color = { (uint8_t)(color >> 24), (uint8_t)(color >> 16), (uint8_t)(color >> 8), (uint8_t)color };
      MTrack.flags |= CLAP_TRACK_INFO_HAS_TRACK_COLOR;
    }
    const clap_plugin_track_info_t* track = MPlugin ? (const clap_plugin_track_info_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_TRACK_INFO) : nullptr;
    if (track) track->changed(MPlugin);
    return SMIE_VST3_OK;
  }

  //----------

  // [main thread] what the plugin has asked for since the last time

  void pump() {
    if (!MPlugin) return;
    if (MWantCallback.exchange(false)) MPlugin->on_main_thread(MPlugin);
    int preset = MWantPreset.exchange(-1);
    if ((preset >= 0) && (preset != MPreset)) loadPreset(preset);
    if (!MIsStarted && MWantFlush.exchange(false)) {
      MNumEvents = 0;
      flush();
    }
    sendEdits();
    int restart = MWantRestart.exchange(0);
    if (restart & Steinberg_Vst_RestartFlags_kParamValuesChanged) readValues();
    if (restart && MHandler) MHandler->lpVtbl->restartComponent(MHandler,restart);
    if (MWantDirty.exchange(false)) sendDirty();
    sendSize();
  }

  //----------

  // [main thread] something that isn't a param has changed, so the project should be saved

  void sendDirty() {
    void* more = nullptr;
    if (!MHandler || (MHandler->lpVtbl->queryInterface(MHandler,Steinberg_Vst_IComponentHandler2_iid,&more) != SMIE_VST3_OK) || !more) return;
    Steinberg_Vst_IComponentHandler2* handler = (Steinberg_Vst_IComponentHandler2*)more;
    handler->lpVtbl->setDirty(handler,1);
    handler->lpVtbl->release(handler);
  }

  //----------

  // [main thread] knobs that have been moved in the window of the plugin

  void sendEdits() {
    for (size_t i=0; i<MInfos.size(); i++) {
      SMIE_Vst3Edit* edit = &MEdits[i];
      bool begin = edit->begin.exchange(false);
      bool end = edit->end.exchange(false);
      bool changed = edit->changed.exchange(false);
      if (!begin && !changed && !end) continue;
      uint32_t id = MInfos[i].id;
      if (changed) MValues[i] = toNormal(i,edit->value);
      if (!MHandler) continue;
      bool was_open = edit->is_open;
      if (!was_open) MHandler->lpVtbl->beginEdit(MHandler,id);
      if (changed) MHandler->lpVtbl->performEdit(MHandler,id,MValues[i]);
      edit->is_open = (begin || was_open) && !end;
      if (!edit->is_open) MHandler->lpVtbl->endEdit(MHandler,id);
    }
  }

  void sendSize();

//------------------------------
private: // parameters
//------------------------------

  // the place in MInfos, or -1

  int findParam(uint32_t AId) {
    if ((AId < MInfos.size()) && (MInfos[AId].id == AId)) return AId;
    for (size_t i=0; i<MInfos.size(); i++) if (MInfos[i].id == AId) return i;
    return -1;
  }

  // the place in MMidiValues, or -1

  int findMidi(uint32_t AId) {
    if (!MHasNotes || (AId < SMIE_VST3_MIDI_PARAMS)) return -1;
    uint32_t channel = (AId - SMIE_VST3_MIDI_PARAMS) >> 8;
    int controller = AId & 255;
    if (channel > 15) return -1;
    for (int i=0; i<SMIE_VST3_NUM_CONTROLLERS; i++) {
      if (SMIE_VST3_CONTROLLERS[i] == controller) return channel * SMIE_VST3_NUM_CONTROLLERS + i;
    }
    return -1;
  }

  //----------

  int getSteps(int AIndex) {
    const clap_param_info_t& info = MInfos[AIndex];
    return (info.flags & CLAP_PARAM_IS_STEPPED) ? (int)(info.max_value - info.min_value) : 0;
  }

  double toNormal(int AIndex, double AValue) {
    const clap_param_info_t& info = MInfos[AIndex];
    double range = info.max_value - info.min_value;
    if (!(range > 0.0)) return 0.0;
    return std::min(std::max((AValue - info.min_value) / range,0.0),1.0);
  }

  double toPlain(int AIndex, double ANormal) {
    const clap_param_info_t& info = MInfos[AIndex];
    double normal = std::min(std::max(ANormal,0.0),1.0);
    int steps = getSteps(AIndex);
    if (steps > 0) return info.min_value + std::min((double)steps,floor(normal * (steps + 1)));
    return info.min_value + normal * (info.max_value - info.min_value);
  }

  //----------

  void readValues() {
    for (size_t i=0; i<MInfos.size(); i++) {
      double value = MInfos[i].default_value;
      MParams->get_value(MPlugin,MInfos[i].id,&value);
      MValues[i] = toNormal(i,value);
    }
  }

//------------------------------
private: // presets
//------------------------------

  // the clap plugin tells about them in the same way as to a clap host

  void findPresets() {
    MPresetNames.clear();
    MPresetKeys.clear();
    MPreset = 0;
    MWantPreset = -1;
    const clap_preset_discovery_factory_t* factory = (const clap_preset_discovery_factory_t*)clap_entry.get_factory(CLAP_PRESET_DISCOVERY_FACTORY_ID);
    if (!factory || !MPlugin->get_extension(MPlugin,CLAP_EXT_PRESET_LOAD)) return;
    static const clap_preset_discovery_indexer_t indexer = {
      CLAP_VERSION, "VST3 host", "", "", "1", nullptr,
      [](const clap_preset_discovery_indexer_t*, const clap_preset_discovery_filetype_t*) { return true; },
      [](const clap_preset_discovery_indexer_t*, const clap_preset_discovery_location_t*) { return true; },
      [](const clap_preset_discovery_indexer_t*, const clap_preset_discovery_soundpack_t*) { return true; },
      [](const clap_preset_discovery_indexer_t*, const char*) -> const void* { return nullptr; }
    };
    typedef clap_preset_discovery_metadata_receiver_t Receiver;
    Receiver receiver = {
      this,
      [](const Receiver*, int32_t, const char*) {},
      [](const Receiver* receiver, const char* name, const char* key) {
        SMIE_Vst3Plugin* plugin = (SMIE_Vst3Plugin*)receiver->receiver_data;
        plugin->MPresetNames.push_back(name ? name : "");
        plugin->MPresetKeys.push_back(key ? key : "");
        return true;
      },
      [](const Receiver*, const clap_universal_plugin_id_t*) {},
      [](const Receiver*, const char*) {},
      [](const Receiver*, uint32_t) {},
      [](const Receiver*, const char*) {},
      [](const Receiver*, const char*) {},
      [](const Receiver*, clap_timestamp, clap_timestamp) {},
      [](const Receiver*, const char*) {},
      [](const Receiver*, const char*, const char*) {}
    };
    for (uint32_t i=0; i<factory->count(factory); i++) {
      const clap_preset_discovery_provider_descriptor_t* descriptor = factory->get_descriptor(factory,i);
      const clap_preset_discovery_provider_t* provider = descriptor ? factory->create(factory,&indexer,descriptor->id) : nullptr;
      if (!provider) continue;
      if (provider->init(provider)) provider->get_metadata(provider,CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN,nullptr,&receiver);
      provider->destroy(provider);
    }
    if (MPresetNames.empty()) return;
    MPresetNames.insert(MPresetNames.begin(),"My own");
    MPresetKeys.insert(MPresetKeys.begin(),"");
  }

  //----------

  int findPreset(double ANormal) {
    int last = MPresetNames.size() - 1;
    return std::min(last,(int)(std::min(std::max(ANormal,0.0),1.0) * (last + 1)));
  }

  double getPresetValue() { return (double)MPreset / std::max((int)MPresetNames.size() - 1,1); }

  bool isPresetParam(uint32_t AId) { return !MPresetNames.empty() && (AId == SMIE_VST3_PROGRAM_PARAM); }

  // [main thread] the plugin asks for a rescan of the values, and then pump tells the host

  void loadPreset(int AIndex) {
    MPreset = AIndex;
    if (AIndex == 0) return;
    const clap_plugin_preset_load_t* load = (const clap_plugin_preset_load_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_PRESET_LOAD);
    if (load->from_location(MPlugin,CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN,nullptr,MPresetKeys[AIndex].c_str())) readValues();
  }

  // after what the clap plugin has written, and it doesn't read this. so a host that sends us the same
  // number again, after it has loaded a project, doesn't load the preset over what has been changed since

  void readPreset(Steinberg_IBStream* AStream) {
    clap_istream_t stream = { AStream, readStream };
    char data[8] = {0};
    int size = 0;
    for (int64_t done = 1; (size < 8) && (done > 0); size += done) done = readStream(&stream,data + size,8 - size);
    int32_t index = 0;
    memcpy(&index,data + 4,4);
    MWantPreset = -1;
    MPreset = ((size == 8) && (memcmp(data,"prog",4) == 0) && (index > 0) && (index < (int)MPresetNames.size())) ? index : 0;
  }

  bool writePreset(Steinberg_IBStream* AStream) {
    clap_ostream_t stream = { AStream, writeStream };
    char data[8] = { 'p','r','o','g' };
    int32_t index = MPreset;
    memcpy(data + 4,&index,4);
    int size = 0;
    for (int64_t done = 1; (size < 8) && (done > 0); size += done) done = writeStream(&stream,data + size,8 - size);
    return size == 8;
  }

  //----------

  SMIE_Vst3Result getUnitInfo(int AIndex, Steinberg_Vst_UnitInfo* AInfo) {
    if (AIndex != 0) return SMIE_VST3_BAD;
    memset(AInfo,0,sizeof(*AInfo));
    AInfo->id = Steinberg_Vst_kRootUnitId;
    AInfo->parentUnitId = Steinberg_Vst_kNoParentUnitId;
    AInfo->programListId = SMIE_VST3_PROGRAM_LIST;
    SMIE_Vst3FromUtf8(AInfo->name,"Root",128);
    return SMIE_VST3_OK;
  }

  SMIE_Vst3Result getProgramList(int AIndex, Steinberg_Vst_ProgramListInfo* AInfo) {
    if (AIndex != 0) return SMIE_VST3_BAD;
    memset(AInfo,0,sizeof(*AInfo));
    AInfo->id = SMIE_VST3_PROGRAM_LIST;
    AInfo->programCount = MPresetNames.size();
    SMIE_Vst3FromUtf8(AInfo->name,"Presets",128);
    return SMIE_VST3_OK;
  }

  SMIE_Vst3Result getProgramName(int AList, int AIndex, Steinberg_char16* AName) {
    if ((AList != SMIE_VST3_PROGRAM_LIST) || (AIndex < 0) || (AIndex >= (int)MPresetNames.size())) return SMIE_VST3_BAD;
    SMIE_Vst3FromUtf8(AName,MPresetNames[AIndex].c_str(),128);
    return SMIE_VST3_OK;
  }

//------------------------------
private: // IComponent
//------------------------------

  SMIE_Vst3Result initialize(void* AContext) {
    if (MPlugin) return SMIE_VST3_NO;
    MPlugin = MFactory->create_plugin(MFactory,&MHost,MDescriptor->id);
    if (!MPlugin) return SMIE_VST3_NO;
    if (!MPlugin->init(MPlugin)) {
      MPlugin->destroy(MPlugin);
      MPlugin = nullptr;
      return SMIE_VST3_NO;
    }
    MParams  = (const clap_plugin_params_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_PARAMS);
    MState   = (const clap_plugin_state_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_STATE);
    MGui     = (const clap_plugin_gui_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_GUI);
    MLatency = (const clap_plugin_latency_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_LATENCY);
    MTail    = (const clap_plugin_tail_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_TAIL);

    const clap_plugin_audio_ports_t* audio = (const clap_plugin_audio_ports_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_AUDIO_PORTS);
    const clap_plugin_note_ports_t* notes = (const clap_plugin_note_ports_t*)MPlugin->get_extension(MPlugin,CLAP_EXT_NOTE_PORTS);
    for (int dir=0; dir<2; dir++) {
      MPorts[dir].clear();
      MPortNames[dir].clear();
      MIsMain[dir].clear();
      uint32_t count = audio ? audio->count(MPlugin,dir == 0) : 0;
      for (uint32_t i=0; i<count; i++) {
        clap_audio_port_info_t info = {};
        audio->get(MPlugin,i,dir == 0,&info);
        MPorts[dir].push_back(std::min(info.channel_count,(uint32_t)SMIE_VST3_MAX_CHANNELS));
        MPortNames[dir].push_back(info.name);
        MIsMain[dir].push_back(info.flags & CLAP_AUDIO_PORT_IS_MAIN);
      }
    }
    MHasNotes = notes && (notes->count(MPlugin,true) > 0);
    MSendsNotes = notes && (notes->count(MPlugin,false) > 0);

    MInfos.clear();
    uint32_t count = MParams ? MParams->count(MPlugin) : 0;
    for (uint32_t i=0; i<count; i++) {
      clap_param_info_t info = {};
      if (MParams->get_info(MPlugin,i,&info)) MInfos.push_back(info);
    }
    MValues.assign(MInfos.size(),0.0);
    MEdits = new SMIE_Vst3Edit[MInfos.size() + 1];
    readValues();
    findPresets();
    MMidiValues.assign(16 * SMIE_VST3_NUM_CONTROLLERS,0.0);
    for (int i=0; i<(int)MMidiValues.size(); i++) if (SMIE_VST3_CONTROLLERS[i % SMIE_VST3_NUM_CONTROLLERS] == 129) MMidiValues[i] = 0.5;
    MWantRestart = 0;

    // most hosts have a timer only when there is a window, but some have it here

    Steinberg_Linux_IRunLoop* loop = nullptr;
    SMIE_Vst3Query(AContext,Steinberg_Linux_IRunLoop_iid,&loop);
    setRunLoop(loop);
    return SMIE_VST3_OK;
  }

  //----------

  SMIE_Vst3Result terminate() {
    if (!MPlugin) return SMIE_VST3_OK;
    setActive(false);
    setRunLoop(nullptr);
    MPlugin->destroy(MPlugin);
    MPlugin = nullptr;
    MParams = nullptr;
    MState = nullptr;
    MGui = nullptr;
    MLatency = nullptr;
    MTail = nullptr;
    MInfos.clear();
    delete[] MEdits;
    MEdits = nullptr;
    SMIE_Vst3Release(&MHandler);
    return SMIE_VST3_OK;
  }

  //----------

  // the one we get is ours to release

  void setRunLoop(Steinberg_Linux_IRunLoop* ALoop) {
    if (MRunLoop) MRunLoop->lpVtbl->unregisterTimer(MRunLoop,(Steinberg_Linux_ITimerHandler*)&MTimer);
    SMIE_Vst3Release(&MRunLoop);
    MRunLoop = ALoop;
    if (MRunLoop) MRunLoop->lpVtbl->registerTimer(MRunLoop,(Steinberg_Linux_ITimerHandler*)&MTimer,SMIE_VST3_TIMER_MS);
  }

  //----------

  int getBusCount(int AType, int ADirection) {
    if (AType == Steinberg_Vst_MediaTypes_kAudio) return ((ADirection == 0) || (ADirection == 1)) ? MPorts[ADirection].size() : 0;
    if (AType != Steinberg_Vst_MediaTypes_kEvent) return 0;
    return ((ADirection == 0) && MHasNotes) || ((ADirection == 1) && MSendsNotes) ? 1 : 0;
  }

  bool isBus(int AType, int ADirection, int AIndex) { return (AIndex >= 0) && (AIndex < getBusCount(AType,ADirection)); }

  //----------

  SMIE_Vst3Result getBusInfo(int AType, int ADirection, int AIndex, Steinberg_Vst_BusInfo* AInfo) {
    if (!isBus(AType,ADirection,AIndex)) return SMIE_VST3_BAD;
    memset(AInfo,0,sizeof(*AInfo));
    AInfo->mediaType = AType;
    AInfo->direction = ADirection;
    bool is_audio = (AType == Steinberg_Vst_MediaTypes_kAudio);
    bool is_main = !is_audio || MIsMain[ADirection][AIndex];
    AInfo->busType = is_main ? Steinberg_Vst_BusTypes_kMain : Steinberg_Vst_BusTypes_kAux;
    AInfo->flags = is_main ? Steinberg_Vst_BusInfo_BusFlags_kDefaultActive : 0;
    AInfo->channelCount = is_audio ? MPorts[ADirection][AIndex] : 16;
    char name[64];
    snprintf(name,sizeof(name),"%s %s %i",is_audio ? "Audio" : "Notes",(ADirection == 0) ? "in" : "out",AIndex + 1);
    if (!is_main && !MPortNames[ADirection][AIndex].empty()) snprintf(name,sizeof(name),"%s",MPortNames[ADirection][AIndex].c_str());
    SMIE_Vst3FromUtf8(AInfo->name,name,128);
    return SMIE_VST3_OK;
  }

  //----------

  SMIE_Vst3Result setActive(bool AState) {
    if (!MPlugin) return SMIE_VST3_NO;
    if (AState == MIsActive) return SMIE_VST3_OK;
    if (AState) {
      setupBuffers();
      if (!MPlugin->activate(MPlugin,MSampleRate,1,MMaxFrames)) return SMIE_VST3_NO;
      MIsActive = true;
    }
    else {
      stop();
      MIsActive = false;
      MPlugin->deactivate(MPlugin);
    }
    pump();
    return SMIE_VST3_OK;
  }

  //----------

  void stop() {
    if (!MIsStarted) return;
    MPlugin->stop_processing(MPlugin);
    MPlugin->reset(MPlugin);
    MIsStarted = false;
  }

  //----------

  void setupBuffers() {
    size_t channels = 0;
    for (int dir=0; dir<2; dir++) for (int count : MPorts[dir]) channels += count;
    MScratch.assign(channels * MMaxFrames,0.0f);
    MChannels.assign(channels,nullptr);
    float** pointers = MChannels.data();
    for (int dir=0; dir<2; dir++) {
      MBuffers[dir].assign(MPorts[dir].size(),clap_audio_buffer_t{});
      for (size_t i=0; i<MPorts[dir].size(); i++) {
        MBuffers[dir][i].data32 = pointers;
        MBuffers[dir][i].channel_count = MPorts[dir][i];
        pointers += MPorts[dir][i];
      }
    }
  }

//------------------------------
private: // state
//------------------------------

  // the host may read or write less than we ask for

  static int64_t readStream(const clap_istream_t* AStream, void* AData, uint64_t ASize) {
    Steinberg_IBStream* stream = (Steinberg_IBStream*)AStream->ctx;
    Steinberg_int32 done = 0;
    int32_t size = (ASize > 0x10000000) ? 0x10000000 : ASize;
    if (stream->lpVtbl->read(stream,AData,size,&done) != SMIE_VST3_OK) return (done > 0) ? done : 0;
    return done;
  }

  static int64_t writeStream(const clap_ostream_t* AStream, const void* AData, uint64_t ASize) {
    Steinberg_IBStream* stream = (Steinberg_IBStream*)AStream->ctx;
    Steinberg_int32 done = 0;
    int32_t size = (ASize > 0x10000000) ? 0x10000000 : ASize;
    if (stream->lpVtbl->write(stream,(void*)AData,size,&done) != SMIE_VST3_OK) return -1;
    return done;
  }

  //----------

  SMIE_Vst3Result setState(Steinberg_IBStream* AStream) {
    if (!AStream || !MState) return SMIE_VST3_NO;
    clap_istream_t stream = { AStream, readStream };
    if (!MState->load(MPlugin,&stream)) return SMIE_VST3_NO;
    if (!MPresetNames.empty()) readPreset(AStream);
    readValues();
    pump();
    return SMIE_VST3_OK;
  }

  SMIE_Vst3Result getState(Steinberg_IBStream* AStream) {
    if (!AStream || !MState) return SMIE_VST3_NO;
    clap_ostream_t stream = { AStream, writeStream };
    bool ok = MState->save(MPlugin,&stream);
    if (ok && !MPresetNames.empty()) ok = writePreset(AStream);
    pump();
    return ok ? SMIE_VST3_OK : SMIE_VST3_NO;
  }

//------------------------------
private: // IAudioProcessor
//------------------------------

  static Steinberg_Vst_SpeakerArrangement getArrangement(int AChannels) {
    return (AChannels == 1) ? Steinberg_Vst_SpeakerArr_kMono : ((Steinberg_Vst_SpeakerArrangement)1 << AChannels) - 1;
  }

  // we have what we have. if the host wants something else, it has to ask what that is

  SMIE_Vst3Result setArrangements(Steinberg_Vst_SpeakerArrangement* AInputs, int ANumInputs, Steinberg_Vst_SpeakerArrangement* AOutputs, int ANumOutputs) {
    if ((ANumInputs < 0) || (ANumOutputs < 0)) return SMIE_VST3_BAD;
    if ((ANumInputs != (int)MPorts[0].size()) || (ANumOutputs != (int)MPorts[1].size())) return SMIE_VST3_NO;
    for (int i=0; i<ANumInputs; i++) if (AInputs[i] != getArrangement(MPorts[0][i])) return SMIE_VST3_NO;
    for (int i=0; i<ANumOutputs; i++) if (AOutputs[i] != getArrangement(MPorts[1][i])) return SMIE_VST3_NO;
    return SMIE_VST3_OK;
  }

  //----------

  SMIE_Vst3Result process(Steinberg_Vst_ProcessData* AData) {
    if (!MPlugin) return SMIE_VST3_NO;
    while (MIsBusy.exchange(true)) {}                     // only if the main thread is in flush, which is short
    SMIE_Vst3Result result = processBlock(AData);
    MIsBusy = false;
    return result;
  }

  //----------

  SMIE_Vst3Result processBlock(Steinberg_Vst_ProcessData* AData) {
    if (AData->symbolicSampleSize != Steinberg_Vst_SymbolicSampleSizes_kSample32) return SMIE_VST3_BAD;
    if ((AData->numSamples < 0) || (AData->numSamples > (int)MMaxFrames)) return SMIE_VST3_BAD;
    MNumEvents = 0;
    readParamChanges(AData->inputParameterChanges);
    readEvents(AData->inputEvents);
    std::sort(MOrder,MOrder + MNumEvents);

    if ((AData->numSamples == 0) || !MIsActive) {         // only parameters
      flushParams();
      return SMIE_VST3_OK;
    }

    if (!MIsStarted) {
      if (!MPlugin->start_processing(MPlugin)) return SMIE_VST3_NO;
      MIsStarted = true;
    }
    MWantFlush = false;

    int frames = AData->numSamples;
    setupAudio(AData);

    clap_event_transport_t transport = {};
    clap_input_events_t in_events = { this, event_count, event_get };
    clap_output_events_t out_events = { this, event_push };
    clap_process_t process = {};
    process.steady_time = MTime;
    process.frames_count = frames;
    process.transport = readTransport(AData->processContext,&transport) ? &transport : nullptr;
    process.audio_inputs = MBuffers[0].data();
    process.audio_outputs = MBuffers[1].data();
    process.audio_inputs_count = MBuffers[0].size();
    process.audio_outputs_count = MBuffers[1].size();
    process.in_events = &in_events;
    process.out_events = &out_events;
    MOutEvents = MSendsNotes ? AData->outputEvents : nullptr;
    clap_process_status status = MPlugin->process(MPlugin,&process);
    MOutEvents = nullptr;
    MTime += frames;
    if (status == CLAP_PROCESS_ERROR) {
      for (clap_audio_buffer_t& buffer : MBuffers[1]) {
        for (uint32_t i=0; i<buffer.channel_count; i++) memset(buffer.data32[i],0,frames * sizeof(float));
      }
    }
    return SMIE_VST3_OK;
  }

  //----------

  // the host can give us the same buffers for in and out, and it can leave some of them out.
  // the plugin gets separate buffers, always

  void setupAudio(Steinberg_Vst_ProcessData* AData) {
    float* scratch = MScratch.data();
    size_t bytes = AData->numSamples * sizeof(float);
    for (int dir=0; dir<2; dir++) {
      int num_buses = (dir == 0) ? AData->numInputs : AData->numOutputs;
      Steinberg_Vst_AudioBusBuffers* buses = (dir == 0) ? AData->inputs : AData->outputs;
      if (!buses) num_buses = 0;
      for (int bus=0; bus<(int)MBuffers[dir].size(); bus++) {
        clap_audio_buffer_t* buffer = &MBuffers[dir][bus];
        for (int i=0; i<(int)buffer->channel_count; i++) {
          float* host = nullptr;
          if ((bus < num_buses) && buses[bus].Steinberg_Vst_AudioBusBuffers_channelBuffers32 && (i < buses[bus].numChannels)) {
            host = buses[bus].Steinberg_Vst_AudioBusBuffers_channelBuffers32[i];
          }
          if (dir == 0) {
            if (!host) memset(scratch,0,bytes);
            else if (isOutput(AData,host)) { memcpy(scratch,host,bytes); host = nullptr; }
          }
          buffer->data32[i] = host ? host : scratch;
          scratch += MMaxFrames;
        }
      }
      if (dir == 1) for (int bus=0; bus<num_buses; bus++) {
        buses[bus].silenceFlags = 0;
        if (bus >= (int)MBuffers[1].size()) continue;
        for (int i=MBuffers[1][bus].channel_count; i<buses[bus].numChannels; i++) {     // more channels than we have
          float** channels = buses[bus].Steinberg_Vst_AudioBusBuffers_channelBuffers32;
          if (channels && channels[i]) memset(channels[i],0,bytes);
        }
      }
    }
  }

  static bool isOutput(const Steinberg_Vst_ProcessData* AData, const float* ABuffer) {
    if (!AData->outputs) return false;
    for (int bus=0; bus<AData->numOutputs; bus++) {
      const Steinberg_Vst_AudioBusBuffers& output = AData->outputs[bus];
      if (!output.Steinberg_Vst_AudioBusBuffers_channelBuffers32) continue;
      for (int i=0; i<output.numChannels; i++) if (output.Steinberg_Vst_AudioBusBuffers_channelBuffers32[i] == ABuffer) return true;
    }
    return false;
  }

  //----------

  static bool readTransport(const Steinberg_Vst_ProcessContext* AContext, clap_event_transport_t* ATransport) {
    if (!AContext) return false;
    uint32_t state = AContext->state;
    ATransport->header.size = sizeof(*ATransport);
    ATransport->header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    ATransport->header.type = CLAP_EVENT_TRANSPORT;
    if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying)     ATransport->flags |= CLAP_TRANSPORT_IS_PLAYING;
    if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kRecording)   ATransport->flags |= CLAP_TRANSPORT_IS_RECORDING;
    if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kCycleActive) ATransport->flags |= CLAP_TRANSPORT_IS_LOOP_ACTIVE;
    if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid) {
      ATransport->flags |= CLAP_TRANSPORT_HAS_TEMPO;
      ATransport->tempo = AContext->tempo;
    }
    if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kTimeSigValid) {
      ATransport->flags |= CLAP_TRANSPORT_HAS_TIME_SIGNATURE;
      ATransport->tsig_num = AContext->timeSigNumerator;
      ATransport->tsig_denom = AContext->timeSigDenominator;
    }
    if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kProjectTimeMusicValid) {
      ATransport->flags |= CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
      ATransport->song_pos_beats = llrint(AContext->projectTimeMusic * CLAP_BEATTIME_FACTOR);
      if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kBarPositionValid) ATransport->bar_start = llrint(AContext->barPositionMusic * CLAP_BEATTIME_FACTOR);
      if (state & Steinberg_Vst_ProcessContext_StatesAndFlags_kCycleValid) {
        ATransport->loop_start_beats = llrint(AContext->cycleStartMusic * CLAP_BEATTIME_FACTOR);
        ATransport->loop_end_beats = llrint(AContext->cycleEndMusic * CLAP_BEATTIME_FACTOR);
      }
    }
    if (AContext->sampleRate > 0.0) {
      ATransport->flags |= CLAP_TRANSPORT_HAS_SECONDS_TIMELINE;
      ATransport->song_pos_seconds = llrint((double)AContext->projectTimeSamples / AContext->sampleRate * CLAP_SECTIME_FACTOR);
    }
    return true;
  }

//------------------------------
private: // events
//------------------------------

  // returns nullptr if there are too many

  SMIE_Vst3Event* addEvent(int AType, int ASize, int ATime) {
    if (MNumEvents >= SMIE_VST3_MAX_EVENTS) return nullptr;
    SMIE_Vst3Event* event = &MEvents[MNumEvents];
    memset((void*)event,0,sizeof(*event));
    event->header.size = ASize;
    event->header.time = (ATime > 0) ? ATime : 0;
    event->header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    event->header.type = AType;
    MOrder[MNumEvents] = ((uint64_t)event->header.time << 32) | MNumEvents;     // things at the same time stay in order
    MNumEvents++;
    return event;
  }

  static uint32_t event_count(const clap_input_events_t* AList) { return ((SMIE_Vst3Plugin*)AList->ctx)->MNumEvents; }

  static const clap_event_header_t* event_get(const clap_input_events_t* AList, uint32_t AIndex) {
    SMIE_Vst3Plugin* plugin = (SMIE_Vst3Plugin*)AList->ctx;
    return &plugin->MEvents[(uint32_t)plugin->MOrder[AIndex]].header;
  }

  //----------

  static bool event_push(const clap_output_events_t* AList, const clap_event_header_t* AEvent) {
    SMIE_Vst3Plugin* plugin = (SMIE_Vst3Plugin*)AList->ctx;
    if (AEvent->space_id != CLAP_CORE_EVENT_SPACE_ID) return true;
    if (AEvent->type == CLAP_EVENT_PARAM_VALUE) {
      const clap_event_param_value_t* event = (const clap_event_param_value_t*)AEvent;
      int index = plugin->findParam(event->param_id);
      if (index < 0) return true;
      plugin->MEdits[index].value = event->value;
      plugin->MEdits[index].changed = true;
    }
    if ((AEvent->type == CLAP_EVENT_PARAM_GESTURE_BEGIN) || (AEvent->type == CLAP_EVENT_PARAM_GESTURE_END)) {
      const clap_event_param_gesture_t* event = (const clap_event_param_gesture_t*)AEvent;
      int index = plugin->findParam(event->param_id);
      if (index < 0) return true;
      if (AEvent->type == CLAP_EVENT_PARAM_GESTURE_BEGIN) plugin->MEdits[index].begin = true;
      else plugin->MEdits[index].end = true;
    }
    if (plugin->MOutEvents) plugin->sendNote(AEvent);
    return true;
  }

  //----------

  // changes in a note need to know which one it is. there is only one for each key

  static int getSentId(int AChannel, int AKey) { return AChannel * 128 + AKey; }

  // notes and controllers that go out

  void sendNote(const clap_event_header_t* AEvent) {
    Steinberg_Vst_Event event;
    memset(&event,0,sizeof(event));
    event.sampleOffset = AEvent->time;
    if (AEvent->type == CLAP_EVENT_NOTE_ON) {
      const clap_event_note_t* note = (const clap_event_note_t*)AEvent;
      event.type = Steinberg_Vst_Event_EventTypes_kNoteOnEvent;
      event.Steinberg_Vst_Event_noteOn.channel = note->channel;
      event.Steinberg_Vst_Event_noteOn.pitch = note->key;
      event.Steinberg_Vst_Event_noteOn.velocity = note->velocity;
      event.Steinberg_Vst_Event_noteOn.noteId = getSentId(note->channel,note->key);
    }
    else if (AEvent->type == CLAP_EVENT_NOTE_OFF) {
      const clap_event_note_t* note = (const clap_event_note_t*)AEvent;
      event.type = Steinberg_Vst_Event_EventTypes_kNoteOffEvent;
      event.Steinberg_Vst_Event_noteOff.channel = note->channel;
      event.Steinberg_Vst_Event_noteOff.pitch = note->key;
      event.Steinberg_Vst_Event_noteOff.velocity = note->velocity;
      event.Steinberg_Vst_Event_noteOff.noteId = getSentId(note->channel,note->key);
    }
    else if (AEvent->type == CLAP_EVENT_NOTE_EXPRESSION) {
      const clap_event_note_expression_t* change = (const clap_event_note_expression_t*)AEvent;
      if (change->expression_id == CLAP_NOTE_EXPRESSION_PRESSURE) {
        event.type = Steinberg_Vst_Event_EventTypes_kPolyPressureEvent;
        event.Steinberg_Vst_Event_polyPressure.channel = change->channel;
        event.Steinberg_Vst_Event_polyPressure.pitch = change->key;
        event.Steinberg_Vst_Event_polyPressure.pressure = change->value;
        event.Steinberg_Vst_Event_polyPressure.noteId = getSentId(change->channel,change->key);
      }
      else {
        bool is_tuning = (change->expression_id == CLAP_NOTE_EXPRESSION_TUNING);
        if (!is_tuning && (change->expression_id != CLAP_NOTE_EXPRESSION_BRIGHTNESS)) return;
        event.type = Steinberg_Vst_Event_EventTypes_kNoteExpressionValueEvent;
        event.Steinberg_Vst_Event_noteExpressionValue.typeId = is_tuning ? Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID : Steinberg_Vst_NoteExpressionTypeIDs_kBrightnessTypeID;
        event.Steinberg_Vst_Event_noteExpressionValue.noteId = getSentId(change->channel,change->key);
        event.Steinberg_Vst_Event_noteExpressionValue.value = fmin(fmax(is_tuning ? change->value / 240.0 + 0.5 : change->value,0.0),1.0);
      }
    }
    else if (AEvent->type == CLAP_EVENT_MIDI) {
      const uint8_t* data = ((const clap_event_midi_t*)AEvent)->data;
      Steinberg_Vst_LegacyMIDICCOutEvent& midi = event.Steinberg_Vst_Event_midiCCOut;
      event.type = Steinberg_Vst_Event_EventTypes_kLegacyMIDICCOutEvent;
      midi.channel = data[0] & 15;
      midi.value = data[1];
      switch (data[0] & 0xf0) {
        case 0xb0: midi.controlNumber = data[1]; midi.value = data[2]; break;
        case 0xd0: midi.controlNumber = 128; break;                             // pressure
        case 0xe0: midi.controlNumber = 129; midi.value2 = data[2]; break;      // pitch bend
        case 0xc0: midi.controlNumber = 130; break;                             // program
        case 0xa0: midi.controlNumber = 131; midi.value2 = data[2]; break;      // pressure for one key
        default: return;
      }
    }
    else return;
    MOutEvents->lpVtbl->addEvent(MOutEvents,&event);
  }

  //----------

  void flushParams() {
    if (!MParams) return;
    clap_input_events_t in_events = { this, event_count, event_get };
    clap_output_events_t out_events = { this, event_push };
    MParams->flush(MPlugin,&in_events,&out_events);
  }

  // [main thread] when there is no sound running

  void flush() {
    if (MIsBusy.exchange(true)) return;
    flushParams();
    MIsBusy = false;
  }

  //----------

  void readParamChanges(Steinberg_Vst_IParameterChanges* AChanges) {
    if (!AChanges) return;
    int count = AChanges->lpVtbl->getParameterCount(AChanges);
    for (int i=0; i<count; i++) {
      Steinberg_Vst_IParamValueQueue* queue = AChanges->lpVtbl->getParameterData(AChanges,i);
      if (!queue) continue;
      uint32_t id = queue->lpVtbl->getParameterId(queue);
      int index = findParam(id);
      int midi = (index < 0) ? findMidi(id) : -1;
      if (isPresetParam(id)) {                            // only the last one, and pump does it
        Steinberg_int32 time = 0;
        double value = 0.0;
        if (queue->lpVtbl->getPoint(queue,queue->lpVtbl->getPointCount(queue) - 1,&time,&value) == SMIE_VST3_OK) MWantPreset = findPreset(value);
        continue;
      }
      if ((index < 0) && (midi < 0)) continue;
      int num_points = queue->lpVtbl->getPointCount(queue);
      for (int j=0; j<num_points; j++) {
        Steinberg_int32 time = 0;
        double value = 0.0;
        if (queue->lpVtbl->getPoint(queue,j,&time,&value) != SMIE_VST3_OK) continue;
        if (index >= 0) addParam(index,time,value);
        else addMidi(id,time,value);
      }
    }
  }

  void addParam(int AIndex, int ATime, double AValue) {
    SMIE_Vst3Event* event = addEvent(CLAP_EVENT_PARAM_VALUE,sizeof(clap_event_param_value_t),ATime);
    if (!event) return;
    event->param.param_id = MInfos[AIndex].id;
    event->param.cookie = MInfos[AIndex].cookie;
    event->param.note_id = -1;
    event->param.port_index = -1;
    event->param.channel = -1;
    event->param.key = -1;
    event->param.value = toPlain(AIndex,AValue);
  }

  void addMidi(uint32_t AId, int ATime, double AValue) {
    SMIE_Vst3Event* event = addEvent(CLAP_EVENT_MIDI,sizeof(clap_event_midi_t),ATime);
    if (!event) return;
    int channel = (AId >> 8) & 15;
    int controller = AId & 255;
    double value = std::min(std::max(AValue,0.0),1.0);
    uint8_t* data = event->midi.data;
    if (controller == 129) {
      int bend = lrint(value * 16383.0);
      data[0] = 0xe0 | channel;
      data[1] = bend & 127;
      data[2] = bend >> 7;
    }
    else if (controller == 128) {
      data[0] = 0xd0 | channel;
      data[1] = lrint(value * 127.0);
    }
    else {
      data[0] = 0xb0 | channel;
      data[1] = controller;
      data[2] = lrint(value * 127.0);
    }
  }

  //----------

  void readEvents(Steinberg_Vst_IEventList* AEvents) {
    if (!AEvents || !MHasNotes) return;
    int count = AEvents->lpVtbl->getEventCount(AEvents);
    for (int i=0; i<count; i++) {
      Steinberg_Vst_Event event;
      memset(&event,0,sizeof(event));
      if (AEvents->lpVtbl->getEvent(AEvents,i,&event) != SMIE_VST3_OK) continue;
      switch (event.type) {
        case Steinberg_Vst_Event_EventTypes_kNoteOnEvent: {
          const Steinberg_Vst_NoteOnEvent& note = event.Steinberg_Vst_Event_noteOn;
          addNote(CLAP_EVENT_NOTE_ON,event.sampleOffset,note.noteId,note.channel,note.pitch,note.velocity);
          if (note.noteId != -1) {
            MNotes[MNextNote].id = note.noteId;
            MNotes[MNextNote].channel = note.channel;
            MNotes[MNextNote].key = note.pitch;
            MNextNote = (MNextNote + 1) % SMIE_VST3_MAX_NOTES;
          }
          if (note.tuning != 0.0f) addExpression(CLAP_NOTE_EXPRESSION_TUNING,event.sampleOffset,note.noteId,note.channel,note.pitch,note.tuning / 100.0);
          break;
        }
        case Steinberg_Vst_Event_EventTypes_kNoteOffEvent: {
          const Steinberg_Vst_NoteOffEvent& note = event.Steinberg_Vst_Event_noteOff;
          addNote(CLAP_EVENT_NOTE_OFF,event.sampleOffset,note.noteId,note.channel,note.pitch,note.velocity);
          break;
        }
        case Steinberg_Vst_Event_EventTypes_kPolyPressureEvent: {
          const Steinberg_Vst_PolyPressureEvent& note = event.Steinberg_Vst_Event_polyPressure;
          addExpression(CLAP_NOTE_EXPRESSION_PRESSURE,event.sampleOffset,note.noteId,note.channel,note.pitch,note.pressure);
          break;
        }
        case Steinberg_Vst_Event_EventTypes_kNoteExpressionValueEvent: {
          const Steinberg_Vst_NoteExpressionValueEvent& change = event.Steinberg_Vst_Event_noteExpressionValue;
          const SMIE_Vst3Note* note = findNote(change.noteId);
          if (!note) break;
          int what = -1;
          double value = change.value;
          if (change.typeId == Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID) { what = CLAP_NOTE_EXPRESSION_TUNING; value = (value - 0.5) * 240.0; }
          if (change.typeId == Steinberg_Vst_NoteExpressionTypeIDs_kBrightnessTypeID) what = CLAP_NOTE_EXPRESSION_BRIGHTNESS;
          if (what >= 0) addExpression(what,event.sampleOffset,note->id,note->channel,note->key,value);
          break;
        }
      }
    }
  }

  // the newest one, if the host uses the same id again

  const SMIE_Vst3Note* findNote(int AId) {
    if (AId == -1) return nullptr;
    for (int i=1; i<=SMIE_VST3_MAX_NOTES; i++) {
      const SMIE_Vst3Note* note = &MNotes[(MNextNote + SMIE_VST3_MAX_NOTES - i) % SMIE_VST3_MAX_NOTES];
      if (note->id == AId) return note;
    }
    return nullptr;
  }

  void addNote(int AType, int ATime, int AId, int AChannel, int AKey, double AVelocity) {
    SMIE_Vst3Event* event = addEvent(AType,sizeof(clap_event_note_t),ATime);
    if (!event) return;
    event->note.note_id = AId;
    event->note.channel = AChannel;
    event->note.key = AKey;
    event->note.velocity = AVelocity;
  }

  void addExpression(int AWhat, int ATime, int AId, int AChannel, int AKey, double AValue) {
    SMIE_Vst3Event* event = addEvent(CLAP_EVENT_NOTE_EXPRESSION,sizeof(clap_event_note_expression_t),ATime);
    if (!event) return;
    event->expression.expression_id = AWhat;
    event->expression.note_id = AId;
    event->expression.channel = AChannel;
    event->expression.key = AKey;
    event->expression.value = AValue;
  }

//------------------------------
private: // IEditController
//------------------------------

  int getNumParams() { return MInfos.size() + (MHasNotes ? MMidiValues.size() : 0) + (MPresetNames.empty() ? 0 : 1); }

  //----------

  SMIE_Vst3Result getParamInfo(int AIndex, Steinberg_Vst_ParameterInfo* AInfo) {
    if ((AIndex < 0) || (AIndex >= getNumParams())) return SMIE_VST3_BAD;
    memset(AInfo,0,sizeof(*AInfo));
    if (!MPresetNames.empty() && (AIndex == getNumParams() - 1)) {
      AInfo->id = SMIE_VST3_PROGRAM_PARAM;
      AInfo->stepCount = MPresetNames.size() - 1;
      AInfo->flags = Steinberg_Vst_ParameterInfo_ParameterFlags_kIsProgramChange | Steinberg_Vst_ParameterInfo_ParameterFlags_kIsList;
      SMIE_Vst3FromUtf8(AInfo->title,"Preset",128);
      SMIE_Vst3FromUtf8(AInfo->shortTitle,"Preset",128);
      return SMIE_VST3_OK;
    }
    if (AIndex >= (int)MInfos.size()) {
      int number = AIndex - MInfos.size();
      int channel = number / SMIE_VST3_NUM_CONTROLLERS;
      int controller = SMIE_VST3_CONTROLLERS[number % SMIE_VST3_NUM_CONTROLLERS];
      char name[64];
      if (controller == 129) snprintf(name,sizeof(name),"MIDI %i pitch bend",channel + 1);
      else if (controller == 128) snprintf(name,sizeof(name),"MIDI %i pressure",channel + 1);
      else snprintf(name,sizeof(name),"MIDI %i CC %i",channel + 1,controller);
      AInfo->id = SMIE_VST3_MIDI_PARAMS + channel * 256 + controller;
      AInfo->defaultNormalizedValue = (controller == 129) ? 0.5 : 0.0;
      AInfo->flags = Steinberg_Vst_ParameterInfo_ParameterFlags_kIsHidden;
      SMIE_Vst3FromUtf8(AInfo->title,name,128);
      SMIE_Vst3FromUtf8(AInfo->shortTitle,name,128);
      return SMIE_VST3_OK;
    }
    clap_param_info_t info = MInfos[AIndex];
    MParams->get_info(MPlugin,AIndex,&info);              // the name can have changed
    AInfo->id = info.id;
    SMIE_Vst3FromUtf8(AInfo->title,info.name,128);
    SMIE_Vst3FromUtf8(AInfo->shortTitle,info.name,128);
    AInfo->stepCount = getSteps(AIndex);
    AInfo->defaultNormalizedValue = toNormal(AIndex,info.default_value);
    if (info.flags & CLAP_PARAM_IS_AUTOMATABLE) AInfo->flags |= Steinberg_Vst_ParameterInfo_ParameterFlags_kCanAutomate;
    if (info.flags & CLAP_PARAM_IS_READONLY)    AInfo->flags |= Steinberg_Vst_ParameterInfo_ParameterFlags_kIsReadOnly;
    if (info.flags & CLAP_PARAM_IS_PERIODIC)    AInfo->flags |= Steinberg_Vst_ParameterInfo_ParameterFlags_kIsWrapAround;
    if (info.flags & CLAP_PARAM_IS_HIDDEN)      AInfo->flags |= Steinberg_Vst_ParameterInfo_ParameterFlags_kIsHidden;
    if (info.flags & CLAP_PARAM_IS_BYPASS)      AInfo->flags |= Steinberg_Vst_ParameterInfo_ParameterFlags_kIsBypass;
    return SMIE_VST3_OK;
  }

  //----------

  SMIE_Vst3Result getParamText(uint32_t AId, double AValue, Steinberg_char16* AText) {
    char text[128] = {0};
    if (isPresetParam(AId)) return getProgramName(SMIE_VST3_PROGRAM_LIST,findPreset(AValue),AText);
    int index = findParam(AId);
    if (index < 0) {
      if (findMidi(AId) < 0) return SMIE_VST3_BAD;
      snprintf(text,sizeof(text),"%.3f",AValue);
    }
    else if (!MParams->value_to_text(MPlugin,AId,toPlain(index,AValue),text,sizeof(text))) return SMIE_VST3_NO;
    SMIE_Vst3FromUtf8(AText,text,128);
    return SMIE_VST3_OK;
  }

  SMIE_Vst3Result getParamFromText(uint32_t AId, const Steinberg_char16* AText, double* AValue) {
    char text[512];
    SMIE_Vst3ToUtf8(text,AText,sizeof(text));
    if (isPresetParam(AId)) {
      for (size_t i=0; i<MPresetNames.size(); i++) {
        if (MPresetNames[i] != text) continue;
        *AValue = (double)i / (MPresetNames.size() - 1);
        return SMIE_VST3_OK;
      }
      return SMIE_VST3_NO;
    }
    int index = findParam(AId);
    if (index < 0) {
      if (findMidi(AId) < 0) return SMIE_VST3_BAD;
      *AValue = std::min(std::max(atof(text),0.0),1.0);
      return SMIE_VST3_OK;
    }
    double value = 0.0;
    if (!MParams->text_to_value(MPlugin,AId,text,&value)) return SMIE_VST3_NO;
    *AValue = toNormal(index,value);
    return SMIE_VST3_OK;
  }

  //----------

  double getValue(uint32_t AId) {
    if (isPresetParam(AId)) return getPresetValue();
    double* value = findValue(AId);
    return value ? *value : 0.0;
  }

  SMIE_Vst3Result setValue(uint32_t AId, double ANormal) {
    if (isPresetParam(AId)) {
      MWantPreset = findPreset(ANormal);
      pump();
      return SMIE_VST3_OK;
    }
    double* value = findValue(AId);
    if (!value) return SMIE_VST3_BAD;
    *value = std::min(std::max(ANormal,0.0),1.0);
    return SMIE_VST3_OK;
  }

  // presets are numbers from 0 for the host, when it asks for more than 0 to 1

  double toHostPlain(uint32_t AId, double ANormal) {
    if (isPresetParam(AId)) return findPreset(ANormal);
    int index = findParam(AId);
    return (index >= 0) ? toPlain(index,ANormal) : ANormal;
  }

  double toHostNormal(uint32_t AId, double APlain) {
    if (isPresetParam(AId)) return std::min(std::max(APlain / (MPresetNames.size() - 1),0.0),1.0);
    int index = findParam(AId);
    return (index >= 0) ? toNormal(index,APlain) : APlain;
  }

  //----------

  double* findValue(uint32_t AId) {
    int index = findParam(AId);
    if (index >= 0) return &MValues[index];
    index = findMidi(AId);
    return (index >= 0) ? &MMidiValues[index] : nullptr;
  }

  //----------

  SMIE_Vst3Result setHandler(Steinberg_Vst_IComponentHandler* AHandler) {
    if (AHandler == MHandler) return SMIE_VST3_OK;
    if (AHandler) AHandler->lpVtbl->addRef(AHandler);
    SMIE_Vst3Release(&MHandler);
    MHandler = AHandler;
    return SMIE_VST3_OK;
  }

  Steinberg_IPlugView* createView(const char* AName);

//------------------------------
private: // note expressions
//------------------------------

  SMIE_Vst3Result getExpressionInfo(int AIndex, Steinberg_Vst_NoteExpressionTypeInfo* AInfo) {
    if (!MHasNotes || (AIndex < 0) || (AIndex > 1)) return SMIE_VST3_BAD;
    bool is_tuning = (AIndex == 0);
    memset(AInfo,0,sizeof(*AInfo));
    AInfo->typeId = is_tuning ? Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID : Steinberg_Vst_NoteExpressionTypeIDs_kBrightnessTypeID;
    SMIE_Vst3FromUtf8(AInfo->title,is_tuning ? "Tuning" : "Brightness",128);
    SMIE_Vst3FromUtf8(AInfo->shortTitle,is_tuning ? "Tune" : "Bright",128);
    SMIE_Vst3FromUtf8(AInfo->units,is_tuning ? "semitones" : "",128);
    AInfo->unitId = -1;
    AInfo->valueDesc.defaultValue = is_tuning ? 0.5 : 0.0;
    AInfo->valueDesc.maximum = 1.0;
    AInfo->associatedParameterId = 0xffffffff;
    AInfo->flags = is_tuning ? Steinberg_Vst_NoteExpressionTypeInfo_NoteExpressionTypeFlags_kIsBipolar : 0;
    return SMIE_VST3_OK;
  }

  // for keyboards where each finger can move. pressure has its own event

  SMIE_Vst3Result getPhysicalMap(Steinberg_Vst_PhysicalUIMapList* AList) {
    if (!MHasNotes) return SMIE_VST3_NO;
    for (uint32_t i=0; i<AList->count; i++) {
      Steinberg_Vst_PhysicalUIMap* map = &AList->map[i];
      map->noteExpressionTypeID = 0xffffffff;
      if (map->physicalUITypeID == Steinberg_Vst_PhysicalUITypeIDs_kPUIXMovement) map->noteExpressionTypeID = Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID;
      if (map->physicalUITypeID == Steinberg_Vst_PhysicalUITypeIDs_kPUIYMovement) map->noteExpressionTypeID = Steinberg_Vst_NoteExpressionTypeIDs_kBrightnessTypeID;
    }
    return SMIE_VST3_OK;
  }

//------------------------------
private: // the tables of functions
//------------------------------

  static SMIE_Vst3Plugin* get(void* AFace) { return ((SMIE_Vst3Face*)AFace)->plugin; }

  static SMIE_Vst3Result  face_query(void* face, const Steinberg_TUID id, void** result) { return get(face)->query(id,result); }
  static Steinberg_uint32 face_add_ref(void* face)                                        { return get(face)->addRef(); }
  static Steinberg_uint32 face_release(void* face)                                        { return get(face)->release(); }
  static SMIE_Vst3Result  face_initialize(void* face, Steinberg_FUnknown* context)        { return get(face)->initialize(context); }
  static SMIE_Vst3Result  face_terminate(void* face)                                      { return get(face)->terminate(); }

  //----------

  void setupFaces();

};

//----------------------------------------------------------------------
// window
//----------------------------------------------------------------------

class SMIE_Vst3View {

private:

  const void*                 MVtbl       = nullptr;      // must be first. this is what the host has a pointer to
  std::atomic<int>            MRefCount   { 1 };
  SMIE_Vst3Plugin*            MPlugin     = nullptr;
  Steinberg_IPlugFrame*       MFrame      = nullptr;
  bool                        MIsAttached = false;
  bool                        MOwnsLoop   = false;        // the timer came with the window

public:

  static SMIE_Vst3View* create(SMIE_Vst3Plugin* APlugin) {
    const clap_plugin_gui_t* gui = APlugin->MGui;
    const clap_plugin_t* plugin = APlugin->MPlugin;
    if (!gui || APlugin->MView || !gui->is_api_supported(plugin,CLAP_WINDOW_API_X11,false)) return nullptr;
    if (!gui->create(plugin,CLAP_WINDOW_API_X11,false)) return nullptr;
    return new SMIE_Vst3View(APlugin);
  }

  Steinberg_IPlugView* getView() { return (Steinberg_IPlugView*)&MVtbl; }

  //----------

  void resize(uint32_t AWidth, uint32_t AHeight) {
    Steinberg_ViewRect rect = { 0, 0, (int)AWidth, (int)AHeight };
    if (MFrame) MFrame->lpVtbl->resizeView(MFrame,getView(),&rect);
  }

private:

  SMIE_Vst3View(SMIE_Vst3Plugin* APlugin);

  ~SMIE_Vst3View() {
    detach();
    setFrame(nullptr);
    if (MPlugin->MPlugin) MPlugin->MGui->destroy(MPlugin->MPlugin);
    MPlugin->MView = nullptr;
    MPlugin->release();
  }

  static SMIE_Vst3View* get(void* AFace) { return (SMIE_Vst3View*)AFace; }

  //----------

  SMIE_Vst3Result query(const char* AId, void** AResult) {
    *AResult = nullptr;
    if (!SMIE_Vst3IsId(AId,Steinberg_FUnknown_iid) && !SMIE_Vst3IsId(AId,Steinberg_IPlugView_iid)) return Steinberg_kNoInterface;
    MRefCount++;
    *AResult = getView();
    return SMIE_VST3_OK;
  }

  uint32_t release() {
    int count = --MRefCount;
    if (count == 0) delete this;
    return count;
  }

  //----------

  void setFrame(Steinberg_IPlugFrame* AFrame) {
    if (AFrame) AFrame->lpVtbl->addRef(AFrame);
    SMIE_Vst3Release(&MFrame);
    MFrame = AFrame;
  }

  //----------

  SMIE_Vst3Result attach(void* AParent, const char* AType) {
    if (MIsAttached || !MPlugin->MPlugin || (strcmp(AType,Steinberg_kPlatformTypeX11EmbedWindowID) != 0)) return SMIE_VST3_NO;
    clap_window_t window = {};
    window.api = CLAP_WINDOW_API_X11;
    window.x11 = (clap_xwnd)(uintptr_t)AParent;
    if (!MPlugin->MGui->set_parent(MPlugin->MPlugin,&window)) return SMIE_VST3_NO;
    MPlugin->MGui->show(MPlugin->MPlugin);
    MIsAttached = true;
    if (!MPlugin->MRunLoop) {
      Steinberg_Linux_IRunLoop* loop = nullptr;
      SMIE_Vst3Query(MFrame,Steinberg_Linux_IRunLoop_iid,&loop);
      MPlugin->setRunLoop(loop);
      MOwnsLoop = (loop != nullptr);
    }
    return SMIE_VST3_OK;
  }

  void detach() {
    if (!MIsAttached) return;
    MIsAttached = false;
    if (MOwnsLoop) MPlugin->setRunLoop(nullptr);
    MOwnsLoop = false;
    if (MPlugin->MPlugin) MPlugin->MGui->hide(MPlugin->MPlugin);
    MPlugin->pump();
  }

  //----------

  SMIE_Vst3Result getSize(Steinberg_ViewRect* ARect) {
    uint32_t width = 0, height = 0;
    if (!MPlugin->MPlugin || !MPlugin->MGui->get_size(MPlugin->MPlugin,&width,&height)) return SMIE_VST3_NO;
    *ARect = { 0, 0, (int)width, (int)height };
    return SMIE_VST3_OK;
  }

  SMIE_Vst3Result setSize(const Steinberg_ViewRect* ARect) {
    if (!MPlugin->MPlugin) return SMIE_VST3_NO;
    int width = ARect->right - ARect->left;
    int height = ARect->bottom - ARect->top;
    if ((width <= 0) || (height <= 0)) return SMIE_VST3_BAD;
    Steinberg_ViewRect now;
    if ((getSize(&now) == SMIE_VST3_OK) && (now.right == width) && (now.bottom == height)) return SMIE_VST3_OK;
    return MPlugin->MGui->set_size(MPlugin->MPlugin,width,height) ? SMIE_VST3_OK : SMIE_VST3_NO;
  }

  bool canResize() { return MPlugin->MPlugin && MPlugin->MGui->can_resize(MPlugin->MPlugin); }

  SMIE_Vst3Result adjustSize(Steinberg_ViewRect* ARect) {
    if (!canResize()) {
      Steinberg_ViewRect now;
      if (getSize(&now) != SMIE_VST3_OK) return SMIE_VST3_NO;
      ARect->right = ARect->left + now.right;
      ARect->bottom = ARect->top + now.bottom;
      return SMIE_VST3_OK;
    }
    uint32_t width = std::max(ARect->right - ARect->left,1);
    uint32_t height = std::max(ARect->bottom - ARect->top,1);
    if (!MPlugin->MGui->adjust_size(MPlugin->MPlugin,&width,&height)) return SMIE_VST3_NO;
    ARect->right = ARect->left + width;
    ARect->bottom = ARect->top + height;
    return SMIE_VST3_OK;
  }

};

//----------

// the keys come from the window itself, so we don't want them from the host

inline SMIE_Vst3View::SMIE_Vst3View(SMIE_Vst3Plugin* APlugin) {
  static const Steinberg_IPlugViewVtbl vtbl = {
    [](void* v, const Steinberg_TUID id, void** result) { return get(v)->query(id,result); },
    [](void* v) { return (Steinberg_uint32)++get(v)->MRefCount; },
    [](void* v) { return (Steinberg_uint32)get(v)->release(); },
    [](void*, const char* type) { return (type && strcmp(type,Steinberg_kPlatformTypeX11EmbedWindowID) == 0) ? SMIE_VST3_OK : SMIE_VST3_NO; },
    [](void* v, void* parent, const char* type) { return get(v)->attach(parent,type); },
    [](void* v) { get(v)->detach(); return SMIE_VST3_OK; },
    [](void*, float) { return SMIE_VST3_NO; },
    [](void*, Steinberg_char16, Steinberg_int16, Steinberg_int16) { return SMIE_VST3_NO; },
    [](void*, Steinberg_char16, Steinberg_int16, Steinberg_int16) { return SMIE_VST3_NO; },
    [](void* v, Steinberg_ViewRect* rect) { return get(v)->getSize(rect); },
    [](void* v, Steinberg_ViewRect* rect) { return get(v)->setSize(rect); },
    [](void*, Steinberg_TBool) { return SMIE_VST3_OK; },
    [](void* v, Steinberg_IPlugFrame* frame) { get(v)->setFrame(frame); return SMIE_VST3_OK; },
    [](void* v) { return get(v)->canResize() ? SMIE_VST3_OK : SMIE_VST3_NO; },
    [](void* v, Steinberg_ViewRect* rect) { return get(v)->adjustSize(rect); }
  };
  MVtbl = &vtbl;
  MPlugin = APlugin;
  MPlugin->addRef();
  MPlugin->MView = this;
}

//----------

inline Steinberg_IPlugView* SMIE_Vst3Plugin::createView(const char* AName) {
  if (!MPlugin || !AName || (strcmp(AName,Steinberg_Vst_ViewType_kEditor) != 0)) return nullptr;
  SMIE_Vst3View* view = SMIE_Vst3View::create(this);
  return view ? view->getView() : nullptr;
}

inline void SMIE_Vst3Plugin::sendSize() {
  uint32_t width = MWantWidth.exchange(0);
  uint32_t height = MWantHeight.exchange(0);
  if (MView && (width > 0) && (height > 0)) MView->resize(width,height);
}

//----------------------------------------------------------------------

inline void SMIE_Vst3Plugin::setupFaces() {

  static const Steinberg_Vst_IComponentVtbl component = {
    face_query, face_add_ref, face_release, face_initialize, face_terminate,
    [](void*, Steinberg_TUID) { return (SMIE_Vst3Result)Steinberg_kNotImplemented; },      // the controller is the same object
    [](void*, Steinberg_Vst_IoMode) { return SMIE_VST3_OK; },
    [](void* f, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir) { return (Steinberg_int32)get(f)->getBusCount(type,dir); },
    [](void* f, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, Steinberg_int32 index, Steinberg_Vst_BusInfo* info) { return get(f)->getBusInfo(type,dir,index,info); },
    [](void*, Steinberg_Vst_RoutingInfo*, Steinberg_Vst_RoutingInfo*) { return (SMIE_Vst3Result)Steinberg_kNotImplemented; },
    [](void* f, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, Steinberg_int32 index, Steinberg_TBool) { return get(f)->isBus(type,dir,index) ? SMIE_VST3_OK : SMIE_VST3_BAD; },
    [](void* f, Steinberg_TBool state) { return get(f)->setActive(state); },
    [](void* f, Steinberg_IBStream* stream) { return get(f)->setState(stream); },
    [](void* f, Steinberg_IBStream* stream) { return get(f)->getState(stream); }
  };

  static const Steinberg_Vst_IAudioProcessorVtbl processor = {
    face_query, face_add_ref, face_release,
    [](void* f, Steinberg_Vst_SpeakerArrangement* in, Steinberg_int32 num_in, Steinberg_Vst_SpeakerArrangement* out, Steinberg_int32 num_out) { return get(f)->setArrangements(in,num_in,out,num_out); },
    [](void* f, Steinberg_Vst_BusDirection dir, Steinberg_int32 index, Steinberg_Vst_SpeakerArrangement* result) {
      if (!get(f)->isBus(Steinberg_Vst_MediaTypes_kAudio,dir,index)) return SMIE_VST3_BAD;
      *result = getArrangement(get(f)->MPorts[dir][index]);
      return SMIE_VST3_OK;
    },
    [](void*, Steinberg_int32 size) { return (size == Steinberg_Vst_SymbolicSampleSizes_kSample32) ? SMIE_VST3_OK : SMIE_VST3_NO; },
    [](void* f) { return (Steinberg_uint32)(get(f)->MLatency && get(f)->MIsActive ? get(f)->MLatency->get(get(f)->MPlugin) : 0); },
    [](void* f, Steinberg_Vst_ProcessSetup* setup) {
      if (get(f)->MIsActive || (setup->maxSamplesPerBlock < 1) || !(setup->sampleRate > 0.0)) return SMIE_VST3_NO;
      if (setup->symbolicSampleSize != Steinberg_Vst_SymbolicSampleSizes_kSample32) return SMIE_VST3_NO;
      get(f)->MSampleRate = setup->sampleRate;
      get(f)->MMaxFrames = setup->maxSamplesPerBlock;
      return SMIE_VST3_OK;
    },
    [](void* f, Steinberg_TBool state) { if (!state) get(f)->stop(); return SMIE_VST3_OK; },
    [](void* f, Steinberg_Vst_ProcessData* data) { return get(f)->process(data); },
    [](void* f) {
      uint32_t tail = get(f)->MTail && get(f)->MPlugin ? get(f)->MTail->get(get(f)->MPlugin) : 0;
      return (Steinberg_uint32)((tail >= INT32_MAX) ? Steinberg_Vst_kInfiniteTail : tail);
    }
  };

  static const Steinberg_Vst_IEditControllerVtbl controller = {
    face_query, face_add_ref, face_release, face_initialize, face_terminate,
    [](void*, Steinberg_IBStream*) { return SMIE_VST3_OK; },                               // we have it already, from the component
    [](void*, Steinberg_IBStream*) { return SMIE_VST3_OK; },
    [](void*, Steinberg_IBStream*) { return SMIE_VST3_OK; },
    [](void* f) { return (Steinberg_int32)get(f)->getNumParams(); },
    [](void* f, Steinberg_int32 index, Steinberg_Vst_ParameterInfo* info) { return get(f)->getParamInfo(index,info); },
    [](void* f, Steinberg_Vst_ParamID id, double value, Steinberg_Vst_TChar* text) { return get(f)->getParamText(id,value,text); },
    [](void* f, Steinberg_Vst_ParamID id, Steinberg_Vst_TChar* text, double* value) { return get(f)->getParamFromText(id,text,value); },
    [](void* f, Steinberg_Vst_ParamID id, double value) { return get(f)->toHostPlain(id,value); },
    [](void* f, Steinberg_Vst_ParamID id, double value) { return get(f)->toHostNormal(id,value); },
    [](void* f, Steinberg_Vst_ParamID id) { return get(f)->getValue(id); },
    [](void* f, Steinberg_Vst_ParamID id, double normal) { return get(f)->setValue(id,normal); },
    [](void* f, Steinberg_Vst_IComponentHandler* handler) { return get(f)->setHandler(handler); },
    [](void* f, const char* name) { return get(f)->createView(name); }
  };

  static const Steinberg_Vst_IMidiMappingVtbl midi_mapping = {
    face_query, face_add_ref, face_release,
    [](void* f, Steinberg_int32 bus, Steinberg_int16 channel, Steinberg_Vst_CtrlNumber controller, Steinberg_Vst_ParamID* id) {
      if ((bus != 0) || (channel < 0) || (channel > 15) || (controller < 0) || (controller > 255)) return SMIE_VST3_NO;
      uint32_t result = SMIE_VST3_MIDI_PARAMS + channel * 256 + controller;
      if (get(f)->findMidi(result) < 0) return SMIE_VST3_NO;
      *id = result;
      return SMIE_VST3_OK;
    }
  };

  static const Steinberg_Vst_ChannelContext_IInfoListenerVtbl channel = {
    face_query, face_add_ref, face_release,
    [](void* f, Steinberg_Vst_IAttributeList* list) { return get(f)->setChannel(list); }
  };

  static const Steinberg_Vst_INoteExpressionControllerVtbl expression = {
    face_query, face_add_ref, face_release,
    [](void* f, Steinberg_int32 bus, Steinberg_int16) { return (Steinberg_int32)((bus == 0) && get(f)->MHasNotes ? 2 : 0); },
    [](void* f, Steinberg_int32 bus, Steinberg_int16, Steinberg_int32 index, Steinberg_Vst_NoteExpressionTypeInfo* info) { return (bus == 0) ? get(f)->getExpressionInfo(index,info) : SMIE_VST3_BAD; },
    [](void*, Steinberg_int32, Steinberg_int16, Steinberg_Vst_NoteExpressionTypeID id, double value, Steinberg_Vst_TChar* result) {
      char text[64];
      bool is_tuning = (id == Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID);
      snprintf(text,sizeof(text),"%.3f",is_tuning ? (value - 0.5) * 240.0 : value);
      SMIE_Vst3FromUtf8(result,text,128);
      return SMIE_VST3_OK;
    },
    [](void*, Steinberg_int32, Steinberg_int16, Steinberg_Vst_NoteExpressionTypeID id, const Steinberg_Vst_TChar* string, double* result) {
      char text[512];
      SMIE_Vst3ToUtf8(text,string,sizeof(text));
      bool is_tuning = (id == Steinberg_Vst_NoteExpressionTypeIDs_kTuningTypeID);
      double value = is_tuning ? atof(text) / 240.0 + 0.5 : atof(text);
      *result = std::min(std::max(value,0.0),1.0);
      return SMIE_VST3_OK;
    }
  };

  static const Steinberg_Vst_INoteExpressionPhysicalUIMappingVtbl physical = {
    face_query, face_add_ref, face_release,
    [](void* f, Steinberg_int32 bus, Steinberg_int16, Steinberg_Vst_PhysicalUIMapList* list) { return (bus == 0) ? get(f)->getPhysicalMap(list) : SMIE_VST3_NO; }
  };

  static const Steinberg_Vst_IProcessContextRequirementsVtbl requirements = {
    face_query, face_add_ref, face_release,
    [](void*) {
      return (Steinberg_uint32)(Steinberg_Vst_IProcessContextRequirements_Flags_kNeedProjectTimeMusic
        | Steinberg_Vst_IProcessContextRequirements_Flags_kNeedBarPositionMusic
        | Steinberg_Vst_IProcessContextRequirements_Flags_kNeedCycleMusic
        | Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTempo
        | Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTimeSignature
        | Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTransportState);
    }
  };

  static const Steinberg_Linux_ITimerHandlerVtbl timer = {
    face_query, face_add_ref, face_release,
    [](void* f) { get(f)->pump(); }
  };

  static const Steinberg_Vst_IUnitInfoVtbl units = {
    face_query, face_add_ref, face_release,
    [](void*) { return (Steinberg_int32)1; },
    [](void* f, Steinberg_int32 index, Steinberg_Vst_UnitInfo* info) { return get(f)->getUnitInfo(index,info); },
    [](void*) { return (Steinberg_int32)1; },
    [](void* f, Steinberg_int32 index, Steinberg_Vst_ProgramListInfo* info) { return get(f)->getProgramList(index,info); },
    [](void* f, Steinberg_Vst_ProgramListID list, Steinberg_int32 index, Steinberg_Vst_TChar* name) { return get(f)->getProgramName(list,index,name); },
    [](void*, Steinberg_Vst_ProgramListID, Steinberg_int32, Steinberg_Vst_CString, Steinberg_Vst_TChar*) { return SMIE_VST3_NO; },
    [](void*, Steinberg_Vst_ProgramListID, Steinberg_int32) { return SMIE_VST3_NO; },
    [](void*, Steinberg_Vst_ProgramListID, Steinberg_int32, Steinberg_int16, Steinberg_Vst_TChar*) { return SMIE_VST3_NO; },
    [](void*) { return Steinberg_Vst_kRootUnitId; },
    [](void*, Steinberg_Vst_UnitID) { return SMIE_VST3_OK; },
    [](void*, Steinberg_Vst_MediaType, Steinberg_Vst_BusDirection, Steinberg_int32, Steinberg_int32, Steinberg_Vst_UnitID* unit) { *unit = Steinberg_Vst_kRootUnitId; return SMIE_VST3_OK; },
    [](void*, Steinberg_int32, Steinberg_int32, Steinberg_IBStream*) { return SMIE_VST3_NO; }
  };

  MComponent    = { &component, this };
  MProcessor    = { &processor, this };
  MController   = { &controller, this };
  MMidiMapping  = { &midi_mapping, this };
  MChannel      = { &channel, this };
  MExpression   = { &expression, this };
  MPhysical     = { &physical, this };
  MRequirements = { &requirements, this };
  MTimer        = { &timer, this };
  MUnits        = { &units, this };
}

//----------------------------------------------------------------------
// factory
//----------------------------------------------------------------------

class SMIE_Vst3Factory {

private:

  static int& getCount() { static int count = 0; return count; }        // how many times we are loaded

public:

  static const clap_plugin_factory_t* getClap() { return (const clap_plugin_factory_t*)clap_entry.get_factory(CLAP_PLUGIN_FACTORY_ID); }

  //----------

  static bool load() {
    if (getCount()++ > 0) return true;
    Dl_info info = {};
    dladdr((void*)&SMIE_Vst3Factory::load,&info);
    if (clap_entry.init(info.dli_fname ? info.dli_fname : "")) return true;
    getCount() = 0;
    return false;
  }

  static bool unload() {
    if (getCount() == 0) return false;
    if (--getCount() == 0) clap_entry.deinit();
    return true;
  }

  //----------

  // the id has only the clap id in it, so it is the same in the next version of the plugin

  static void getId(const clap_plugin_descriptor_t* ADescriptor, char* AId) {
    for (int part=0; part<2; part++) {
      uint64_t hash = 14695981039346656037ull + part * 0x9e3779b97f4a7c15ull;
      for (const char* c = ADescriptor->id; *c; c++) hash = (hash ^ (uint8_t)*c) * 1099511628211ull;
      hash ^= hash >> 32;
      for (int i=0; i<8; i++) AId[part * 8 + i] = (char)(hash >> (i * 8));
    }
  }

  static const char* getCategory(const clap_plugin_descriptor_t* ADescriptor) {
    for (const char* const* feature = ADescriptor->features; feature && *feature; feature++) {
      if (strcmp(*feature,CLAP_PLUGIN_FEATURE_INSTRUMENT) == 0) return Steinberg_Vst_PlugType_kInstrumentSynth;
    }
    return Steinberg_Vst_PlugType_kFx;
  }

  //----------

  static const clap_plugin_descriptor_t* getDescriptor(int AIndex) {
    const clap_plugin_factory_t* clap = getClap();
    if (!clap || (AIndex < 0) || (AIndex >= (int)clap->get_plugin_count(clap))) return nullptr;
    return clap->get_plugin_descriptor(clap,AIndex);
  }

  static void copy(char* ADst, const char* AText, int ASize) { snprintf(ADst,ASize,"%s",AText ? AText : ""); }

  //----------

  static SMIE_Vst3Result getInfo(int AIndex, Steinberg_PClassInfo2* AInfo) {
    const clap_plugin_descriptor_t* descriptor = getDescriptor(AIndex);
    if (!descriptor) return SMIE_VST3_BAD;
    memset(AInfo,0,sizeof(*AInfo));
    getId(descriptor,AInfo->cid);
    AInfo->cardinality = Steinberg_PClassInfo_ClassCardinality_kManyInstances;
    copy(AInfo->category,"Audio Module Class",sizeof(AInfo->category));
    copy(AInfo->name,descriptor->name,sizeof(AInfo->name));
    copy(AInfo->subCategories,getCategory(descriptor),sizeof(AInfo->subCategories));
    copy(AInfo->vendor,descriptor->vendor,sizeof(AInfo->vendor));
    copy(AInfo->version,descriptor->version,sizeof(AInfo->version));
    copy(AInfo->sdkVersion,Steinberg_Vst_SDKVersionString,sizeof(AInfo->sdkVersion));
    return SMIE_VST3_OK;
  }

  //----------

  static SMIE_Vst3Result createInstance(const char* AClass, const char* AInterface, void** AResult) {
    *AResult = nullptr;
    if (!AClass || !AInterface) return SMIE_VST3_BAD;
    for (int i=0; ; i++) {
      const clap_plugin_descriptor_t* descriptor = getDescriptor(i);
      if (!descriptor) return SMIE_VST3_BAD;
      char id[16];
      getId(descriptor,id);
      if (memcmp(id,AClass,16) != 0) continue;
      SMIE_Vst3Plugin* plugin = new (std::nothrow) SMIE_Vst3Plugin(getClap(),descriptor);
      if (!plugin) return Steinberg_kOutOfMemory;
      SMIE_Vst3Result result = plugin->query(AInterface,AResult);
      plugin->release();
      return result;
    }
  }

  //----------

  // there is only one, and it is never deleted

  static Steinberg_IPluginFactory* get() {
    static const Steinberg_IPluginFactory3Vtbl vtbl = {
      [](void* factory, const Steinberg_TUID id, void** result) {
        bool ok = SMIE_Vst3IsId(id,Steinberg_FUnknown_iid) || SMIE_Vst3IsId(id,Steinberg_IPluginFactory_iid)
          || SMIE_Vst3IsId(id,Steinberg_IPluginFactory2_iid) || SMIE_Vst3IsId(id,Steinberg_IPluginFactory3_iid);
        *result = ok ? factory : nullptr;
        return ok ? SMIE_VST3_OK : (SMIE_Vst3Result)Steinberg_kNoInterface;
      },
      [](void*) { return (Steinberg_uint32)1; },
      [](void*) { return (Steinberg_uint32)1; },
      [](void*, Steinberg_PFactoryInfo* info) {
        const clap_plugin_descriptor_t* descriptor = getDescriptor(0);
        memset(info,0,sizeof(*info));
        if (descriptor) copy(info->vendor,descriptor->vendor,sizeof(info->vendor));
        if (descriptor) copy(info->url,descriptor->url,sizeof(info->url));
        info->flags = Steinberg_PFactoryInfo_FactoryFlags_kUnicode;
        return SMIE_VST3_OK;
      },
      [](void*) { return (Steinberg_int32)(getClap() ? getClap()->get_plugin_count(getClap()) : 0); },
      [](void*, Steinberg_int32 index, Steinberg_PClassInfo* info) {
        Steinberg_PClassInfo2 all;
        SMIE_Vst3Result result = getInfo(index,&all);
        if (result != SMIE_VST3_OK) return result;
        memcpy(info->cid,all.cid,sizeof(info->cid));
        info->cardinality = all.cardinality;
        memcpy(info->category,all.category,sizeof(info->category));
        memcpy(info->name,all.name,sizeof(info->name));
        return result;
      },
      [](void*, const char* id, const char* interface, void** result) { return createInstance(id,interface,result); },
      [](void*, Steinberg_int32 index, Steinberg_PClassInfo2* info) { return getInfo(index,info); },
      [](void*, Steinberg_int32 index, Steinberg_PClassInfoW* info) {
        Steinberg_PClassInfo2 all;
        SMIE_Vst3Result result = getInfo(index,&all);
        if (result != SMIE_VST3_OK) return result;
        memset(info,0,sizeof(*info));
        memcpy(info->cid,all.cid,sizeof(info->cid));
        info->cardinality = all.cardinality;
        memcpy(info->category,all.category,sizeof(info->category));
        memcpy(info->subCategories,all.subCategories,sizeof(info->subCategories));
        SMIE_Vst3FromUtf8(info->name,all.name,64);
        SMIE_Vst3FromUtf8(info->vendor,all.vendor,64);
        SMIE_Vst3FromUtf8(info->version,all.version,64);
        SMIE_Vst3FromUtf8(info->sdkVersion,all.sdkVersion,64);
        return result;
      },
      [](void*, Steinberg_FUnknown*) { return SMIE_VST3_OK; }
    };
    static Steinberg_IPluginFactory3 factory = { (Steinberg_IPluginFactory3Vtbl*)&vtbl };
    if (getCount() == 0) load();                          // the host should have called ModuleEntry
    return (Steinberg_IPluginFactory*)&factory;
  }

};

//----------------------------------------------------------------------
// what the host looks for in the library
//----------------------------------------------------------------------

#define SMIE_VST3_EXPORT extern "C" __attribute__((visibility("default"),used))

SMIE_VST3_EXPORT bool ModuleEntry(void*)                        { return SMIE_Vst3Factory::load(); }
SMIE_VST3_EXPORT bool ModuleExit()                              { return SMIE_Vst3Factory::unload(); }
SMIE_VST3_EXPORT Steinberg_IPluginFactory* GetPluginFactory()   { return SMIE_Vst3Factory::get(); }

//----------------------------------------------------------------------
#endif
