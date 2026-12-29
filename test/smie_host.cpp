/*
  a very small clap host. loads a plugin, plays two seconds, and checks the sound.
  generators get a note, which ends after one and a half
  smie_host <file.clap> <file.wav>
  smie_host <file.clap> tail [knob]    how long it says it is heard, also when the knob is all the way up
  smie_host <file.clap> side [id] [graph]    the sound should be turned down while there is something in the sidechain
  smie_host <file.clap> presets        tells which presets it has, and loads the last one while it plays
  smie_host <file.clap> texts          what the values of the parameters are called
  smie_host <file.clap> keys [id] [graph]    what the keys are called
  smie_host <file.clap> notes [id]    turns "Cutoff" for one note, which should be heard only for that note

  the first parameter is moved after one second, to see that it is heard
*/

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <dlfcn.h>
#include <unistd.h>
#include "clap/clap.h"

static const int RATE  = 48000;
static const int BLOCK = 480;

static int fail(const char* text) { printf("FAILED: %s\n",text); return 1; }

static int num_tails = 0;     // how many times it said that the tail has changed
static const clap_host_tail_t host_tail = { [](const clap_host_t*) { num_tails++; } };
static std::string loaded_preset = "";
static const clap_host_preset_load_t host_presets = {
  [](const clap_host_t*, uint32_t, const char*, const char*, int32_t, const char*) { loaded_preset = "error"; },
  [](const clap_host_t*, uint32_t, const char*, const char* key) { loaded_preset = key; }
};
static const void* getExtension(const clap_host_t*, const char* AId) {
  if (strcmp(AId,CLAP_EXT_PRESET_LOAD) == 0) return &host_presets;
  return strcmp(AId,CLAP_EXT_TAIL) ? nullptr : &host_tail;
}
static void ignore(const clap_host_t*) {}

static clap_event_param_value_t event;
static clap_event_note_t note;
static const clap_event_header_t* events[1];
static uint32_t num_events = 0;

static uint32_t eventCount(const clap_input_events_t*) { return num_events; }
static const clap_event_header_t* getEvent(const clap_input_events_t*, uint32_t) { return events[0]; }

static int num_ended = 0;

static bool pushEvent(const clap_output_events_t*, const clap_event_header_t* AEvent) {
  if ((AEvent->type == CLAP_EVENT_NOTE_END) && (((const clap_event_note_t*)AEvent)->note_id > 0)) num_ended++;
  return true;
}

static void writeWav(const char* APath, const std::vector<float>& AData) {
  FILE* file = fopen(APath,"wb");
  if (!file) return;
  uint32_t bytes = AData.size() * 4;
  uint32_t riff = bytes + 36, sixteen = 16, rate = RATE, speed = RATE * 8;
  uint16_t format[2] = { 3, 2 }, align[2] = { 8, 32 };
  fwrite("RIFF",4,1,file); fwrite(&riff,4,1,file); fwrite("WAVEfmt ",8,1,file); fwrite(&sixteen,4,1,file);
  fwrite(format,4,1,file); fwrite(&rate,4,1,file); fwrite(&speed,4,1,file); fwrite(align,4,1,file);
  fwrite("data",4,1,file); fwrite(&bytes,4,1,file); fwrite(AData.data(),bytes,1,file);
  fclose(file);
}

static int zeroCrossings(const std::vector<float>& AData, size_t AFrom, size_t ATo) {
  int count = 0;
  for (size_t i=AFrom+1; i<ATo; i++) if ((AData[i*2-2] < 0.0f) != (AData[i*2] < 0.0f)) count++;
  return count;
}

//----------------------------------------------------------------------

// two notes at the same time, and cutoff is turned for the one with this id (0 = none). the second note has id 2

static std::vector<const clap_event_header_t*> list;
static uint32_t listCount(const clap_input_events_t*) { return list.size(); }
static const clap_event_header_t* getListed(const clap_input_events_t*, uint32_t AIndex) { return list[AIndex]; }

static std::vector<float> playNotes(const clap_plugin_t* APlugin, const clap_param_info_t* AInfo, int AFirst, int ASecond, int ATurned, double AAmount) {
  std::vector<float> result;
  float left[BLOCK], right[BLOCK];
  float* out[2] = { left, right };
  clap_audio_buffer_t output = {};
  output.data32 = out;
  output.channel_count = 2;
  clap_input_events_t in_events = { nullptr, listCount, getListed };
  clap_output_events_t out_events = { nullptr, pushEvent };
  APlugin->reset(APlugin);
  for (int block=0; block<300; block++) {
    clap_event_note_t notes[2] = {};
    clap_event_param_mod_t turn = {};
    list.clear();
    for (int i=0; i<2; i++) {
      notes[i].header.size = sizeof(notes[i]);
      notes[i].header.type = (block == 0) ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
      notes[i].note_id = i + 1;
      notes[i].key = i ? ASecond : AFirst;
      notes[i].velocity = 1.0;
      if (((block == 0) || (block == 40)) && (notes[i].key > 0)) list.push_back(&notes[i].header);
    }
    if ((block == 10) && ATurned) {
      turn.header.size = sizeof(turn);
      turn.header.type = CLAP_EVENT_PARAM_MOD;
      turn.param_id = AInfo->id;
      turn.cookie = AInfo->cookie;
      turn.note_id = ATurned;
      turn.port_index = turn.channel = turn.key = -1;
      turn.amount = AAmount;
      list.push_back(&turn.header);
    }
    clap_process_t process = {};
    process.steady_time = -1;
    process.frames_count = BLOCK;
    process.audio_outputs = &output;
    process.audio_outputs_count = 1;
    process.in_events = &in_events;
    process.out_events = &out_events;
    APlugin->process(APlugin,&process);
    for (int i=0; i<BLOCK; i++) result.push_back(left[i]);
  }
  return result;
}

static float difference(const std::vector<float>& A, const std::vector<float>& B) {
  float most = 0.0f;
  for (size_t i=0; i<A.size(); i++) most = fmaxf(most,fabsf(A[i] - B[i]));
  return most;
}

static int testNotes(const clap_plugin_t* APlugin, const clap_plugin_params_t* AParams) {
  clap_param_info_t info;
  uint32_t index = 0;
  while (AParams->get_info(APlugin,index,&info) && strcmp(info.name,"Cutoff")) index++;
  if (index >= AParams->count(APlugin)) return fail("no parameter called cutoff");
  if (!(info.flags & CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID)) return fail("the host can't turn cutoff for one note");
  const clap_plugin_voice_info_t* voices = (const clap_plugin_voice_info_t*)APlugin->get_extension(APlugin,CLAP_EXT_VOICE_INFO);
  clap_voice_info_t voice_info = {};
  if (!voices || !voices->get(APlugin,&voice_info) || (voice_info.voice_count != 8)) return fail("it should say that it has 8 voices");
  if (!APlugin->activate(APlugin,RATE,1,BLOCK) || !APlugin->start_processing(APlugin)) return fail("can't start");
  std::vector<float> plain;
  for (int i=0; i<100; i++) {                                     // smie itself has to compile first
    plain = playNotes(APlugin,&info,45,64,0,0.0);
    if (difference(plain,std::vector<float>(plain.size(),0.0f)) > 0.01f) break;
    usleep(100000);
  }
  plain = playNotes(APlugin,&info,45,64,0,0.0);
  float again = difference(plain,playNotes(APlugin,&info,45,64,0,0.0));
  float other = difference(plain,playNotes(APlugin,&info,45,64,77,0.5));
  std::vector<float> turned = playNotes(APlugin,&info,45,64,2,0.5);
  std::vector<float> first = playNotes(APlugin,&info,45,0,0,0.0);
  std::vector<float> second = playNotes(APlugin,&info,0,64,2,0.5);
  for (size_t i=0; i<first.size(); i++) first[i] += second[i];
  num_ended = 0;
  playNotes(APlugin,&info,45,64,1,0.5);
  int ended = num_ended;
  float after = difference(plain,playNotes(APlugin,&info,45,64,0,0.0));
  APlugin->stop_processing(APlugin);
  APlugin->deactivate(APlugin);
  printf("turned for one note: %.3f, not its own part of the sound: %.5f, a note that isn't there: %.5f, twice the same: %.5f, afterwards: %.5f\n",
    difference(plain,turned),difference(first,turned),other,again,after);
  if (ended != 2) return fail("each note should end once");
  if (difference(plain,turned) < 0.01f) return fail("turning cutoff for one note did nothing");
  if (difference(first,turned) > 0.001f) return fail("turning cutoff for one note changed the other");
  if ((other > 0.001f) || (after > 0.001f)) return fail("cutoff was turned for the wrong note");
  return 0;
}

// tempo 0 is without anything about the song

static std::vector<float> playSong(const clap_plugin_t* APlugin, double ATempo, double ABeat, bool AIsPlaying) {
  std::vector<float> result;
  float left[BLOCK], right[BLOCK];
  float* out[2] = { left, right };
  clap_audio_buffer_t output = {};
  output.data32 = out;
  output.channel_count = 2;
  list.clear();
  clap_input_events_t in_events = { nullptr, listCount, getListed };
  clap_output_events_t out_events = { nullptr, pushEvent };
  if (!APlugin->activate(APlugin,RATE,1,BLOCK) || !APlugin->start_processing(APlugin)) return result;
  for (int block=0; block<RATE/BLOCK; block++) {
    clap_event_transport_t song = {};
    song.header.size = sizeof(song);
    song.header.type = CLAP_EVENT_TRANSPORT;
    song.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | (AIsPlaying ? CLAP_TRANSPORT_IS_PLAYING : 0);
    song.tempo = ATempo;
    song.song_pos_beats = llround((ABeat + (AIsPlaying ? block * BLOCK * ATempo / (60.0 * RATE) : 0.0)) * CLAP_BEATTIME_FACTOR);
    clap_process_t process = {};
    process.steady_time = -1;
    process.frames_count = BLOCK;
    process.transport = (ATempo > 0.0) ? &song : nullptr;
    process.audio_outputs = &output;
    process.audio_outputs_count = 1;
    process.in_events = &in_events;
    process.out_events = &out_events;
    APlugin->process(APlugin,&process);
    for (int i=0; i<BLOCK; i++) result.push_back(left[i]);
  }
  APlugin->stop_processing(APlugin);
  APlugin->deactivate(APlugin);
  return result;
}

// how loud it is, 100 times each second. a step can begin one sample earlier or later, and that is fine

static float differentLoudness(const std::vector<float>& A, const std::vector<float>& B) {
  float most = 0.0f;
  for (size_t i=0; i+RATE/100<=A.size(); i+=RATE/100) {
    float a = 0.0f, b = 0.0f;
    for (size_t j=i; j<i+RATE/100; j++) { a += fabsf(A[j]); b += fabsf(B[j]); }
    most = fmaxf(most,fabsf(a - b) / (RATE / 100));
  }
  return most;
}

static int testSong(const clap_plugin_t* APlugin) {
  std::vector<float> plain   = playSong(APlugin,0.0,0.0,false);
  std::vector<float> same    = playSong(APlugin,120.0,0.0,true);
  std::vector<float> stopped = playSong(APlugin,120.0,0.0,false);
  std::vector<float> fast    = playSong(APlugin,180.0,0.0,true);
  std::vector<float> waiting = playSong(APlugin,180.0,7.0,false);
  std::vector<float> later   = playSong(APlugin,120.0,2.5,true);
  if (plain.empty()) return fail("can't start");
  printf("the same tempo: %.5f, stopped: %.5f, faster: %.3f, faster and stopped: %.5f, later in the song: %.3f\n",
    differentLoudness(plain,same),differentLoudness(plain,stopped),differentLoudness(plain,fast),differentLoudness(fast,waiting),differentLoudness(plain,later));
  if ((differentLoudness(plain,same) > 0.01f) || (differentLoudness(plain,stopped) > 0.01f)) return fail("it should be 120 when nobody says anything else");
  if (differentLoudness(fast,waiting) > 0.01f) return fail("it should follow the tempo when the song stands still");
  if ((differentLoudness(plain,fast) < 0.02f) || (differentLoudness(plain,later) < 0.02f)) return fail("it doesn't follow the song");
  return 0;
}

//----------

// how loud it is when something is in the sidechain. AInputs: how many inputs we give it

static float playSide(const clap_plugin_t* APlugin, int AInputs, float ALevel) {
  std::vector<float> data[6];
  for (std::vector<float>& d : data) d.assign(BLOCK,0.0f);
  float* in[4] = { data[0].data(), data[1].data(), data[2].data(), data[3].data() };
  float* out[2] = { data[4].data(), data[5].data() };
  clap_audio_buffer_t inputs[2] = {}, output = {};
  for (int i=0; i<2; i++) { inputs[i].data32 = in + i * 2; inputs[i].channel_count = 2; }
  output.data32 = out;
  output.channel_count = 2;
  list.clear();
  clap_input_events_t in_events = { nullptr, listCount, getListed };
  clap_output_events_t out_events = { nullptr, pushEvent };
  if (!APlugin->activate(APlugin,RATE,1,BLOCK) || !APlugin->start_processing(APlugin)) return -1.0f;
  float loudest = 0.0f;
  int num_blocks = RATE / BLOCK;
  for (int block=0; block<num_blocks; block++) {
    for (int i=0; i<BLOCK; i++) {
      float time = (block * BLOCK + i) / (float)RATE;
      in[0][i] = in[1][i] = 0.01f * sinf(220.0f * 6.2831853f * time);
      in[2][i] = in[3][i] = ALevel * sinf(100.0f * 6.2831853f * time);
    }
    clap_process_t process = {};
    process.steady_time = -1;
    process.frames_count = BLOCK;
    process.audio_inputs = inputs;
    process.audio_inputs_count = AInputs;
    process.audio_outputs = &output;
    process.audio_outputs_count = 1;
    process.in_events = &in_events;
    process.out_events = &out_events;
    APlugin->process(APlugin,&process);
    if (block > num_blocks / 2) for (int i=0; i<BLOCK; i++) loudest = fmaxf(loudest,fabsf(out[0][i]));
  }
  APlugin->stop_processing(APlugin);
  APlugin->deactivate(APlugin);
  return loudest;
}

// how long it says it is heard, before and after the first knob is turned all the way up

static int testTail(const clap_plugin_t* APlugin, const char* AKnob) {
  const clap_plugin_tail_t* tail = (const clap_plugin_tail_t*)APlugin->get_extension(APlugin,CLAP_EXT_TAIL);
  const clap_plugin_params_t* params = (const clap_plugin_params_t*)APlugin->get_extension(APlugin,CLAP_EXT_PARAMS);
  if (!tail) return fail("it should say how long it is heard");
  num_tails = 0;
  playSide(APlugin,1,0.0f);
  uint32_t before = tail->get(APlugin);
  int said = num_tails;
  if (!AKnob) { printf("tail %u, said %i\n",before,said); return 0; }
  clap_param_info_t info;
  if (!params->get_info(APlugin,atoi(AKnob),&info)) return fail("no such knob");
  memset(&event,0,sizeof(event));
  event.header.size = sizeof(event);
  event.header.type = CLAP_EVENT_PARAM_VALUE;
  event.param_id = info.id;
  event.cookie = info.cookie;
  event.note_id = event.port_index = event.channel = event.key = -1;
  event.value = info.max_value;
  events[0] = &event.header;
  num_events = 1;
  clap_input_events_t in_events = { nullptr, eventCount, getEvent };
  clap_output_events_t out_events = { nullptr, pushEvent };
  params->flush(APlugin,&in_events,&out_events);
  playSide(APlugin,1,0.0f);
  printf("tail %u, said %i, then %u, said %i\n",before,said,tail->get(APlugin),num_tails - said);
  return 0;
}

//----------

struct Text { std::string text; size_t pos; };

static int64_t writeText(const clap_ostream_t* AStream, const void* AData, uint64_t ASize) {
  ((Text*)AStream->ctx)->text.append((const char*)AData,ASize);
  return ASize;
}

static int64_t readText(const clap_istream_t* AStream, void* AData, uint64_t ASize) {
  Text* text = (Text*)AStream->ctx;
  size_t size = text->text.copy((char*)AData,ASize,text->pos);
  text->pos += size;
  return size;
}

static int loadGraph(const clap_plugin_t* APlugin, const char* AGraph) {
  // what smie saves, with our graph instead of its own. without knobs, because they would get the values of the old ones
  const clap_plugin_state_t* state = (const clap_plugin_state_t*)APlugin->get_extension(APlugin,CLAP_EXT_STATE);
  Text text = { "", 0 };
  clap_ostream_t out_stream = { &text, writeText };
  if (!state || !state->save(APlugin,&out_stream)) return fail("can't save the state");
  size_t begin = text.text.find("smie-graph");
  if ((begin == std::string::npos) || (begin < 4)) return fail("no graph in the state");
  std::ifstream file(AGraph);
  std::string graph, line;
  while (std::getline(file,line)) if (line.compare(0,5,"knob ") != 0) graph += line + "\n";
  uint32_t size = graph.size();
  text.text = text.text.substr(0,begin - 4) + std::string((const char*)&size,4) + graph;
  clap_istream_t stream = { &text, readText };
  if (!state->load(APlugin,&stream)) return fail("can't load the graph");
  return 0;
}

//----------

static int testSide(const clap_plugin_t* APlugin, const clap_plugin_audio_ports_t* APorts, const char* AGraph) {
  clap_audio_port_info_t first, second;
  if ((APorts->count(APlugin,true) != 2) || !APorts->get(APlugin,0,true,&first) || !APorts->get(APlugin,1,true,&second)) return fail("there should be two inputs");
  if (!(first.flags & CLAP_AUDIO_PORT_IS_MAIN) || (second.flags & CLAP_AUDIO_PORT_IS_MAIN) || (first.id == second.id)) return fail("the first input is the main one");
  if (AGraph) {
    if (int error = loadGraph(APlugin,AGraph)) return error;
    for (int i=0; (i < 50) && (fabsf(playSide(APlugin,2,0.0f) - 0.01f) > 0.0005f); i++) usleep(100000);       // it compiles
  }
  float quiet = playSide(APlugin,2,0.0f), loud = playSide(APlugin,2,1.0f), missing = playSide(APlugin,1,1.0f);
  printf("%s: %.4f, with something loud in it: %.4f, when the host doesn't have it: %.4f\n",second.name,quiet,loud,missing);
  if (fabsf(quiet - 0.01f) > 0.0005f) return fail("it should do nothing when the sidechain is silent");
  if (loud > 0.002f) return fail("it doesn't listen to the sidechain");
  if (fabsf(missing - 0.01f) > 0.0005f) return fail("it should work without a sidechain");
  return 0;
}

//----------

// the drums: one key each, and one output each. ANum: how many outputs it should have

static int testOutputs(const clap_plugin_t* APlugin, const clap_plugin_audio_ports_t* APorts, uint32_t ANum) {
  if (!APorts || (APorts->count(APlugin,false) != ANum)) return fail("the number of outputs");
  for (uint32_t i=0; i<ANum; i++) {
    clap_audio_port_info_t info = {};
    if (!APorts->get(APlugin,i,false,&info) || (info.channel_count != 2)) return fail("the outputs should be in stereo");
    if ((info.id != i) || ((info.flags & CLAP_AUDIO_PORT_IS_MAIN) != (i == 0))) return fail("only the first output is the main one");
    printf("output %u: %s\n",i + 1,info.name);
  }
  static float buffer[16][BLOCK];
  const int keys[3] = { 36, 38, 42 };
  for (uint32_t given : { ANum, 1u }) {                                // some hosts only take the first
    for (int drum=0; drum<3; drum++) {
      float* out[16];
      clap_audio_buffer_t outputs[8] = {};
      for (int i=0; i<16; i++) out[i] = buffer[i];
      for (int i=0; i<8; i++) { outputs[i].data32 = out + i * 2; outputs[i].channel_count = 2; }
      float loudest[8] = {0};
      if (!APlugin->activate(APlugin,RATE,1,BLOCK) || !APlugin->start_processing(APlugin)) return fail("can't start");
      for (int block=0; block<100; block++) {
        for (auto& b : buffer) for (float& x : b) x = 0.0f;
        clap_event_note_t on = {};
        on.header.size = sizeof(on);
        on.header.time = 10;
        on.header.type = CLAP_EVENT_NOTE_ON;
        on.note_id = 1;
        on.key = keys[drum];
        on.velocity = 1.0;
        list.clear();
        if (block == 50) list.push_back(&on.header);
        clap_input_events_t in_events = { nullptr, listCount, getListed };
        clap_output_events_t out_events = { nullptr, pushEvent };
        clap_process_t process = {};
        process.steady_time = -1;
        process.frames_count = BLOCK;
        process.audio_outputs = outputs;
        process.audio_outputs_count = given;
        process.in_events = &in_events;
        process.out_events = &out_events;
        APlugin->process(APlugin,&process);
        for (int i=0; i<8; i++) for (int j=0; j<BLOCK; j++) loudest[i] = fmaxf(loudest[i],fmaxf(fabsf(out[i * 2][j]),fabsf(out[i * 2 + 1][j])));
      }
      APlugin->stop_processing(APlugin);
      APlugin->deactivate(APlugin);
      printf("%u outputs, key %i: %.3f %.3f %.3f\n",given,keys[drum],loudest[0],loudest[1],loudest[2]);
      for (int i=0; i<8; i++) {
        bool should = (i == drum) && (i < (int)given);
        if (should ? (loudest[i] < 0.05f) : (loudest[i] > 0.0f)) return fail("each drum should be in its own output");
      }
    }
  }
  return 0;
}

//----------

// what goes out: "on 60 on 64 on 67". AGraph: load this first

static std::string sent;

static bool pushSent(const clap_output_events_t*, const clap_event_header_t* AEvent) {
  const clap_event_note_t* note = (const clap_event_note_t*)AEvent;
  if (AEvent->type == CLAP_EVENT_NOTE_ON)  sent += "on " + std::to_string(note->key) + " ";
  if (AEvent->type == CLAP_EVENT_NOTE_OFF) sent += "off " + std::to_string(note->key) + " ";
  if (AEvent->type == CLAP_EVENT_NOTE_EXPRESSION) {
    const clap_event_note_expression_t* change = (const clap_event_note_expression_t*)AEvent;
    sent += "change " + std::to_string(change->expression_id) + " " + std::to_string(change->key) + " " + std::to_string((int)(change->value * 100.0 + 0.5)) + " ";
  }
  if (AEvent->type == CLAP_EVENT_MIDI)     sent += "cc " + std::to_string(((const clap_event_midi_t*)AEvent)->data[1]) + " " + std::to_string(((const clap_event_midi_t*)AEvent)->data[2]) + " ";
  return true;
}

static int testSends(const clap_plugin_t* APlugin, const clap_plugin_audio_ports_t* APorts, const char* AGraph) {
  const clap_plugin_note_ports_t* notes = (const clap_plugin_note_ports_t*)APlugin->get_extension(APlugin,CLAP_EXT_NOTE_PORTS);
  clap_note_port_info_t info = {};
  if (!notes || (notes->count(APlugin,true) != 1) || (notes->count(APlugin,false) != 1) || !notes->get(APlugin,0,false,&info)) return fail("notes should go in and out");
  if (!(info.supported_dialects & CLAP_NOTE_DIALECT_CLAP) || !(info.supported_dialects & CLAP_NOTE_DIALECT_MIDI)) return fail("both notes and controllers should go out");
  if (!AGraph && APorts && (APorts->count(APlugin,true) + APorts->count(APlugin,false) > 0)) return fail("there should be no sound");
  if (AGraph) {
    if (int error = loadGraph(APlugin,AGraph)) return error;
    usleep(3000000);                // it compiles
  }
  bool has_sound = APorts && (APorts->count(APlugin,false) > 0);
  if (has_sound == !strcmp(APlugin->desc->features[0],CLAP_PLUGIN_FEATURE_NOTE_EFFECT)) return fail("only a note effect has no sound");
  static float buffer[2][BLOCK];
  float* out[2] = { buffer[0], buffer[1] };
  clap_audio_buffer_t output = {};
  output.data32 = out;
  output.channel_count = 2;
  if (!APlugin->activate(APlugin,RATE,1,BLOCK) || !APlugin->start_processing(APlugin)) return fail("can't start");
  clap_event_note_t note = {};
  note.header.size = sizeof(note);
  note.header.time = 10;
  note.note_id = 7;
  note.key = 60;
  note.velocity = 0.5;
  clap_event_midi_t wheel = {};
  wheel.header.size = sizeof(wheel);
  wheel.header.time = 20;
  wheel.header.type = CLAP_EVENT_MIDI;
  wheel.data[0] = 0xb0;
  wheel.data[1] = 1;
  wheel.data[2] = 127;
  clap_event_note_expression_t bend = {};
  bend.header.size = sizeof(bend);
  bend.header.time = 30;
  bend.header.type = CLAP_EVENT_NOTE_EXPRESSION;
  bend.note_id = 7;
  bend.key = 60;
  bend.value = 0.25;
  clap_event_note_expression_t press = bend;
  bend.expression_id = CLAP_NOTE_EXPRESSION_TUNING;
  press.expression_id = CLAP_NOTE_EXPRESSION_PRESSURE;
  std::string found[4];
  for (int part=0; part<4; part++) {                  // nothing, a key, the wheel, and the key up
    sent = "";
    for (int block=0; block<20; block++) {
      list.clear();
      note.header.type = (part == 1) ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
      if ((block == 0) && ((part == 1) || (part == 3))) list.push_back(&note.header);
      if ((block == 0) && (part == 2)) { list.push_back(&wheel.header); list.push_back(&bend.header); list.push_back(&press.header); }
      clap_input_events_t in_events = { nullptr, listCount, getListed };
      clap_output_events_t out_events = { nullptr, pushSent };
      clap_process_t process = {};
      process.steady_time = -1;
      process.frames_count = BLOCK;
      process.audio_outputs = has_sound ? &output : nullptr;
      process.audio_outputs_count = has_sound ? 1 : 0;
      process.in_events = &in_events;
      process.out_events = &out_events;
      if (APlugin->process(APlugin,&process) == CLAP_PROCESS_ERROR) return fail("process returned an error");
    }
    found[part] = sent;
    printf("sent %i: %.100s\n",part,sent.c_str());
  }
  APlugin->stop_processing(APlugin);
  APlugin->deactivate(APlugin);
  for (const char* key : { "60 ", "64 ", "67 " }) {
    if (found[1].find(std::string("on ") + key) == std::string::npos) return fail("the chord should begin");
    if (found[3].find(std::string("off ") + key) == std::string::npos) return fail("the chord should end");
  }
  for (int expression : { CLAP_NOTE_EXPRESSION_TUNING, CLAP_NOTE_EXPRESSION_PRESSURE }) {
    for (const char* key : { "60", "64", "67" }) {
      if (found[2].find("change " + std::to_string(expression) + " " + key + " 25 ") == std::string::npos) return fail("bend and pressure should go to each note");
    }
  }
  if ((found[2].find("cc 1 ") == std::string::npos) || (found[2].find("cc 1 127 ") == std::string::npos)) return fail("the wheel should go through");
  return 0;
}

//----------------------------------------------------------------------

static int testPresets(const clap_plugin_entry_t* AEntry, const clap_plugin_t* APlugin, const clap_plugin_params_t* AParams) {
  const clap_preset_discovery_factory_t* factory = (const clap_preset_discovery_factory_t*)AEntry->get_factory(CLAP_PRESET_DISCOVERY_FACTORY_ID);
  const clap_plugin_preset_load_t* load = (const clap_plugin_preset_load_t*)APlugin->get_extension(APlugin,CLAP_EXT_PRESET_LOAD);
  if (!factory || !load) return fail("no presets");
  static int num_locations = 0;
  static std::vector<std::string> keys;
  static std::string id;
  clap_preset_discovery_indexer_t indexer = { CLAP_VERSION, "smie_host", "", "", "1", nullptr, nullptr,
    [](const clap_preset_discovery_indexer_t*, const clap_preset_discovery_location_t* location) {
      if ((location->kind == CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN) && !location->location && location->name[0]) num_locations++;
      return true;
    }, nullptr, nullptr };
  typedef clap_preset_discovery_metadata_receiver_t Receiver;
  Receiver receiver = { nullptr, [](const Receiver*, int32_t, const char*) {},
    [](const Receiver*, const char* name, const char* key) { printf("%s, ",name); keys.push_back(key); return true; },
    [](const Receiver*, const clap_universal_plugin_id_t* plugin) { if (!strcmp(plugin->abi,"clap")) id = plugin->id; },
    [](const Receiver*, const char*) {}, [](const Receiver*, uint32_t) {}, [](const Receiver*, const char*) {}, [](const Receiver*, const char*) {},
    [](const Receiver*, clap_timestamp, clap_timestamp) {}, [](const Receiver*, const char*) {}, [](const Receiver*, const char*, const char*) {} };
  if (factory->count(factory) != 1) return fail("there should be one provider");
  if (factory->create(factory,&indexer,"something else")) return fail("there is no such provider");
  const clap_preset_discovery_provider_t* provider = factory->create(factory,&indexer,factory->get_descriptor(factory,0)->id);
  if (!provider || !provider->init(provider) || (num_locations != 1)) return fail("the provider");
  if (!provider->get_metadata(provider,CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN,nullptr,&receiver) || keys.empty()) return fail("the list of presets");
  provider->destroy(provider);
  printf("\n");
  if (id != APlugin->desc->id) return fail("they should be for this plugin");
  if (load->from_location(APlugin,CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN,nullptr,"no such preset") || (loaded_preset != "error")) return fail("a preset that isn't there");
  APlugin->activate(APlugin,RATE,1,BLOCK);
  APlugin->start_processing(APlugin);
  if (!load->from_location(APlugin,CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN,nullptr,keys.back().c_str()) || (loaded_preset != keys.back())) return fail("loading a preset");
  for (uint32_t i=0; i<AParams->count(APlugin); i++) {
    clap_param_info_t info = {};
    double value = 0.0;
    char text[64] = "";
    AParams->get_info(APlugin,i,&info);
    AParams->get_value(APlugin,info.id,&value);
    AParams->value_to_text(APlugin,info.id,value,text,sizeof(text));
    printf("%s %s, ",info.name,text);
  }
  printf("\n");
  APlugin->stop_processing(APlugin);
  APlugin->deactivate(APlugin);
  return 0;
}

//----------------------------------------------------------------------

int main(int argc, char** argv) {
  if (argc < 3) return 1;
  void* lib = dlopen(argv[1],RTLD_NOW | RTLD_LOCAL);
  if (!lib) return fail(dlerror());
  const clap_plugin_entry_t* entry = (const clap_plugin_entry_t*)dlsym(lib,"clap_entry");
  if (!entry || !entry->init(argv[1])) return fail("no clap entry");
  const clap_plugin_factory_t* factory = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  const clap_plugin_descriptor_t* descriptor = factory->get_plugin_descriptor(factory,0);
  for (uint32_t i=0; (argc > 3) && (i < factory->get_plugin_count(factory)); i++) {
    if (!strcmp(factory->get_plugin_descriptor(factory,i)->id,argv[3])) descriptor = factory->get_plugin_descriptor(factory,i);
  }
  clap_host_t host = { CLAP_VERSION, nullptr, "smie_host", "", "", "1", getExtension, ignore, ignore, ignore };
  const clap_plugin_t* plugin = factory->create_plugin(factory,&host,descriptor->id);
  if (!plugin || !plugin->init(plugin)) return fail("can't create plugin");
  const clap_plugin_params_t* params = (const clap_plugin_params_t*)plugin->get_extension(plugin,CLAP_EXT_PARAMS);
  const clap_plugin_audio_ports_t* ports = (const clap_plugin_audio_ports_t*)plugin->get_extension(plugin,CLAP_EXT_AUDIO_PORTS);
  if (!strcmp(argv[2],"notes")) {
    int error = params ? testNotes(plugin,params) : fail("no parameters");
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"texts")) {
    const clap_plugin_params_t* params = (const clap_plugin_params_t*)plugin->get_extension(plugin,CLAP_EXT_PARAMS);
    for (uint32_t i=0; params && i<params->count(plugin); i++) {
      clap_param_info_t info = {};
      params->get_info(plugin,i,&info);
      printf("%s:%s",info.name,(info.flags & CLAP_PARAM_IS_ENUM) ? " names" : (info.flags & CLAP_PARAM_IS_STEPPED) ? " steps" : "");
      for (double part : { 0.0, 0.5, 1.0 }) {
        char text[64] = "";
        double back = -1.0;
        params->value_to_text(plugin,info.id,info.min_value + part * (info.max_value - info.min_value),text,sizeof(text));
        params->text_to_value(plugin,info.id,text,&back);
        printf(" %s = %g,",text,back);
      }
      printf("\n");
    }
    plugin->destroy(plugin);
    return 0;
  }
  if (!strcmp(argv[2],"presets")) {
    int error = testPresets(entry,plugin,params);
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"song")) {
    int error = testSong(plugin);
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"tail")) {
    int error = testTail(plugin,(argc > 3) && isdigit(argv[3][0]) ? argv[3] : nullptr);
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"sends")) {
    int error = testSends(plugin,ports,(argc > 4) ? argv[4] : nullptr);
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"outputs")) {
    int error = 0;
    if (argc > 4) error = loadGraph(plugin,argv[4]);
    if (argc > 4) usleep(3000000);                // it compiles
    if (!error) error = testOutputs(plugin,ports,(argc > 4) ? 8 : 3);
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"keys")) {
    int error = (argc > 4) ? loadGraph(plugin,argv[4]) : 0;
    const clap_plugin_note_name_t* names = (const clap_plugin_note_name_t*)plugin->get_extension(plugin,CLAP_EXT_NOTE_NAME);
    for (uint32_t i=0; names && (i < names->count(plugin)); i++) {
      clap_note_name_t name = {};
      if (!names->get(plugin,i,&name) || (name.port != -1) || (name.channel != -1)) error = fail("the name of a key");
      printf("%i %s, ",name.key,name.name);
    }
    printf("\n");
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  if (!strcmp(argv[2],"side")) {
    int error = testSide(plugin,ports,(argc > 4) ? argv[4] : nullptr);
    plugin->destroy(plugin);
    entry->deinit();
    return error;
  }
  bool is_effect = (ports->count(plugin,true) > 0);
  const clap_plugin_note_ports_t* notes = (const clap_plugin_note_ports_t*)plugin->get_extension(plugin,CLAP_EXT_NOTE_PORTS);
  clap_note_port_info_t note_info;
  if (!is_effect && (!notes || (notes->count(plugin,true) != 1) || !notes->get(plugin,0,true,&note_info))) return fail("a generator needs a note input");
  clap_param_info_t info;
  if (!params || !params->get_info(plugin,0,&info)) return fail("no parameters");
  const clap_plugin_remote_controls_t* controls = (const clap_plugin_remote_controls_t*)plugin->get_extension(plugin,CLAP_EXT_REMOTE_CONTROLS);
  std::vector<int> seen(params->count(plugin),0);                 // each knob should be on one page
  clap_remote_controls_page_t page;
  for (uint32_t i=0; controls && (i < controls->count(plugin)); i++) {
    if (!controls->get(plugin,i,&page)) return fail("a page of knobs is missing");
    printf("page: %s\n",page.page_name);
    for (clap_id id : page.param_ids) if (id < seen.size()) seen[id]++;
  }
  for (int count : seen) if (count != 1) return fail("each knob should be on one page");
  double moved = 0.0;                                             // parameters that multiply are 0 to 1
  if (!params->text_to_value(plugin,info.id,is_effect ? "0.1" : "440",&moved)) return fail("can't make a value from text");
  char text[64];
  if (!params->value_to_text(plugin,info.id,moved,text,sizeof(text)) || (fabs(atof(text) - (is_effect ? 0.1 : 440.0)) > 0.01)) return fail("the text of a value is wrong");
  if (!plugin->activate(plugin,RATE,1,BLOCK) || !plugin->start_processing(plugin)) return fail("can't start");
  const clap_plugin_latency_t* latency = (const clap_plugin_latency_t*)plugin->get_extension(plugin,CLAP_EXT_LATENCY);
  if (!latency) return fail("it should say how late it is");
  if (latency->get(plugin) > 0) printf("latency: %u of %i\n",latency->get(plugin),RATE);

  std::vector<float> result;
  float in0[BLOCK], in1[BLOCK], out0[BLOCK], out1[BLOCK];
  float* in[2] = { in0, in1 };
  float* out[2] = { out0, out1 };
  clap_audio_buffer_t input = {}, output = {};
  input.data32 = in;    input.channel_count = 2;
  output.data32 = out;  output.channel_count = 2;
  clap_input_events_t in_events = { nullptr, eventCount, getEvent };
  clap_output_events_t out_events = { nullptr, pushEvent };

  int num_blocks = 2 * RATE / BLOCK;
  for (int block=0; block<num_blocks; block++) {
    memset(in0,0,sizeof(in0));
    memset(in1,0,sizeof(in1));
    if ((block % (num_blocks / 2)) == 0) in0[0] = in1[0] = 1.0f;    // a click every second
    num_events = 0;
    if (block == num_blocks / 2) {
      memset(&event,0,sizeof(event));
      event.header.size = sizeof(event);
      event.header.time = 100;
      event.header.type = CLAP_EVENT_PARAM_VALUE;
      event.param_id = info.id;
      event.cookie = info.cookie;
      event.note_id = event.port_index = event.channel = event.key = -1;
      event.value = moved;
      events[0] = &event.header;
      num_events = 1;
    }
    if (!is_effect && ((block == 0) || (block == num_blocks * 3 / 4))) {
      memset(&note,0,sizeof(note));
      note.header.size = sizeof(note);
      note.header.type = (block == 0) ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
      note.note_id = 1;
      note.key = 57;
      note.velocity = 1.0;
      events[0] = &note.header;
      num_events = 1;
    }
    clap_process_t process = {};
    process.steady_time = block * BLOCK;
    process.frames_count = BLOCK;
    process.audio_inputs = is_effect ? &input : nullptr;
    process.audio_outputs = &output;
    process.audio_inputs_count = is_effect ? 1 : 0;
    process.audio_outputs_count = 1;
    process.in_events = &in_events;
    process.out_events = &out_events;
    if (plugin->process(plugin,&process) == CLAP_PROCESS_ERROR) return fail("process returned an error");
    for (int i=0; i<BLOCK; i++) { result.push_back(out0[i]); result.push_back(out1[i]); }
  }

  plugin->stop_processing(plugin);
  plugin->deactivate(plugin);
  plugin->destroy(plugin);
  entry->deinit();
  writeWav(argv[2],result);

  float peak = 0.0f;
  for (float x : result) {
    if (!std::isfinite(x)) return fail("the sound has invalid numbers");
    if (fabsf(x) > peak) peak = fabsf(x);
  }
  if (peak < 0.01f) return fail("no sound");
  if (peak > 2.0f) return fail("much too loud");

  if (is_effect) {
    // the echo comes after 0.25 s in the first second, and is moved to 0.1 s in the next
    int first = 0;
    for (int i=100; i<RATE; i++) if (fabsf(result[i*2]) > 1e-4f) { first = i; break; }
    if (first != RATE / 4) return fail("the echo is not at 0.25 seconds");
    float early = 0.0f;
    for (int i=RATE+RATE/20; i<RATE+RATE/5; i++) early = fmaxf(early,fabsf(result[i*2]));
    if (early < 1e-3f) return fail("moving the parameter did nothing");
  }
  else {
    if (strstr(descriptor->id,"synth") || strstr(descriptor->id,"lead") || strstr(descriptor->id,"mael")) {
      float end = 0.0f;
      for (int i=RATE*2-RATE/20; i<RATE*2; i++) end = fmaxf(end,fabsf(result[i*2]));
      if (end > peak * 0.3f) return fail("the note didn't end");
      if (num_ended != 1) return fail("the host wasn't told that the note ended");
    }
    else if (!strstr(descriptor->id,"beat")) {
      int before = zeroCrossings(result,0,RATE);
      int after = zeroCrossings(result,RATE,RATE*2);
      if (after < before * 2) return fail("moving the parameter did nothing");
    }
  }
  printf("%s: sounds ok, peak %.2f\n",descriptor->name,peak);
  return 0;
}
