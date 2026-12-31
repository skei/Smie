#ifndef smie_program_included
#define smie_program_included
//----------------------------------------------------------------------

/*
  a graph, compiled with gcc and loaded, ready to play.

  compiling, and deleting, happens in the gui or main thread.
  only process() and the things it calls are for the audio thread
*/

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <dlfcn.h>
#include "core/smie_sound_file.h"
#include "front/smie_canvas.h"
#include "graph/smie_codegen.h"
#include "graph/smie_shell.h"
#include "live/smie_c_headers.h"

//----------------------------------------------------------------------

// the value of a param. the graph and all programs that use it share the same one,
// so turning a knob is heard at once, without compiling

typedef std::shared_ptr<std::atomic<float>> SMIE_SharedValue;
typedef std::map<std::string,SMIE_SharedValue> SMIE_SharedValues;   // "node.pin"

#define SMIE_NOTE_FROM_WINDOW (-2)      // the id of notes the host doesn't know about

//----------------------------------------------------------------------

// something about a note, on its way to the graph. the numbers are the same as in the
// functions of the generated code, see src/graph/smie_notes.h

// what goes out. the three bytes of a midi message, or a change in one note, see SMIE_SEND_HEADER in src/graph/smie_midi.h

struct SMIE_MidiMessage {
  int time    = 0;            // samples
  int status  = 0;
  int data1   = 0;
  int data2   = 0;
};

struct SMIE_NoteEvent {
  enum Type { ON, OFF, CHANGE, KNOB, MIDI };
  enum What { BEND, PRESSURE, TIMBRE };       // for CHANGE
  Type  type      = ON;
  int   id        = -1;                       // the number the host has for this note, or -1. not for MIDI
  int   channel   = 0;                        // MIDI: the first byte
  int   key       = 0;                        // MIDI: the second byte
  int   what      = 0;                        // KNOB: which one. MIDI: the third byte
  float value     = 0.0f;                     // ON and OFF: velocity. KNOB: how far it is turned, -1 to 1
};

//----------------------------------------------------------------------

static const char* SMIE_LINK_ADVICE = "look for a package for developers, often called something with -dev or -devel. if it is in an unusual place, see [libraries] in settings.cfg";

// what the linker and pkg-config say about libraries, with the line that asks for it. empty if it is something else

inline std::string SMIE_FindLinkErrors(const std::string& AText, const SMIE_Links& ALinks) {
  std::string result;
  for (const SMIE_Link& link : ALinks) {
    std::string error;
    if (link.is_package) {
      if (AText.find("pkg-config: ") == 0 || (AText.find(": pkg-config: ") != std::string::npos)) error = "pkg-config isn't installed, and it is needed for 'package'";
      else if ((AText.compare(0,8,"Package ") == 0) && (AText.find(link.name) != std::string::npos)) error = "pkg-config can't find the package " + link.name + ", or another one that it needs. " + SMIE_LINK_ADVICE;
      if (!error.empty()) result += (result.empty() ? "" : "\n") + SMIE_Error(link.file,link.line,error);
      continue;
    }
    for (const char* before : { "cannot find -l", "unable to find library -l" }) {        // ld and gold, and lld
      const std::string text = before + link.name;
      for (size_t pos=0; (pos = AText.find(text,pos)) != std::string::npos; pos+=text.size()) {
        char next = (pos + text.size() < AText.size()) ? AText[pos + text.size()] : '\n';
        if (strchr(":\n\r ",next)) error = "the library " + link.name + " isn't installed here, or only a part of it. " + SMIE_LINK_ADVICE;
      }
    }
    std::string archive = link.isInside() ? link.name.substr(1) : "lib" + link.name + ".a";
    if ((AText.find("recompile with -fPIC") != std::string::npos) && (AText.find("/" + archive + "(") != std::string::npos)) {
      error = archive + " can't be a part of a plugin, because it was made without -fPIC";
    }
    if (!error.empty()) result += (result.empty() ? "" : "\n") + SMIE_Error(link.file,link.line,error);
  }
  return result;
}

//----------------------------------------------------------------------

class SMIE_Program {

private:

  struct Item {               // same as in the generated code
    const char* name;
    size_t      offset;
    size_t      size;
    size_t      step;         // to the same thing in the next voice
    size_t      count;        // how many voices, or 1
  };

  struct Param {
    size_t            offset;
    SMIE_SharedValue  value;
    int               knob;   // index of the knob that controls it, or -1
    SMIE_Pin          pin;
  };

  struct Cell {               // one number in a list of values
    size_t            offset;
    SMIE_SharedValue  value;
  };

  struct State {
    uint64_t  id;             // the same in two programs = the same module, with the same variables
    size_t    offset;
    size_t    size;
    size_t    step;
    size_t    count;
  };

  struct Meter {              // a float in a state. the window can see it
    size_t            offset;
    size_t            step;
    size_t            count;
    SMIE_SharedValue  value;
  };

  struct File {               // same as in the generated code
    const float*  left;
    const float*  right;
    int           length;
    float         rate;
  };

  struct View {               // same as in the generated code
    const char* name;
    float       width;
    float       height;
  };

  typedef size_t (*SizeFunc)(void);
  typedef void (*InitFunc)(void* self, float sample_rate);
  typedef void (*CloseFunc)(void* self);
  typedef void (*ResetFunc)(void* self);
  typedef void (*ProcessFunc)(void* self, const float* const* inputs, float* const* outputs, int frames);
  typedef float (*GetTailFunc)(const void* self);
  typedef void (*SetSongFunc)(void* self, float tempo, double beat, int is_playing);
  typedef void (*NoteOnFunc)(void* self, int id, int channel, int key, float velocity);
  typedef void (*NoteOffFunc)(void* self, int id, int channel, int key, float velocity);
  typedef void (*NoteChangeFunc)(void* self, int id, int channel, int key, int what, float value);
  typedef void (*NoteKnobFunc)(void* self, int id, int channel, int key, int index, float amount);
  typedef int  (*NoteEndedFunc)(void* self, int* id, int* channel, int* key);
  typedef void (*MidiFunc)(void* self, int status, int data1, int data2);
  typedef int  (*GetSentFunc)(void* self, int* time, int* status, int* data1, int* data2);
  typedef const View* (*GetViewFunc)(int index);
  typedef void (*MouseViewFunc)(const void* self, int index, SMIE_Mouse* mouse, float width, float height);
  typedef const char* (*GetPictureFunc)(int which);
  typedef void (*DrawViewFunc)(const void* self, int index, const SMIE_Canvas* canvas, float width, float height);

  void*               MLib      = nullptr;
  void*               MSelf     = nullptr;
  InitFunc            MInit     = nullptr;
  CloseFunc           MClose    = nullptr;
  bool                MIsOpen   = false;
  ResetFunc           MReset    = nullptr;
  ProcessFunc         MProcess  = nullptr;
  GetTailFunc         MGetTail  = nullptr;
  SetSongFunc         MSetSong  = nullptr;    // nullptr if nothing follows the tempo
  NoteOnFunc          MNoteOn   = nullptr;    // these are nullptr if the graph has no notes
  NoteOffFunc         MNoteOff  = nullptr;
  NoteChangeFunc      MNoteChange = nullptr;
  NoteKnobFunc        MNoteKnob = nullptr;
  NoteEndedFunc       MNoteEnded = nullptr;
  MidiFunc            MMidi     = nullptr;
  GetSentFunc         MGetSent  = nullptr;    // nullptr if the graph sends nothing
  uint64_t            MSendId   = 0;
  GetViewFunc         MGetView  = nullptr;    // these are nullptr if no modules draw anything
  DrawViewFunc        MDrawView = nullptr;
  MouseViewFunc       MMouseView = nullptr;   // nullptr if no modules have mouse:
  GetPictureFunc      MGetPicture = nullptr;  // nullptr if they draw no pictures from files
  State               MVoices   = {};         // what the voices are doing. count is 0 if there are none
  std::vector<Param>  MParams   = {};
  std::vector<Cell>   MCells    = {};
  std::vector<State>  MStates   = {};
  std::vector<Meter>  MMeters   = {};
  std::vector<Meter>  MShown    = {};         // params that something is connected to
  float               MKnobAmounts[SMIE_MAX_KNOBS] = {0};   // knobs that can't be different for each note follow the last one
  bool                MIsNoteKnob[SMIE_MAX_KNOBS] = {false};
  std::string         MErrors   = "";
  std::vector<SMIE_SoundPtr> MSounds = {};    // so they are here as long as the program is
  SMIE_Strings        MWarnings = {};
  std::atomic<uint32_t> MBlocks { 0 };        // how many times it has played
  uint32_t            MSeenBlocks = 0;        // the same, when the window looked at it
  int                 MNumOutputs = 1;        // in stereo: 1, or all of them

public:

  SMIE_Program() {
  }

  //----------

  ~SMIE_Program() {
    close();
    if (MLib) dlclose(MLib);
    free(MSelf);
  }

  SMIE_Program(const SMIE_Program&) = delete;
  SMIE_Program& operator = (const SMIE_Program&) = delete;

  //----------

  // what went wrong, or empty if ok

  SMIE_Strings compile(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, SMIE_SharedValues* AValues, float ASampleRate) {
    SMIE_CodeOptions options;
    options.live = true;
    SMIE_CodeGenerator generator(AGraph,ALibrary,options);
    SMIE_Strings errors = generator.generate();
    if (!errors.empty()) return errors;
    if (!compileSource(generator.getSource(),generator.getLinks(),ALibrary.link_folders)) return { MErrors.empty() ? "gcc: unknown error" : MErrors };
    MSelf = calloc(1,((SizeFunc)getSymbol("patch_size"))());
    if (!MSelf) return { "out of memory" };
    setupFiles(generator.getGraph(),ALibrary);
    setupParams(generator.getGraph(),ALibrary,AValues);
    setupLists(generator.getGraph(),ALibrary,AValues);
    setupStates(generator.getGraph(),ALibrary);
    setupMeters((const Item*)getSymbol("patch_meters"),&MMeters,AValues,0.0f);
    setupMeters((const Item*)getSymbol("patch_shown"),&MShown,AValues,NAN);
    setupNoteKnobs(generator);
    MNumOutputs = generator.getNumOutputs();
    init(ASampleRate);
    return {};
  }

  // sound files that couldn't be read. the rest of it plays

  const SMIE_Strings& getWarnings() const { return MWarnings; }

  //----------

  void init(float ASampleRate) {
    close();
    MInit(MSelf,ASampleRate);
    MIsOpen = true;
  }

  void reset() {
    MReset(MSelf);
  }

  //----------

  // the picture a module draws. also while the audio thread uses the program: gfx: can only read.
  // false if this module has none

  bool draw(const std::string& ANode, const SMIE_Canvas* ACanvas, float AWidth, float AHeight) {
    if (!MGetView || !MDrawView) return false;
    refresh();
    const View* view = nullptr;
    for (int i=0; (view = MGetView(i)); i++) {
      if (ANode != view->name) continue;
      MDrawView(MSelf,i,ACanvas,AWidth,AHeight);
      return true;
    }
    return false;
  }

  // the file with one of the pictures they use, or empty

  std::string getPicture(int AWhich) const {
    const char* name = MGetPicture ? MGetPicture(AWhich) : nullptr;
    return name ? name : "";
  }

  // a click in the picture, or something else with the mouse. false if this module has no mouse:

  bool mouse(const std::string& ANode, SMIE_Mouse* AMouse, float AWidth, float AHeight) {
    if (!MGetView || !MMouseView) return false;
    refresh();
    const View* view = nullptr;
    for (int i=0; (view = MGetView(i)); i++) {
      if (ANode != view->name) continue;
      MMouseView(MSelf,i,AMouse,AWidth,AHeight);
      return true;
    }
    return false;
  }

private:

  // when nothing is playing, nobody else gives it the values. the ones in lists can always be written here, and then
  // a click sees what the one before has done

  void refresh() {
    writeCells();
    uint32_t blocks = MBlocks.load();
    bool is_playing = (blocks != MSeenBlocks);
    MSeenBlocks = blocks;
    if (is_playing) return;
    for (const Param& param : MParams) {
      float value = param.value->load(std::memory_order_relaxed);
      memcpy((char*)MSelf + param.offset,&value,sizeof(float));
    }
  }

  void writeCells() {
    for (const Cell& cell : MCells) {
      float value = cell.value->load(std::memory_order_relaxed);
      memcpy((char*)MSelf + cell.offset,&value,sizeof(float));
    }
  }

//------------------------------
public: // audio thread
//------------------------------

  // for how many seconds it is heard after the sound that comes in, with the knobs as they were in the last block

  float getTail() const { return MGetTail(MSelf); }

  //----------

  int getNumOutputs() const { return MNumOutputs; }

  // AKnobs: where the knobs in the host are, 0 to 1

  void process(const float* const* AInputs, float* const* AOutputs, int AFrames, const float* AKnobs) {
    for (Param& param : MParams) {
      float value = (param.knob >= 0) ? SMIE_KnobToValue(param.pin,AKnobs[param.knob] + MKnobAmounts[param.knob]) : param.value->load(std::memory_order_relaxed);
      memcpy((char*)MSelf + param.offset,&value,sizeof(float));
    }
    writeCells();
    MBlocks++;
    MProcess(MSelf,AInputs,AOutputs,AFrames);
    for (Meter& meter : MMeters) {            // the largest of the voices
      float largest = 0.0f;
      for (size_t i=0; i<meter.count; i++) {
        if ((meter.step > 0) && !isPlaying(i)) continue;
        float value = 0.0f;
        memcpy(&value,(const char*)MSelf + meter.offset + i * meter.step,sizeof(float));
        if (value > largest) largest = value;
      }
      meter.value->store(largest,std::memory_order_relaxed);
    }
    for (Meter& shown : MShown) {             // also the largest. without notes, the first voice has it
      bool found = false;
      float largest = 0.0f;
      memcpy(&largest,(const char*)MSelf + shown.offset,sizeof(float));
      for (size_t i=0; i<shown.count; i++) {
        if ((shown.step > 0) && !isPlaying(i)) continue;
        float value = 0.0f;
        memcpy(&value,(const char*)MSelf + shown.offset + i * shown.step,sizeof(float));
        if (!found || (value > largest)) largest = value;
        found = true;
      }
      shown.value->store(largest,std::memory_order_relaxed);
    }
  }

  //----------

  void setSong(float ATempo, double ABeat, bool AIsPlaying) {
    if (MSetSong) MSetSong(MSelf,ATempo,ABeat,AIsPlaying);
  }

  //----------

  void note(const SMIE_NoteEvent& AEvent) {
    if (!MNoteOn) return;
    switch (AEvent.type) {
      case SMIE_NoteEvent::ON:
        MNoteOn(MSelf,AEvent.id,AEvent.channel,AEvent.key,AEvent.value);
        memset(MKnobAmounts,0,sizeof(MKnobAmounts));
        break;
      case SMIE_NoteEvent::OFF:    MNoteOff(MSelf,AEvent.id,AEvent.channel,AEvent.key,AEvent.value); break;
      case SMIE_NoteEvent::CHANGE: if (MNoteChange) MNoteChange(MSelf,AEvent.id,AEvent.channel,AEvent.key,AEvent.what,AEvent.value); break;
      case SMIE_NoteEvent::KNOB:
        if ((AEvent.what < 0) || (AEvent.what >= SMIE_MAX_KNOBS)) break;
        if (MIsNoteKnob[AEvent.what]) MNoteKnob(MSelf,AEvent.id,AEvent.channel,AEvent.key,AEvent.what,AEvent.value);
        else MKnobAmounts[AEvent.what] = AEvent.value;
        break;
      case SMIE_NoteEvent::MIDI:   MMidi(MSelf,AEvent.channel,AEvent.key,AEvent.what); break;
    }
  }

  //----------

  // a note that isn't heard any more. returns false when there are no more of them

  bool getEnded(SMIE_NoteEvent* AEvent) {
    return MNoteEnded && MNoteEnded(MSelf,&AEvent->id,&AEvent->channel,&AEvent->key);
  }

  //----------

  // notes and controllers that go out. returns false when there are no more. time is from the start of the last process()

  bool getSent(SMIE_MidiMessage* AMessage) {
    return MGetSent && MGetSent(MSelf,&AMessage->time,&AMessage->status,&AMessage->data1,&AMessage->data2);
  }

  // does it know which notes the other one has started, after copyStates()?

  bool hasSameSends(const SMIE_Program* AOther) const { return MSendId == AOther->MSendId; }

  //----------

  // modules that are in both keep playing from where they were, and so do the notes

  void copyStates(const SMIE_Program* AFrom) {
    memcpy(MKnobAmounts,AFrom->MKnobAmounts,sizeof(MKnobAmounts));
    for (const State& to : MStates) {
      for (const State& from : AFrom->MStates) {
        if ((to.id != from.id) || (to.size != from.size)) continue;
        for (size_t i=0; (i < to.count) && (i < from.count); i++) {
          if ((from.step > 0) && !AFrom->isPlaying(i)) continue;
          memcpy((char*)MSelf + to.offset + i * to.step,(const char*)AFrom->MSelf + from.offset + i * from.step,to.size);
        }
        break;
      }
    }
  }

  //----------

  // the first thing in note_data is is_active

  bool isPlaying(size_t AVoice) const {
    int active = 0;
    if (AVoice < MVoices.count) memcpy(&active,(const char*)MSelf + MVoices.offset + AVoice * MVoices.step,sizeof(int));
    return active;
  }

  int getNumPlaying() const {
    int result = 0;
    for (size_t i=0; i<MVoices.count; i++) if (isPlaying(i)) result++;
    return result;
  }

//------------------------------
private:
//------------------------------

  // modules that use a library give back what they have got

  void close() {
    if (MClose && MIsOpen) MClose(MSelf);
    MIsOpen = false;
  }

  //----------

  void* getSymbol(const char* AName) {
    return dlsym(MLib,AName);
  }

  //----------

  // the shared library is written to a new temporary directory, loaded, and deleted again.
  // (it stays in memory until dlclose)

  bool compileSource(const std::string& ASource, const SMIE_Links& ALinks, const SMIE_Strings& AFolders) {
    std::error_code ec;
    std::string directory = (std::filesystem::temp_directory_path(ec) / "smie_XXXXXX").string();
    if (!mkdtemp(&directory[0])) { MErrors = "can't write to the temporary directory"; return false; }
    bool ok = loadSource(ASource,ALinks,AFolders,directory);
    std::filesystem::remove_all(directory,ec);
    return ok;
  }

  //----------

  bool loadSource(const std::string& ASource, const SMIE_Links& ALinks, const SMIE_Strings& AFolders, const std::string& ADirectory) {
    std::string lib = ADirectory + "/patch.so";
    if (!SMIE_WriteFile(ADirectory + "/patch.c",ASource)) { MErrors = "can't write to the temporary directory"; return false; }
    std::string flags = "-std=c99 -O1 -w -fPIC -shared -Wl,-Bsymbolic -Wl,--exclude-libs,ALL -fno-diagnostics-show-caret";      // a library in the host isn't used instead of ours
    std::string packages = SMIE_LinkFlags::getPackageCommand(ALinks,AFolders);
    std::string libraries = SMIE_LinkFlags::getFolders(AFolders,!ALinks.empty()) + " " + SMIE_LinkFlags::getLibraries(ALinks);
    if (!packages.empty()) libraries += " $PACKAGE_FLAGS";
    SMIE_Gcc::compile(packages,flags,libraries,ADirectory);
    if (!std::filesystem::exists(lib)) {
      std::string text;
      SMIE_ReadFile(ADirectory + "/errors.txt",&text);
      MErrors = SMIE_Gcc::explain(text);
      if (!MErrors.empty()) return false;
      MErrors = SMIE_FindLinkErrors(text,ALinks);
      if (!MErrors.empty()) return false;
      std::stringstream lines(text);
      std::string line;
      while (std::getline(lines,line)) {
        if (line.find("error: ") == std::string::npos) continue;
        const std::string missing = ": No such file or directory";
        size_t pos = line.find(missing);
        if ((pos != std::string::npos) && (line.find("fatal error: ") != std::string::npos)) {
          line.replace(pos,missing.size(),std::string(" isn't there. if it belongs to a library, ") + SMIE_LINK_ADVICE);
        }
        MErrors += (MErrors.empty() ? "" : "\n") + line;
      }
      if (MErrors.empty()) MErrors = text.empty() ? "can't run gcc" : text;
      return false;
    }
    MLib = dlopen(lib.c_str(),RTLD_NOW | RTLD_LOCAL);
    if (!MLib) {
      MErrors = dlerror();
      const std::string text = "undefined symbol: ";
      size_t pos = MErrors.find(text);
      if (pos != std::string::npos) MErrors = "nothing is called " + MErrors.substr(pos + text.size()) + ". if it is in a library, the module needs a line with 'link', and the name of the library";
      return false;
    }
    MClose   = (CloseFunc)getSymbol("patch_close");         // only if something needs it
    MInit    = (InitFunc)getSymbol("patch_init");
    MGetTail = (GetTailFunc)getSymbol("patch_get_tail");
    MSetSong = (SetSongFunc)getSymbol("patch_set_song");
    MReset   = (ResetFunc)getSymbol("patch_reset");
    MProcess = (ProcessFunc)getSymbol("patch_process");
    MNoteOn     = (NoteOnFunc)getSymbol("patch_note_on");
    MNoteOff    = (NoteOffFunc)getSymbol("patch_note_release");
    MNoteChange = (NoteChangeFunc)getSymbol("patch_note_change");
    MNoteKnob   = (NoteKnobFunc)getSymbol("patch_note_knob");
    MNoteEnded  = (NoteEndedFunc)getSymbol("patch_note_ended");
    MMidi       = (MidiFunc)getSymbol("patch_midi");
    MGetSent    = (GetSentFunc)getSymbol("patch_get_sent");
    MGetView    = (GetViewFunc)getSymbol("patch_get_view");
    MDrawView   = (DrawViewFunc)getSymbol("patch_draw_view");
    MMouseView  = (MouseViewFunc)getSymbol("patch_mouse_view");
    MGetPicture = (GetPictureFunc)getSymbol("patch_get_picture");
    return MInit && MReset && MProcess && MGetTail && getSymbol("patch_size") && getSymbol("patch_params") && getSymbol("patch_lists") && getSymbol("patch_files") && getSymbol("patch_states") && getSymbol("patch_meters") && getSymbol("patch_shown");
  }

  //----------

  void setupParams(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, SMIE_SharedValues* AValues) {
    for (const Item* item = (const Item*)getSymbol("patch_params"); item->name; item++) {
      std::string name = item->name;
      size_t dot = name.find('.');
      const SMIE_Node& node = AGraph.nodes[AGraph.findNode(name.substr(0,dot))];
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      Param param;
      param.offset = item->offset;
      param.pin    = AGraph.getShownPin(node.name,module->inputs[SMIE_Module::findPin(module->inputs,name.substr(dot+1))]);
      param.knob   = -1;
      for (size_t i=0; i<AGraph.knobs.size(); i++) {
        if ((AGraph.knobs[i].node == node.name) && (AGraph.knobs[i].pin == param.pin.name)) param.knob = (int)i;
      }
      SMIE_SharedValue& shared = (*AValues)[name];
      if (!shared) shared = std::make_shared<std::atomic<float>>(0.0f);
      shared->store(SMIE_Graph::getValue(node,param.pin));
      param.value = shared;
      MParams.push_back(param);
    }
  }

  //----------

  // in the same list as the params, as "node.list.5"

  void setupLists(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, SMIE_SharedValues* AValues) {
    for (const Item* item = (const Item*)getSymbol("patch_lists"); item->name; item++) {
      std::string name = item->name;
      size_t dot = name.find('.');
      const SMIE_Node& node = AGraph.nodes[AGraph.findNode(name.substr(0,dot))];
      const SMIE_List* list = SMIE_Graph::findModule(ALibrary,node)->findList(name.substr(dot + 1));
      for (size_t i=0; i<item->count; i++) {
        SMIE_SharedValue& shared = (*AValues)[name + "." + std::to_string(i)];
        if (!shared) shared = std::make_shared<std::atomic<float>>(0.0f);
        shared->store(node.getListValue(*list,(int)i));
        MCells.push_back({ item->offset + i * sizeof(float), shared });
      }
    }
  }

  //----------

  void setupFiles(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary) {
    for (const Item* item = (const Item*)getSymbol("patch_files"); item->name; item++) {
      std::string name = item->name;
      size_t dot = name.find('.');
      const SMIE_Node& node = AGraph.nodes[AGraph.findNode(name.substr(0,dot))];
      const SMIE_Module& module = *SMIE_Graph::findModule(ALibrary,node);
      std::string path = node.getFile(name.substr(dot + 1));
      if (path.empty()) continue;
      std::string error;
      SMIE_SoundPtr sound = SMIE_SoundFile::load(ALibrary.findModuleFile(module,name.substr(dot + 1),path),&error,module.isImageFile(name.substr(dot + 1)));
      if (!sound) { MWarnings.push_back(error); continue; }
      MSounds.push_back(sound);
      File file = { sound->left.data(), sound->right.empty() ? sound->left.data() : sound->right.data(), (int)sound->left.size(), sound->rate };
      memcpy((char*)MSelf + item->offset,&file,sizeof(file));
    }
  }

  //----------

  void setupStates(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary) {
    for (const Item* item = (const Item*)getSymbol("patch_states"); item->name; item++) {
      State state;
      state.offset = item->offset;
      state.size   = item->size;
      state.step   = item->step;
      state.count  = item->count;
      std::string text = item->name;
      if (text[0] != '#') {                     // else it is about the voices themselves
        const SMIE_Node& node = AGraph.nodes[AGraph.findNode(text)];
        const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
        text += "\n" + node.module + "\n" + module->state.code;
        if (!module->latencies.empty()) text += "\nlatency " + SMIE_FloatToText(SMIE_Graph::getLatency(node,*module));     // begin again with another one
        for (const std::string& file : module->files) text += "\nfile " + node.getFile(file);
        for (const std::string& name : ALibrary.getUnits(*module)) text += ALibrary.findShared(name)->code;      // the types can be there
        if (item->step > 0) text += "\nvoice";
      }
      state.id = hash(text);
      MStates.push_back(state);
      if (text == "#voices") MVoices = state;
      if (text.compare(0,7,"#sends ") == 0) MSendId = state.id;
    }
  }

  //----------

  void setupNoteKnobs(const SMIE_CodeGenerator& AGenerator) {
    for (int i=0; i<SMIE_MAX_KNOBS; i++) MIsNoteKnob[i] = AGenerator.isNoteKnob(i);
  }

  //----------

  // in the same list as the params, as "node.s.variable"

  static void setupMeters(const Item* AItems, std::vector<Meter>* AMeters, SMIE_SharedValues* AValues, float AStart) {
    for (const Item* item = AItems; item->name; item++) {
      SMIE_SharedValue& shared = (*AValues)[item->name];
      if (!shared) shared = std::make_shared<std::atomic<float>>(AStart);
      AMeters->push_back({ item->offset, item->step, item->count, shared });
    }
  }

  //----------

  static uint64_t hash(const std::string& AText) {    // fnv-1a
    uint64_t result = 14695981039346656037ull;
    for (char c : AText) result = (result ^ (unsigned char)c) * 1099511628211ull;
    return result;
  }

};

//----------------------------------------------------------------------
#endif
