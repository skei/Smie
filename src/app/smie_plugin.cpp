/*
  smie as a plugin: draw a graph, and hear it. there is one plugin for each config file

  the values of the knobs are in two places: in the graph, and in the parameters the host
  sees (0 to 1). syncKnobs() makes them the same
*/

#include "sat.h"
#include "front/smie_opengl.h"
#include "plugin/sat_plugin.h"
#include "plugin/sat_parameter.h"
#include "plugin/processor/sat_interleaved_processor.h"

#include "app/smie_app.h"
#include "app/smie_configs.h"
#include "app/smie_shell_widget.h"
#include "graph/smie_front_layout.h"
#include "extensions/smie_extensions.h"

#define SMIE_STATE_LIMIT    (64 * 1024 * 1024)

// for smie --info

void SMIE_PrintOpenGl() { SMIE_TestOpenGl(true); }

//----------------------------------------------------------------------
// parameter
//----------------------------------------------------------------------

// the host always sees the same number of knobs. what they do depends on the graph

class SMIE_HostKnob
: public SAT_Parameter {

private:

  int       MNumber     = 0;
  bool      MIsUsed     = false;
  SMIE_Pin  MPin        = {};
  double    MModulation = 0.0;      // for all notes
  char      MText[64]   = {0};

public:

  SMIE_HostKnob(int ANumber, double AValue)
  : SAT_Parameter("","",AValue,0.0,1.0,CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_MODULATABLE
    | CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID | CLAP_PARAM_IS_MODULATABLE_PER_KEY | CLAP_PARAM_IS_MODULATABLE_PER_CHANNEL) {
    MNumber = ANumber;
    setUnused();
  }

  //----------

  // the toolkit thinks that all modulation is for all notes. returns true if it is

  bool modulate(const clap_event_param_mod_t* event) {
    bool is_all = (event->note_id == -1) && (event->channel == -1) && (event->key == -1);
    if (is_all) MModulation = event->amount;
    setModulation(MModulation);
    return is_all;
  }

  //----------

  // only from the main thread, because the host reads the names there

  void setUsed(const std::string& ATitle, const SMIE_Pin& APin) {
    setName(ATitle.c_str());
    MPin = APin;
    MIsUsed = true;
  }

  void setUnused() {
    snprintf(MText,sizeof(MText),"Knob %i",MNumber + 1);
    setName(MText);
    MIsUsed = false;
  }

  //----------

  const char* valueToText(sat_param_t AValue) override {
    float value = MIsUsed ? SMIE_KnobToValue(MPin,AValue) : AValue;
    std::string shown = MIsUsed ? SMIE_ShowValue(MPin,value) : "";
    if (!shown.empty()) {
      snprintf(MText,sizeof(MText),"%s%s%s",shown.c_str(),MPin.unit.empty() ? "" : " ",MPin.unit.c_str());
      return MText;
    }
    float size = fabsf(value);                                              // no more decimals than a float can hold
    if (MIsUsed && !MPin.is_log) size = fmaxf(fabsf(MPin.min_value),fabsf(MPin.max_value));
    int decimals = (size >= 1000.0f) ? 1 : (size >= 100.0f) ? 2 : 3;
    snprintf(MText,sizeof(MText),"%.*f%s%s",decimals,value,MIsUsed && !MPin.unit.empty() ? " " : "",MIsUsed ? MPin.unit.c_str() : "");
    return MText;
  }

  sat_param_t textToValue(const char* AText) override {
    float value = atof(AText);
    if (MIsUsed) SMIE_ReadShown(MPin,AText,&value);
    return MIsUsed ? SMIE_ValueToKnob(MPin,value) : value;
  }

};

//----------------------------------------------------------------------
// processor
//----------------------------------------------------------------------

class SMIE_LiveProcessor
: public SAT_InterleavedProcessor {

private:

  SMIE_Engine*        MEngine   = nullptr;
  std::vector<float>  MSilence  = {};       // for inputs the host has nothing for
  bool                MIsInstrument = false;
  const clap_host_t*  MHost     = nullptr;
  const clap_host_tail_t* MTailHost = nullptr;
  float               MTailSaid = 0.0f;     // seconds, when the host was told about it

public:

  SMIE_LiveProcessor(SAT_ProcessorListener* AListener, SMIE_Engine* AEngine, bool AIsInstrument)
  : SAT_InterleavedProcessor(AListener) {
    MEngine = AEngine;
    MIsInstrument = AIsInstrument;
  }

  //----------

  void setHost(const clap_host_t* AHost) {
    MHost = AHost;
    MTailHost = (const clap_host_tail_t*)AHost->get_extension(AHost,CLAP_EXT_TAIL);
  }

  void setMaxFrames(uint32_t AFrames) { MSilence.assign(AFrames,0.0f); }

  //----------

  // key and channel are -1 when all notes are meant

  void noteOnEvent(const clap_event_note_t* event) override    { send(SMIE_NoteEvent::ON,event->channel,event->key,0,event->velocity,event->note_id); }
  void noteOffEvent(const clap_event_note_t* event) override   { send(SMIE_NoteEvent::OFF,event->channel,event->key,0,event->velocity,event->note_id); }
  void noteChokeEvent(const clap_event_note_t* event) override { send(SMIE_NoteEvent::OFF,event->channel,event->key,0,event->velocity,event->note_id); }
  void midiEvent(const clap_event_midi_t* event) override      { send(SMIE_NoteEvent::MIDI,event->data[0],event->data[1],event->data[2],0.0f); }

  void noteExpressionEvent(const clap_event_note_expression_t* event) override {
    int what = -1;
    if (event->expression_id == CLAP_NOTE_EXPRESSION_TUNING)     what = SMIE_NoteEvent::BEND;
    if (event->expression_id == CLAP_NOTE_EXPRESSION_PRESSURE)   what = SMIE_NoteEvent::PRESSURE;
    if (event->expression_id == CLAP_NOTE_EXPRESSION_BRIGHTNESS) what = SMIE_NoteEvent::TIMBRE;
    if (what >= 0) send(SMIE_NoteEvent::CHANGE,event->channel,event->key,what,event->value,event->note_id);
  }

  void paramModEvent(const clap_event_param_mod_t* event) override {
    SMIE_HostKnob* knob = (SMIE_HostKnob*)getParameter(event->param_id);
    if (!knob->modulate(event)) send(SMIE_NoteEvent::KNOB,event->channel,event->key,event->param_id,event->amount,event->note_id);
  }

  void send(SMIE_NoteEvent::Type AType, int AChannel, int AKey, int AWhat, float AValue, int AId=-1) {
    SMIE_NoteEvent event;
    event.type    = AType;
    event.id      = AId;
    event.channel = AChannel;
    event.key     = AKey;
    event.what    = AWhat;
    event.value   = AValue;
    MEngine->note(event);
  }

  //----------

  void processAudio(SAT_ProcessContext* AContext, uint32_t AOffset, uint32_t ALength) override {
    const clap_process_t* process = AContext->process;
    if ((AOffset == 0) && process->transport) {                   // it is for the start of the block
      const clap_event_transport_t* song = process->transport;
      bool is_playing = (song->flags & CLAP_TRANSPORT_IS_PLAYING) && (song->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
      float tempo = (song->flags & CLAP_TRANSPORT_HAS_TEMPO) ? song->tempo : 0.0;
      MEngine->setSong(tempo,(double)song->song_pos_beats / CLAP_BEATTIME_FACTOR,is_playing);
    }
    float knobs[SMIE_MAX_KNOBS];
    for (int i=0; i<SMIE_MAX_KNOBS; i++) knobs[i] = getParameter(i)->getModulatedValue();
    const float* inputs[4]  = { MSilence.data(), MSilence.data(), MSilence.data(), MSilence.data() };
    uint32_t first = MIsInstrument ? 2 : 0;                       // an instrument has only the side input
    for (uint32_t i=first; i<4; i++) {
      uint32_t port = (i - first) / 2;
      if (port >= process->audio_inputs_count) break;
      const clap_audio_buffer_t* buffer = &process->audio_inputs[port];
      if (buffer->data32 && (buffer->channel_count == 2) && buffer->data32[i % 2]) inputs[i] = buffer->data32[i % 2] + AOffset;
    }
    float* outputs[SMIE_MAX_OUTPUTS * 2] = {0};
    for (uint32_t i=0; i<SMIE_MAX_OUTPUTS*2; i++) {
      if (i / 2 >= process->audio_outputs_count) break;
      const clap_audio_buffer_t* buffer = &process->audio_outputs[i / 2];
      if (buffer->data32 && (buffer->channel_count == 2) && buffer->data32[i % 2]) outputs[i] = buffer->data32[i % 2] + AOffset;
    }
    MEngine->process(inputs,outputs,ALength,knobs,SMIE_MAX_OUTPUTS);
    float tail = MEngine->getTail();
    if (fabsf(tail - MTailSaid) > 0.02f * MTailSaid) {              // not for every little move of a knob
      MTailSaid = tail;
      if (MTailHost) MTailHost->changed(MHost);
    }
    for (int i=0; i<MEngine->getNumSent(); i++) {
      const SMIE_MidiMessage& message = MEngine->getSent(i);
      send(process->out_events,AOffset + message.time,message.status,message.data1,message.data2);
    }
    sendEnded(process->out_events,AOffset + ALength - 1);
  }

  //----------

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

  //----------

  // the host wants to know when a note is finished, so its modulators for that note can stop

  void sendEnded(const clap_output_events_t* AEvents, uint32_t ATime) {
    SMIE_NoteEvent note;
    while (MEngine->getEnded(&note)) {
      if (note.id == SMIE_NOTE_FROM_WINDOW) continue;
      clap_event_note_t event = {};
      event.header.size = sizeof(event);
      event.header.time = ATime;
      event.header.type = CLAP_EVENT_NOTE_END;
      event.note_id = note.id;
      event.channel = note.channel;
      event.key = note.key;
      if (AEvents && AEvents->try_push) AEvents->try_push(AEvents,&event.header);
    }
  }

};

//----------------------------------------------------------------------
// plugin
//----------------------------------------------------------------------

class SMIE_LivePlugin
: public SAT_Plugin {

private:

  std::string     MConfig   = "";       // path
  bool            MIsInstrument = false;
  bool            MIsNotes  = false;    // a note effect, without sound
  SMIE_LiveProcessor* MLiveProcessor = nullptr;
  SMIE_App*       MApp      = nullptr;
  SMIE_OwnHost*   MOwnHost  = nullptr;  // only when smie is a program of its own
  SMIE_Document*  MDocument = nullptr;  // belongs to MApp
  SMIE_HostKnob*  MKnobs[SMIE_MAX_KNOBS] = {0};
  SMIE_KnobPages  MPages          = {};
  uint32_t        MPagesRevision  = 0xffffffff;
  std::vector<SMIE_KeyName> MKeyNames = {};
  uint32_t        MNamesRevision  = 0xffffffff;
  std::atomic<bool> MNamesChanged { false };
  std::atomic<int> MNumVoices { 0 };    // what we have told the host
  std::atomic<uint32_t> MLatency { 0 }; // the same, in samples. it can only change in activate()
  std::atomic<double> MSampleRate { 48000.0 };
  std::atomic<float> MLatencyUsed { 0.0f };   // seconds
  std::atomic<bool> MIsActive { false };

public:

  SMIE_LivePlugin(const clap_plugin_descriptor_t* ADescriptor, const clap_host_t* AHost, const std::string& AConfig, bool AIsInstrument, bool AIsNotes)
  : SAT_Plugin(ADescriptor,AHost) {
    MConfig = AConfig;
    MIsInstrument = AIsInstrument;
    MIsNotes = AIsNotes;
  }

  //----------

  void setOwnHost(SMIE_OwnHost* AOwnHost) { MOwnHost = AOwnHost; }      // before init()

  //----------

  virtual ~SMIE_LivePlugin() {
    delete MApp;
  }

//------------------------------
public: // plugin
//------------------------------

  bool init() final {
    MApp = new SMIE_App(SMIE_Configs::getHome(),SMIE_Configs::getToolkit(),MConfig,MOwnHost);
    MDocument = &MApp->document;
    MDocument->wake_host = [this]() { getClapHost()->request_process(getClapHost()); };
    registerDefaultExtensions();
    registerExtension(CLAP_EXT_NOTE_PORTS);
    registerExtension(CLAP_EXT_VOICE_INFO);
    registerExtension(CLAP_EXT_REMOTE_CONTROLS);
    registerExtension(CLAP_EXT_NOTE_NAME);
    registerExtension(CLAP_EXT_PARAM_INDICATION);
    registerExtension(CLAP_EXT_TRACK_INFO);
    registerExtension(CLAP_EXT_LATENCY);
    registerExtension(CLAP_EXT_TAIL);
    appendClapNoteInputPort();
    appendClapNoteOutputPort();
    if (!MIsNotes) appendAudioPorts();
    MLiveProcessor = new SMIE_LiveProcessor(this,&MDocument->engine,MIsInstrument);
    MLiveProcessor->setHost(getClapHost());
    setProcessor(MLiveProcessor);
    for (int i=0; i<SMIE_MAX_KNOBS; i++) {
      const SMIE_Pin* pin = MDocument->getKnobPin(i);         // the config may begin with a graph
      MKnobs[i] = new SMIE_HostKnob(i,pin ? MDocument->getKnobValue(i) : 0.0);
      if (pin) MKnobs[i]->setUsed(MDocument->graph.knobs[i].title,*pin);
      appendParameter(MKnobs[i]);
    }
    MDocument->clearKnobsChanged();
    setInitialEditorSize(MApp->width,MApp->height);
    track_info_changed();
    return SAT_Plugin::init();
  }

  //----------

  // no window is better than a crash, when opengl is too old

  bool gui_create(const char* AApi, bool AIsFloating) final { return SMIE_HasOpenGl() && SAT_Plugin::gui_create(AApi,AIsFloating); }

  //----------

  void appendAudioPorts() {
    if (!MIsInstrument) appendStereoAudioInputPort();
    SAT_AudioPort* side = new SAT_AudioPort("Sidechain",1);
    side->getInfo()->flags = 0;                               // not the main one. the host only fills it when somebody asks
    appendAudioInputPort(side);
    appendStereoAudioOutputPort();
    for (int i=2; i<=SMIE_MAX_OUTPUTS; i++) {
      char name[16];
      snprintf(name,sizeof(name),"Out %i",i);
      SAT_AudioPort* port = new SAT_AudioPort(name,i - 1);
      port->getInfo()->flags = 0;                             // not the main one
      appendAudioOutputPort(port);
    }
  }

  //----------

  bool activate(double sample_rate, uint32_t min_frames_count, uint32_t max_frames_count) final {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MDocument->engine.activate(sample_rate);
    MSampleRate = sample_rate;
    MLiveProcessor->setMaxFrames(max_frames_count);
    uint32_t old = MLatency;
    MLatencyUsed = MDocument->graph.getLatency(MDocument->library);
    MLatency = (uint32_t)(MLatencyUsed * sample_rate);
    const clap_host_t* host = getClapHost();
    const clap_host_latency_t* latency = (const clap_host_latency_t*)host->get_extension(host,CLAP_EXT_LATENCY);
    if (latency && (MLatency != old)) latency->changed(host);
    MIsActive = true;
    return SAT_Plugin::activate(sample_rate,min_frames_count,max_frames_count);
  }

  //----------

  void deactivate() final {
    MIsActive = false;
    SAT_Plugin::deactivate();
  }

  //----------

  uint32_t latency_get() final { return MLatency; }

  // clap counts in samples, and forever is a number of its own

  static uint32_t toSamples(float ASeconds, double ASampleRate) {
    double samples = ceil(ASeconds * ASampleRate);
    return (samples < INT32_MAX) ? (uint32_t)samples : INT32_MAX;
  }

  uint32_t tail_get() final { return toSamples(MDocument->engine.getTail(),MSampleRate); }

  // the host has to start us again when it changes. call it with the mutex locked

  void checkLatency() {
    float latency = MDocument->graph.getLatency(MDocument->library);
    if (!MIsActive || (latency == MLatencyUsed)) return;
    MLatencyUsed = latency;                             // asked only once
    getClapHost()->request_restart(getClapHost());
  }

  //----------

  // which knobs a controller turns, and which have automation. the colors and the texts can be missing.
  // the host may call this while we are talking to it, so the document is not locked

  void param_indication_set_mapping(clap_id param_id, bool has_mapping, const clap_color_t* color, const char* label, const char* description) final {
    uint32_t number = color ? toNumber(*color) : 0;
    if (param_id < SMIE_MAX_KNOBS) MDocument->signs.setMapping(param_id,has_mapping,&number,label,description);
  }

  void param_indication_set_automation(clap_id param_id, uint32_t automation_state, const clap_color_t* color) final {
    uint32_t number = color ? toNumber(*color) : 0;
    if (param_id < SMIE_MAX_KNOBS) MDocument->signs.setAutomation(param_id,automation_state,&number);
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
    MDocument->signs.setTrack((info.flags & CLAP_TRACK_INFO_HAS_TRACK_NAME) ? info.name : "",(info.flags & CLAP_TRACK_INFO_HAS_TRACK_COLOR) ? &color : nullptr);
  }

  static uint32_t toNumber(const clap_color_t& AColor) {
    return ((uint32_t)AColor.alpha << 24) | (AColor.red << 16) | (AColor.green << 8) | AColor.blue;
  }

  //----------

  // midi too, for the pitch bend and the pedal

  bool note_ports_get(uint32_t index, bool is_input, clap_note_port_info_t* info) final {
    if (!SAT_Plugin::note_ports_get(index,is_input,info)) return false;
    info->supported_dialects |= CLAP_NOTE_DIALECT_MIDI;
    return true;
  }

  //----------

  bool voice_info_get(clap_voice_info_t* info) final {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    MNumVoices = MDocument->getNumVoices();
    info->voice_count    = MNumVoices;
    info->voice_capacity = SMIE_MAX_VOICES;
    info->flags          = CLAP_VOICE_INFO_SUPPORTS_OVERLAPPING_NOTES;
    return true;
  }

  //----------

  void reset() final {
    MDocument->engine.reset();
    SAT_Plugin::reset();
  }

//------------------------------
public: // knobs
//------------------------------

  // the names can only be changed from the main thread

  void on_main_thread() final {
    updateKnobNames();
    const clap_host_t* host = getClapHost();
    const clap_host_voice_info_t* voices = (const clap_host_voice_info_t*)host->get_extension(host,CLAP_EXT_VOICE_INFO);
    if (voices) voices->changed(host);
    const clap_host_remote_controls_t* controls = (const clap_host_remote_controls_t*)host->get_extension(host,CLAP_EXT_REMOTE_CONTROLS);
    if (controls) controls->changed(host);
    const clap_host_note_name_t* names = (const clap_host_note_name_t*)host->get_extension(host,CLAP_EXT_NOTE_NAME);
    if (names && MNamesChanged.exchange(false)) names->changed(host);
    SAT_Plugin::on_main_thread();
  }

  //----------

  // what some of the keys are called, like the drums

  uint32_t note_name_count() final {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    updateKeyNames();
    return MKeyNames.size();
  }

  bool note_name_get(uint32_t index, clap_note_name_t* note_name) final {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    if (index >= MKeyNames.size()) return false;
    memset(note_name,0,sizeof(*note_name));
    note_name->port = note_name->channel = -1;
    note_name->key = MKeyNames[index].key;
    snprintf(note_name->name,sizeof(note_name->name),"%s",MKeyNames[index].name.c_str());
    return true;
  }

  //----------

  // pages of 8 knobs, for the host and for controllers. they are the boxes on the front

  uint32_t remote_controls_count() final {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    updatePages();
    return MPages.size();
  }

  bool remote_controls_get(uint32_t page_index, clap_remote_controls_page_t* page) final {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    if (page_index >= MPages.size()) return false;
    memset(page,0,sizeof(*page));
    page->page_id = page_index;
    page->is_for_preset = true;
    snprintf(page->section_name,sizeof(page->section_name),"%s","Knobs");
    snprintf(page->page_name,sizeof(page->page_name),"%s",MPages[page_index].name.c_str());
    for (int i=0; i<CLAP_REMOTE_CONTROLS_COUNT; i++) {
      int knob = MPages[page_index].knobs[i];
      page->param_ids[i] = ((knob >= 0) && (knob < SMIE_MAX_KNOBS)) ? knob : CLAP_INVALID_ID;
    }
    return true;
  }

  //----------

  // [gui]

  void on_EditorListener_timer(double ADelta) final {
    SAT_Plugin::on_EditorListener_timer(ADelta);
    bool changed = syncKnobs();
    if (changed) getClapHost()->request_callback(getClapHost());
  }

//------------------------------
public: // state: the parameters, and then the graph as text
//------------------------------

  bool state_save(const clap_ostream_t *stream) final {
    if (syncKnobs()) getClapHost()->request_callback(getClapHost());
    if (!SAT_Plugin::state_save(stream)) return false;
    std::string text;
    {
      std::lock_guard<std::mutex> lock(MDocument->mutex);
      text = MDocument->getState();
    }
    uint32_t size = text.size();
    return writeAll(stream,&size,sizeof(size)) && writeAll(stream,text.data(),size);
  }

  //----------

  bool state_load(const clap_istream_t *stream) final {
    if (!SAT_Plugin::state_load(stream)) return false;
    uint32_t size = 0;
    if (!readAll(stream,&size,sizeof(size)) || (size > SMIE_STATE_LIMIT)) return false;
    std::string text(size,' ');
    if (!readAll(stream,&text[0],size)) return false;
    {
      std::lock_guard<std::mutex> lock(MDocument->mutex);
      if (!MDocument->setState(text)) return false;
      MDocument->clearKnobsChanged();
      checkLatency();
      for (int i=0; i<SMIE_MAX_KNOBS; i++) {
        if (!MDocument->getKnobPin(i)) continue;
        double value = MDocument->getKnobValue(i);
        if (fabs(MDocument->snapKnob(i,MKnobs[i]->getValue()) - value) > 1e-6) MKnobs[i]->setValue(value);   // normally they are the same
      }
    }
    updateKnobNames();
    return true;
  }

//------------------------------
public: // editor
//------------------------------

  bool setupEditor(SAT_Editor* AEditor) final {
    SAT_Window* window = AEditor->getWindow();
    SAT_RootWidget* root = new SAT_RootWidget(window);
    window->setRootWidget(root);
    root->setFillBackground(false);
    root->setDrawBorder(false);
    SMIE_Shell* shell = new SMIE_Shell(MApp,window);
    root->appendChild(shell);
    root->do_Widget_key_capture(shell);
    return true;
  }

//------------------------------
public: // for the standalone program
//------------------------------

  SMIE_App* getApp() { return MApp; }

//------------------------------
private:
//------------------------------

  // call it with the mutex locked. returns true if something is different

  bool updatePages() {
    if (MPagesRevision == MDocument->revision) return false;
    MPagesRevision = MDocument->revision;
    checkLatency();
    SMIE_KnobPages pages = SMIE_FrontLayout::getPages(MDocument->graph,MDocument->library);
    if (pages == MPages) return false;
    MPages = pages;
    return true;
  }

  //----------

  void updateKeyNames() {
    if (MNamesRevision == MDocument->revision) return;
    MNamesRevision = MDocument->revision;
    std::vector<SMIE_KeyName> names = MDocument->graph.getKeyNames(MDocument->library);
    if (names == MKeyNames) return;
    MKeyNames = names;
    MNamesChanged = true;
  }

  //----------

  // if the graph has been changed here, the host is told. else we do what the host says.
  // returns true if the knobs may have new names

  bool syncKnobs() {
    std::lock_guard<std::mutex> lock(MDocument->mutex);
    bool changed = MDocument->clearKnobsChanged();
    bool tell_host = changed;
    if (updatePages()) tell_host = true;
    updateKeyNames();
    if (MNamesChanged) tell_host = true;
    if ((MNumVoices > 0) && (MNumVoices != MDocument->getNumVoices())) {
      MNumVoices = MDocument->getNumVoices();
      tell_host = true;
    }
    for (int i=0; i<(int)MDocument->graph.knobs.size() && (i < SMIE_MAX_KNOBS); i++) {
      double here = MDocument->getKnobValue(i);
      double there = MDocument->snapKnob(i,MKnobs[i]->getValue());
      if (fabs(here - there) < 1e-6) continue;
      if (changed) on_EditorListener_update(i,here);
      else MDocument->setKnobFromHost(i,there);
    }
    return tell_host;
  }

  //----------

  // [main-thread]

  void updateKnobNames() {
    {
      std::lock_guard<std::mutex> lock(MDocument->mutex);
      for (int i=0; i<SMIE_MAX_KNOBS; i++) {
        const SMIE_Pin* pin = MDocument->getKnobPin(i);
        if (pin) MKnobs[i]->setUsed(MDocument->graph.knobs[i].title,*pin);
        else MKnobs[i]->setUnused();
      }
    }
    const clap_host_t* host = getClapHost();
    const clap_host_params_t* params = (const clap_host_params_t*)host->get_extension(host,CLAP_EXT_PARAMS);
    if (params) params->rescan(host,CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_TEXT | CLAP_PARAM_RESCAN_VALUES);
  }

};

//----------------------------------------------------------------------
// entry point
//----------------------------------------------------------------------

void SAT_Register(SAT_Registry* ARegistry) {
  for (SMIE_Configs::Item& item : SMIE_Configs::get()->getItems()) {
    if (item.is_plugin) ARegistry->registerDescriptor(&item.descriptor);
  }
}

SAT_ClapPlugin* SAT_CreatePlugin(uint32_t AIndex, const clap_plugin_descriptor_t* ADescriptor, const clap_host_t* AHost) {
  SMIE_Configs::Item* item = SMIE_Configs::get()->findId(ADescriptor->id);
  return item ? new SMIE_LivePlugin(ADescriptor,AHost,item->path,item->is_instrument,item->is_notes) : nullptr;
}

#include "plugin/sat_entry.h"
#include "vst3/smie_vst3.h"      // makes it a vst3 plugin too

//----------

// for the standalone program, which is linked together with this file

// it can use any config. returns nullptr if there is no such config

const clap_plugin_t* SMIE_CreatePlugin(const char* AConfig, const clap_host_t* AHost, SMIE_OwnHost* AOwnHost) {
  SMIE_Configs::Item* item = SMIE_Configs::get()->use(AConfig);
  if (!item) return nullptr;
  SMIE_LivePlugin* plugin = new SMIE_LivePlugin(&item->descriptor,AHost,item->path,item->is_instrument,item->is_notes);
  plugin->setOwnHost(AOwnHost);
  return plugin->getClapPlugin();
}

static SMIE_App* getApp(const clap_plugin_t* APlugin) {
  return ((SMIE_LivePlugin*)(SAT_ClapPlugin*)APlugin->plugin_data)->getApp();
}

bool SMIE_OpenFile(const clap_plugin_t* APlugin, const char* APath) {
  SMIE_App* app = getApp(APlugin);
  std::lock_guard<std::mutex> lock(app->document.mutex);
  return app->openFile(APath);
}

bool SMIE_HasSound(const clap_plugin_t* APlugin) { return getApp(APlugin)->has_sound; }

void SMIE_Say(const clap_plugin_t* APlugin, const char* AText, bool AIsError) {
  SMIE_App* app = getApp(APlugin);
  std::lock_guard<std::mutex> lock(app->document.mutex);
  if (AIsError) app->document.fail(AText);
  else if (app->document.is_error) app->document.log.push_back({ AText, false });     // the mistake is more important
  else app->document.say(AText);
}

// what the midi ports are connected to

void SMIE_SetKeyboards(const clap_plugin_t* APlugin, const std::vector<std::vector<std::string>>& APorts) {
  SMIE_App* app = getApp(APlugin);
  std::lock_guard<std::mutex> lock(app->document.mutex);
  app->own_host->ports = APorts;
  app->own_host->is_known_changed = true;
}

SMIE_Keyboards SMIE_GetKnownKeyboards(const clap_plugin_t* APlugin) {
  SMIE_App* app = getApp(APlugin);
  std::lock_guard<std::mutex> lock(app->document.mutex);
  return app->own_host->keyboards;
}

// where the standalone program remembers what was open. empty if there is no place for it

std::string SMIE_GetSessionPath(const clap_plugin_t* APlugin) {
  SMIE_App* app = getApp(APlugin);
  std::string directory = SMIE_App::getStateDirectory();
  std::string name = app->id.empty() ? "unnamed" : app->id;
  return directory.empty() ? "" : directory + "/" + name + ".session";
}
