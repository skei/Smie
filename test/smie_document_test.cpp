/*
  the document: undo, knobs, files, export. smie_document_test <a copy of the project> <toolkit>
*/

#include <array>
#include <chrono>
#include "app/smie_document.h"
#include "app/smie_loader.h"
#include "app/smie_manual.h"
#include "app/smie_preview.h"

static int failed = 0;
static int passed = 0;

static void check(bool AOk, const char* AText) {
  if (AOk) { passed++; return; }
  failed++;
  printf("FAILED: %s\n",AText);
}

#define CHECK(x) check((x),#x)

static bool contains(const std::string& AText, const std::string& APart) {
  return AText.find(APart) != std::string::npos;
}

// draws on nothing, and remembers what was drawn

static SMIE_Canvas getRecorder(std::vector<float>* ALines) {
  SMIE_Canvas c = {};
  c.user = ALines;
  auto add = [](void* AUser, std::initializer_list<float> ANumbers) { ((std::vector<float>*)AUser)->insert(((std::vector<float>*)AUser)->end(),ANumbers); };
  static auto keep = add;
  c.color = [](void*, float, float, float, float) {};
  c.theme = [](void*, int, float) {};
  c.width = [](void*, float) {};
  c.begin = c.stroke = c.fill = c.close = c.hole = c.push = c.pop = [](void*) {};
  c.move = c.to = [](void* u, float x, float y) { keep(u,{ x, y }); };
  c.text = [](void* u, float x, float y, float, int, const char*) { keep(u,{ x, y }); };
  c.curve = [](void* u, float, float, float, float, float x, float y) { keep(u,{ x, y }); };
  c.ends = c.blend = [](void*, int) {};
  c.shift = c.scale = [](void*, float, float) {};
  c.turn = c.alpha = [](void*, float) {};
  c.clip = [](void*, float, float, float, float) {};
  c.gradient = [](void*, int, const float*) {};
  c.text_width = [](void*, float ASize, const char* AText) { return ASize * 0.5f * strlen(AText); };
  c.picture = [](void* u, int, const float*, const float*, int) { keep(u,{ 1 }); };
  c.picture_size = [](void*, int, float* w, float* h) { *w = *h = 64.0f; };
  c.pixels = [](void* u, const unsigned int* APixels, int AAcross, int ADown, const float*, int) { for (int i=0; i<AAcross*ADown; i++) keep(u,{ (float)APixels[i] }); };
  c.time = 1.0f;
  c.mouse_x = c.mouse_y = -1.0f;
  return c;
}

// the modules under the list. a picture is ready when it has been asked for a few times

static const SMIE_Preview* waitForPreview(SMIE_Previews* APreviews, SMIE_Document* ADocument, const std::string& AName) {
  const SMIE_Preview* preview = APreviews->get(ADocument,AName,false,true);
  for (int i=0; preview && !preview->is_tried && (i < 2000); i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    preview = APreviews->get(ADocument,AName,false,true);
  }
  return preview;
}

static void testPreviews(const std::string& AHome, const std::string& AToolkit) {
  SMIE_Document doc(AHome,AToolkit);
  SMIE_Previews previews;
  std::string before = doc.getState();
  CHECK(!previews.get(&doc,"not_there",false,true) && !previews.get(&doc,"not_there",true,true));
  const SMIE_Preview* gain = previews.get(&doc,"gain",false,true);
  CHECK(gain && (gain->node.module == "gain") && !gain->program && !previews.isNew());        // nothing to compile
  std::filesystem::create_directories(AHome + "/containers");
  SMIE_WriteFile(AHome + "/containers/preview_box.graph","smie-graph 2\nnode box container 0 0\npin box in param freq = 110 min 20 max 10000\npin box out signal out\nnode saw1 saw 0 80 box\nwire box.freq saw1.freq\nwire saw1.out box.out\n");
  const SMIE_Preview* box = previews.get(&doc,"preview_box",true,true);
  CHECK(box && box->node.isContainer() && (box->node.box.inputs.size() == 1) && !box->program);
  std::filesystem::remove(AHome + "/containers/preview_box.graph");
  const SMIE_Preview* lorenz = waitForPreview(&previews,&doc,"lorenz");
  CHECK(lorenz && lorenz->program && (doc.graph.findNode(lorenz->node.name) < 0));
  std::vector<float> first, second;
  SMIE_Canvas one = getRecorder(&first), two = getRecorder(&second);
  CHECK(lorenz->program->draw(lorenz->draws,&one,170,130) && lorenz->program->draw(lorenz->draws,&two,170,130));
  CHECK((first.size() > 1000) && (first == second));          // it stands still
  float least = 1e9f, most = -1e9f;
  for (size_t i=0; i<first.size(); i+=2) { least = fminf(least,first[i]); most = fmaxf(most,first[i]); }
  CHECK(most - least > 50.0f);                                // and it has been playing

  // one without a small graph in the manual, and one that can't be compiled

  SMIE_WriteFile(AHome + "/modules/preview_ok.mod","module preview_ok\nout signal out\nsize 50 50\nsample:\n  out = 0.0f;\ngfx:\n  gfx_line(0,0,50,50);\n");
  SMIE_WriteFile(AHome + "/modules/preview_bad.mod","module preview_bad\nout signal out\nsize 50 50\nsample:\n  out = oh_no;\ngfx:\n  gfx_line(0,0,50,50);\n");
  CHECK(doc.loadModules());
  const SMIE_Preview* ok = waitForPreview(&previews,&doc,"preview_ok");
  CHECK(ok && ok->program);
  const SMIE_Preview* bad = waitForPreview(&previews,&doc,"preview_bad");
  CHECK(bad && bad->is_tried && !bad->program && !doc.is_error);
  previews.get(&doc,"scope",false,true);                      // and it can be closed while it works
  CHECK(doc.getState() == before);
  std::filesystem::remove(AHome + "/modules/preview_ok.mod");
  std::filesystem::remove(AHome + "/modules/preview_bad.mod");
}

// the front of a graph that isn't open, under the list of files

static void testFrontPreviews(const std::string& AHome, const std::string& AToolkit) {
  SMIE_Document doc(AHome,AToolkit);
  SMIE_Previews previews;
  std::string before = doc.getState();
  CHECK(!previews.getGraph(&doc,"examples/other/not_there"));
  const std::string name = "examples/effects/equalizer";
  const SMIE_Preview* front = previews.getGraph(&doc,name);
  CHECK(front && (front->front.width > 0.0f) && !front->graph.knobs.empty());                 // at once, and then it is compiled
  for (int i=0; front && !front->is_tried && (i < 2000); i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    front = previews.getGraph(&doc,name);
  }
  CHECK(front && front->program && !front->graph.knobs.empty());
  std::vector<float> drawn;
  SMIE_Canvas canvas = getRecorder(&drawn);
  for (const SMIE_FrontItem& item : front->front.items) if (item.kind == SMIE_FRONT_VIEW) CHECK(front->program->draw(item.text,&canvas,item.w,item.h));
  CHECK(drawn.size() > 100);

  // a graph that has been changed is read again, and one that can't be read isn't shown

  std::filesystem::create_directories(AHome + "/graphs");
  const std::string file = AHome + "/graphs/preview_front.graph", start = "smie-graph 2\nnode saw1 saw 0 0\nnode out audio_out 0 100\nwire saw1.out out.left\n";
  SMIE_WriteFile(file,start);
  const SMIE_Preview* mine = previews.getGraph(&doc,"graphs/preview_front");
  CHECK(mine && mine->graph.knobs.empty());
  SMIE_WriteFile(file,start + "knob saw1.freq \"Pitch\"\n");
  std::filesystem::last_write_time(file,std::filesystem::last_write_time(file) + std::chrono::seconds(2));
  mine = previews.getGraph(&doc,"graphs/preview_front");
  CHECK(mine && (mine->graph.knobs.size() == 1) && !previews.isNew());
  SMIE_WriteFile(file,"smie-graph 9999\n");
  std::filesystem::last_write_time(file,std::filesystem::last_write_time(file) + std::chrono::seconds(4));
  CHECK(!previews.getGraph(&doc,"graphs/preview_front"));
  std::filesystem::remove(file);
  CHECK((doc.getState() == before) && !doc.is_error);
}

// where the modules are in the manual

static void testManual(const std::string& AHome) {
  SMIE_Manual manual;
  manual.read(AHome + "/no_manual");
  CHECK(manual.isEmpty() && (manual.getPage("saw") == 0));
  std::filesystem::create_directories(AHome + "/a manual/docs");
  SMIE_WriteFile(AHome + "/a manual/docs/smie-manual.pages","saw 12\nladder 345\n");
  SMIE_Manual other;
  other.read(AHome + "/a manual");
  CHECK(other.isEmpty());                                     // the pdf isn't there
  SMIE_WriteFile(AHome + "/a manual/docs/smie-manual.pdf","pdf");
  manual.read(AHome + "/a manual");
  CHECK((manual.getPage("saw") == 12) && (manual.getPage("ladder") == 345) && (manual.getPage("sa") == 0));
  std::filesystem::remove_all(AHome + "/a manual");
}

// the colors, for smie and for the front of a plugin

static void testThemes(const std::string& AHome, const std::string& AToolkit) {
  SMIE_Theme colors;
  for (const char* name : { "dark", "light", "warm", "track" }) CHECK(SMIE_Theme().load(AHome + "/themes/" + name + ".cfg").empty());
  CHECK(colors.load(AHome + "/themes/dark.cfg").empty());
  for (int i=0; i<SMIE_NUM_THEME_ITEMS; i++) CHECK(colors.getColor(i) == SMIE_THEME_ITEMS[i].color);
  std::string mine = AHome + "/themes/mine.cfg";
  SMIE_WriteFile(mine,"[front]\naccent = FF0010   # red\nback = red\nbanana = 112233\n[editor]\ntext = 000000\n");
  SMIE_Strings errors = colors.load(mine);
  CHECK((errors.size() == 2) && contains(errors[0],"mine.cfg:3:") && contains(errors[1],"banana"));
  CHECK((colors.getGroupColor("filters") == 0x66b8fa) && (colors.getGroupColor("spectrum") == colors.getColor("editor","spectrum")) && (colors.getGroupColor("my own") == colors.getGroupColor("my own")));
  // the color of the track in the host

  SMIE_WriteFile(mine,"[front]\nsecond = track\npanel = track\n[editor]\ntext = track\n");
  SMIE_Theme with_track;
  errors = with_track.load(mine);
  CHECK((errors.size() == 1) && contains(errors[0],"mine.cfg:5:") && with_track.isTrack(4) && with_track.isTrack(5) && !with_track.isTrack(3));
  CHECK(contains(SMIE_Exporter::getColors(with_track,"MTheme"),"    MTheme.from_track.push_back(4);") && contains(SMIE_Exporter::getColors(with_track,"MTheme"),"push_back(5);  // panel"));
  SMIE_KnobSigns signs;
  uint32_t color = 0xff102030, before = signs.getRevision();
  signs.setTrack("Bass",&color);
  CHECK((signs.getRevision() != before) && (signs.getTrack() == "Bass") && signs.getTrackColor(&color) && (color == 0x102030));
  signs.setTrack("Bass",nullptr);
  CHECK(!signs.getTrackColor(&color));
  SMIE_WriteFile(mine,"[front]\naccent = FF0010\n");

  SMIE_Theme light, groups;
  light.load(AHome + "/themes/light.cfg");
  CHECK(light.getGroupColor("filters") < colors.getGroupColor("filters"));
  std::string other = AHome + "/other_colors.cfg";
  SMIE_WriteFile(other,"[groups]\nmy own = 010203\nin and out = 040506\nmidi = pink\n");
  errors = groups.load(other);
  CHECK((errors.size() == 1) && contains(errors[0],"other_colors.cfg:4:") && (groups.getGroupColor("my own") == 0x010203) && (groups.getGroupColor("in and out") == 0x040506));
  CHECK((colors.getColor("front","accent") == 0xff0010) && (colors.getColor("editor","text") == 0));

  SMIE_Document doc(AHome,AToolkit);
  doc.checkModules();
  CHECK(doc.listThemes() == SMIE_Strings({ "dark", "light", "mine", "track", "warm" }));
  std::string old = doc.getState();
  doc.setFrontTheme("mine");
  CHECK(contains(doc.getState(),"smie-graph 6\n") && contains(doc.getState(),"plugin theme       \"mine\"\n"));
  CHECK(doc.getTheme(doc.graph.info.theme).getColor("front","accent") == 0xff0010);
  uint32_t revision = doc.revision;
  std::error_code ec;
  SMIE_WriteFile(mine,"[front]\naccent = 00ff00\n");
  std::filesystem::last_write_time(mine,std::filesystem::file_time_type::clock::now() + std::chrono::seconds(5),ec);
  doc.checkModules();
  CHECK((doc.revision != revision) && (doc.getTheme("mine").getColor("front","accent") == 0x00ff00));
  doc.setFrontTheme("dark");
  CHECK(doc.getState() == old);
  doc.is_error = false;
  CHECK((doc.getTheme("nothing").getColor("front","back") == 0x21242a) && doc.is_error);
  std::filesystem::remove(mine,ec);
}

//----------

// your own files in other folders, and the ones that come with smie are still there

static void testFolders(const std::string& AHome, const std::string& AToolkit) {
  std::string user = getenv("HOME");
  std::error_code ec;
  std::filesystem::create_directories(user + "/.config/smie",ec);
  std::filesystem::create_directories(user + "/mine/modules",ec);
  SMIE_WriteFile(user + "/.config/smie/settings.cfg","[folders]\nmodules = ~/mine/modules/\ncontainers = ~/mine/containers\ngraphs = ~/mine/graphs\nexport = out\nclap = " + user + "/plugins\nmusic = x\n[libraries]\nfolder = ~/mine\nfolder = ~/mine\nfolder = ~/isnt\n");
  std::filesystem::create_directories(user + "/mine",ec);
  SMIE_Folders folders(AHome);
  CHECK((folders.getAll("graphs").size() == 1) && (folders.get("vst3") == user + "/.vst3"));
  SMIE_Strings errors = folders.readSettings();
  CHECK((errors.size() == 2) && contains(errors[0],"settings.cfg:7:") && contains(errors[0],"music") && contains(errors[1],"settings.cfg:11: there is no folder " + user + "/isnt"));
  CHECK((folders.getLibraries().size() == 1) && (folders.getLibraries()[0] == user + "/mine"));
  CHECK((folders.get("modules") == user + "/mine/modules") && (folders.get("export") == AHome + "/out") && (folders.get("clap") == user + "/plugins"));
  CHECK((folders.findPlace("modules",AHome + "/modules/gain.mod") == 1) && (folders.findPlace("modules",user + "/mine/modules/x.mod") == 0) && (folders.findPlace("modules",user + "/x.mod") == -1));
  CHECK(SMIE_Folders::shorten(user + "/a/b") == "~/a/b");
  std::filesystem::remove(user + "/.config/smie/settings.cfg",ec);

  SMIE_Document doc(AHome,AToolkit);
  size_t before = doc.library.size();
  std::string text;
  CHECK(SMIE_ReadFile(AHome + "/modules/gain.mod",&text));
  SMIE_WriteFile(user + "/mine/modules/gain.mod",text + "\n");
  SMIE_WriteFile(user + "/mine/modules/mine.mod","module mine\nin signal in\nout signal out\nsample:\n  out = in;\n");
  doc.setFolders(folders);
  CHECK(!doc.is_error && (doc.library.size() == before + 1) && doc.library.find("mine"));
  CHECK(doc.library.find("gain")->file == user + "/mine/modules/gain.mod");
  CHECK(contains(doc.library.find("filter")->file,AHome));

  // folders in the folder. a module can be moved while a graph uses it, and links that go in circles are read once

  std::string mine = user + "/mine/modules";
  std::filesystem::create_directories(mine + "/old/drums",ec);
  std::filesystem::create_directories(mine + "/.off",ec);
  std::filesystem::create_directories(user + "/elsewhere",ec);
  SMIE_WriteFile(mine + "/.off/hidden.mod","module hidden\nout signal out\nsample:\n  out = 0.0f;\n");
  SMIE_WriteFile(user + "/elsewhere/linked.mod","module linked\nuses halves\nout signal out\nsample:\n  out = half(1.0f);\n");
  SMIE_WriteFile(mine + "/old/halves.h","static float half(float x) { return x * 0.5f; }\n");
  std::filesystem::create_directory_symlink(user + "/elsewhere",mine + "/linked",ec);
  std::filesystem::create_directory_symlink(mine,mine + "/old/circle",ec);
  doc.newGraph();
  doc.addNode("mine",0,0);
  std::filesystem::rename(mine + "/mine.mod",mine + "/old/drums/mine.mod",ec);
  doc.checkModules();
  CHECK(!doc.is_error && (doc.library.size() == before + 2) && !doc.library.find("hidden"));
  CHECK(doc.library.find("mine") && (doc.library.find("mine")->folder == "old/drums") && (doc.library.find("linked")->folder == "linked"));
  CHECK((doc.graph.nodes.back().module == "mine") && doc.findModule(doc.graph.nodes.back()));
  CHECK(doc.findModuleFile("mine.mod") == mine + "/old/drums/mine.mod");
  CHECK((folders.findPlace("modules",mine + "/old/drums/mine.mod",true) == 0) && (folders.findPlace("modules",AHome + "/modules/a/b.mod",true) == 1) && (folders.findPlace("modules",user + "/x/y.mod",true) == -1));
  doc.addNode("linked",100,0);
  CHECK(!doc.is_error);
  std::string half = mine + "/old/halves.h";
  SMIE_WriteFile(half,"static float half(float x) { return x * 0.25f; }\n");
  doc.moduleSaved(half);
  CHECK(!doc.is_error && contains(doc.message,"1 module uses it"));
  SMIE_WriteFile(mine + "/mine.mod","module mine\nin signal in\nout signal out\nsample:\n  out = -in;\n");     // two with one name: the first is used
  doc.checkModules();
  CHECK(doc.is_error && contains(doc.message,"/old/drums/mine.mod:1:") && contains(doc.message,"already defined in " + mine + "/mine.mod"));
  CHECK(doc.library.find("mine")->folder.empty());
  std::filesystem::remove_all(mine + "/old",ec);
  std::filesystem::remove(mine + "/linked",ec);
  doc.checkModules();
  doc.newGraph();
  CHECK(!doc.is_error && (doc.library.size() == before + 1));

  size_t num_graphs = doc.listGraphs().size();
  doc.graph.info.name = "Folder test";
  doc.save();
  CHECK(std::filesystem::exists(user + "/mine/graphs/folder_test.graph",ec) && !std::filesystem::exists(AHome + "/graphs/folder_test.graph",ec));
  CHECK(doc.listGraphs().size() == num_graphs + 1);
  doc.newGraph();
  doc.open("graphs/folder_test");
  CHECK(!doc.is_error && (doc.graph.info.name == "Folder test"));
  doc.open("examples/pad");
  CHECK(!doc.is_error);

  // exports: a link to another folder stays a link

  std::filesystem::create_directories(user + "/plugins",ec);
  std::filesystem::create_directories(user + "/all",ec);
  SMIE_WriteFile(user + "/all/folder_test.clap","old");
  std::filesystem::create_symlink(user + "/all/folder_test.clap",user + "/plugins/folder_test.clap",ec);
  doc.open("graphs/folder_test");
  doc.startExport();
  while (doc.isExporting()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(doc.message == "exported to ~/plugins/folder_test.clap");
  if (doc.is_error) printf("%s\n",doc.message.c_str());
  CHECK(std::filesystem::is_symlink(user + "/plugins/folder_test.clap",ec) && (std::filesystem::file_size(user + "/all/folder_test.clap",ec) > 1000));
  CHECK(std::filesystem::exists(AHome + "/out/folder_test/build.sh",ec));
  std::filesystem::remove_all(AHome + "/out",ec);
}


//----------

// units: in units/, beside the modules, and in your own folders

static void testUnits(const std::string& AHome) {
  std::string user = getenv("HOME"), home = user + "/units_home", mine = user + "/units_mine";
  std::error_code ec;
  for (const char* name : { "/modules/old", "/units/more", "/configs" }) std::filesystem::create_directories(home + name,ec);
  for (const char* name : { "/modules", "/units" }) std::filesystem::create_directories(mine + name,ec);
  auto unit = [](const std::string& AFile, int ANumber) { SMIE_WriteFile(AFile,"#define NUMBER " + std::to_string(ANumber) + "\n"); };
  auto load = [&](SMIE_Library* ALibrary, const std::string& ASettings) {
    std::filesystem::create_directories(user + "/.config/smie",ec);
    SMIE_WriteFile(user + "/.config/smie/settings.cfg",ASettings);
    SMIE_Folders folders(home);
    folders.readSettings();
    std::filesystem::remove(user + "/.config/smie/settings.cfg",ec);
    return ALibrary->loadPlaces(folders.getAll("modules"),folders.getAll("units"));
  };
  auto number = [](const SMIE_Library& ALibrary, const std::string& AName) { const SMIE_Shared* shared = ALibrary.findShared(AName); return shared ? shared->code[15] - '0' : 0; };

  // the old place is fine too, and an old copy that is left there does no harm

  unit(home + "/modules/a.h",1); unit(home + "/units/a.h",2);
  unit(home + "/modules/old/b.h",1);
  unit(home + "/units/more/c.h",2);
  unit(home + "/modules/d.h",2); unit(home + "/units/d.h",2);
  SMIE_Library library;
  SMIE_Strings errors = load(&library,"");
  CHECK((errors.size() == 1) && contains(errors[0],"modules/a.h") && contains(errors[0],"already in " + home + "/units/a.h, and that one is used"));
  CHECK((number(library,"a") == 2) && (number(library,"b") == 1) && (number(library,"c") == 2) && (library.findShared("d")->file == home + "/units/d.h"));
  std::filesystem::remove(home + "/modules/a.h",ec);

  // your own replace them: beside your modules, and in a folder of their own if you have one

  unit(mine + "/modules/a.h",3); unit(mine + "/units/c.h",4);
  SMIE_Library beside, both, only;
  CHECK(load(&beside,"[folders]\nmodules = ~/units_mine/modules\n").empty() && (number(beside,"a") == 3) && (number(beside,"b") == 1) && (number(beside,"c") == 2));
  CHECK(load(&both,"[folders]\nmodules = ~/units_mine/modules\nunits = ~/units_mine/units\n").empty() && (number(both,"a") == 3) && (number(both,"c") == 4));
  CHECK(load(&only,"[folders]\nunits = ~/units_mine/units\n").empty() && (number(only,"a") == 2) && (number(only,"c") == 4));

  // where they are saved

  SMIE_Folders folders(AHome);
  CHECK((folders.get("units") == AHome + "/units") && (folders.findKind(AHome + "/units/fft.h") == "units") && (folders.findKind(AHome + "/modules/x.h") == "modules"));
  CHECK((folders.findKind(AHome + "/modules/gain.mod") == "modules") && folders.findKind(AHome + "/units/x.mod").empty() && folders.findKind(user + "/x.h").empty());

  // no units/ at all, as in a version before 0.1.1

  std::filesystem::rename(home + "/units",home + "/other",ec);
  SMIE_Library older;
  CHECK(load(&older,"").empty() && (number(older,"d") == 2));
}

//----------

// compiling and loading extensions. in HOME, so it must be a temporary one

static void testLoader(const std::string& AHome) {
  std::string own = std::string(getenv("HOME")) + "/.config/smie/extensions/mine";
  CHECK(contains(SMIE_Loader::find(AHome,"hello"),"/extensions/hello"));
  CHECK(SMIE_Loader::find(AHome,"mine").empty());
  CHECK(SMIE_Loader::find(AHome,"../extensions/hello").empty());
  CHECK(SMIE_Loader::find(AHome,"").empty());
  std::filesystem::create_directories(own);
  CHECK(SMIE_Loader::find(AHome,"mine") == own);

  auto load = [&](SMIE_Loader* ALoader) { return ALoader->load(AHome,"mine",own); };
  { SMIE_Loader loader; CHECK(!load(&loader) && contains(loader.getErrors()[0],"no .c or .cpp")); }

  // c and c++ together

  std::string end = "static void* start(const smie_host* host) { (void)host; return (void*)get_number; }\nSMIE_EXTENSION(TITLE,start,0)\n";
  std::string begin = "#include \"smie_api.h\"\n#include \"mine.h\"\n";
  SMIE_WriteFile(own + "/mine.h","#ifdef __cplusplus\nextern \"C\"\n#endif\nint get_number(void);\n#define TITLE \"one\"\n");
  SMIE_WriteFile(own + "/number.cpp","#include <string>\n#include \"mine.h\"\nint get_number(void) { return (int)std::string(\"12345\").size(); }\n");
  SMIE_WriteFile(own + "/mine.c",begin + end);
  SMIE_Loader first;
  CHECK(load(&first) && (std::string(first.getExtension()->title) == "one"));
  if (!first.getExtension()) { for (const std::string& error : first.getErrors()) printf("%s\n",error.c_str()); return; }
  CHECK(((int(*)(void))first.getExtension()->start(nullptr))() == 5);

  // the same again doesn't compile. a change in the .h file does, and the old one can still be used

  std::string cache = std::string(getenv("HOME")) + "/.cache/smie/extensions";
  auto count = [&]() { int result = 0; for (const auto& file : std::filesystem::directory_iterator(cache)) { (void)file; result++; } return result; };
  auto when = [&]() { return std::filesystem::last_write_time(std::filesystem::directory_iterator(cache)->path()); };
  auto before = when();
  { SMIE_Loader again; CHECK(load(&again) && (count() == 1) && (when() == before)); }
  SMIE_WriteFile(own + "/mine.h","#ifdef __cplusplus\nextern \"C\"\n#endif\nint get_number(void);\n#define TITLE \"two\"\n");
  { SMIE_Loader second; CHECK(load(&second) && (std::string(second.getExtension()->title) == "two") && (count() == 1)); }
  CHECK(((int(*)(void))first.getExtension()->start(nullptr))() == 5);

  // mistakes

  SMIE_WriteFile(own + "/mine.c",begin + "int x = y;\n" + end);
  { SMIE_Loader loader; SMIE_Problem problem; CHECK(!load(&loader) && problem.parse(loader.getErrors()[0]) && (problem.line == 3) && (problem.file == own + "/mine.c")); }
  SMIE_WriteFile(own + "/mine.c",begin + "int not_there(void);\nint x(void) { return not_there(); }\n" + end);
  { SMIE_Loader loader; CHECK(!load(&loader) && contains(loader.getErrors()[0],"not_there")); }
  SMIE_WriteFile(own + "/mine.c","int x;\n");
  { SMIE_Loader loader; CHECK(!load(&loader) && contains(loader.getErrors()[0],"SMIE_EXTENSION")); }
  SMIE_WriteFile(own + "/mine.c",begin + "#undef SMIE_API_VERSION\n#define SMIE_API_VERSION 1000\n" + end);
  { SMIE_Loader loader; CHECK(!load(&loader) && contains(loader.getErrors()[0],"newer version")); }
  SMIE_WriteFile(own + "/mine.c",begin + "int x = FROM_FLAGS;\n" + end);
  { SMIE_Loader loader; CHECK(!load(&loader)); }
  SMIE_WriteFile(own + "/flags","-DFROM_FLAGS=7\n-Wall\n");
  { SMIE_Loader loader; CHECK(load(&loader)); }
  CHECK(count() == 1);                                                                  // nothing is left behind
  std::filesystem::remove_all(own);
}

// a knob on the plugin can have a wire that only moves it, and not one that decides

static void testMovedKnob(const std::string& AHome, const std::string& AToolkit) {
  SMIE_Document doc(AHome,AToolkit);
  doc.newGraph();
  doc.addNode("mod_matrix",0,0);
  doc.addNode("filter",0,0);
  doc.addNode("lfo",0,0);
  doc.toggleKnob("filter1","cutoff");
  doc.connect({"lfo1","out","filter1","cutoff"});
  CHECK(doc.is_error && !doc.graph.findInputWire("filter1","cutoff"));
  doc.connect({"mod_matrix1","out1","filter1","cutoff"});
  CHECK(!doc.is_error && doc.graph.findInputWire("filter1","cutoff") && (doc.findKnob("filter1","cutoff") == 0));
  doc.toggleKnob("filter1","cutoff");
  doc.toggleKnob("filter1","cutoff");                       // and it can be made one again
  CHECK(!doc.is_error && (doc.findKnob("filter1","cutoff") == 0) && doc.graph.check(doc.library).empty());
  doc.addLoosePin(*doc.graph.findInputWire("filter1","cutoff"),0,0);
  CHECK(!doc.is_error && doc.graph.check(doc.library).empty());
  const SMIE_Wire pinned = *doc.graph.findInputWire("filter1","cutoff");
  doc.connect({"lfo1","out",pinned.from_node,"in"});        // then it would decide
  CHECK(doc.is_error && (doc.graph.findInputWire(pinned.from_node,"in")->from_node == "mod_matrix1"));
}

//----------

int main(int argc, char** argv) {
  if (argc != 3) return 1;
  std::string home = argv[1];
  SMIE_Document doc(home,argv[2]);
  CHECK(!doc.is_error);
  std::string start = doc.getState();

  testLoader(home);
  testThemes(home,argv[2]);
  testFolders(home,argv[2]);
  testUnits(home);
  testMovedKnob(home,argv[2]);

  // loose pins on the wires

  const SMIE_Wire wire = doc.graph.wires[0];
  doc.addLoosePin(wire,50,50);
  CHECK(doc.graph.isThru("pin1") && doc.isSelected("pin1") && !doc.is_error && contains(doc.getState(),"node pin1 thru 50 50"));
  doc.addLoosePin({ "pin1", "out", "", "" },90,90);             // one that isn't finished
  CHECK(doc.graph.isThru("pin2") && (doc.graph.findInputWire("pin2","in")->from_node == "pin1") && !doc.is_error);
  doc.undo();
  doc.selectAll();
  doc.paste(doc.copySelected(),100);
  CHECK(doc.graph.isThru("pin2") && !doc.is_error);
  doc.undo();
  doc.select("pin1");
  doc.toggleShown();
  doc.removeSelected();
  CHECK(!doc.graph.hasThrus() && (doc.graph.findInputWire(wire.to_node,wire.to_pin)->from_node == wire.from_node));
  doc.undo();
  CHECK(doc.graph.isThru("pin1"));
  doc.undo();
  CHECK((doc.getState() == start) && !doc.canUndo());

  // a graph that something else has edited

  std::string edited = start + "node extra gain 5 5\n";
  CHECK(doc.changeGraph(edited).empty() && (doc.graph.findNode("extra") >= 0) && !doc.is_error);
  doc.select("extra");
  CHECK(!doc.changeGraph("nonsense").empty() && (doc.graph.findNode("extra") >= 0));
  CHECK(doc.changeGraph(start).empty() && doc.selection.empty());
  doc.undo();
  doc.undo();
  CHECK((doc.getState() == start) && !doc.canUndo());

  // undo and redo

  doc.addNode("filter",10,10);
  doc.addNode("filter",20,20);
  CHECK(doc.getSelected() == "filter2");
  doc.connect({"in","left","filter1","in"});
  std::string three = doc.getState();
  const SMIE_Pin cutoff = doc.library.find("filter")->inputs[1];
  for (int i=0; i<10; i++) doc.setValue("filter1",cutoff,500.0f + i);
  doc.undo();                                     // all ten at once
  CHECK(doc.getState() == three);
  doc.undo();
  doc.undo();
  doc.undo();
  CHECK(doc.getState() == start);
  doc.undo();
  CHECK(doc.message == "nothing to undo");
  for (int i=0; i<4; i++) doc.redo();
  CHECK(contains(doc.getState(),"set filter1.cutoff 509"));

  // knobs

  doc.clearKnobsChanged();
  doc.toggleKnob("filter1","cutoff");
  CHECK(doc.clearKnobsChanged() && !doc.clearKnobsChanged());
  CHECK(fabsf(SMIE_KnobToValue(cutoff,doc.getKnobValue(0)) - 509.0f) < 0.01f);
  std::string before = doc.getState();
  doc.setKnobFromHost(0,doc.getKnobValue(0));     // the same value must not change the file
  CHECK(doc.getState() == before);
  doc.setKnobFromHost(0,1.0f);
  CHECK(contains(doc.getState(),"set filter1.cutoff 18000"));
  doc.addNode("arp",0,0);                        // whole numbers, from all sides
  std::string arp = doc.graph.nodes.back().name;
  before = doc.getState();                        // a number for a signal, and back
  doc.setSignal("filter1","in",0.5f);
  CHECK(contains(doc.getState(),"set filter1.in 0.5\n"));
  doc.setSignal("filter1","in",0.25f);
  doc.undo();
  CHECK(contains(doc.getState(),"set filter1.in 0.5\n"));
  doc.clearSignal("filter1","in");
  CHECK(doc.getState() == before);
  const SMIE_Pin octaves = doc.library.find("arp")->inputs[SMIE_Module::findPin(doc.library.find("arp")->inputs,"octaves")];
  doc.toggleKnob(arp,"octaves");
  doc.setValue(arp,octaves,2.7f);
  CHECK(SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode(arp)],octaves) == 3.0f);
  before = doc.getState();
  doc.setKnobFromHost(1,0.6f);                   // almost there, so it is still 3
  CHECK((doc.getState() == before) && (fabsf(doc.snapKnob(1,0.6f) - doc.getKnobValue(1)) < 1e-6f));
  doc.setKnobFromHost(1,0.9f);
  CHECK(SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode(arp)],octaves) == 4.0f);
  std::string plain = doc.getState();             // the knob decides, and not the module
  doc.setKnobShow(1,"rounded");
  doc.setValue(arp,octaves,2.7f);
  CHECK((SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode(arp)],octaves) == 2.7f) && (SMIE_ShowValue(*doc.getKnobPin(1),2.7f) == "3"));
  doc.setKnobShow(1,"off/on");
  CHECK((SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode(arp)],octaves) == 4.0f) && (SMIE_ShowValue(doc.getShownPin(arp,octaves),4.0f) == "on"));
  CHECK(contains(doc.getState(),"smie-graph 10\n") && contains(doc.getState(),"octaves\" show \"off/on\"\n") && doc.clearKnobsChanged());
  SMIE_Graph again;
  CHECK((again.parse("f",doc.getState()) == "") && (again.toText() == doc.getState()) && (again.knobs[1].show == "off/on"));
  CHECK(contains(again.parse("f","smie-graph 10\nnode a arp 0 0\nknob a.hold \"x\" show thing\n"),"show is whole"));
  doc.setKnobShow(1,"");
  CHECK(doc.getState() == plain);
  doc.setKnobRange(1,"1 to 3");                  // a smaller range than the module has. it was 4
  CHECK((SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode(arp)],octaves) == 3.0f) && (doc.getKnobValue(1) == 1.0f) && (doc.getShownPin(arp,octaves).max_value == 3.0f));
  CHECK(contains(doc.getState(),"smie-graph 17\n") && contains(doc.getState(),"octaves\" range 1 3\n") && doc.clearKnobsChanged());
  CHECK((again.parse("f",doc.getState()) == "") && (again.toText() == doc.getState()));
  doc.setKnobFromHost(1,0.0f);
  CHECK(SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode(arp)],octaves) == 1.0f);
  for (const char* wrong : { "3 to 1", "1", "1 to x", "1 2 3", "-500 to 2" }) { std::string same = doc.getState(); doc.setKnobRange(1,wrong); CHECK(doc.getState() == same); }
  CHECK(contains(again.parse("f","smie-graph 17\nnode a arp 0 0\nknob a.hold \"x\" range 1 0\n"),"range of a knob"));
  CHECK((again.parse("f","smie-graph 18\nnode f multi_filter 0 0\nknob f.kind \"Kind\"\nfront size 200 100\nfront knob f.kind 10 10 110 50 list\n") == "") && contains(again.toText(),"smie-graph 18\n"));     // a list on the front
  doc.setKnobRange(1,"");
  doc.setKnobFromHost(1,0.9f);
  CHECK(doc.getState() == plain);
  doc.select(arp);
  doc.removeSelected();
  doc.addNode("lfo",0,0);
  doc.select("filter1");
  doc.removeSelected();
  CHECK(doc.graph.knobs.empty() && doc.clearKnobsChanged());

  // notes: how many voices, and what a new synth is

  doc.newGraph();
  CHECK(!doc.graph.hasNotes(doc.library));
  doc.new_kind = "instrument";
  doc.newGraph();
  CHECK(!doc.is_error && doc.graph.isSynth(doc.library));
  doc.graph.info.voices = 3;
  doc.changed();
  CHECK(!doc.is_error && contains(doc.getState(),"plugin voices      3"));
  CHECK(contains(doc.getCode(),"voice_count = 3"));
  doc.new_kind = "effect";

  // wires, names, and new graphs

  doc.newGraph();
  doc.addNode("filter",0,0);
  doc.addNode("filter",0,0);
  doc.connect({"in","left","filter1","in"});
  doc.connect({"filter1","low","out","left"});
  doc.moveWire({"in","left","filter1","in"},{"in","left","filter2","in"});
  CHECK(contains(doc.getState(),"in.left filter2.in") && !contains(doc.getState(),"in.left filter1.in"));
  doc.undo();
  CHECK(contains(doc.getState(),"in.left filter1.in"));
  doc.toggleKnob("filter1","cutoff");
  doc.select("filter1");
  doc.renameNode("filter1","tone");
  CHECK(doc.getSelected() == "tone");
  CHECK(contains(doc.getState(),"tone.low out.left") && contains(doc.getState(),"in.left tone.in") && contains(doc.getState(),"tone.cutoff"));
  std::string renamed = doc.getState();
  doc.renameNode("tone","filter2");               // taken
  CHECK(doc.is_error && (doc.getState() == renamed));
  doc.renameNode("tone","not a name");
  CHECK(doc.is_error && (doc.getState() == renamed));
  doc.newGraph();
  CHECK(doc.getState() != renamed);
  doc.undo();
  CHECK(doc.getState() == renamed);

  // several at once

  doc.newGraph();
  CHECK(!doc.isModified());
  doc.addNode("saw",0,0);
  doc.addNode("filter",0,100);
  doc.setValue("saw1",doc.library.find("saw")->inputs[0],55.0f);
  doc.connect({"saw1","out","filter1","in"});
  doc.connect({"filter1","low","out","left"});
  CHECK(doc.isModified());
  doc.select("saw1");
  doc.toggleSelected("filter1");
  std::string copied = doc.copySelected();
  std::string single = doc.getState();
  doc.paste(copied,30);
  CHECK((doc.selection == SMIE_Strings({ "saw2", "filter2" })) && !doc.is_error);
  CHECK(contains(doc.getState(),"wire saw2.out filter2.in") && contains(doc.getState(),"set saw2.freq 55"));
  CHECK(!contains(doc.getState(),"wire filter2.low"));
  doc.undo();
  CHECK((doc.getState() == single) && doc.selection.empty());
  doc.redo();
  doc.selectAll();
  CHECK(doc.selection.size() == 6);
  doc.removeSelected();
  CHECK(doc.graph.nodes.empty() && doc.graph.wires.empty());
  doc.undo();
  doc.paste("rubbish",0);
  CHECK(doc.graph.nodes.size() == 6);

  // what a click changes in the examples is a knob, or it doesn't work on the front

  int num_pictures = 0;
  for (const std::string& name : doc.listGraphs()) {
    if ((name.compare(0,9,"examples/") != 0) || SMIE_Document::isFromManual(name)) continue;
    doc.open(name);
    for (const SMIE_Node& node : SMIE_Graph(doc.graph).nodes) {
      if (!doc.hasMouse(node.name)) continue;
      num_pictures++;
      SMIE_PictureMouse click;
      for (int y=5; y<150; y+=20) for (int x=5; x<150; x+=20) {
        click.press((float)x,(float)y,false,false);
        doc.message = "";
        doc.sendMouse(node.name,&click,150.0f,150.0f,true);
        if (contains(doc.message,"isn't a knob")) { printf("%s: %s\n",name.c_str(),doc.message.c_str()); CHECK(false); y = 150; break; }
        click.release();
        doc.sendMouse(node.name,&click,150.0f,150.0f,true);
      }
    }
  }
  CHECK(num_pictures >= 6);

  // knobs in the graph

  doc.newGraph();
  doc.addNode("knob",0,0);
  CHECK(contains(doc.getState(),"show knob1"));
  doc.toggleShown();
  CHECK(!contains(doc.getState(),"show"));
  doc.selectAll();
  CHECK(!doc.canTogglePicture());
  doc.toggleShown();
  CHECK(contains(doc.getState(),"show in\n") && contains(doc.getState(),"show knob1"));
  doc.addNode("scope",0,0);
  CHECK(doc.canTogglePicture() && contains(doc.getState(),"show scope1\n"));
  doc.togglePicture();
  CHECK(contains(doc.getState(),"show scope1 knobs\n"));
  doc.toggleShown();
  CHECK(!contains(doc.getState(),"show scope1"));
  doc.togglePicture();
  CHECK(contains(doc.getState(),"show scope1 picture\n"));
  std::string shown = doc.getState();
  doc.pushValue("knob1","value",1.0f);
  CHECK((doc.getState() == shown) && (doc.getMeter("knob1","nothing") == 0.0f));

  // skin says which knobs are the main ones, and the others have only all or none

  doc.newGraph();
  doc.addNode("skin",0,0);
  doc.toggleShown();
  CHECK(contains(doc.getState(),"show skin1 main\nshow skin1 picture\n") && contains(doc.getState(),"smie-graph 15"));
  doc.togglePicture();
  CHECK(contains(doc.getState(),"show skin1 main\n") && !contains(doc.getState(),"picture"));
  std::string main_state = doc.getState();
  SMIE_Graph main_graph;
  CHECK((main_graph.parse("x",main_state) == "") && (main_graph.toText() == main_state));
  doc.toggleShown();
  CHECK(!contains(doc.getState(),"show skin1"));
  doc.selectAll();
  doc.toggleShown();
  CHECK(contains(doc.getState(),"show skin1 knobs\n") && contains(doc.getState(),"show in\n"));
  doc.toggleShown();
  CHECK(contains(doc.getState(),"show skin1 main\n") && contains(doc.getState(),"show in\n"));
  doc.toggleShown();
  CHECK(!contains(doc.getState(),"show "));

  // containers

  doc.open("examples/synth");
  std::string synth = doc.getState();
  std::string code = doc.getCode();
  size_t count = doc.graph.nodes.size();
  doc.select("saw1");
  doc.toggleSelected("saw2");
  doc.toggleSelected("both");
  doc.packSelected();
  CHECK(!doc.is_error && (doc.getSelected() == "container1") && (doc.getCode() == code));
  doc.renameNode("container1","tone");
  doc.openContainer(doc.getSelected());
  CHECK((doc.scope == "tone") && doc.selection.empty());
  doc.selectAll();
  CHECK(doc.selection.size() == 3);
  doc.toggleSelected("saw1");
  doc.packSelected();                                   // one more, inside
  doc.openContainer("container1");
  CHECK(doc.getPath() == SMIE_Strings({ "tone", "container1" }));
  doc.addNode("lfo",0,0);
  CHECK(doc.graph.nodes.back().parent == "container1");
  doc.addPin("lfo1","rate",true);
  doc.addPin("lfo1","out",false);
  doc.renamePin("container1","rate","speed");
  doc.toggleKnob("container1","speed");
  CHECK(!doc.is_error && doc.getKnobPin(doc.graph.knobs.size() - 1));
  doc.setValue("container1",*doc.getKnobPin(doc.graph.knobs.size() - 1),3.0f);
  CHECK(contains(doc.getState(),"set container1.speed 3"));
  doc.changeFace("container1","speed");
  CHECK(contains(doc.getState(),"scale log face slider"));
  doc.leaveContainer();
  CHECK((doc.scope == "tone") && (doc.getSelected() == "container1"));
  doc.leaveContainer();
  CHECK((doc.scope == "") && (doc.getSelected() == "tone"));
  doc.saveContainer();
  CHECK(!doc.is_error && (doc.listContainers() == SMIE_Strings({ "tone" })));
  std::string old_state = doc.getState();
  auto fast = [&]() { return doc.graph.nodes[doc.graph.findNode("tone")].fast; };
  for (int times : { 2, 4, 8, 1 }) { doc.changeFast("tone"); CHECK(!doc.is_error && (fast() == times)); }
  CHECK(doc.getState() == old_state);
  doc.changeFast("tone");
  doc.undo();
  CHECK((fast() == 1) && (doc.getState() == old_state));
  auto hasOn = [&]() { return SMIE_Module::findPin(doc.graph.nodes[doc.graph.findNode("tone")].box.inputs,"on") >= 0; };
  doc.changeSwitch("tone");
  CHECK(!doc.is_error && hasOn() && contains(doc.getState(),"switch tone silent"));
  while (doc.graph.nodes[doc.graph.findNode("tone")].can_switch != SMIE_SWITCH_NONE) doc.changeSwitch("tone");
  CHECK(!doc.is_error && !hasOn() && (doc.getState() == old_state));

  // containers that choose. two kinds of sound in the same place, and the second one has no wires yet

  {
    const std::string file_state = doc.getState();
    auto isWired = [&](const char* AFrom, const char* AFromPin, const char* ATo, const char* AToPin) { return doc.hasWire({ AFrom, AFromPin, ATo, AToPin }); };
    auto getChoice = [&]() { return doc.graph.nodes[doc.graph.findNode("choice1")]; };
    auto getList = [&]() { return getChoice().box.inputs[SMIE_Module::findPin(getChoice().box.inputs,"choice")].show; };
    doc.setState("smie-graph 1\nplugin type generator\nnode n notes 0 0\nnode w saw 0 80\nnode p string 90 80\nnode e envelope 200 80\nnode a multiply 0 160\nnode out audio_out 0 240\nwire n.freq w.freq\nwire n.gate e.gate\nwire w.out a.a\nwire e.out a.b\nwire a.out out.left\n");
    const std::string plain = doc.getState();
    doc.select("p");
    doc.toggleSelected("w");
    doc.chooseSelected();
    CHECK(!doc.is_error && (doc.getSelected() == "choice1") && (getChoice().choices == SMIE_Strings({ "w", "p" })) && (getList() == "w/p"));
    CHECK(isWired("choice1","freq","p","freq") && isWired("choice1","gate","p","gate") && isWired("n","gate","choice1","gate") && isWired("p","out","choice1","out") && isWired("w","out","choice1","out") && isWired("choice1","out","a","a"));
    CHECK(contains(doc.getState(),"smie-graph 24") && contains(doc.getState(),"choose choice1 w p\n"));
    doc.openContainer("choice1");
    CHECK(doc.isHeard("w") && !doc.isHeard("p"));
    doc.chooseNode("p");
    CHECK(!doc.isHeard("w") && doc.isHeard("p") && contains(doc.getState(),"set choice1.choice 1\n"));
    doc.moveChoice("p",-1);
    CHECK(doc.isHeard("p") && (getList() == "p/w"));
    doc.addNode("wavetable",0,0);                         // comes in, is connected, and is one more in the list
    CHECK(!doc.is_error && (getList() == "p/w/wavetable") && isWired("choice1","freq","wavetable1","freq") && isWired("wavetable1","out","choice1","out"));
    doc.addNode("lfo",0,0);
    doc.disconnect({ "lfo1", "out", "choice1", "out" });  // it is only for one of them
    doc.connect({ "lfo1", "out", "wavetable1", "move" });
    CHECK(!doc.is_error && (getList() == "p/w/wavetable") && (doc.graph.findChooser("lfo1") < 0));
    SMIE_DropPlace place;
    place.type = SMIE_DROP_MODULE;
    place.node = "w";
    auto arrange = [](const std::string&) {};
    CHECK(doc.drop(SMIE_Document::DROP_MODULE,"fm",place,arrange).error.empty() && (getChoice().choices[1] == "w") && (doc.graph.nodes[doc.graph.findNode("w")].module == "fm"));
    place.type = SMIE_DROP_WIRE;
    place.wire = { "p", "out", "choice1", "out" };
    CHECK(doc.drop(SMIE_Document::DROP_MODULE,"drive",place,arrange).error.empty() && (getList() == "drive/w/wavetable") && doc.isHeard("drive1") && isWired("p","out","drive1","in") && !isWired("p","out","choice1","out"));
    place.type = SMIE_DROP_PIN;
    place.node = "choice1";
    place.pin = "out";
    place.is_input = true;
    CHECK(doc.drop(SMIE_Document::DROP_MODULE,"noise",place,arrange).error.empty() && (getList() == "drive/w/wavetable/noise"));
    doc.select("p");
    doc.toggleSelected("drive1");
    doc.packSelected();
    CHECK(!doc.is_error && (getChoice().choices[0] == doc.getSelected()) && (getChoice().choices.size() == 4));
    doc.unpackSelected();
    CHECK(!doc.is_error && (getList() == "drive/w/wavetable/noise"));
    doc.select("w");
    doc.paste(doc.copySelected(),30);
    CHECK(!doc.is_error && (getChoice().choices.size() == 5));
    doc.removeSelected();
    doc.select("noise1");
    doc.removeSelected();
    CHECK(!doc.is_error && (getList() == "drive/w/wavetable"));
    doc.removePin("choice1","choice");
    CHECK(doc.is_error && (getList() == "drive/w/wavetable"));
    doc.leaveContainer();
    doc.unpackSelected();
    CHECK(doc.is_error && doc.isContainer("choice1"));
    doc.toggleKnob("choice1","choice");
    CHECK(doc.getKnobPin(0) && (SMIE_GetSteps(*doc.getKnobPin(0)) == 2));
    doc.paste(doc.copySelected(),30);
    CHECK(!doc.is_error && (doc.graph.nodes[doc.graph.findNode("choice2")].choices.size() == 3) && (doc.graph.nodes[doc.graph.findNode("choice2")].choices[0] != "drive1"));
    doc.undo();
    doc.changeChoice("choice1");                          // an ordinary container again, with the one that was on
    CHECK(!doc.is_error && !contains(doc.getState(),"choose ") && doc.graph.knobs.empty() && isWired("drive1","out","choice1","out") && !isWired("w","out","choice1","out"));
    doc.changeChoice("choice1");
    CHECK(!doc.is_error && (getList() == "drive/none"));
    while (doc.canUndo() && (doc.getState() != plain)) doc.undo();
    CHECK(doc.getState() == plain);
    doc.select("w");
    doc.toggleSelected("a");
    doc.chooseSelected();                                 // one goes into the other
    CHECK(doc.is_error && (doc.getState() == plain));
    doc.setState(file_state);
    doc.select("tone");
  }

  // containers where the effects can come in any order

  {
    const std::string file_state = doc.getState();
    auto isWired = [&](const char* AFrom, const char* AFromPin, const char* ATo, const char* AToPin) { return doc.hasWire({ AFrom, AFromPin, ATo, AToPin }); };
    auto getBox = [&]() { return doc.graph.nodes[doc.graph.findNode("order1")]; };
    auto getNow = [&]() { std::string text; for (const std::string& name : SMIE_Graph::getOrder(getBox())) text += name + " "; return text; };
    doc.setState("smie-graph 1\nplugin type effect\nnode in audio_in 0 0\nnode d drive 0 80\nnode g gain 0 160\nnode t ladder 0 240\nnode out audio_out 0 320\nwire in.left d.in\nwire d.out g.in\nwire g.out t.in\nwire t.out out.left\n");
    const std::string plain = doc.getState();
    doc.select("g");
    doc.toggleSelected("d");
    doc.toggleSelected("t");
    doc.orderSelected();
    CHECK(!doc.is_error && (doc.getSelected() == "order1") && getBox().is_order && (getNow() == "d g t ") && contains(doc.getState(),"smie-graph 27") && contains(doc.getState(),"order order1 d g t\n"));
    doc.openContainer("order1");
    CHECK((doc.getPlace("d") == 0) && (doc.getPlace("t") == 2) && (doc.getPlace("order1") == -1) && doc.isHeard("d") && doc.isHeard("t"));
    const std::string packed = doc.getState();
    doc.moveInOrder("t",-1);
    CHECK(!doc.is_error && (getNow() == "d t g ") && (doc.getPlace("t") == 1));
    doc.moveInOrder("t",-1);
    doc.moveInOrder("t",-1);                              // it is the first one already
    CHECK(getNow() == "t d g ");
    doc.undo();
    doc.undo();
    CHECK(doc.getState() == packed);
    doc.moveInOrder("g",-1);
    CHECK(getNow() == "g d t ");
    doc.addNode("delay",0,0);                             // comes in, is connected, and is the last one. the others stay where they are
    CHECK(!doc.is_error && (getNow() == "g d t delay1 ") && isWired("order1","left","delay1","in") == isWired("order1","left","d","in"));
    doc.addNode("lfo",0,0);                               // not an effect
    CHECK(!doc.is_error && (getBox().choices.size() == 4) && (doc.getPlace("lfo1") == -1));
    doc.select("d");
    doc.toggleSelected("t");
    doc.packSelected();                                   // two that stay together
    const std::string both = doc.getSelected();
    CHECK(!doc.is_error && (getNow() == "g " + both + " delay1 ") && isWired("d","out","t","in"));
    doc.unpackSelected();                                 // it is one of those that move, so it says so
    CHECK(doc.is_error && (doc.graph.findNode(both) >= 0) && doc.graph.check(doc.library).empty());
    doc.undo();
    CHECK(getNow() == "g d t delay1 ");
    doc.select("d");
    doc.paste(doc.copySelected(),30);
    CHECK(!doc.is_error && (getBox().choices.size() == 5));
    doc.removeSelected();
    CHECK(!doc.is_error && (getNow() == "g d t delay1 "));
    doc.select("g");
    doc.removeSelected();
    CHECK(!doc.is_error && (getNow() == "d t delay1 "));
    doc.removePin("order1","order");
    CHECK(doc.is_error && (getNow() == "d t delay1 "));
    doc.leaveContainer();
    doc.toggleKnob("order1","order");
    CHECK(doc.getKnobPin(0) && (SMIE_GetSteps(*doc.getKnobPin(0)) == 5) && SMIE_IsOrder(*doc.getKnobPin(0)));
    doc.toggleKnob("order1","order");
    doc.addNode("lfo",300,0);
    doc.connect({ doc.graph.nodes.back().name, "out", "order1", "order" });      // then nobody knows where they are
    CHECK(!doc.is_error && (doc.getPlace("d") == -1));
    doc.moveInOrder("d",1);
    CHECK(doc.is_error);
    doc.undo();
    doc.select("order1");
    doc.changeOrder("order1");                            // ordinary wires, as they are now
    CHECK(!doc.is_error && !getBox().is_order && isWired("d","out","t","in") && isWired("t","out","delay1","in") && !isWired("d","out","order1","left_out"));
    doc.orderSelected();                                  // and back
    CHECK(!doc.is_error && getBox().is_order && (getNow() == "d t delay1 "));
    doc.changeChoice("order1");                           // one or the other
    CHECK(doc.is_error && getBox().is_order);
    doc.unpackSelected();
    CHECK(!doc.is_error && !doc.isContainer("order1") && isWired("d","out","t","in") && isWired("t","out","delay1","in"));
    while (doc.canUndo() && (doc.getState() != plain)) doc.undo();
    CHECK(doc.getState() == plain);
    doc.setState(file_state);
    doc.select("tone");
  }

  // containers with several copies. an oscillator is tuned differently in each at once

  {
    const std::string file_state = doc.getState();
    auto isWired = [&](const char* AFrom, const char* AFromPin, const char* ATo, const char* AToPin) { return doc.hasWire({ AFrom, AFromPin, ATo, AToPin }); };
    auto getBox = [&]() { return doc.graph.nodes[doc.graph.findNode("copies1")]; };
    auto getMost = [&]() { return getBox().box.inputs[SMIE_Module::findPin(getBox().box.inputs,"copies")].max_value; };
    doc.setState("smie-graph 1\nplugin type generator\nnode n notes 0 0\nnode w saw 0 80\nnode p triangle 90 80\nnode m mix 0 160\nnode f ladder 0 240\nnode out audio_out 0 320\nwire n.freq w.freq\nwire n.freq p.freq\nwire w.out m.a\nwire p.out m.b\nwire m.out f.in\nwire f.out out.left\n");
    const std::string plain = doc.getState();
    doc.select("w");
    doc.toggleSelected("p");
    doc.toggleSelected("m");
    doc.copySelectedInside();
    CHECK(!doc.is_error && (doc.getSelected() == "copies1") && (getMost() == 4.0f) && contains(doc.getState(),"smie-graph 26") && contains(doc.getState(),"copies copies1 4\n"));
    CHECK(isWired("copies1","freq","copy_tune1","freq") && isWired("copy_tune1","out","w","freq") && isWired("copy_tune1","out","p","freq") && (doc.graph.findNode("copy_tune2") < 0));
    doc.toggleKnob("copies1","copies");
    CHECK(doc.getKnobPin(0) && (SMIE_GetSteps(*doc.getKnobPin(0)) == 3));
    doc.changeCopies("copies1",16);
    CHECK(!doc.is_error && (getMost() == 16.0f));
    const std::string many = doc.getState();
    doc.removePin("copies1","copies");
    CHECK(doc.is_error);
    doc.renamePin("copies1","copies","voices");
    CHECK(doc.is_error);
    doc.unpackSelected();
    CHECK(doc.is_error && (doc.getState() == many));
    doc.changeChoice("copies1");                          // both at once
    CHECK(!doc.is_error && contains(doc.getState(),"copies copies1 16\n") && contains(doc.getState(),"choose copies1 m\n"));
    doc.undo();
    doc.select("copies1");
    doc.copySelectedInside();                             // copies of the copies, but not more than there can be
    CHECK(!doc.is_error && (doc.getSelected() == "copies2"));
    doc.changeCopies("copies2",5);
    CHECK(doc.is_error && contains(doc.getState(),"copies copies2 4\n"));
    doc.undo();
    doc.select("copies1");
    doc.paste(doc.copySelected(),30);
    CHECK(!doc.is_error && (doc.graph.nodes[doc.graph.findNode("copies2")].copies == 16));
    doc.undo();
    doc.changeCopies("copies1",1);
    CHECK(!doc.is_error && doc.graph.knobs.empty() && !contains(doc.getState(),"copies copies1") && (SMIE_Module::findPin(getBox().box.inputs,"copies") < 0));
    while (doc.canUndo() && (doc.getState() != plain)) doc.undo();
    CHECK(doc.getState() == plain);
    doc.select("f");                                      // nothing to tune, so there is a number to use
    doc.copySelectedInside();
    CHECK(!doc.is_error && (doc.graph.findNode("copy1") >= 0) && (doc.graph.nodes[doc.graph.findNode("copy1")].parent == "copies1"));
    doc.undo();
    doc.select("n");                                      // notes can be in there too
    doc.toggleSelected("w");
    doc.copySelectedInside();
    CHECK(!doc.is_error && isWired("n","freq","copy_tune1","freq"));
    doc.undo();
    doc.disconnect({ "n", "freq", "w", "freq" });
    doc.toggleKnob("w","freq");
    doc.select("w");
    doc.copySelectedInside();                             // the knob is for all of them
    CHECK(!doc.is_error && (doc.graph.knobs.size() == 1) && (doc.graph.knobs[0].node == "copy_tune1"));
    doc.setState(file_state);
    doc.select("tone");
  }

  doc.saveContainer();
  CHECK(doc.is_error);
  size_t packed = doc.graph.nodes.size();
  doc.paste(doc.copySelected(),30);
  CHECK((doc.graph.nodes.size() == packed + 6) && (doc.getSelected() == "tone1"));
  doc.openContainer("tone1");
  doc.undo();                                           // the one we are inside is gone
  CHECK(doc.scope.empty() && (doc.graph.nodes.size() == packed));
  doc.newGraph();
  doc.addContainer("tone",10,10);
  CHECK(!doc.is_error && (doc.graph.nodes.size() == 8) && (doc.graph.nodes[doc.graph.findNode("container1")].parent == "tone"));
  doc.select("tone");
  doc.removeSelected();
  CHECK(doc.graph.nodes.size() == 2);
  doc.open("examples/synth");
  CHECK(doc.getState() == synth);
  doc.selectAll();
  doc.packSelected();
  CHECK(!doc.is_error && (doc.graph.nodes.size() == count + 1));
  doc.unpackSelected();
  size_t outside = 0;                                   // the container in it is one thing
  for (const SMIE_Node& node : doc.graph.nodes) outside += node.parent.empty();
  CHECK(!doc.is_error && (outside < count) && (doc.selection.size() == outside));
  CHECK(doc.getState() == synth);

  // state, with something that isn't there

  std::string state = "smie-graph 1\nnode a not_here 0 0\n";
  CHECK(doc.setState(state));
  CHECK(doc.is_error && contains(doc.message,"not_here"));
  CHECK(contains(doc.getState(),"node a not_here 0 0"));
  CHECK(!doc.setState("rubbish"));
  CHECK(contains(doc.getState(),"not_here"));

  // files

  size_t num_examples = doc.listGraphs().size();
  CHECK(num_examples >= 23);
  doc.open("examples/echo");
  CHECK(!doc.is_error && (doc.graph.nodes.size() == 12));
  doc.save();
  CHECK(!doc.is_error && (doc.listGraphs().size() == num_examples + 1));
  doc.open("examples/echo");
  doc.save();
  CHECK(doc.is_error);
  doc.save();
  CHECK(!doc.is_error);

  // examples are in folders, and a name without the folder is found too. your own folders in graphs/ work the same way, but there
  // a graph is saved where it was

  SMIE_Strings names = doc.listGraphs();
  auto isListed = [&names](const char* AName) { return std::find(names.begin(),names.end(),AName) != names.end(); };
  CHECK(isListed("examples/setups/gate") && isListed("examples/recipes/kick") && !SMIE_Document::isFromManual("examples/effects/gate") && SMIE_Document::isFromManual("examples/setups/gate"));
  CHECK((doc.findSetup("gate") == "examples/setups/gate") && (doc.findSetup("nothing") == "") && (doc.findSetup("") == ""));
  CHECK(isListed("examples/effects/echo") && isListed("examples/instruments/pad") && isListed("examples/other/arp") && !isListed("examples/echo"));
  CHECK((doc.findGraph("examples/echo") == doc.findGraph("examples/effects/echo")) && doc.isIncluded(doc.findGraph("examples/echo")));
  std::string mine;
  SMIE_ReadFile(doc.findGraph("examples/echo"),&mine);
  std::filesystem::create_directories(home + "/graphs/live");
  SMIE_WriteFile(home + "/graphs/live/smie_echo.graph",mine);
  names = doc.listGraphs();
  CHECK(isListed("graphs/live/smie_echo"));

  // folders in folders, and one that is turned off. an open graph that is moved is saved where it is now

  std::filesystem::create_directories(home + "/graphs/live/old/drums");
  std::filesystem::create_directories(home + "/graphs/.off");
  SMIE_WriteFile(home + "/graphs/live/old/drums/deep.graph",mine);
  SMIE_WriteFile(home + "/graphs/.off/hidden.graph",mine);
  names = doc.listGraphs();
  CHECK(isListed("graphs/live/old/drums/deep") && !isListed("graphs/.off/hidden"));
  CHECK(doc.findGraph("graphs/deep") == doc.findGraph("graphs/live/old/drums/deep"));
  doc.open("graphs/deep");
  CHECK(!doc.is_error && doc.isOpenFile(home + "/graphs/live/old/drums/deep.graph"));
  std::filesystem::rename(home + "/graphs/live/old/drums/deep.graph",home + "/graphs/live/old/deep.graph");
  doc.setMoved(home + "/graphs/live/old/deep.graph");
  doc.graph.info.description = "moved";
  doc.save();
  std::string moved;
  SMIE_ReadFile(home + "/graphs/live/old/deep.graph",&moved);
  CHECK(!doc.is_error && (moved.find("moved") != std::string::npos) && !std::filesystem::exists(home + "/graphs/live/old/drums/deep.graph"));
  std::filesystem::remove(home + "/graphs/live/old/deep.graph");
  doc.open("graphs/live/smie_echo");
  doc.graph.info.description = "changed here";
  doc.save();
  mine = "";
  SMIE_ReadFile(home + "/graphs/live/smie_echo.graph",&mine);
  CHECK(!doc.is_error && contains(mine,"changed here"));
  std::filesystem::remove_all(home + "/graphs/live");
  doc.open("examples/echo");

  // a module changed in another program, first with a mistake

  std::string file = home + "/modules/mix.mod";
  std::string text;
  SMIE_ReadFile(file,&text);
  doc.checkModules();
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  SMIE_WriteFile(file,text + "      out = oops;\n");
  doc.checkModules();
  CHECK(doc.is_error && (doc.message.compare(0,8,"mix.mod:") == 0));
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  SMIE_WriteFile(file,text);
  doc.checkModules();
  CHECK(!doc.is_error);

  // the same from the editor in smie: all mistakes, with lines, also in modules that aren't used

  int lines = 0;
  for (char c : text) if (c == '\n') lines++;
  SMIE_WriteFile(file,text + "      out = oops;\n      out = help;\n");
  doc.moduleSaved(file);
  CHECK(doc.is_error && (doc.message.compare(0,8,"mix.mod:") == 0));
  SMIE_Problems problems = doc.getProblems(home + "/modules/../modules/mix.mod");
  CHECK((problems.size() == 2) && (problems[1].line == lines + 2) && contains(problems[1].text,"help"));
  CHECK(doc.getProblems(home + "/modules/saw.mod").empty());
  SMIE_WriteFile(file,text);
  doc.moduleSaved(file);
  CHECK(!doc.is_error && contains(doc.message,"playing it") && doc.getProblems(file).empty());
  std::string fresh = home + "/modules/fresh.mod";
  SMIE_WriteFile(fresh,"module fresh\nout signal out\nsample:\n  out = x;\n");
  doc.moduleSaved(fresh);
  CHECK(doc.is_error && (doc.getProblems(fresh).size() == 1) && (doc.getProblems(fresh)[0].line == 4));
  SMIE_WriteFile(fresh,"module fresh\nout signal out\nwrong\nsample:\n  out = 0.0f;\n");
  doc.moduleSaved(fresh);
  CHECK(doc.is_error && (doc.getProblems(fresh).size() == 1) && (doc.getProblems(fresh)[0].line == 3));
  SMIE_WriteFile(fresh,"module fresh\nout signal out\nsample:\n  out = 0.0f;\n");
  doc.moduleSaved(fresh);
  CHECK(!doc.is_error && doc.library.find("fresh") && doc.getProblems(fresh).empty());

  // sound files. one that isn't there doesn't stop the others

  SMIE_Strings sounds = doc.listSounds();
  CHECK(std::find(sounds.begin(),sounds.end(),"bell.wav") != sounds.end());
  std::string without = doc.getState();
  doc.graph.addNode("player","sampler",0,0);
  doc.setFile("player","sound","bell.wav");
  CHECK(!doc.is_error && contains(doc.getState(),"file player sound \"bell.wav\"\n"));
  doc.setFile("player","sound","gone.wav");
  CHECK(doc.is_error && contains(doc.message,"gone.wav"));
  doc.setFile("player","sound","");
  CHECK(!doc.is_error && !contains(doc.getState(),"\nfile "));
  doc.setState(without);

  // functions that several modules use: all of them are tried

  std::string tools = home + "/units/tools.h";
  SMIE_WriteFile(tools,"static float half(float x) { return x * 0.5f; }\n");
  doc.moduleSaved(tools);
  CHECK(!doc.is_error && contains(doc.message,"write 'uses tools'"));
  SMIE_WriteFile(fresh,"module fresh\nuses tools\nout signal out\nsample:\n  out = half(1.0f);\n");
  doc.moduleSaved(fresh);
  CHECK(!doc.is_error);
  SMIE_WriteFile(tools,"// more\nstatic float half(float x) { return y * 0.5f; }\n");
  doc.moduleSaved(tools);
  CHECK(doc.is_error && (doc.message.compare(0,10,"tools.h:2:") == 0) && (doc.getProblems(tools).size() == 1) && (doc.getProblems(tools)[0].line == 2));
  SMIE_WriteFile(tools,"static float half(float x) { return x * 0.25f; }\n");
  doc.moduleSaved(tools);
  CHECK(!doc.is_error && contains(doc.message,"1 module uses it") && doc.getProblems(tools).empty());

  SMIE_Problem problem;
  CHECK(problem.parse("/a b/c.mod:12:5: error: no: x") && (problem.file == "/a b/c.mod") && (problem.line == 12) && (problem.text == "no: x"));
  CHECK(problem.parse("a.cfg:3: what") && (problem.line == 3) && (problem.text == "what"));
  CHECK(!problem.parse("exported to ~/.clap") && !problem.parse("a: b") && !problem.parse(""));

  // new graphs, and a module that is connected at once

  doc.newGraph("empty");
  CHECK(doc.graph.nodes.empty() && !doc.is_error);
  doc.undo();
  CHECK(!doc.graph.nodes.empty());
  doc.newGraph("instrument");
  CHECK(doc.graph.hasNotes(doc.library) && !doc.is_error);
  doc.newGraph("notes");
  CHECK(doc.graph.isNoteEffect(doc.library) && doc.graph.hasMidiIn(doc.library) && !doc.is_error);
  doc.newGraph("effect");
  CHECK(!doc.graph.hasNotes(doc.library) && (doc.graph.wires.size() == 2));
  SMIE_WriteFile(home + "/templates/mine.graph","smie-graph 1\nplugin name Mine\nplugin id a.b\nnode f filter 0 0\n");
  CHECK(doc.listTemplates() == SMIE_Strings({ "mine" }));
  doc.openTemplate("mine");
  CHECK((doc.graph.findNode("f") == 0) && doc.graph.info.id.empty() && (doc.graph.info.name == "Untitled"));
  std::string empty_text = doc.graph.toText();
  doc.addConnected("knob",10,-90,{ "", "out", "f", "cutoff" },{ { "low", 20.0f }, { "high", 18000.0f } });
  CHECK(!doc.is_error && (doc.getSelected() == "knob1") && doc.graph.findInputWire("f","cutoff") && contains(doc.graph.toText(),"set knob1.high 18000"));
  doc.undo();
  CHECK(doc.graph.toText() == empty_text);
  doc.addConnected("knob",10,-90,{ "", "nothing", "f", "cutoff" },{});
  CHECK(doc.is_error && (doc.graph.toText() == empty_text));
  doc.addConnected("multiply",10,90,{ "f", "low", "", "a" },{});
  CHECK(doc.graph.findInputWire("multiply1","a") && doc.param_nodes.empty());
  doc.addConnected("knob",10,-90,{ "", "out", "f", "cutoff" },{});
  doc.addConnected("scale",10,0,{ "knob1", "out", "", "in" },{});
  CHECK(doc.param_nodes.count("scale1") && (doc.param_nodes.size() == 1));
  float comes_in = 0.0f;
  CHECK(!doc.getShown("f","resonance",&comes_in));

  // a module dropped on something

  {
    std::string box_file = home + "/containers/two_saws.graph";
    std::filesystem::create_directories(home + "/containers");
    SMIE_WriteFile(box_file,"smie-graph 2\nnode two_saws container 0 0\npin two_saws in param freq = 110 min 20 max 10000\npin two_saws in signal fm\npin two_saws out signal out\n"
      "node saw1 saw 0 80 two_saws\nnode saw2 saw 140 80 two_saws\nnode both mix 40 160 two_saws\nwire two_saws.freq saw1.freq\nwire two_saws.freq saw2.freq\nwire two_saws.fm saw1.fm\n"
      "wire saw1.out both.a\nwire saw2.out both.b\nwire both.out two_saws.out\n");
    SMIE_Document d(home,argv[2]);
    auto nothing = [](const std::string&) {};
    auto wire = [&](const char* a, const char* b, const char* c, const char* e) {
      const SMIE_Wire* w = d.graph.findInputWire(c,e);
      return w && (w->from_node == a) && (w->from_pin == b);
    };
    auto on = [](const char* node) { SMIE_DropPlace p; p.type = SMIE_DROP_MODULE; p.node = node; return p; };
    auto onWire = [](const char* a, const char* b, const char* c, const char* e) { SMIE_DropPlace p; p.type = SMIE_DROP_WIRE; p.wire = { a, b, c, e }; return p; };
    auto onPin = [](const char* node, const char* pin, bool in) { SMIE_DropPlace p; p.type = SMIE_DROP_PIN; p.node = node; p.pin = pin; p.is_input = in; return p; };
    std::string text = "smie-graph 1\nplugin name Drop\nplugin id a.b\nnode saw1 saw 0 0\nnode lfo1 lfo 100 0\nnode bass filter 0 100\nnode out audio_out 0 200\n"
      "wire saw1.out bass.in\nwire lfo1.out bass.mod\nwire bass.low out.left\nwire bass.low out.right\nset saw1.freq 200\nset bass.cutoff 900\nset bass.resonance 0.3\n"
      "knob saw1.freq \"Freq\"\nknob bass.cutoff \"Cutoff\"\nknob bass.resonance \"Res\"\n";
    CHECK(d.graph.parse("drop",text) == "");
    d.changed();
    std::string before = d.graph.toText();

    // instead of another one

    SMIE_DropResult r = d.tryDrop(SMIE_Document::DROP_MODULE,"pulse",on("saw1"));
    CHECK((r.error == "") && r.lost.empty() && (d.graph.toText() == before) && d.selection.empty());
    d.drop(SMIE_Document::DROP_MODULE,"pulse",on("saw1"),nothing);
    CHECK((d.graph.findNode("saw1") < 0) && wire("pulse1","out","bass","in") && (d.getSelected() == "pulse1") && contains(d.graph.toText(),"set pulse1.freq 200\n"));
    CHECK((d.graph.knobs.size() == 3) && (d.graph.knobs[0].node == "pulse1") && (d.graph.knobs[0].title == "Freq"));
    d.undo();
    CHECK(d.graph.toText() == before);
    r = d.drop(SMIE_Document::DROP_MODULE,"gain",on("bass"),nothing);          // the name was chosen by somebody, so it stays
    int bass = d.graph.findNode("bass");
    CHECK((bass >= 0) && (d.graph.nodes[bass].module == "gain") && wire("saw1","out","bass","in") && wire("bass","out","out","left") && wire("bass","out","out","right"));
    CHECK((r.lost == SMIE_Strings({ "mod", "knob Cutoff", "knob Res" })) && (d.graph.knobs.size() == 1) && contains(d.message,"no place for mod"));
    d.undo();
    d.drop(SMIE_Document::DROP_MODULE,"echoes",on("bass"),nothing);            // two outputs
    CHECK(wire("saw1","out","bass","left") && wire("bass","left_out","out","left") && wire("bass","right_out","out","right"));
    d.undo();
    d.drop(SMIE_Document::DROP_MODULE,"envelope",on("saw1"),nothing);
    CHECK(wire("envelope1","out","bass","in"));
    d.undo();
    d.drop(SMIE_Document::DROP_CONTAINER,"two_saws",on("saw1"),nothing);
    CHECK((d.graph.findNode("saw1") < 0) && d.isContainer(d.getSelected()) && d.graph.findInputWire("bass","in") && (d.graph.findInputWire("bass","in")->from_node == d.getSelected()) && d.graph.check(d.library).empty());
    d.drop(SMIE_Document::DROP_MODULE,"sine",on(d.getSelected().c_str()),nothing);      // and what was inside is gone too
    CHECK((d.graph.nodes.size() == 4) && d.graph.findInputWire("bass","in") && d.graph.check(d.library).empty());
    d.undo();
    d.undo();
    CHECK(d.graph.toText() == before);

    // on a wire

    r = d.drop(SMIE_Document::DROP_MODULE,"drive",onWire("saw1","out","bass","in"),nothing);
    CHECK(r.between && wire("saw1","out","drive1","in") && wire("drive1","out","bass","in"));
    d.undo();
    d.drop(SMIE_Document::DROP_MODULE,"drive",onWire("bass","low","out","left"),nothing);          // both sides, because it is the same sound
    CHECK(wire("bass","low","drive1","in") && wire("drive1","out","out","left") && wire("drive1","out","out","right"));
    d.undo();
    d.drop(SMIE_Document::DROP_MODULE,"echoes",onWire("bass","low","out","right"),nothing);
    CHECK(wire("echoes1","left_out","out","left") && wire("echoes1","right_out","out","right"));
    d.drop(SMIE_Document::DROP_MODULE,"width",onWire("echoes1","right_out","out","right"),nothing);
    CHECK(wire("echoes1","left_out","width1","left") && wire("echoes1","right_out","width1","right") && wire("width1","left_out","out","left") && wire("width1","right_out","out","right"));
    std::string stereo = d.graph.toText();
    d.drop(SMIE_Document::DROP_MODULE,"drive",onWire("width1","right_out","out","right"),nothing);  // only one side
    CHECK(wire("width1","left_out","out","left") && wire("drive1","out","out","right"));
    d.undo();
    CHECK(d.graph.toText() == stereo);
    r = d.drop(SMIE_Document::DROP_MODULE,"noise",onWire("saw1","out","bass","in"),nothing);        // nothing goes into it
    CHECK((r.error != "") && d.is_error && (d.graph.toText() == stereo));
    d.undo();
    d.undo();
    CHECK(d.graph.toText() == before);
    d.addNode("gain",300,300);                                                 // one that is there already
    std::string added = d.graph.toText();
    d.drop(SMIE_Document::DROP_NODE,"gain1",onWire("saw1","out","bass","in"),nothing);
    CHECK(wire("saw1","out","gain1","in") && wire("gain1","out","bass","in") && (d.graph.nodes.size() == 5));
    d.undo();
    CHECK(d.graph.toText() == added);
    d.undo();

    // on a pin

    d.drop(SMIE_Document::DROP_MODULE,"drive",onPin("saw1","out",false),nothing);
    CHECK(wire("saw1","out","drive1","in") && wire("saw1","out","bass","in"));
    d.undo();
    r = d.drop(SMIE_Document::DROP_MODULE,"knob",onPin("bass","cutoff",true),nothing);
    CHECK((r.error != "") && contains(r.error,"knob on the plugin") && (d.graph.toText() == before));
    d.drop(SMIE_Document::DROP_MODULE,"knob",onPin("lfo1","rate",true),nothing);
    CHECK(wire("knob1","out","lfo1","rate") && contains(d.graph.toText(),"set knob1.high "));
    d.undo();
    r = d.drop(SMIE_Document::DROP_MODULE,"drive",onPin("bass","in",true),nothing);        // it has a wire, and keeps it
    CHECK(r.between && wire("saw1","out","drive1","in"));
    d.undo();
    r = d.drop(SMIE_Document::DROP_MODULE,"noise",onPin("bass","in",true),nothing);        // but this one has no input
    CHECK(!r.between && wire("noise1","out","bass","in"));
    d.undo();
    d.removeSelected();
    d.selection = { "bass" };
    d.removeSelected();
    d.drop(SMIE_Document::DROP_MODULE,"echoes",onPin("out","left",true),nothing);
    CHECK(wire("echoes1","left_out","out","left") && wire("echoes1","right_out","out","right"));

    // every module on every kind of place: it can always be used after that, or nothing has changed

    CHECK(d.graph.parse("drop",text) == "");
    d.changed();
    before = d.graph.toText();
    int bad = 0;
    for (const auto& module : d.library.getModules()) {
      for (const SMIE_DropPlace& place : { on("saw1"), on("bass"), on("lfo1"), on("out"), onWire("saw1","out","bass","in"), onWire("bass","low","out","left"), onPin("bass","mod",true), onPin("out","right",true), onPin("saw1","out",false) }) {
        SMIE_Graph after;
        r = d.tryDrop(SMIE_Document::DROP_MODULE,module.first,place,&after);
        if (!r.error.empty()) continue;
        for (const std::string& error : after.check(d.library)) { if (contains(error,"audio_out") || contains(error,"no sound")) continue; bad++; printf("%s: %s\n",module.first.c_str(),error.c_str()); }
      }
    }
    CHECK((bad == 0) && (d.graph.toText() == before));

    // in and out are only what they are called from the start, so the name doesn't stay

    CHECK(d.graph.parse("drop","smie-graph 1\nplugin name Drop\nplugin id a.b\nnode in audio_in 0 0\nnode out audio_out 0 100\nwire in.left out.left\nwire in.right out.right\n") == "");
    d.changed();
    d.drop(SMIE_Document::DROP_MODULE,"saw",on("in"),nothing);
    CHECK((d.graph.findNode("in") < 0) && wire("saw1","out","out","left") && wire("saw1","out","out","right"));

    // small modules. what is below comes closer, and goes back to exactly where it was

    CHECK(d.graph.parse("drop",text + "node side gain 300 40\nnode deep gain 300 500\n") == "");
    d.changed();
    std::string large = d.graph.toText();
    std::map<std::string,float> heights = { { "saw1", 88.0f }, { "lfo1", 60.0f }, { "bass", 88.0f }, { "out", 36.0f }, { "side", 300.0f }, { "deep", 88.0f } };
    d.selectAll();
    d.toggleSmall(heights);
    float out_y = d.graph.nodes[d.graph.findNode("out")].ypos;
    CHECK((out_y < 200.0f) && (out_y >= 100.0f) && contains(d.graph.toText(),"smie-graph 19\n") && contains(d.graph.toText(),"show bass small\n"));
    SMIE_Graph again;
    CHECK((again.parse("again",d.graph.toText()) == "") && (again.toText() == d.graph.toText()));
    d.toggleSmall(heights);
    CHECK(d.graph.toText() == large);
    d.selection = { "saw1", "deep" };                                          // the others are still in the way
    d.toggleSmall(heights);
    d.toggleSmall(heights);
    CHECK(d.graph.toText() == large);
    d.selection = { "bass", "side" };
    d.toggleSmall(heights);
    d.drop(SMIE_Document::DROP_MODULE,"drive",on("side"),nothing);
    CHECK(d.graph.nodes[d.graph.findNode("side")].is_small && (d.graph.nodes[d.graph.findNode("side")].module == "drive"));

    // a wire that is let go on a small module

    CHECK(SMIE_Drop::findPin(d.graph,d.library,"deep",{ "saw1", "out", "", "" }) == "in");
    CHECK(SMIE_Drop::findPin(d.graph,d.library,"bass",{ "saw1", "out", "", "" }) == "in");             // everything is used
    d.disconnect("bass","mod");
    CHECK(SMIE_Drop::findPin(d.graph,d.library,"bass",{ "lfo1", "out", "", "" }) == "mod");            // so the sound isn't lost
    CHECK(SMIE_Drop::findPin(d.graph,d.library,"bass",{ "", "", "deep", "in" }) == "low");
    CHECK(SMIE_Drop::findPin(d.graph,d.library,"out",{ "saw1", "out", "", "" }) != "");
    CHECK(SMIE_Drop::findPin(d.graph,d.library,"saw1",{ "saw1", "out", "", "" }) == "");

    // a module that didn't have a picture before: older graphs show only the knobs

    {
      SMIE_Document& e = d;
      CHECK(e.graph.parse("old","smie-graph 2\nnode a envelope 0 0\nshow a\nnode b drum_grid 0 0\nshow b\n") == "");
      CHECK(!e.showsPicture(e.graph.nodes[0]) && e.showsPicture(e.graph.nodes[1]));
      auto countViews = [&]() { int n = 0; for (const SMIE_FrontItem& item : SMIE_FrontLayout::get(e.graph,e.library).items) if (item.kind == SMIE_FRONT_VIEW) n++; return n; };
      CHECK(countViews() == 1);                                    // and the front, that is made by itself, looks as before
      e.selection = { "a", "b" };
      e.togglePicture();
      CHECK(e.showsPicture(e.graph.nodes[0]) && contains(e.graph.toText(),"show a knobs\nshow a picture\n") && contains(e.graph.toText(),"show b\n"));
      CHECK(countViews() == 2);
      SMIE_Graph again;
      CHECK((again.parse("again",e.graph.toText()) == "") && e.showsPicture(again.nodes[0]) && again.nodes[0].show);
      e.selection = { "a" };
      e.togglePicture();
      CHECK(!e.showsPicture(e.graph.nodes[0]) && contains(e.graph.toText(),"show a knobs\n") && !contains(e.graph.toText(),"show a picture"));
      e.addNode("contour",300,0);
      CHECK(e.showsPicture(e.graph.nodes.back()));
    }

    // every module has an icon, and it can be drawn

    for (const auto& icon : SMIE_GetIconTexts()) { SMIE_Icon parts; CHECK(SMIE_ParseIcon(icon.text,&parts) == ""); }
    for (const auto& module : d.library.getModules()) if (module.first != "fresh" && &module.second.getIcon() == &SMIE_GetUsualIcon("unknown","")) { CHECK(false); printf("no icon: %s\n",module.first.c_str()); }
    SMIE_Module own, other;
    CHECK((own.parse("own.mod","module own\nicon m 3 3 21 21 c 12 12 5\nout signal out\nsample:\n  out = 0;\n") == "") && (own.getIcon().size() == 2));
    CHECK((other.parse("own.mod","module own\nicon saw\nout signal out\nsample:\n  out = 0;\n") == "") && (other.getIcon().size() == 1));
    CHECK(own.parse("own.mod","module own\nicon m 3 3 30 21\nout signal out\nsample:\n  out = 0;\n") != "");
    CHECK(own.parse("own.mod","module own\nicon horse\nout signal out\nsample:\n  out = 0;\n") != "");

    CHECK(d.graph.parse("drop",text) == "");
    d.changed();

    // inside a container, on the pins it has on the outside

    d.addContainer("two_saws",0,300);
    std::string box = d.getSelected();
    d.openContainer(box);
    d.drop(SMIE_Document::DROP_MODULE,"drive",onPin(box.c_str(),"out",true),nothing);
    std::string inner = d.getSelected();
    CHECK(wire(inner.c_str(),"out",box.c_str(),"out") && d.graph.findInputWire(inner,"in") && (d.graph.nodes[d.graph.findNode(inner)].parent == box) && d.graph.check(d.library).empty());
    d.drop(SMIE_Document::DROP_MODULE,"drive",onPin(box.c_str(),"fm",false),nothing);
    CHECK(wire(box.c_str(),"fm",d.getSelected().c_str(),"in") && !d.is_error);
    std::filesystem::remove(box_file);
  }

  // another latency: only saved when it isn't the usual one

  doc.addNode("freeze",0,900);
  std::string usual = doc.graph.toText(), late = doc.getSelected();
  doc.setLatency(late,0.1f);
  CHECK(!doc.is_error && contains(doc.graph.toText(),"latency " + late + " 0.1\n") && (doc.graph.toText().compare(0,14,"smie-graph 13\n") == 0));
  doc.setLatency(late,0.05f);
  CHECK(doc.graph.toText() == usual);
  doc.undo();
  doc.undo();
  doc.undo();

  // a wire that makes a loop

  doc.addNode("gain",0,900);
  std::string loop = doc.getSelected();
  doc.addConnected("gain",0,1000,{ loop, "out", "", "in" },{});
  std::string last = doc.getSelected();
  std::string before_loop = doc.graph.toText();
  SMIE_Wire back = { last, "out", loop, "in" };
  CHECK(doc.needsDelay(back,"delay1") && doc.needsDelay(back,"delay") && !doc.needsDelay(back,"gain") && !doc.needsDelay({ loop, "out", last, "in" },"delay1") && (doc.graph.toText() == before_loop));
  doc.connectThrough(back,"delay1");
  CHECK(!doc.is_error && (doc.getSelected() == "delay11") && (doc.graph.findInputWire(loop,"in")->from_node == "delay11") && (doc.graph.findInputWire("delay11","in")->from_node == last));
  doc.undo();
  CHECK(doc.graph.toText() == before_loop);
  doc.connectThrough({ loop, "out", loop, "in" },"delay");
  CHECK(!doc.is_error && doc.graph.findInputWire("delay1","in"));
  doc.undo();
  doc.undo();
  doc.undo();

  // the order of the pins on a container

  doc.select("f");
  doc.packSelected();
  std::string container = doc.getSelected();
  doc.openContainer(container);
  doc.addPin("f","resonance",true);
  const SMIE_Pins* pins = &doc.graph.nodes[doc.graph.findNode(container)].box.inputs;
  CHECK((pins->size() == 2) && ((*pins)[0].name == "cutoff"));
  doc.movePin(container,"resonance",-1);
  pins = &doc.graph.nodes[doc.graph.findNode(container)].box.inputs;
  CHECK((*pins)[0].name == "resonance");
  doc.movePin(container,"resonance",-1);
  doc.movePin(container,"cutoff",1);
  CHECK(((*pins)[0].name == "resonance") && doc.graph.check(doc.library).empty());

  // the front follows, when things get other names, go into containers, or are removed

  doc.open("examples/pad");
  SMIE_KnobPages pages = SMIE_FrontLayout::getPages(doc.graph,doc.library);
  CHECK((pages.size() == 3) && (pages[0].name == "Saws, Filter, Movement") && (pages[1].name == "Amount, Loudness, Space") && (pages[2].name == "Knobs"));
  auto knobAt = [&](int APage, int AIndex) { int knob = pages[APage].knobs[AIndex]; return (knob >= 0) ? doc.graph.knobs[knob].node + "." + doc.graph.knobs[knob].pin : ""; };
  CHECK((knobAt(0,0) == "big.detune") && (knobAt(0,7) == "sweep.decay") && (knobAt(1,2) == "loudness.attack") && (knobAt(2,0) == "loud.level") && (knobAt(2,1) == ""));
  auto countFront = [&doc](int AKind) {
    int result = 0;
    for (const SMIE_FrontItem& item : SMIE_FrontLayout::get(doc.graph,doc.library).items) if (item.kind == AKind) result++;
    return result;
  };
  CHECK((countFront(SMIE_FRONT_VIEW) == 3) && (countFront(SMIE_FRONT_KNOB) == (int)doc.graph.knobs.size()));
  int front_knobs = countFront(SMIE_FRONT_KNOB);
  doc.renameNode("wave","picture");
  doc.renameNode("room","hall");
  doc.select("hall");
  doc.packSelected();
  CHECK((countFront(SMIE_FRONT_VIEW) == 3) && (countFront(SMIE_FRONT_KNOB) == front_knobs));
  std::string text_with_front = doc.getState();
  doc.removeSelected();
  doc.select("picture");
  doc.removeSelected();
  CHECK((countFront(SMIE_FRONT_VIEW) == 2) && (countFront(SMIE_FRONT_KNOB) == front_knobs - 2));
  doc.undo();
  doc.undo();
  CHECK(doc.getState() == text_with_front);
  doc.select("picture");
  doc.paste(doc.copySelected(),30.0f);
  CHECK(countFront(SMIE_FRONT_VIEW) == 3);        // the copy isn't on top of the first one

  // presets

  doc.open("examples/pad");
  CHECK((doc.graph.presets.size() == 4) && (doc.getPreset() == 0) && doc.isPreset(0));
  std::string first_state = doc.getState();
  doc.stepPreset(-1);
  CHECK((doc.getPreset() == 3) && doc.clearKnobsChanged() && (doc.getState() != first_state));
  doc.undo();
  CHECK((doc.getState() == first_state) && (doc.getPreset() == 0));
  doc.choosePreset(2);
  const SMIE_Pin* the_cutoff = doc.getKnobPin(3);
  CHECK(the_cutoff && (the_cutoff->name == "cutoff"));
  doc.setValue("filter",*the_cutoff,5000.0f);
  CHECK((doc.getPreset() == 2) && !doc.isPreset(2));
  doc.savePreset(doc.graph.presets[2]);
  CHECK((doc.graph.presets.size() == 4) && doc.isPreset(2) && (doc.graph.knobs[3].getPreset(2) == 5000.0f));
  doc.savePreset("Mine");
  CHECK((doc.graph.presets.size() == 5) && (doc.getPreset() == 4));
  doc.renamePreset(4,"Brass");
  CHECK(doc.is_error && (doc.graph.presets[4] == "Mine"));
  doc.renamePreset(4,"Yours");
  CHECK((doc.graph.presets[4] == "Yours") && (doc.getPreset() == 4));
  CHECK(countFront(SMIE_FRONT_PRESETS) == 1);
  SMIE_FrontLayout::clear(&doc.graph);            // the automatic front has them too
  CHECK((countFront(SMIE_FRONT_PRESETS) == 1) && !doc.graph.front_presets.used);
  doc.undo();
  doc.redo();
  doc.savePreset("  ");
  CHECK(doc.is_error && (doc.graph.presets.size() == 5));
  doc.renameNode("filter","sieve");               // the presets follow
  doc.choosePreset(0);
  CHECK(SMIE_Graph::getValue(doc.graph.nodes[doc.graph.findNode("sieve")],*doc.getKnobPin(3)) == 600.0f);
  doc.toggleKnob("room","damping");               // a new knob: the presets have what it is now
  CHECK((doc.graph.knobs.back().pin == "damping") && (doc.graph.knobs.back().getPreset(1) == 0.5f));
  doc.removePreset(1);
  CHECK((doc.graph.presets.size() == 4) && (doc.graph.presets[1] == "Plucked glass") && (doc.graph.knobs[3].getPreset(1) == 5000.0f));
  doc.open("examples/echo");
  CHECK((doc.getPreset() == -1) && doc.graph.presets.empty());
  doc.stepPreset(1);

  // export, to ~/.clap ($HOME is a temporary directory in the tests)

  // libraries: what an exported plugin needs, and one that isn't here

  std::string before_links = doc.getState();
  for (const char* name : { "m", "smie_isnt" }) {
    SMIE_WriteFile(fresh,"module fresh\nlink " + std::string(name) + "\nout signal out\nsample:\n  out = 0.0f;\n");
    doc.moduleSaved(fresh);
    CHECK(doc.is_error == (name[0] == 's'));
    if (doc.is_error) CHECK((doc.message.compare(0,12,"fresh.mod:2:") == 0) && (doc.getProblems(fresh).size() == 1));
    if (doc.graph.findNode("linked") < 0) doc.graph.addNode("linked","fresh",0,0);
    doc.startExport();
    while (doc.isExporting()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(contains(doc.message,(name[0] == 's') ? "the library smie_isnt isn't installed" : ". it only works where this is installed: m"));
    if (doc.is_error != (name[0] == 's')) printf("%s\n",doc.message.c_str());
  }
  SMIE_WriteFile(fresh,"module fresh\nout signal out\nsample:\n  out = 0.0f;\n");
  doc.setState(before_links);

  doc.graph.info.id = "";
  doc.startExport();
  while (doc.isExporting()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  if (doc.is_error) printf("%s\n",doc.message.c_str());
  CHECK(!doc.is_error);
  CHECK(std::filesystem::exists(std::string(getenv("HOME")) + "/.clap/smie_echo.clap"));
  doc.startExport(true);
  while (doc.isExporting()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  CHECK(!doc.is_error);
  bool has_vst3 = false;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(std::string(getenv("HOME")) + "/.vst3/smie_echo.vst3")) {
    if (entry.path().filename() == "smie_echo.so") has_vst3 = true;
  }
  CHECK(has_vst3);

  // clicks in the picture of a module. everything until the button is released is one undo step

  doc.open("examples/groove");
  CHECK(!doc.is_error && doc.hasMouse("line") && !doc.hasMouse("kick") && !doc.hasMouse("line","mouse_wheel"));
  std::string groove = doc.getState();
  SMIE_PictureMouse mouse;
  mouse.press(8.0f,10.0f,false,false);                                 // the first step in the upper row
  CHECK(doc.sendMouse("drums",&mouse,320.0f,168.0f));
  CHECK(doc.graph.nodes[doc.graph.findNode("drums")].getListValue(doc.library.find("drum_grid")->lists[0],112) == 1.0f);
  for (int i=1; i<=5; i++) { mouse.moveTo(8.0f + 20.0f * i,10.0f,false,false); doc.sendMouse("drums",&mouse,320.0f,168.0f); }
  mouse.release();
  doc.sendMouse("drums",&mouse,320.0f,168.0f);
  doc.endEdit();
  CHECK(contains(doc.getState(),"1 1 1 1 1 1") && doc.isModified());
  std::string drawn = doc.getState();
  mouse.press(8.0f,1.0f,false,false);
  doc.sendMouse("line",&mouse,320.0f,150.0f);
  mouse.moveTo(312.0f,129.0f,false,false);                             // a line down over all of them, in one move
  doc.sendMouse("line",&mouse,320.0f,150.0f);
  mouse.release();
  doc.sendMouse("line",&mouse,320.0f,150.0f);
  doc.endEdit();
  CHECK(contains(doc.getState(),"values line note 24 23 21 19 18 16 14 13 11 10 8 6 5 3 1\n"));
  if (!contains(doc.getState(),"values line note 24 23 21 19 18 16 14 13 11 10 8 6 5 3 1\n")) printf("%s\n",doc.getState().c_str());
  doc.undo();
  CHECK(doc.getState() == drawn);
  doc.undo();
  CHECK(doc.getState() == groove);
  doc.redo();
  CHECK(doc.getState() == drawn);
  CHECK(!doc.sendMouse("kick",&mouse,10.0f,10.0f));
  doc.undo();

  // the compressor, the gate and the limiter: what is under the mouse is dragged, and nothing else changes

  auto drag = [&](const std::string& AName, float AFromX, float AFromY, float AToX, float AToY, bool ATwice=false) {
    std::string name = AName + "1";
    doc.newGraph("effect");
    doc.addNode(AName,0,0);
    name = doc.getSelected();
    SMIE_PictureMouse hand;
    const float h = (AName == "limiter") ? 130.0f : 170.0f;
    hand.press(AFromX,AFromY,false,false);
    doc.sendMouse(name,&hand,360.0f,h);
    for (int i=1; i<=4; i++) { hand.moveTo(AFromX + (AToX - AFromX) * i / 4,AFromY + (AToY - AFromY) * i / 4,false,false); doc.sendMouse(name,&hand,360.0f,h); }
    if (ATwice) { hand.clickAgain(); doc.sendMouse(name,&hand,360.0f,h); }
    hand.release();
    doc.sendMouse(name,&hand,360.0f,h);
    doc.endEdit();
    std::string text;
    const SMIE_Node& node = doc.graph.nodes[doc.graph.findNode(name)];
    for (const SMIE_Pin& pin : doc.library.find(AName)->inputs) {
      if ((pin.type != SMIE_PIN_PARAM) || (SMIE_Graph::getValue(node,pin) == pin.value)) continue;
      char part[100];
      snprintf(part,sizeof(part),"%s %.2f ",pin.name.c_str(),SMIE_Graph::getValue(node,pin));
      text += part;
    }
    return text;
  };
  const float line = 170.0f * 26.0f / 66.0f;
  CHECK(drag("compressor",50,line,50,line + 170.0f * 10.0f / 66.0f) == "threshold -30.00 ");
  CHECK(drag("compressor",50,line,50,900) == "threshold -60.00 ");
  CHECK(drag("compressor",50,line,50,line + 20.0f,true) == "");           // a double-click takes it back
  CHECK(drag("compressor",50,140,50,140 - 170.0f * 6.0f / 66.0f) == "gain 6.00 ");
  CHECK(drag("compressor",355,55,355,-900) == "ratio 1.00 ");
  CHECK(drag("compressor",355,55,355,900) == "ratio 20.00 ");
  CHECK(drag("compressor",198 + 162.0f * 37.0f / 66.0f - 12.0f,170.0f * 29.0f / 66.0f + 12.0f,150,200).substr(0,5) == "knee ");
  CHECK(drag("gate",50,170.0f * 46.0f / 86.0f,50,170.0f * 56.0f / 86.0f) == "threshold -50.00 ");
  CHECK(drag("gate",330,163,330,163 - 170.0f * 40.0f / 86.0f) == "closed -40.00 ");
  CHECK(drag("limiter",50,130.0f * 12.3f / 42.0f,50,130.0f * 18.3f / 42.0f) == "limit -6.30 ");
  CHECK(drag("limiter",50,100,50,100 - 130.0f * 3.0f / 42.0f) == "gain 3.00 ");
  const float middle = 360.0f * 1.69897f / 3.0f;                            // 1000 Hz
  CHECK(drag("equalizer",middle,85,middle,85.0f - 170.0f * 6.0f / 48.0f) == "middle 6.00 ");
  CHECK(drag("equalizer",middle,85,middle + 120.0f,85) == "middle_freq 10000.00 ");
  CHECK(drag("equalizer",middle,85,middle,-900) == "middle 18.00 ");
  CHECK(drag("equalizer",middle,85,middle + 40.0f,30,true) == "");
  CHECK(drag("equalizer",6,85,120.0f * 0.69897f + 6.0f,40).substr(0,8) == "low_cut ");      // up does nothing there
  CHECK(drag("echoes",67,50,45.5f,50) == "beats 0.50 ");              // 4 beats across, and it stays on the sixteenths
  CHECK(drag("echoes",67,50,67,50.0f - 77.0f * 0.25f) == "loud 0.75 ");
  CHECK(drag("echoes",135,120,135,900) == "again 1.00 ");
  CHECK(drag("echoes",135,120,135,-900) == "again 0.00 ");
  CHECK(drag("echoes",300,6.0f + 79.0f * 0.26144f,300,300) == "tone 200.00 ");
  CHECK(drag("echoes",67,50,120,70,true) == "");
  CHECK(drag("shaper",50,85,50,85.0f - 170.0f * 6.0f / 44.0f) == "drive 18.00 ");
  CHECK(drag("shaper",350,10,350,900).find("top 0.05") != std::string::npos);
  CHECK(drag("shaper",350,10,320,40,true) == "");
  printf("the knee: %s\n",drag("compressor",198 + 162.0f * 37.0f / 66.0f - 12.0f,170.0f * 29.0f / 66.0f + 12.0f,250,150).c_str());

  // blocks in lanes: 32 steps of 10 pixels after the names, and ten lanes of 20

  doc.newGraph("effect");
  doc.addNode("timeline",0,0);
  const std::string lanes = doc.getSelected();
  auto draw = [&](std::vector<std::array<float,2>> APath, bool ATwice=false) {
    SMIE_PictureMouse hand;
    auto send = [&]() { doc.sendMouse(lanes,&hand,372.0f,218.0f); };
    hand.press(52.0f + APath[0][0] * 10.0f,APath[0][1] * 20.0f,false,false);
    send();
    for (size_t i=1; i<APath.size(); i++) { hand.moveTo(52.0f + APath[i][0] * 10.0f,APath[i][1] * 20.0f,false,false); send(); }
    if (ATwice) { hand.release(); send(); hand.press(52.0f + APath[0][0] * 10.0f,APath[0][1] * 20.0f,false,false); send(); hand.clickAgain(); send(); }
    hand.release();
    send();
    doc.endEdit();
    std::string text;
    const SMIE_Node& node = doc.graph.nodes[doc.graph.findNode(lanes)];
    const std::vector<SMIE_List>& lists = doc.library.find("timeline")->lists;
    for (int i=0; i<640; i++) {
      const float value = node.getListValue(lists[0],i);
      if (value <= 0.0f) continue;
      if (value < 0.06f) { text += "-"; continue; }
      char part[50];
      snprintf(part,sizeof(part)," %d:%d(%.0f)",i / 64,i % 64,(value - 0.1f) / 0.009f);
      text += part;
    }
    for (int i=0; i<10; i++) if (node.getListValue(lists[1],i) > 0.5f) text += " no " + std::to_string(i);
    return text;
  };
  auto drawnAs = [](const std::string& AText, const char* AWanted) { if (AText != AWanted) printf("blocks:%s, and not%s\n",AText.c_str(),AWanted); return AText == AWanted; };
  CHECK(drawnAs(draw({{4.5f,0.5f},{5.5f,0.5f},{7.5f,0.5f}})," 0:4(60)---"));                     // a new one
  CHECK(drawnAs(draw({{12.5f,0.5f},{9.5f,0.5f},{2.0f,0.5f}})," 0:4(60)--- 0:8(60)----"));        // to the left, until the other one
  CHECK(drawnAs(draw({{12.8f,0.5f},{9.5f,0.5f}})," 0:4(60)--- 0:8(60)-"));                       // its right end
  CHECK(drawnAs(draw({{7.8f,0.5f},{20.0f,0.5f}})," 0:4(60)--- 0:8(60)-"));                       // there is no room
  CHECK(drawnAs(draw({{8.5f,0.5f},{12.0f,0.6f},{14.5f,0.9f}})," 0:4(60)--- 0:14(60)-"));         // moved
  CHECK(drawnAs(draw({{14.5f,0.5f},{5.0f,0.5f},{0.5f,0.5f}})," 0:0(60)- 0:4(60)---"));           // over the other one
  CHECK(drawnAs(draw({{0.5f,0.5f},{0.5f,1.0f},{0.5f,1.5f}})," 0:0(40)- 0:4(60)---"));            // 20 pixels down is 20 less
  CHECK(drawnAs(draw({{5.5f,0.5f}},true)," 0:0(40)-"));
  CHECK(drawnAs(draw({{30.5f,9.5f},{50.0f,9.5f}})," 0:0(40)- 9:30(70)-"));
  CHECK(drawnAs(draw({{-3.0f,2.5f}})," 0:0(40)- 9:30(70)- no 2"));
  CHECK(drawnAs(draw({{-3.0f,2.5f}})," 0:0(40)- 9:30(70)-"));
  CHECK(drawnAs(draw({{1.7f,10.4f},{8.5f,10.4f}})," 0:0(40)- 9:30(70)-"));                       // the number 1 to the number 3: a copy
  CHECK(contains(doc.getState(),"values " + lanes + " block3 0.45999998 0.02") && contains(doc.getState(),"set " + lanes + ".pattern 3") && !contains(doc.getState()," block2 "));
  CHECK(drawnAs(draw({{3.5f,2.5f}})," 0:0(40)- 9:30(70)-") && contains(doc.getState(),"values " + lanes + " block3 0.45999998 0.02"));       // drawn in that one
  draw({{1.7f,10.4f}});
  CHECK(!contains(doc.getState(),"set " + lanes + ".pattern 3"));
  for (int i=0; i<3; i++) doc.undo();
  doc.undo();
  doc.undo();
  doc.undo();
  CHECK(!contains(doc.getState()," 0.73"));

  // a module that changes its params. on the front only the knobs can be changed

  std::string plus = home + "/modules/plus.mod";
  SMIE_WriteFile(plus,"module plus\nin param x = 1 min 0 max 5\nin param y = 1 min 0 max 5\nout signal out\nsize 40 40\nsample:\n  out = x + y;\ngfx:\n  gfx_rect(0,0,x,y);\nmouse:\n  if (mouse_begin) { x += 1.0f; y += 10.0f; }\n  x += mouse_wheel;\n");
  doc.newGraph("effect");
  doc.checkModules();
  doc.addNode("plus",0,0);
  std::string node = doc.getSelected();
  doc.toggleKnob(node,"x");
  for (int i=0; i<2; i++) {
    doc.is_error = false;
    mouse.press(1.0f,1.0f,false,false);
    CHECK(doc.sendMouse(node,&mouse,40.0f,40.0f,i == 0));
    doc.endEdit();
    CHECK(contains(doc.message,"isn't a knob") == (i == 0));
    CHECK(contains(doc.getState(),"set " + node + ".x " + std::to_string(2 + i)) && (contains(doc.getState(),"set " + node + ".y 5") == (i == 1)));
    doc.message = "";
  }
  CHECK(doc.hasMouse(node,"mouse_wheel"));
  mouse.turn(1.0f,1.0f,-1.0f,false,false);
  doc.sendMouse(node,&mouse,40.0f,40.0f);
  CHECK(contains(doc.getState(),"set " + node + ".x 2"));
  std::filesystem::remove(plus);
  doc.checkModules();

  // options for the export, from settings.cfg

  SMIE_Folders folders = doc.getFolders();
  SMIE_Config settings;
  settings.parse("settings.cfg","[export]\noptimize = -O1 -march=x86-64\nvendor = Somebody\n");
  CHECK(folders.read(settings).empty());
  doc.setFolders(folders);
  doc.newGraph("instrument");
  CHECK((doc.graph.info.vendor == "Somebody") && !doc.is_error);
  doc.open("examples/echo");
  CHECK(doc.graph.info.vendor == "skei.audio");
  settings.parse("settings.cfg","[export]\noptimize = -O1; echo oh no\nsomething = 1\n");
  CHECK((folders.read(settings).size() == 2) && (folders.getExport("optimize") == "-O1 -march=x86-64"));
  doc.graph.info.id = "com.somebody.echo";
  doc.renameCopy("Other Echo");
  CHECK((doc.graph.info.id == "com.somebody.other_echo") && (doc.graph.info.name == "Other Echo"));
  doc.saveAs("Third Echo");
  CHECK(!doc.is_error && std::filesystem::exists(doc.getSavePath("Third Echo")) && (doc.graph.info.id == "com.somebody.third_echo"));
  doc.saveAs("Other Echo");
  doc.saveAs("Third Echo");                       // it has been asked about already
  CHECK(!doc.is_error && !doc.isModified());
  doc.saveAs("Other Echo");
  doc.startExport();
  while (doc.isExporting()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  std::string script;
  CHECK(!doc.is_error && SMIE_ReadFile(folders.get("export") + "/other_echo/build.sh",&script));
  CHECK(script.find("OPTIMIZE:--O1 -march=x86-64}") != std::string::npos);

  // a graph from another folder goes back there, and the one that was open before it does not

  std::string other = home + "/other", saved;
  std::filesystem::create_directories(other);
  std::string echo = other + "/an old echo.graph";
  doc.open("examples/echo");
  doc.saveAs("Same Name");
  std::string first = doc.getState();
  CHECK(SMIE_WriteFile(echo,first) && doc.openFile(echo));
  CHECK(SMIE_Document::readFileAbout(echo,&saved) == doc.graph.info.description);
  CHECK(saved.empty());
  doc.graph.info.url = "changed";
  doc.changed("",false);
  doc.save();
  CHECK(!doc.is_error && SMIE_ReadFile(echo,&saved) && (saved == doc.getState()) && (saved != first));
  CHECK(SMIE_ReadFile(doc.getSavePath("Same Name"),&saved) && (saved == first));
  CHECK(doc.openFile(echo));
  doc.undo();
  doc.graph.info.url = "changed again";
  doc.changed("",false);
  doc.save();
  CHECK(doc.is_error && (doc.message.find("graphs/same_name.graph") == 0));       // it isn't from the other folder any more
  CHECK(doc.openFile(echo));
  doc.renamePlugin("New Name");
  doc.save();
  CHECK(!doc.is_error && std::filesystem::exists(other + "/new_name.graph"));
  SMIE_WriteFile(other + "/wrong.graph","rubbish\n");
  SMIE_Document::readFileAbout(other + "/wrong.graph",&saved);
  CHECK(!saved.empty() && !doc.openFile(other + "/wrong.graph") && !doc.openFile(other + "/not_there.graph"));

  testPreviews(home,argv[2]);
  testFrontPreviews(home,argv[2]);
  testManual(home);

  printf("document: %i passed, %i failed\n",passed,failed);
  return failed ? 1 : 0;
}
