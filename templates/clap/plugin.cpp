// @NAME@. made with smie.
// this file is written again on every export, so change a copy if you want to edit it

#include <atomic>
#include <math.h>
#include <locale>
#include <new>
#include <sstream>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "sat.h"
#ifndef SAT_NO_GUI
  #include "front/smie_opengl.h"
#endif
#include "plugin/sat_plugin.h"
#include "plugin/sat_parameter.h"
#include "plugin/processor/sat_interleaved_processor.h"

#include "front/smie_front_item.h"
#ifndef SAT_NO_GUI
  #include "front/smie_front_widget.h"
#endif

#if @HAS_FILES@
  #include <memory>
  #include <mutex>
  #include "core/smie_sound_file.h"
#endif

#include "@PREFIX@.h"
#if @HAS_PICTURES@ && !defined(SAT_NO_GUI)
  #include "@PREFIX@_pictures.h"
#endif

//----------------------------------------------------------------------
// descriptor
//----------------------------------------------------------------------

clap_plugin_descriptor_t smie_descriptor = {
  .clap_version = CLAP_VERSION,
  .id           = @ID_TEXT@,
  .name         = @NAME_TEXT@,
  .vendor       = @VENDOR_TEXT@,
  .url          = @URL_TEXT@,
  .manual_url   = "",
  .support_url  = "",
  .version      = @VERSION_TEXT@,
  .description  = @DESCRIPTION_TEXT@,
  .features     = (const char*[]){ @FEATURES@, nullptr }
};

#define SMIE_LIST_MARK 0x7473696cu     // "list", before the lists of values in the state
#define SMIE_FILE_MARK 0x656c6966u     // "file", before the names of the sound files

//----------------------------------------------------------------------
// parameter
//----------------------------------------------------------------------

// "3" or "off", with the unit after it. ADecimals is for the ones that aren't whole numbers

static void smie_show_value(const @PREFIX@_knob* AKnob, double AValue, int ADecimals, char* AText, size_t ASize) {
  const char* unit = AKnob->unit;
  if (SMIE_IsOrder(AKnob->names)) {
    SMIE_ShowOrder(AKnob->names,(int)(AValue - AKnob->min_value + 0.5),AText,ASize);
    return;
  }
  if (AKnob->names[0]) {
    double range = AKnob->max_value - AKnob->min_value;
    int number = (int)((AValue - AKnob->min_value) / range * AKnob->steps + 0.5);
    const char* name = AKnob->names;
    for (; (number > 0) && strchr(name,'/'); number--) name = strchr(name,'/') + 1;
    snprintf(AText,ASize,"%.*s%s%s",(int)strcspn(name,"/"),name,unit[0] ? " " : "",unit);
    return;
  }
  if (AKnob->is_whole) AValue = floor(AValue + 0.5) + 0.0;
  snprintf(AText,ASize,"%.*f%s%s",AKnob->is_whole ? 0 : ADecimals,AValue,unit[0] ? " " : "",unit);
}

// the other way. a name can be shorter, as long as it begins the same

static double smie_read_value(const @PREFIX@_knob* AKnob, const char* AText) {
  size_t length = strlen(AText);
  int order = 0;
  if (SMIE_IsOrder(AKnob->names) && SMIE_ReadOrder(AKnob->names,AText,&order)) return AKnob->min_value + order;
  for (int pass=0; (pass < 2) && AKnob->names[0] && length; pass++) {        // first the whole name
    const char* name = AKnob->names;
    for (int i=0; name; i++) {
      if (((pass == 1) || (strcspn(name,"/") == length)) && (strcspn(name,"/") >= length) && (strncasecmp(name,AText,length) == 0)) {
        return AKnob->min_value + i * (AKnob->max_value - AKnob->min_value) / AKnob->steps;
      }
      name = strchr(name,'/');
      if (name) name++;
    }
  }
  return atof(AText);
}

// where it will be, when it can only be at some places. 0 to 1

static double smie_snap(const @PREFIX@_knob* AKnob, double AValue) {
  if ((AKnob->steps == 0) || AKnob->is_log) return AValue;
  return floor(AValue * AKnob->steps + 0.5) / AKnob->steps;
}

//----------

// a knob that multiplies (is_log), like a frequency, is 0 to 1 in the host

class smie_parameter
: public SAT_Parameter {

private:

  const @PREFIX@_knob*  MKnob       = nullptr;
  double                MModulation = 0.0;        // for all notes
  char                  MText[64]   = {0};

  static uint32_t getFlags(const @PREFIX@_knob* AKnob) {
    uint32_t flags = CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_MODULATABLE;
    if (AKnob->per_note) flags |= CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID | CLAP_PARAM_IS_MODULATABLE_PER_KEY | CLAP_PARAM_IS_MODULATABLE_PER_CHANNEL;
    if ((AKnob->steps > 0) && !AKnob->is_log && (AKnob->max_value - AKnob->min_value == (float)AKnob->steps)) {
      flags |= CLAP_PARAM_IS_STEPPED;                                       // only whole numbers can be that
      if (AKnob->names[0]) flags |= CLAP_PARAM_IS_ENUM;
    }
    return flags;
  }

public:

  static double toParam(const @PREFIX@_knob* AKnob, double AValue) {
    if (!AKnob->is_log) return AValue;
    if (AValue <= AKnob->min_value) return 0.0;
    if (AValue >= AKnob->max_value) return 1.0;
    return log(AValue / AKnob->min_value) / log(AKnob->max_value / AKnob->min_value);
  }

  smie_parameter(const @PREFIX@_knob* AKnob)
  : SAT_Parameter(AKnob->name,"",toParam(AKnob,AKnob->default_value),AKnob->is_log ? 0.0 : AKnob->min_value,AKnob->is_log ? 1.0 : AKnob->max_value,getFlags(AKnob)) {
    MKnob = AKnob;
  }

  //----------

  double toKnob(double AParam) {
    return MKnob->is_log ? MKnob->min_value * pow(MKnob->max_value / MKnob->min_value,AParam) : AParam;
  }

  double getKnobValue() { return toKnob(getModulatedValue()); }

  // the toolkit thinks that all modulation is for all notes. returns true if it is

  bool modulate(const clap_event_param_mod_t* event) {
    bool is_all = (event->note_id == -1) && (event->channel == -1) && (event->key == -1);
    if (is_all) MModulation = event->amount;
    setModulation(MModulation);
    return is_all;
  }

  // from -1 to 1

  double getAmount(double AModulation) { return MKnob->is_log ? AModulation : AModulation / (MKnob->max_value - MKnob->min_value); }

  //----------

  const char* valueToText(sat_param_t AValue) override {
    int decimals = 3;
    if (MKnob->is_log && (MKnob->max_value >= 100.0)) decimals = (MKnob->max_value >= 1000.0) ? 1 : 2;
    smie_show_value(MKnob,toKnob(AValue),decimals,MText,sizeof(MText));
    return MText;
  }

  sat_param_t textToValue(const char* AText) override {
    return toParam(MKnob,smie_read_value(MKnob,AText));
  }

};

//----------------------------------------------------------------------
// processor
//----------------------------------------------------------------------

class smie_processor
: public SAT_InterleavedProcessor {

private:

  std::atomic<@PREFIX@*> MPatch { nullptr };                           // the one that plays
  const clap_host_t* MHost = nullptr;
  const clap_host_tail_t* MTailHost = nullptr;
  std::atomic<float> MTail { 0.0f };                                   // seconds
  std::vector<std::atomic<float>> MLists;                              // the lists of values from the modules, one after the other
  std::atomic<uint32_t> MBlocks { 0 };                                 // how many times it has played
  uint32_t MSeenBlocks = 0;                                            // the same, when the window looked at it
  float* MNobody = nullptr;                                            // for outputs the host doesn't have
  float MTailSaid = 0.0f;                                              // when the host was told about it
  #if @HAS_CLOSE@
    bool MIsOpen = false;
  #endif
  #if @HAS_FILES@
    typedef std::vector<SMIE_SoundPtr> Sounds;
    struct Old { @PREFIX@* patch; bool is_open; Sounds sounds; };
    std::mutex MLoadMutex;                                             // the window and the host can choose files at the same time
    std::mutex MSwapMutex;                                             // for what is below. only a moment, and the one that plays never waits for it
    std::atomic<@PREFIX@*> MNext { nullptr };                          // with the new sounds, until it is played
    std::vector<std::string> MPaths;                                   // the files. empty: what is built in
    Sounds MSounds;                                                    // what they are. nullptr: what is built in
    Sounds MNextSounds;                                                // the ones that MNext uses
    Sounds MPlayedSounds;                                              // the ones that MPatch uses
    std::vector<Old> MOld;                                             // the ones before. the window can still be drawing the last one
    float MFileRate = 48000.0f;
  #endif
  #if @HAS_SIDE@
    float* MSilence = nullptr;                                         // when the host has no sidechain for us
  #endif
  #if @HAS_SONG@
    float  MSampleRate = 48000.0f;
    float  MTempo = 120.0f;
    double MBeat = 0.0;
  #endif

public:

  smie_processor(SAT_ProcessorListener* AListener)
  : SAT_InterleavedProcessor(AListener) {
    MPatch = (@PREFIX@*)calloc(1,@PREFIX@_size());
    #if @HAS_FILES@
      MPaths.resize(@PREFIX@_num_files);
      MSounds.resize(@PREFIX@_num_files);
    #endif
    #if @HAS_LISTS@
      if (MPatch) @PREFIX@_init(MPatch,48000.0f);                      // so we know what is in them from the beginning
      MLists = std::vector<std::atomic<float>>(getListSize());
      forLists([this](int list, int index, int place) { MLists[place] = MPatch ? @PREFIX@_get_list_values(MPatch,list)[index] : 0.0f; });
      #if @HAS_CLOSE@
        MIsOpen = (MPatch != nullptr);
      #endif
    #endif
  }

  //----------

  virtual ~smie_processor() {
    #if @HAS_FILES@
      playNext();
      for (Old& old : MOld) freeOld(old);
    #endif
    close();
    free(MPatch);
    free(MNobody);
    #if @HAS_SIDE@
      free(MSilence);
    #endif
  }

  //----------

  void setHost(const clap_host_t* AHost) {
    MHost = AHost;
    MTailHost = (const clap_host_tail_t*)AHost->get_extension(AHost,CLAP_EXT_TAIL);
  }

  float getTail()                     { return MTail; }
  bool isValid()                      { return (MPatch != nullptr); }

  // for the window

  @PREFIX@* getPatch() {
    #if @HAS_FILES@
      if (@PREFIX@* next = MNext) return next;
    #endif
    return MPatch;
  }

  //----------

  // lists of values, like the steps in a sequencer. they aren't params, but are saved with them

  #if @HAS_LISTS@

  static size_t getListSize() {
    size_t result = 0;
    for (int i=0; i<@PREFIX@_num_lists; i++) result += @PREFIX@_get_list(i)->count;
    return result;
  }

  template <class F> static void forLists(F AFunction) {
    int place = 0;
    for (int list=0; list<@PREFIX@_num_lists; list++) for (int i=0; i<@PREFIX@_get_list(list)->count; i++) AFunction(list,i,place++);
  }

  void writeLists(@PREFIX@* APatch) { forLists([this,APatch](int list, int index, int place) { @PREFIX@_set_list(APatch,list,index,MLists[place]); }); }

  std::vector<float> getLists() { return std::vector<float>(MLists.begin(),MLists.end()); }

  void setListValue(int AList, int AIndex, float AValue) {
    if (isnan(AValue)) return;
    const @PREFIX@_list* info = @PREFIX@_get_list(AList);
    forLists([&](int list, int index, int place) { if ((list == AList) && (index == AIndex)) MLists[place] = fminf(fmaxf(AValue,info->min_value),info->max_value); });
  }

  #endif

  // before the window looks at it. when nothing is playing, nobody else gives it the values

  void refresh() {
    #if @HAS_LISTS@
      writeLists(getPatch());
    #endif
    uint32_t blocks = MBlocks;
    bool is_playing = (blocks != MSeenBlocks);
    MSeenBlocks = blocks;
    for (int i=0; !is_playing && (i<@PREFIX@_num_knobs); i++) @PREFIX@_set_value(getPatch(),i,((smie_parameter*)getParameter(i))->getKnobValue());
  }

  //----------

  // other sound files. it is made ready beside the one that plays, and then they change places

  #if @HAS_FILES@

  std::vector<std::string> getPaths() {
    std::lock_guard<std::mutex> lock(MSwapMutex);
    return MPaths;
  }

  bool isMissing(int AFile) {
    std::lock_guard<std::mutex> lock(MSwapMutex);
    return !MPaths[AFile].empty() && !MSounds[AFile];
  }

  // a file that can't be read is remembered, but what is built in is used. returns what is wrong, or an empty text

  std::string setPaths(const std::vector<std::string>& APaths) {
    std::lock_guard<std::mutex> load_lock(MLoadMutex);
    std::string error;
    Sounds sounds(@PREFIX@_num_files);
    for (int i=0; i<@PREFIX@_num_files; i++) if (!APaths[i].empty()) sounds[i] = SMIE_SoundFile::load(APaths[i],&error,@PREFIX@_file_is_picture(i));
    {
      std::lock_guard<std::mutex> lock(MSwapMutex);
      MPaths = APaths;
      if (sounds == MSounds) return error;
    }
    @PREFIX@* patch = (@PREFIX@*)calloc(1,@PREFIX@_size());
    if (!patch) return "there is no room for it";
    init(patch,sounds,MFileRate);
    #if @HAS_LISTS@
      writeLists(patch);
    #endif
    for (int i=0; i<@PREFIX@_num_knobs; i++) @PREFIX@_set_value(patch,i,((smie_parameter*)getParameter(i))->getKnobValue());
    std::vector<Old> old;
    {
      std::lock_guard<std::mutex> lock(MSwapMutex);
      old.swap(MOld);
      MOld.reserve(4);                                                 // so playNext doesn't have to
      if (MNext) MOld.push_back({ MNext, true, MNextSounds });         // it was never played
      MSounds = sounds;
      MNextSounds = sounds;
      MNext = patch;
    }
    for (Old& one : old) freeOld(one);
    return error;
  }

  static void init(@PREFIX@* APatch, const Sounds& ASounds, float ASampleRate) {
    @PREFIX@_file files[@PREFIX@_num_files] = {};
    for (int i=0; i<@PREFIX@_num_files; i++) {
      const SMIE_Sound* sound = ASounds[i].get();
      if (sound) files[i] = { sound->left.data(), sound->right.empty() ? sound->left.data() : sound->right.data(), (int)sound->left.size(), sound->rate };
    }
    @PREFIX@_init_with_files(APatch,ASampleRate,files);
  }

  static void freeOld(Old& AOld) {
    #if @HAS_CLOSE@
      if (AOld.is_open) @PREFIX@_close(AOld.patch);
    #endif
    free(AOld.patch);
  }

  // if somebody else is just there, it can wait until the next time

  void playNext() {
    if (!MNext || !MSwapMutex.try_lock()) return;
    if (MNext) {
      bool is_open = true;
      #if @HAS_CLOSE@
        is_open = MIsOpen;
        MIsOpen = true;
      #endif
      MOld.push_back({ MPatch, is_open, {} });
      MOld.back().sounds.swap(MPlayedSounds);
      MPlayedSounds.swap(MNextSounds);
      MPatch = MNext.exchange(nullptr);
    }
    MSwapMutex.unlock();
  }

  #endif

  //----------

  // modules that use a library give back what they have got

  void close() {
    #if @HAS_CLOSE@
      if (MIsOpen) @PREFIX@_close(MPatch);
      MIsOpen = false;
    #endif
  }

  void start(float ASampleRate, uint32_t AMaxFrames) {
    #if @HAS_FILES@
      std::lock_guard<std::mutex> lock(MLoadMutex);
      playNext();
    #endif
    close();
    free(MNobody);
    MNobody = (float*)calloc(AMaxFrames,sizeof(float));
    #if @HAS_SIDE@
      free(MSilence);
      MSilence = (float*)calloc(AMaxFrames,sizeof(float));
    #endif
    #if @HAS_SONG@
      MSampleRate = ASampleRate;
      MBeat = 0.0;
    #endif
    #if @HAS_FILES@
      MFileRate = ASampleRate;
      init(MPatch,MSounds,ASampleRate);
      MPlayedSounds = MSounds;
    #else
      @PREFIX@_init(MPatch,ASampleRate);
    #endif
    #if @HAS_CLOSE@
      MIsOpen = true;
    #endif
    MTail = @PREFIX@_get_tail(MPatch);
  }

  void silence()                      { @PREFIX@_reset(MPatch); }

  //----------

  #if @HAS_MIDI@

  // key and channel are -1 when all notes are meant

  void noteOnEvent(const clap_event_note_t* event) override    { @PREFIX@_note_on(MPatch,event->note_id,event->channel,event->key,event->velocity); }
  void noteOffEvent(const clap_event_note_t* event) override   { @PREFIX@_note_release(MPatch,event->note_id,event->channel,event->key,event->velocity); }
  void noteChokeEvent(const clap_event_note_t* event) override { @PREFIX@_note_release(MPatch,event->note_id,event->channel,event->key,event->velocity); }
  void midiEvent(const clap_event_midi_t* event) override      { @PREFIX@_midi(MPatch,event->data[0],event->data[1],event->data[2]); }

  #endif

  #if @HAS_NOTES@

  void noteExpressionEvent(const clap_event_note_expression_t* event) override {
    switch (event->expression_id) {
      case CLAP_NOTE_EXPRESSION_TUNING:     @PREFIX@_note_change(MPatch,event->note_id,event->channel,event->key,@PREFIX@_BEND,event->value); break;
      case CLAP_NOTE_EXPRESSION_PRESSURE:   @PREFIX@_note_change(MPatch,event->note_id,event->channel,event->key,@PREFIX@_PRESSURE,event->value); break;
      case CLAP_NOTE_EXPRESSION_BRIGHTNESS: @PREFIX@_note_change(MPatch,event->note_id,event->channel,event->key,@PREFIX@_TIMBRE,event->value); break;
    }
  }

  #endif

  //----------

  void paramModEvent(const clap_event_param_mod_t* event) override {
    smie_parameter* parameter = (smie_parameter*)getParameter(event->param_id);
    if (parameter->modulate(event)) return;
    #if @HAS_NOTES@
      @PREFIX@_note_knob(MPatch,event->note_id,event->channel,event->key,event->param_id,parameter->getAmount(event->amount));
    #endif
  }

  //----------

  // called for the audio between two events

  // never louder than 12 dB over the top, and never something that isn't a number. an echo that feeds itself can grow for ever. the ears first

  void protect(float* const* AOutputs, uint32_t ALength) {
    bool is_broken = false;
    for (uint32_t i=0; i<@PREFIX@_num_outputs*2; i++) {
      float* output = AOutputs[i];
      for (uint32_t j=0; j<ALength; j++) {
        if (!(fabsf(output[j]) < 1e18f)) is_broken = true;
        else if (output[j] > 4.0f) output[j] = 4.0f;
        else if (output[j] < -4.0f) output[j] = -4.0f;
      }
    }
    if (!is_broken) return;
    @PREFIX@_reset(MPatch);
    for (uint32_t i=0; i<@PREFIX@_num_outputs*2; i++) memset(AOutputs[i],0,ALength * sizeof(float));
  }

  //----------

  void processAudio(SAT_ProcessContext* AContext, uint32_t AOffset, uint32_t ALength) override {
    const clap_process_t* process = AContext->process;
    #if @HAS_FILES@
      if (AOffset == 0) playNext();
    #endif
    for (uint32_t i=0; i<@PREFIX@_num_knobs; i++) {
      @PREFIX@_set_value(MPatch,i,((smie_parameter*)getParameter(i))->getKnobValue());
    }
    MBlocks++;
    #if @HAS_LISTS@
      writeLists(MPatch);
    #endif
    #if @HAS_SONG@
      const clap_event_transport_t* song = process->transport;      // it is for the start of the block
      if ((AOffset == 0) && song) {
        if ((song->flags & CLAP_TRANSPORT_HAS_TEMPO) && (song->tempo > 1.0)) MTempo = song->tempo;
        bool is_playing = (song->flags & CLAP_TRANSPORT_IS_PLAYING) && (song->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
        if (is_playing) MBeat = (double)song->song_pos_beats / CLAP_BEATTIME_FACTOR;    // else it goes on by itself
        @PREFIX@_set_song(MPatch,MTempo,MBeat,is_playing);
      }
      MBeat += ALength * MTempo / (60.0 * MSampleRate);
    #endif
    const float* inputs[4] = { nullptr, nullptr, nullptr, nullptr };
    #if @HAS_INPUT@
      inputs[0] = process->audio_inputs[0].data32[0] + AOffset;
      inputs[1] = process->audio_inputs[0].data32[1] + AOffset;
    #endif
    #if @HAS_SIDE@
      const uint32_t port = @HAS_INPUT@;                             // after the main input, if there is one
      inputs[2] = inputs[3] = MSilence;
      if ((process->audio_inputs_count > port) && process->audio_inputs[port].data32) {
        const clap_audio_buffer_t* side = &process->audio_inputs[port];
        if ((side->channel_count > 0) && side->data32[0]) inputs[2] = inputs[3] = side->data32[0] + AOffset;
        if ((side->channel_count > 1) && side->data32[1]) inputs[3] = side->data32[1] + AOffset;
      }
    #endif
    float* outputs[@PREFIX@_num_outputs * 2];
    for (uint32_t i=0; i<@PREFIX@_num_outputs*2; i++) {
      const clap_audio_buffer_t* buffer = (i / 2 < process->audio_outputs_count) ? &process->audio_outputs[i / 2] : nullptr;
      bool is_there = buffer && buffer->data32 && (i % 2 < buffer->channel_count) && buffer->data32[i % 2];
      outputs[i] = (is_there ? buffer->data32[i % 2] : MNobody) + AOffset;       // the host doesn't have to use all of them
    }
    @PREFIX@_process(MPatch,inputs,outputs,ALength);
    protect(outputs,ALength);
    float tail = @PREFIX@_get_tail(MPatch);
    MTail = tail;
    if (fabsf(tail - MTailSaid) > 0.02f * MTailSaid) {                 // not for every little move of a knob
      MTailSaid = tail;
      if (MTailHost) MTailHost->changed(MHost);
    }
    #if @HAS_SEND@
      int time, status, data1, data2;
      while (@PREFIX@_get_sent(MPatch,&time,&status,&data1,&data2)) {
        if (time >= (int)ALength) time = ALength - 1;
        send(process->out_events,AOffset + time,status,data1,data2);
      }
    #endif
    #if @HAS_NOTES@
      sendEnded(process->out_events,AOffset + ALength - 1);
    #endif
  }

  //----------

  #if @HAS_SEND@

  // notes and controllers for something else

  void send(const clap_output_events_t* AEvents, uint32_t ATime, int AStatus, int AData1, int AData2) {
    if (!AEvents || !AEvents->try_push) return;
    if (AStatus >= 256) {                         // a change in one note
      static const int what[] = { CLAP_NOTE_EXPRESSION_TUNING, CLAP_NOTE_EXPRESSION_PRESSURE, CLAP_NOTE_EXPRESSION_BRIGHTNESS };
      clap_event_note_expression_t event = {};
      event.header.size = sizeof(event);
      event.header.time = ATime;
      event.header.type = CLAP_EVENT_NOTE_EXPRESSION;
      event.expression_id = what[(AStatus / 256 - 1) % 3];
      event.note_id = -1;
      event.channel = AStatus & 15;
      event.key = AData1;
      event.value = AData2 / 10000.0;
      AEvents->try_push(AEvents,&event.header);
      return;
    }
    int type = AStatus & 0xf0;
    if ((type == 0x90) || (type == 0x80)) {
      clap_event_note_t event = {};
      event.header.size = sizeof(event);
      event.header.time = ATime;
      event.header.type = ((type == 0x90) && (AData2 > 0)) ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
      event.note_id = -1;
      event.channel = AStatus & 15;
      event.key = AData1;
      event.velocity = AData2 / 127.0;
      AEvents->try_push(AEvents,&event.header);
      return;
    }
    clap_event_midi_t event = {};
    event.header.size = sizeof(event);
    event.header.time = ATime;
    event.header.type = CLAP_EVENT_MIDI;
    event.data[0] = AStatus;
    event.data[1] = AData1;
    event.data[2] = AData2;
    AEvents->try_push(AEvents,&event.header);
  }

  #endif

  //----------

  #if @HAS_NOTES@

  // the host wants to know when a note is finished, so its modulators for that note can stop

  void sendEnded(const clap_output_events_t* AEvents, uint32_t ATime) {
    int id, channel, key;
    while (@PREFIX@_note_ended(MPatch,&id,&channel,&key)) {
      clap_event_note_t event = {};
      event.header.size = sizeof(event);
      event.header.time = ATime;
      event.header.type = CLAP_EVENT_NOTE_END;
      event.note_id = id;
      event.channel = channel;
      event.key = key;
      AEvents->try_push(AEvents,&event.header);
    }
  }

  #endif

};

#ifndef SAT_NO_GUI

//----------------------------------------------------------------------
// window
//----------------------------------------------------------------------

// where everything is:  kind, x, y, width, height, number, knob, text, face, size of the letters, colors, picture, frames, bare,
// and for boxes with pages: the number of the one it is in, which page, its own number, the names of the pages

static const std::vector<SMIE_FrontItem> smie_front_items = {
@FRONT_ITEMS@};

class smie_plugin;

class smie_window
: public SMIE_FrontWidget {

private:

  smie_plugin*                 MPlugin = nullptr;
  std::vector<SMIE_PicturePtr> MViewPictures = {};      // the files that modules draw

public:

  smie_window(smie_plugin* APlugin, SMIE_KnobSigns* ASigns)
  : SMIE_FrontWidget(@FRONT_WIDTH@,@FRONT_HEIGHT@,smie_front_items) {
    MPlugin = APlugin;
    MSigns = ASigns;
@FRONT_COLORS@@FRONT_PICTURES@  }

  double      getKnob(int AKnob) override;
  void        setKnob(int AKnob, double AValue) override;
  double      getKnobDefault(int AKnob) override;
  double      getKnobStep(int AKnob) override;
  std::string getKnobText(int AKnob, double AValue) override;
  void        drawView(const SMIE_FrontItem& AItem, const SMIE_Canvas* ACanvas) override;
  std::string getTyped(int AKnob) override;
  void        typeKnob(int AKnob, const std::string& AText) override;
  SMIE_PicturePtr getViewPicture(int AWhich) override { return (AWhich < (int)MViewPictures.size()) ? MViewPictures[AWhich] : nullptr; }
  #if @HAS_MOUSE@
    void      mouseView(const SMIE_FrontItem& AItem, SMIE_PictureMouse* AMouse) override;
  #endif
  #if @HAS_FILES@
    std::vector<int> getFiles(const SMIE_FrontItem& AItem) override;
    std::string getFileTitle(int AFile) override { return @PREFIX@_get_file_name(AFile); }
    std::string getFilePath(int AFile) override;
    std::string getFileError(int AFile) override;
    std::string getFileEndings(int AFile) override { return @PREFIX@_file_is_picture(AFile) ? SMIE_IMAGE_ENDINGS : SMIE_SOUND_ENDINGS; }
    std::string chooseFile(int AFile, const std::string& APath) override;
  #endif
  #if @HAS_PRESETS@
    int         getNumPresets() override;
    std::string getPresetName(int APreset) override;
    int         getPreset() override;
    bool        isPresetChanged() override;
    void        choosePreset(int APreset) override;
  #endif

};

#endif // SAT_NO_GUI

//----------------------------------------------------------------------
// pages of 8 knobs, for the host and for controllers. they are the boxes on the front
//----------------------------------------------------------------------

struct smie_page {
  const char* name;
  int         knobs[8];     // -1 = nothing
};

static const std::vector<smie_page> smie_pages = {
@KNOB_PAGES@};

#if @HAS_KEY_NAMES@

// what some of the keys are called in the host

struct smie_key_name {
  int         key;
  const char* name;
};

static const std::vector<smie_key_name> smie_key_names = {
@KEY_NAMES@};

#endif

#if @HAS_PRESETS@

//----------------------------------------------------------------------
// presets
//----------------------------------------------------------------------

struct smie_preset {
  const char* name;                       // also the key that the host uses to load it
  float       values[@PREFIX@_num_knobs]; // NAN = stays as it is
};

static const std::vector<smie_preset> smie_presets = {
@PRESETS@};

// the state of the plugin, in memory

struct smie_state {
  std::vector<uint8_t> data = {};
  size_t               pos  = 0;

  void add(const void* AData, size_t ASize) { data.insert(data.end(),(const uint8_t*)AData,(const uint8_t*)AData + ASize); }

  static int64_t read(const clap_istream_t* AStream, void* AData, uint64_t ASize) {
    smie_state* state = (smie_state*)AStream->ctx;
    size_t size = state->data.size() - state->pos;
    if (size > ASize) size = ASize;
    memcpy(AData,state->data.data() + state->pos,size);
    state->pos += size;
    return size;
  }
};

#endif

//----------------------------------------------------------------------
// plugin
//----------------------------------------------------------------------

class smie_plugin
: public SAT_Plugin {

private:

  smie_processor* MSmieProcessor  = nullptr;
  uint32_t        MLatency        = 0;        // samples
  std::atomic<double> MSampleRate { 48000.0 };
  #if @HAS_PRESETS@
    std::atomic<int> MPreset  { -1 };         // the last one that was chosen, or -1
  #endif
  #ifndef SAT_NO_GUI
    SMIE_KnobSigns MSigns;                    // what the host says about the knobs
  #endif

public:

  smie_plugin(const clap_plugin_descriptor_t* ADescriptor, const clap_host_t* AHost)
  : SAT_Plugin(ADescriptor,AHost) {
  }

  virtual ~smie_plugin() {
  }

public:

  #ifndef SAT_NO_GUI
    // no window is better than a crash, when opengl is too old

    bool gui_create(const char* AApi, bool AIsFloating) final { return SMIE_HasOpenGl() && SAT_Plugin::gui_create(AApi,AIsFloating); }
  #endif

  //----------

  bool init() final {
    registerDefaultExtensions();
    registerExtension(CLAP_EXT_REMOTE_CONTROLS);
    #if @HAS_KEY_NAMES@
      registerExtension(CLAP_EXT_NOTE_NAME);
    #endif
    #ifndef SAT_NO_GUI
      registerExtension(CLAP_EXT_PARAM_INDICATION);
      registerExtension(CLAP_EXT_TRACK_INFO);
    #endif
    #if @HAS_PRESETS@
      registerExtension(CLAP_EXT_PRESET_LOAD);
    #endif
    registerExtension(CLAP_EXT_LATENCY);
    registerExtension(CLAP_EXT_TAIL);
    #if @HAS_INPUT@
      appendStereoAudioInputPort();
    #endif
    #if @HAS_SIDE@
      SAT_AudioPort* side = new SAT_AudioPort("Sidechain",1);
      side->getInfo()->flags = 0;                 // not the main one
      appendAudioInputPort(side);
    #endif
    #if @HAS_MIDI@ || !@HAS_INPUT@
      registerExtension(CLAP_EXT_NOTE_PORTS);  // also without notes, so the host lets us sit on an instrument track
      appendClapNoteInputPort();
    #elif @HAS_SEND@
      registerExtension(CLAP_EXT_NOTE_PORTS);
    #endif
    #if @HAS_SEND@
      appendClapNoteOutputPort();
    #endif
    #if @HAS_NOTES@
      registerExtension(CLAP_EXT_VOICE_INFO);
    #endif
    #if @HAS_OUTPUT@
      appendStereoAudioOutputPort();
    #endif
    for (int i=2; i<=@PREFIX@_num_outputs; i++) {
      char name[16];
      snprintf(name,sizeof(name),"Out %i",i);
      SAT_AudioPort* port = new SAT_AudioPort(name,i - 1);
      port->getInfo()->flags = 0;                 // not the main one
      appendAudioOutputPort(port);
    }
    MSmieProcessor = new smie_processor(this);
    MSmieProcessor->setHost(getClapHost());
    setProcessor(MSmieProcessor);
    if (!MSmieProcessor->isValid()) return false;
    for (int i=0; i<@PREFIX@_num_knobs; i++) {
      appendParameter(new smie_parameter(@PREFIX@_get_knob(i)));
    }
    #ifndef SAT_NO_GUI
      setInitialEditorSize(@FRONT_WIDTH@,@FRONT_HEIGHT@);
      track_info_changed();
    #endif
    return SAT_Plugin::init();
  }

  //----------

  @PREFIX@* getPatch() { return MSmieProcessor->getPatch(); }
  smie_processor* getSmieProcessor() { return MSmieProcessor; }

  //----------

  // the lists come after the params, and then the files. a state without them is ok: it is from a preset, or from before they were there

  bool state_save(const clap_ostream_t* stream) final {
    if (!SAT_Plugin::state_save(stream)) return false;
    #if @HAS_LISTS@
      std::vector<float> values = MSmieProcessor->getLists();
      uint32_t head[2] = { SMIE_LIST_MARK, (uint32_t)values.size() };
      if (!writeAll(stream,head,sizeof(head)) || !writeAll(stream,values.data(),values.size() * sizeof(float))) return false;
    #endif
    #if @HAS_FILES@
      std::string text;
      std::vector<std::string> paths = MSmieProcessor->getPaths();
      for (int i=0; i<@PREFIX@_num_files; i++) text += std::string(@PREFIX@_get_file_name(i)) + "\n" + paths[i] + "\n";
      uint32_t files[2] = { SMIE_FILE_MARK, (uint32_t)text.size() };
      if (!writeAll(stream,files,sizeof(files)) || !writeAll(stream,text.data(),text.size())) return false;
    #endif
    return true;
  }

  void loadMore(const clap_istream_t* stream) {
    #if @HAS_LISTS@
      loadLists(stream);
    #endif
    #if @HAS_FILES@
      loadFiles(stream);
    #endif
  }

  #if @HAS_LISTS@

  void loadLists(const clap_istream_t* stream) {
    uint32_t head[2] = { 0, 0 };
    if (!readAll(stream,head,sizeof(head)) || (head[0] != SMIE_LIST_MARK) || (head[1] > 1000000)) return;
    std::vector<float> values(head[1]);
    if (!values.empty() && !readAll(stream,values.data(),values.size() * sizeof(float))) return;
    smie_processor::forLists([&](int list, int index, int place) { if (place < (int)values.size()) MSmieProcessor->setListValue(list,index,values[place]); });
  }

  #endif

  #if @HAS_FILES@

  // the names of the modules are there, so it doesn't matter if there are more of them now

  void loadFiles(const clap_istream_t* stream) {
    uint32_t head[2] = { 0, 0 };
    if (!readAll(stream,head,sizeof(head)) || (head[0] != SMIE_FILE_MARK) || (head[1] > 1000000)) return;
    std::string text(head[1],' ');
    if (!text.empty() && !readAll(stream,&text[0],text.size())) return;
    std::vector<std::string> paths(@PREFIX@_num_files);
    std::istringstream lines(text);
    std::string name, path;
    while (std::getline(lines,name) && std::getline(lines,path)) {
      for (int i=0; i<@PREFIX@_num_files; i++) if (name == @PREFIX@_get_file_name(i)) paths[i] = path;
    }
    MSmieProcessor->setPaths(paths);
  }

  #endif

  #if !@HAS_PRESETS@

  bool state_load(const clap_istream_t* stream) final {
    if (!SAT_Plugin::state_load(stream)) return false;
    loadMore(stream);
    return true;
  }

  #endif

  void tellChanged() {
    const clap_host_t* host = getClapHost();
    const clap_host_state_t* state = (const clap_host_state_t*)host->get_extension(host,CLAP_EXT_STATE);
    if (state && state->mark_dirty) state->mark_dirty(host);
  }

  #if @HAS_FILES@

  // from the window. returns what is wrong, or an empty text. then it is as it was

  std::string chooseFile(int AFile, const std::string& APath) {
    std::string error;
    if (!APath.empty() && !SMIE_SoundFile::load(APath,&error,@PREFIX@_file_is_picture(AFile))) return error;
    std::vector<std::string> paths = MSmieProcessor->getPaths();
    paths[AFile] = APath;
    MSmieProcessor->setPaths(paths);
    tellChanged();
    return "";
  }

  #endif

  #if @HAS_LISTS@

  // from the window. the host must know that there is something new to save

  void setListValue(int AList, int AIndex, float AValue) {
    MSmieProcessor->setListValue(AList,AIndex,AValue);
    tellChanged();
  }

  #endif

  //----------

  #ifndef SAT_NO_GUI

  bool setupEditor(SAT_Editor* AEditor) final {
    SAT_Window* window = AEditor->getWindow();
    SAT_RootWidget* root = new SAT_RootWidget(window);
    window->setRootWidget(root);
    root->setFillBackground(false);
    root->setDrawBorder(false);
    smie_window* front = new smie_window(this,&MSigns);
    front->setWindow(window);
    root->appendChild(front);
    return true;
  }

  //----------

  // which knobs a controller turns, and which have automation.
  // the colors and the texts can be missing

  void param_indication_set_mapping(clap_id param_id, bool has_mapping, const clap_color_t* color, const char* label, const char* description) final {
    uint32_t number = color ? toNumber(*color) : 0;
    if (param_id < getNumParameters()) MSigns.setMapping(param_id,has_mapping,&number,label,description);
  }

  void param_indication_set_automation(clap_id param_id, uint32_t automation_state, const clap_color_t* color) final {
    uint32_t number = color ? toNumber(*color) : 0;
    if (param_id < getNumParameters()) MSigns.setAutomation(param_id,automation_state,&number);
  }

  // the name and the color of the track we are on. some hosts only know it later, and then they call this

  void track_info_changed() final {
    const clap_host_t* host = getClapHost();
    const clap_host_track_info_t* track = (const clap_host_track_info_t*)host->get_extension(host,CLAP_EXT_TRACK_INFO);
    if (!track) track = (const clap_host_track_info_t*)host->get_extension(host,CLAP_EXT_TRACK_INFO_COMPAT);
    clap_track_info_t info = {};
    if (!track || !track->get(host,&info)) return;
    info.name[sizeof(info.name) - 1] = 0;
    uint32_t color = toNumber(info.color);
    MSigns.setTrack((info.flags & CLAP_TRACK_INFO_HAS_TRACK_NAME) ? info.name : "",(info.flags & CLAP_TRACK_INFO_HAS_TRACK_COLOR) ? &color : nullptr);
  }

  static uint32_t toNumber(const clap_color_t& AColor) {
    return ((uint32_t)AColor.alpha << 24) | (AColor.red << 16) | (AColor.green << 8) | AColor.blue;
  }

  #endif

  //----------

  bool activate(double sample_rate, uint32_t min_frames_count, uint32_t max_frames_count) final {
    MSmieProcessor->start(sample_rate,max_frames_count);
    MLatency = (uint32_t)(@LATENCY@ * sample_rate);
    MSampleRate = sample_rate;
    return SAT_Plugin::activate(sample_rate,min_frames_count,max_frames_count);
  }

  //----------

  uint32_t latency_get() final { return MLatency; }

  // in samples. INT32_MAX is forever

  uint32_t tail_get() final {
    double samples = ceil(MSmieProcessor->getTail() * MSampleRate);
    return (samples < INT32_MAX) ? (uint32_t)samples : INT32_MAX;
  }

  //----------

  #if @HAS_PRESETS@

  // the presets are inside the plugin, so there is no file

  bool preset_load_from_location(uint32_t location_kind, const char* location, const char* load_key) final {
    const clap_host_t* host = getClapHost();
    const clap_host_preset_load_t* answer = (const clap_host_preset_load_t*)host->get_extension(host,CLAP_EXT_PRESET_LOAD);
    bool ok = false;
    for (const smie_preset& preset : smie_presets) {
      if ((location_kind != CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN) || !load_key || (strcmp(load_key,preset.name) != 0)) continue;
      ok = loadPreset(preset);
      break;
    }
    if (ok && answer && answer->loaded) answer->loaded(host,location_kind,location,load_key);
    if (!ok && answer && answer->on_error) answer->on_error(host,location_kind,location,load_key,0,"there is no such preset");
    return ok;
  }

  // the same as when the host loads a project. it can be playing

  bool loadPreset(const smie_preset& APreset) {
    smie_state state;
    uint32_t version = SAT_PLUGIN_STATE_VERSION, count = @PREFIX@_num_knobs;
    state.add(&version,sizeof(version));
    state.add(&count,sizeof(count));
    for (uint32_t i=0; i<count; i++) {
      double value = getParameter(i)->getValue();
      if (!isnan(APreset.values[i])) value = smie_parameter::toParam(@PREFIX@_get_knob(i),APreset.values[i]);
      state.add(&value,sizeof(value));
    }
    clap_istream_t stream = { &state, smie_state::read };
    if (!state_load(&stream)) return false;
    MPreset = &APreset - smie_presets.data();
    return true;
  }

  bool state_load(const clap_istream_t* stream) final {
    MPreset = -1;                                         // something else
    if (!SAT_Plugin::state_load(stream)) return false;
    loadMore(stream);
    return true;
  }

  // where a knob is in a preset, 0 to 1. a knob that isn't in it is where it is

  double getPresetKnob(int APreset, int AKnob) {
    SAT_Parameter* parameter = getParameter(AKnob);
    float value = smie_presets[APreset].values[AKnob];
    return parameter->normalize(isnan(value) ? parameter->getValue() : smie_parameter::toParam(@PREFIX@_get_knob(AKnob),value));
  }

  bool isPreset(int APreset) {
    for (int i=0; i<@PREFIX@_num_knobs; i++) {
      if (fabs(getParameter(i)->normalize(getParameter(i)->getValue()) - getPresetKnob(APreset,i)) > 1e-5) return false;
    }
    return true;
  }

  // the last one, or one that is the same. -1 = none. it can be changed after that

  int getPreset() {
    int last = MPreset;
    if ((last >= 0) && isPreset(last)) return last;
    for (size_t i=0; i<smie_presets.size(); i++) if (isPreset(i)) return i;
    return last;
  }

  #ifndef SAT_NO_GUI

  // from the window: like turning all the knobs, so the host sees it too

  void choosePreset(int APreset) {
    for (int i=0; i<@PREFIX@_num_knobs; i++) {
      if (!isnan(smie_presets[APreset].values[i])) on_EditorListener_update(i,getPresetKnob(APreset,i));
    }
    MPreset = APreset;
  }

  #endif

  #endif

  //----------

  #if @HAS_KEY_NAMES@

  uint32_t note_name_count() final { return smie_key_names.size(); }

  bool note_name_get(uint32_t index, clap_note_name_t* note_name) final {
    if (index >= smie_key_names.size()) return false;
    memset(note_name,0,sizeof(*note_name));
    note_name->port = note_name->channel = -1;
    note_name->key = smie_key_names[index].key;
    snprintf(note_name->name,sizeof(note_name->name),"%s",smie_key_names[index].name);
    return true;
  }

  #endif

  //----------

  uint32_t remote_controls_count() final { return smie_pages.size(); }

  bool remote_controls_get(uint32_t page_index, clap_remote_controls_page_t* page) final {
    if (page_index >= smie_pages.size()) return false;
    memset(page,0,sizeof(*page));
    page->page_id = page_index;
    snprintf(page->section_name,sizeof(page->section_name),"%s","Knobs");
    snprintf(page->page_name,sizeof(page->page_name),"%s",smie_pages[page_index].name);
    for (int i=0; i<CLAP_REMOTE_CONTROLS_COUNT; i++) {
      int knob = smie_pages[page_index].knobs[i];
      page->param_ids[i] = (knob >= 0) ? knob : CLAP_INVALID_ID;
    }
    return true;
  }

  //----------

  // midi too, for the pitch bend and the pedal

  bool note_ports_get(uint32_t index, bool is_input, clap_note_port_info_t* info) final {
    if (!SAT_Plugin::note_ports_get(index,is_input,info)) return false;
    info->supported_dialects |= CLAP_NOTE_DIALECT_MIDI;
    return true;
  }

  //----------

  #if @HAS_NOTES@

  bool voice_info_get(clap_voice_info_t* info) final {
    info->voice_count    = @PREFIX@_num_voices;
    info->voice_capacity = @PREFIX@_num_voices;
    info->flags          = CLAP_VOICE_INFO_SUPPORTS_OVERLAPPING_NOTES;
    return true;
  }

  #endif

  //----------

  void reset() final {
    MSmieProcessor->silence();
    SAT_Plugin::reset();
  }

};

#ifndef SAT_NO_GUI

// knobs are from 0 to 1 here

double smie_window::getKnob(int AKnob) {
  SAT_Parameter* parameter = MPlugin->getParameter(AKnob);
  return smie_snap(@PREFIX@_get_knob(AKnob),parameter->normalize(parameter->getValue()));
}

void smie_window::setKnob(int AKnob, double AValue) {
  MPlugin->on_EditorListener_update(AKnob,smie_snap(@PREFIX@_get_knob(AKnob),AValue));
}

double smie_window::getKnobDefault(int AKnob) {
  SAT_Parameter* parameter = MPlugin->getParameter(AKnob);
  return parameter->normalize(parameter->getDefaultValue());
}

double smie_window::getKnobStep(int AKnob) {
  int steps = @PREFIX@_get_knob(AKnob)->steps;
  return (steps > 0) ? 1.0 / steps : 0.0;
}

std::string smie_window::getKnobText(int AKnob, double AValue) {
  const @PREFIX@_knob* knob = @PREFIX@_get_knob(AKnob);
  double value = knob->is_log ? knob->min_value * pow(knob->max_value / knob->min_value,AValue) : knob->min_value + AValue * (knob->max_value - knob->min_value);
  double size = fabs(value);
  char text[512];
  smie_show_value(knob,value,(size >= 1000.0) ? 0 : (size >= 100.0) ? 1 : (size >= 1.0) ? 2 : 3,text,sizeof(text));
  return text;
}

// the right button: what is typed, with a point or a comma. the unit can be after it

std::string smie_window::getTyped(int AKnob) {
  const @PREFIX@_knob* knob = @PREFIX@_get_knob(AKnob);
  double value = ((smie_parameter*)MPlugin->getParameter(AKnob))->toKnob(MPlugin->getParameter(AKnob)->getValue());
  if (!knob->names[0]) {
    std::ostringstream number;
    number.imbue(std::locale::classic());                             // always with a point
    number << (knob->is_whole ? floor(value + 0.5) + 0.0 : value);
    return number.str();
  }
  char text[512];
  smie_show_value(knob,value,0,text,sizeof(text));
  return text;
}

void smie_window::typeKnob(int AKnob, const std::string& AText) {
  const @PREFIX@_knob* knob = @PREFIX@_get_knob(AKnob);
  if (AText.empty()) return;
  char shown[512];
  int order = 0;
  float value = smie_read_value(knob,AText.c_str());                  // first the names
  smie_show_value(knob,value,0,shown,sizeof(shown));
  const bool is_order = SMIE_IsOrder(knob->names) && SMIE_ReadOrder(knob->names,AText.c_str(),&order);
  if (!is_order && (!knob->names[0] || (strncasecmp(shown,AText.c_str(),AText.size()) != 0))) {
    std::string text = AText.substr(0,AText.find(' '));
    for (char& c : text) if (c == ',') c = '.';
    std::istringstream number(text);
    number.imbue(std::locale::classic());
    if (!(number >> value) || !isfinite(value)) return;
  }
  value = fminf(fmaxf(value,knob->min_value),knob->max_value);
  setKnob(AKnob,MPlugin->getParameter(AKnob)->normalize(smie_parameter::toParam(knob,value)));
}

#if @HAS_FILES@

// the ones that belong to the module with this picture

std::vector<int> smie_window::getFiles(const SMIE_FrontItem& AItem) {
  std::vector<int> result;
  std::string begin = AItem.text + ".";
  for (int i=0; (AItem.kind == SMIE_FRONT_VIEW) && (i<@PREFIX@_num_files); i++) {
    if (std::string(@PREFIX@_get_file_name(i)).compare(0,begin.size(),begin) == 0) result.push_back(i);
  }
  return result;
}

std::string smie_window::getFilePath(int AFile) { return MPlugin->getSmieProcessor()->getPaths()[AFile]; }
std::string smie_window::getFileError(int AFile) { return MPlugin->getSmieProcessor()->isMissing(AFile) ? "it can't be read now, so the built in one is used" : ""; }
std::string smie_window::chooseFile(int AFile, const std::string& APath) { return MPlugin->chooseFile(AFile,APath); }

#endif

#if @HAS_PRESETS@

int         smie_window::getNumPresets()            { return smie_presets.size(); }
std::string smie_window::getPresetName(int APreset) { return smie_presets[APreset].name; }
int         smie_window::getPreset()                { return MPlugin->getPreset(); }
bool        smie_window::isPresetChanged()          { int now = MPlugin->getPreset(); return (now >= 0) && !MPlugin->isPreset(now); }
void        smie_window::choosePreset(int APreset)  { MPlugin->choosePreset(APreset); }

#endif

// the modules draw it themselves. SMIE_Canvas is the same as @PREFIX@_canvas

void smie_window::drawView(const SMIE_FrontItem& AItem, const SMIE_Canvas* ACanvas) {
  #if @HAS_VIEWS@
    MPlugin->getSmieProcessor()->refresh();
    @PREFIX@_draw_view(MPlugin->getPatch(),AItem.index,(const @PREFIX@_canvas*)ACanvas,AItem.w,AItem.h);
  #endif
}

#if @HAS_MOUSE@

// clicks in the pictures. SMIE_Mouse is the same as @PREFIX@_mouse. a param that isn't a knob can't be changed, because it isn't saved

void smie_window::mouseView(const SMIE_FrontItem& AItem, SMIE_PictureMouse* AMouse) {
  AMouse->user = this;
  AMouse->set_param = [](void* user, const char*, int knob, float value) {
    smie_window* window = (smie_window*)user;
    if ((knob < 0) || isnan(value)) return;
    const @PREFIX@_knob* info = @PREFIX@_get_knob(knob);
    value = fminf(fmaxf(value,info->min_value),info->max_value);
    window->setKnob(knob,window->MPlugin->getParameter(knob)->normalize(smie_parameter::toParam(info,value)));
  };
  AMouse->set_value = [](void* user, const char*, int list, int index, float value) {
    #if @HAS_LISTS@
      ((smie_window*)user)->MPlugin->setListValue(list,index,value);
    #endif
  };
  MPlugin->getSmieProcessor()->refresh();
  @PREFIX@_mouse_view(MPlugin->getPatch(),AItem.index,(@PREFIX@_mouse*)(SMIE_Mouse*)AMouse,AItem.w,AItem.h);
}

#endif

#endif // SAT_NO_GUI

#if @HAS_PRESETS@

//----------------------------------------------------------------------
// tells the host which presets there are, without making a plugin
//----------------------------------------------------------------------

static const clap_preset_discovery_provider_descriptor_t smie_provider_descriptor = {
  CLAP_VERSION, @ID_TEXT@ ".presets", @NAME_TEXT@, @VENDOR_TEXT@
};

static bool smie_provider_init(const clap_preset_discovery_provider_t* provider) {
  const clap_preset_discovery_indexer_t* indexer = (const clap_preset_discovery_indexer_t*)provider->provider_data;
  clap_preset_discovery_location_t location = { CLAP_PRESET_DISCOVERY_IS_FACTORY_CONTENT, @NAME_TEXT@, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr };
  return indexer->declare_location(indexer,&location);
}

static bool smie_provider_get_metadata(const clap_preset_discovery_provider_t* provider, uint32_t location_kind, const char* location, const clap_preset_discovery_metadata_receiver_t* receiver) {
  if (location_kind != CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN) return false;
  clap_universal_plugin_id_t id = { "clap", smie_descriptor.id };
  for (const smie_preset& preset : smie_presets) {
    if (!receiver->begin_preset(receiver,preset.name,preset.name)) break;         // the host has got enough
    receiver->add_plugin_id(receiver,&id);
    receiver->set_flags(receiver,CLAP_PRESET_DISCOVERY_IS_FACTORY_CONTENT);
    if (smie_descriptor.vendor[0]) receiver->add_creator(receiver,smie_descriptor.vendor);
  }
  return true;
}

static const clap_preset_discovery_provider_t* smie_provider_create(const clap_preset_discovery_factory_t* factory, const clap_preset_discovery_indexer_t* indexer, const char* provider_id) {
  if (!provider_id || (strcmp(provider_id,smie_provider_descriptor.id) != 0)) return nullptr;
  return new clap_preset_discovery_provider_t {
    &smie_provider_descriptor, (void*)indexer, smie_provider_init,
    [](const clap_preset_discovery_provider_t* provider) { delete provider; },
    smie_provider_get_metadata,
    [](const clap_preset_discovery_provider_t*, const char*) -> const void* { return nullptr; }
  };
}

// the toolkit has the place for this factory, but not the factory. it looks for this name

#include "plugin/clap/sat_clap_factory.h"
#define SAT_PLUGIN_INCLUDE_CLAP_PRESET_DISCOVERY_FACTORY

static const clap_preset_discovery_factory_t SAT_CLAP_PRESET_DISCOVERY_FACTORY = {
  [](const clap_preset_discovery_factory_t*) -> uint32_t { return 1; },
  [](const clap_preset_discovery_factory_t*, uint32_t index) { return (index == 0) ? &smie_provider_descriptor : nullptr; },
  smie_provider_create
};

#endif

//----------------------------------------------------------------------
// entry point
//----------------------------------------------------------------------

#include "plugin/sat_entry.h"
SAT_PLUGIN_ENTRY(smie_descriptor,smie_plugin);

#include "vst3/smie_vst3.h"      // makes it a vst3 plugin too
