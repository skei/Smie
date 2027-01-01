#ifndef smie_preview_included
#define smie_preview_included
//----------------------------------------------------------------------

/*
  a module that isn't in the graph, ready to be drawn, for the panel under the list of modules. and the front of a graph
  that isn't open, for the one under the list of files.

  what gfx: draws is code, so it has to be compiled, and many modules have nothing to show before some sound has been
  through them. so the small graph from the manual (examples/setups/) is played for a moment, where nobody hears it, and
  then it stands still. a module without one is tried alone, and a graph is played as it is. all of this is in a thread, and the window never waits for it
*/

#include <chrono>
#include <thread>
#include "app/smie_document.h"
#include "graph/smie_front_layout.h"

#define SMIE_PREVIEW_KEEP     16      // programs. the one that was used longest ago is thrown away
#define SMIE_PREVIEW_SECONDS  2.0     // how long it plays
#define SMIE_PREVIEW_PATIENCE 1.0     // but no longer than this on the clock

//----------------------------------------------------------------------

struct SMIE_Preview {
  SMIE_Node                     node      = {};       // how it is drawn. the name is the title, and no module in a graph can have it
  std::string                   draws     = "";       // what it is called in the program
  std::shared_ptr<SMIE_Program> program   = nullptr;  // nullptr: nothing is drawn, or it isn't ready yet
  bool                          is_tried  = false;
  uint32_t                      used      = 0;
  std::filesystem::file_time_type time    = {};       // of the file, if it is a container or a graph
  SMIE_Graph                    graph     = {};       // these two are only for a graph. then there is no node
  SMIE_Front                    front     = {};
};

//----------------------------------------------------------------------

class SMIE_Previews {

private:

  enum Kind { MODULE, CONTAINER, GRAPH };

  struct Job {                          // the thread only touches this
    std::string                         key     = "";
    std::vector<SMIE_Graph>             graphs  = {};     // the first one that works is used
    SMIE_Strings                        draws   = {};     // the module, in each of them
    std::shared_ptr<const SMIE_Library> library = nullptr;
    float                               rate    = 48000.0f;
    std::shared_ptr<SMIE_Program>       program = nullptr;
    std::string                         found   = "";
    std::atomic<bool>                   is_done { false };
  };

  std::map<std::string,SMIE_Preview>    MPreviews = {};
  std::shared_ptr<const SMIE_Library>   MLibrary  = nullptr;    // a copy, because the real one can change while the thread reads it
  std::unique_ptr<Job>                  MJob      = nullptr;
  std::thread                           MThread;
  uint32_t                              MLoads    = 0;
  uint32_t                              MTime     = 0;

public:

  ~SMIE_Previews() { if (MThread.joinable()) MThread.join(); }

  // has the thread finished something, so it must be drawn again?

  bool isNew() const { return MJob && MJob->is_done; }

  //----------

  // nullptr if it can't be read. AWantPicture: compile it, if it draws something. only one at a time, so call this each time
  // it is drawn. it is there until the next call

  const SMIE_Preview* get(SMIE_Document* ADocument, const std::string& AName, bool AIsContainer, bool AWantPicture) {
    return find(ADocument,AName,AIsContainer ? CONTAINER : MODULE,AWantPicture);
  }

  // the same, for the front of a graph. AName: as in the list of files, like examples/effects/echo

  const SMIE_Preview* getGraph(SMIE_Document* ADocument, const std::string& AName) { return find(ADocument,AName,GRAPH,true); }

//------------------------------
private:
//------------------------------

  const SMIE_Preview* find(SMIE_Document* ADocument, const std::string& AName, Kind AKind, bool AWantPicture) {
    finishJob();
    if (MLoads != ADocument->num_loads) {
      MPreviews.clear();
      MLibrary = nullptr;
      MLoads = ADocument->num_loads;
      if (MJob) MJob->key = "";                               // it was made from the old ones
    }
    const std::string names[] = { "module " + AName, "container " + AName, "graph " + AName };
    const std::string& key = names[AKind];
    const std::string file = (AKind == CONTAINER) ? "containers/" + AName : AName;
    std::map<std::string,SMIE_Preview>::iterator it = MPreviews.find(key);
    if ((AKind != MODULE) && (it != MPreviews.end()) && (it->second.time != ADocument->getGraphInfo(file).time)) {
      if (MJob && (MJob->key == key)) MJob->key = "";
      MPreviews.erase(it);
      it = MPreviews.end();
    }
    if (it == MPreviews.end()) {
      SMIE_Preview fresh;
      bool is_read = (AKind == MODULE) ? readModule(ADocument,AName,&fresh) : (AKind == CONTAINER) ? readContainer(ADocument,AName,&fresh) : readGraph(ADocument,AName,&fresh);
      if (!is_read) return nullptr;
      it = MPreviews.insert({ key, fresh }).first;
    }
    SMIE_Preview* preview = &it->second;
    preview->used = ++MTime;
    if (AWantPicture && !preview->is_tried && !MJob && hasView(ADocument,*preview)) startJob(ADocument,key,AName,*preview);
    return preview;
  }

  static bool hasView(SMIE_Document* ADocument, const SMIE_Preview& APreview) {
    for (const SMIE_FrontItem& item : APreview.front.items) if (item.kind == SMIE_FRONT_VIEW) return true;
    const SMIE_Module* module = ADocument->findModule(APreview.node);
    return module && module->hasView();
  }

  //----------

  bool readModule(SMIE_Document* ADocument, const std::string& AName, SMIE_Preview* APreview) {
    if (!ADocument->library.find(AName)) return false;
    SMIE_Graph setup;
    int node = readSetup(ADocument,AName,&setup);
    if (node >= 0) APreview->node = setup.nodes[node];        // with the same values as in the picture
    APreview->node.name = AName + " ";
    APreview->node.module = AName;
    APreview->node.is_small = false;
    ADocument->showAll(&APreview->node);
    APreview->node.show_main = true;                          // there isn't much room
    return true;
  }

  bool readContainer(SMIE_Document* ADocument, const std::string& AName, SMIE_Preview* APreview) {
    SMIE_Graph part;
    if (!ADocument->readContainer(AName,&part).empty()) return false;
    for (const SMIE_Node& node : part.nodes) {
      if (!node.isContainer() || !node.parent.empty()) continue;
      APreview->node = node;
      APreview->node.name = AName + " ";
      APreview->node.is_small = false;
      APreview->time = ADocument->getGraphInfo("containers/" + AName).time;
      return true;
    }
    return false;
  }

  bool readGraph(SMIE_Document* ADocument, const std::string& AName, SMIE_Preview* APreview) {
    std::string path = ADocument->findGraph(AName), text;
    if (!SMIE_ReadFile(path,&text) || !APreview->graph.parse(path,text).empty()) return false;
    APreview->front = SMIE_FrontLayout::get(APreview->graph,ADocument->library);
    APreview->time = ADocument->getGraphInfo(AName).time;
    return true;
  }

  // the place of the module in its small graph, or -1

  static int readSetup(SMIE_Document* ADocument, const std::string& AName, SMIE_Graph* AGraph) {
    std::string setup = ADocument->findSetup(AName), text;
    if (setup.empty()) return -1;
    std::string path = ADocument->findGraph(setup);
    if (!SMIE_ReadFile(path,&text) || !AGraph->parse(path,text).empty()) return -1;
    for (size_t i=0; i<AGraph->nodes.size(); i++) if (AGraph->nodes[i].module == AName) return (int)i;
    return -1;
  }

  //----------

  void startJob(SMIE_Document* ADocument, const std::string& AKey, const std::string& AName, const SMIE_Preview& APreview) {
    if (!MLibrary) MLibrary = std::make_shared<const SMIE_Library>(ADocument->library);
    MJob.reset(new Job());
    MJob->key = AKey;
    MJob->library = MLibrary;
    MJob->rate = ADocument->engine.getSampleRate();
    SMIE_Graph setup, alone;
    bool is_graph = !APreview.front.items.empty();
    int node = is_graph ? -1 : readSetup(ADocument,AName,&setup);
    if (is_graph) {
      MJob->draws.push_back("");
      MJob->graphs.push_back(APreview.graph);
    }
    if (node >= 0) {
      MJob->draws.push_back(setup.nodes[node].name);
      MJob->graphs.push_back(setup);
    }
    if (!is_graph) {
      alone.addNode("test",AName);
      MJob->draws.push_back("test");
      MJob->graphs.push_back(alone);
    }
    for (SMIE_Graph& graph : MJob->graphs) graph.knobs.clear();     // nobody turns them, so the values are used as they are
    Job* job = MJob.get();
    MThread = std::thread([job]() {
      for (size_t i=0; (i < job->graphs.size()) && !job->program; i++) {
        std::shared_ptr<SMIE_Program> program = std::make_shared<SMIE_Program>();
        SMIE_SharedValues values;
        if (!program->compile(job->graphs[i],*job->library,&values,job->rate).empty()) continue;
        play(program.get(),job->rate);
        job->program = program;
        job->found = job->draws[i];
      }
      job->is_done = true;
    });
  }

  void finishJob() {
    if (!isNew()) return;
    MThread.join();
    std::map<std::string,SMIE_Preview>::iterator it = MPreviews.find(MJob->key);
    if (it != MPreviews.end()) {
      it->second.is_tried = true;
      it->second.program = MJob->program;
      it->second.draws = MJob->found;
    }
    MJob = nullptr;
    size_t count = 0;
    SMIE_Preview* oldest = nullptr;
    for (auto& preview : MPreviews) {
      if (!preview.second.program) continue;
      count++;
      if (!oldest || (preview.second.used < oldest->used)) oldest = &preview.second;
    }
    if (count <= SMIE_PREVIEW_KEEP) return;
    oldest->program = nullptr;
    oldest->is_tried = false;
  }

  //----------

  // a note that is held, in a song that plays, and a tone that fades away twice a second for those that want sound

  static void play(SMIE_Program* AProgram, float ARate) {
    enum { LENGTH = 64 };
    float in[LENGTH], out[SMIE_MAX_OUTPUTS * 2][LENGTH], knobs[SMIE_MAX_KNOBS] = {0};
    const float* inputs[4] = { in, in, in, in };
    float* outputs[SMIE_MAX_OUTPUTS * 2];
    for (int i=0; i<SMIE_MAX_OUTPUTS*2; i++) outputs[i] = out[i];
    SMIE_NoteEvent note;
    note.id = SMIE_NOTE_FROM_WINDOW;
    note.key = 57;
    note.value = 0.8f;
    AProgram->note(note);
    const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    const long samples = (long)(SMIE_PREVIEW_SECONDS * ARate);
    for (long pos=0; pos<samples; pos+=LENGTH) {
      for (int i=0; i<LENGTH; i++) {
        const double time = (double)(pos + i) / ARate;
        in[i] = (float)((fmod(time * 110.0,1.0) * 2.0 - 1.0) * 0.5 * exp(-6.0 * fmod(time,0.5)));
      }
      AProgram->setSong(120.0f,2.0 * (double)pos / ARate,true);
      AProgram->process(inputs,outputs,LENGTH,knobs);
      if (std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() > SMIE_PREVIEW_PATIENCE) break;
    }
  }

};

//----------------------------------------------------------------------
#endif
