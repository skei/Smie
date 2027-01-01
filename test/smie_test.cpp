/*
  tests for the graph core. run by run.sh:  smie_test <modules dir> <examples dir> <temp dir>
*/

#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/smie_sound_file.h"
#include "graph/smie_codegen.h"
#include "front/smie_front_areas.h"
#include "graph/smie_front_layout.h"
#include "graph/smie_container.h"
#include "graph/smie_choice.h"
#include "graph/smie_drop.h"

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

static std::string parseModule(const std::string& AText, SMIE_Module* AModule=nullptr) {
  SMIE_Module module;
  std::string error = module.parse("x.mod",AText);
  if (AModule) *AModule = module;
  return error;
}

static std::string generate(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, SMIE_Strings* AErrors=nullptr, bool ALive=false) {
  SMIE_CodeOptions options;
  options.live = ALive;
  SMIE_CodeGenerator generator(AGraph,ALibrary,options);
  SMIE_Strings errors = generator.generate();
  if (AErrors) *AErrors = errors;
  return generator.getSource();
}

//----------------------------------------------------------------------

static void testText() {
  const float values[] = { 0.0f, 1.0f, -1.0f, 0.1f, 0.0000004f, 1e-30f, 3.4e38f, 12345.678f, 16777217.0f, 1.0f/3.0f };
  for (float value : values) {
    float back = -99.0f;
    CHECK(SMIE_ParseFloat(SMIE_FloatToText(value),&back) && (back == value));
    std::string code = SMIE_FloatToCode(value);
    CHECK(code.back() == 'f');
    CHECK(strtof(code.c_str(),nullptr) == value);
  }
  float value = 0.0f;
  CHECK(!SMIE_ParseFloat("nan",&value));
  CHECK(!SMIE_ParseFloat("inf",&value));
  CHECK(!SMIE_ParseFloat("1.5x",&value));
  CHECK(!SMIE_ParseFloat("0,5",&value));
  CHECK(!SMIE_ParseFloat("",&value));
  CHECK(SMIE_IsName("osc1"));
  CHECK(!SMIE_IsName("1osc"));
  CHECK(!SMIE_IsName("float"));
  CHECK(!SMIE_IsName("self"));
  CHECK(!SMIE_IsName("a b"));
  CHECK(!SMIE_IsName("_a"));
  SMIE_Strings words;
  CHECK(SMIE_SplitLine("a \"b # \\\"c\" d # comment",&words));
  CHECK((words.size() == 3) && (words[1] == "b # \"c"));
  CHECK(!SMIE_SplitLine("a \"b",&words));
}

//----------

static void testModule() {
  SMIE_Module module;
  CHECK(parseModule("module a\nin signal in\nin param x = 2 min 1 max 3 unit Hz\nout signal out\nsample:\n  out = in * x;\n",&module) == "");
  CHECK((module.inputs.size() == 2) && (module.inputs[1].unit == "Hz") && (module.inputs[1].max_value == 3.0f));
  CHECK(module.sample.line == 6);
  CHECK(parseModule("module a\r\nout signal out\r\nsample:\r\n  out = 1;\r\n") == "");
  CHECK(contains(parseModule("in signal a\n"),"no 'module"));
  SMIE_Module newer;
  CHECK((newer.parse("x.mod","module a\nbanana\nout signal o\n") == "") && contains(newer.warning,"x.mod:2: unknown word") && (newer.outputs.size() == 1));
  CHECK(parseModule("module a\nin param x smooth 0.01\nout signal y\nsample:\n  y = x;\n") == "");
  CHECK(contains(parseModule("module a\nin signal x smooth 0.01\n"),"x.mod:2: only params"));
  CHECK(contains(parseModule("module a\nin param x smooth -1\n"),"x.mod:2: smooth is"));
  CHECK(contains(parseModule("module a\nin signal b\nin signal b\n"),"x.mod:3: two pins"));
  CHECK(contains(parseModule("module a\nin param b = 5 min 0 max 1\n"),"outside"));
  CHECK(contains(parseModule("module a\nin param b min 1 max 1\n"),"min must"));
  CHECK(contains(parseModule("module a\nin signal b = c\n"),"not a number"));
  CHECK(contains(parseModule("module a\nin param b = 1 min 0 max 2 scale log\n"),"more than 0"));
  SMIE_Module user;
  CHECK((parseModule("module a\nuses one two\nuses three\nout signal o\n",&user) == "") && (user.uses.size() == 3) && (user.uses[2] == "three"));
  CHECK(contains(parseModule("module a\nuses\n"),"x.mod:2: expected: uses"));
  CHECK(contains(parseModule("module a\nuses \"../fft.h\"\n"),"x.mod:2: expected: uses"));
  SMIE_Module late;
  CHECK((parseModule("module a\nlatency 0.05 or 0.1 0.025\n",&late) == "") && (late.latency == 0.05f) && (late.latencies.size() == 3) && (late.latencies[0] == 0.025f));
  for (const char* wrong : { "0.05 or", "0.05 0.1", "0.05 or x", "0.05 or -1", "" }) CHECK(contains(parseModule(std::string("module a\nlatency ") + wrong + "\n"),"expected: latency"));
  CHECK(contains(parseModule("module a\nlatency 0.05 or 0.05\n"),"twice"));
  SMIE_Pin pin;
  pin.min_value = 20.0f;
  pin.max_value = 20000.0f;
  for (int i=0; i<2; i++) {
    pin.is_log = (i == 1);
    CHECK(SMIE_KnobToValue(pin,0.0f) == 20.0f);
    CHECK(SMIE_KnobToValue(pin,1.0f) == 20000.0f);
    CHECK(fabsf(SMIE_KnobToValue(pin,SMIE_ValueToKnob(pin,440.0f)) - 440.0f) < 0.05f);
  }
  CHECK(contains(parseModule("module a\nsample:\nsample:\n"),"twice"));
}

//----------

static SMIE_Pin makePin(const char* AText) {
  SMIE_Module module;
  std::string error = parseModule(std::string("module a\nin param x ") + AText + "\n",&module);
  if (!error.empty()) printf("%s\n",error.c_str());
  return module.inputs.empty() ? SMIE_Pin() : module.inputs[0];
}

// lists of values, and the mouse in the picture

static void testMouse() {
  SMIE_Module module;
  std::string text = "module steps8\nvalues level 4 = 0.5 min 0 max 1\nin param x = 1\nin param y = 1\nout signal out\nsize 80 40\nsample:\n  out = level[1] * x;\ngfx:\n  gfx_rect(0,0,level[0],mouse_x);\nmouse:\n  level[(int)(mouse_x / gfx_w * 4.0f)] = 1.0f;\n  x += mouse_wheel;\n  mouse_keep[0] = 1.0f;\n";
  CHECK(parseModule(text,&module) == "");
  CHECK(module.hasMouse() && (module.lists.size() == 1) && (module.lists[0].count == 4) && (module.lists[0].value == 0.5f) && module.findList("level") && !module.findList("x"));
  for (const char* wrong : { "values", "values a", "values a 0", "values a 1025", "values a 4 = 5 min 0 max 1", "values a 4\nvalues a 4", "values a 4\nin param a", "values mouse_x 4", "values 4 4" }) {
    CHECK(contains(parseModule(std::string("module a\n") + wrong + "\nout signal out\nsample:\n  out = 0;\n"),"x.mod:"));
  }
  CHECK(parseModule("module a\nout signal out\nsample:\n  out = 0;\nmouse:\n  ;\n") != "");              // no picture

  SMIE_Library library;
  CHECK(library.add(module) == "");
  SMIE_Graph graph, again;
  graph.addNode("a","steps8");
  graph.addNode("b","steps8");
  CHECK(!contains(graph.toText(),"values "));
  graph.nodes[1].setListValue(module.lists[0],2,7.0f);
  CHECK((graph.nodes[1].getListValue(module.lists[0],2) == 1.0f) && (graph.nodes[1].getListValue(module.lists[0],1) == 0.5f));
  std::string saved = graph.toText();
  CHECK(contains(saved,"smie-graph 14\n") && contains(saved,"values b level 0.5 0.5 1"));
  CHECK((again.parse("f",saved) == "") && (again.toText() == saved));
  CHECK(contains(again.parse("f","smie-graph 14\nnode a steps8 0 0\nvalues a level 1 x\n"),"f:3:"));
  CHECK(contains(again.parse("f","smie-graph 14\nvalues a level 1\n"),"f:2:"));

  SMIE_Pin pin = module.inputs[0];
  SMIE_Knob knob;
  knob.node = "b";
  knob.pin = "x";
  knob.title = "X";
  graph.knobs.push_back(knob);
  std::string code = generate(graph,library);
  CHECK(contains(code,"float b_level[4];") && contains(code,"mouse->set_param(mouse->user,\"b.x\",0,x)") && contains(code,"mouse->set_param(mouse->user,\"a.x\",-1,x)"));
  CHECK(contains(code,"mouse->set_value(mouse->user,\"b.level\",1,mouse_index,level[mouse_index])") && !contains(code,"mouse_old_y"));
}

//----------

// params that show whole numbers, or names

static void testShow() {
  SMIE_Pin pin = makePin("= 1 min -2 max 8 show whole");
  CHECK((SMIE_GetSteps(pin) == 10) && (SMIE_KnobToValue(pin,0.33f) == 1.0f) && (SMIE_KnobToValue(pin,0.36f) == 2.0f));
  CHECK((SMIE_SnapValue(pin,100.0f) == 8.0f) && (SMIE_SnapValue(pin,-0.4f) == 0.0f));
  CHECK((SMIE_ShowValue(pin,2.7f) == "3") && (SMIE_ShowValue(pin,-0.3f) == "0") && (SMIE_ShowValue(pin,-2.0f) == "-2"));
  pin = makePin("= 40 min 0 max 20000 show whole");
  bool same = true;
  for (int i=0; i<=20000; i++) if (SMIE_KnobToValue(pin,SMIE_ValueToKnob(pin,(float)i)) != (float)i) same = false;
  CHECK(same);
  pin = makePin("= 1 min 1 max 1000 scale log show whole");
  CHECK(SMIE_KnobToValue(pin,0.5f) == 32.0f);
  pin = makePin("min 0 max 10 show rounded");
  CHECK((SMIE_GetSteps(pin) == 0) && (SMIE_KnobToValue(pin,0.27f) > 2.6f) && (SMIE_KnobToValue(pin,0.27f) < 2.8f) && (SMIE_ShowValue(pin,2.7f) == "3"));
  pin = makePin("= 1 min 1 max 3 show up/down/random");
  float value = 0.0f;
  CHECK((SMIE_GetSteps(pin) == 2) && (SMIE_ShowValue(pin,1.0f) == "up") && (SMIE_ShowValue(pin,2.2f) == "down") && (SMIE_ShowValue(pin,9.0f) == "random"));
  CHECK(SMIE_ReadShown(pin,"Ran",&value) && (value == 3.0f) && SMIE_ReadShown(pin,"down",&value) && (value == 2.0f));
  CHECK(!SMIE_ReadShown(pin,"left",&value) && !SMIE_ReadShown(pin,"",&value) && !SMIE_ReadShown(pin,"2",&value));
  CHECK(contains(SMIE_Module::pinToText(pin,true)," show \"up/down/random\""));
  pin = makePin("face switch");                       // on/off without asking for it
  CHECK((SMIE_KnobToValue(pin,0.4f) == 0.0f) && (SMIE_KnobToValue(pin,0.6f) == 1.0f) && (SMIE_ShowValue(pin,1.0f) == "on"));
  CHECK(!contains(SMIE_Module::pinToText(pin,true),"show"));
  pin = makePin("face switch show false/true");
  CHECK(SMIE_ShowValue(pin,0.0f) == "false");
  pin = makePin("max 3");
  CHECK((SMIE_GetSteps(pin) == 0) && SMIE_ShowValue(pin,1.0f).empty() && !SMIE_ReadShown(pin,"on",&value));
  CHECK(contains(parseModule("module a\nin param x show thing\n"),"show is whole"));
  CHECK(contains(parseModule("module a\nin param x show a//b\n"),"show is whole"));
  CHECK(contains(parseModule("module a\nin signal x show whole\n"),"only params"));
  CHECK(contains(parseModule("module a\nin param x = 1 min 0.5 max 3 show whole\n"),"must be whole numbers"));
  CHECK(contains(parseModule("module a\nin param x min 1 max 3 = 1 scale log show a/b\n"),"can't be log"));
}

//----------

static std::string findExample(const std::string& AExamples, const std::string& AName) {
  for (const char* folder : { "/instruments/", "/effects/", "/other/" }) if (std::filesystem::exists(AExamples + folder + AName + ".graph")) return AExamples + folder + AName + ".graph";
  return "";
}

static void testGraph(const SMIE_Library& ALibrary, const std::string& AExamples) {
  SMIE_Graph graph;
  CHECK(graph.addNode("osc","sine") == "");
  CHECK(graph.addNode("osc","sine") != "");
  CHECK(graph.addNode("a","gain") == "");
  CHECK(graph.addNode("b","gain") == "");
  CHECK(graph.connect(ALibrary,{"osc","out","a","in"}) == "");
  CHECK(graph.connect(ALibrary,{"a","out","b","in"}) == "");

  // refused, and nothing changed

  size_t wires = graph.wires.size();
  CHECK(contains(graph.connect(ALibrary,{"b","out","a","in"}),"loop"));
  CHECK(graph.wires.size() == wires);
  CHECK(graph.findInputWire("a","in")->from_node == "osc");
  CHECK(graph.connect(ALibrary,{"osc","out","a","gain"}) == "");      // a signal can go to a param
  graph.wires.pop_back();
  CHECK(contains(graph.connect(ALibrary,{"osc","nope","a","in"}),"no output"));
  CHECK(contains(graph.connect(ALibrary,{"osc","out","zzz","in"}),"nothing is called"));

  // a loop with a delay1 is ok

  graph.addNode("m","mix");
  graph.addNode("z","delay1");
  CHECK(graph.connect(ALibrary,{"m","out","z","in"}) == "");
  CHECK(graph.connect(ALibrary,{"z","out","m","a"}) == "");

  // removing something in the middle doesn't disturb the rest

  graph.knobs.push_back({"a","gain","A"});
  graph.knobs.push_back({"b","gain","B"});
  graph.removeNode("a");
  CHECK((graph.knobs.size() == 1) && (graph.knobs[0].node == "b"));
  CHECK(graph.findNode("b") >= 0);
  CHECK(graph.check(ALibrary).empty());
  CHECK(!graph.findInputWire("b","in"));

  // knobs

  graph.knobs.push_back({"b","in","x"});
  CHECK(!graph.check(ALibrary).empty());
  graph.knobs.pop_back();
  graph.knobs.push_back({"b","gain","again"});
  CHECK(!graph.check(ALibrary).empty());

  // files

  for (const char* name : { "drone", "echo", "synth", "lead", "pad", "space" }) {
    std::string text;
    SMIE_Graph a, b;
    CHECK(SMIE_ReadFile(findExample(AExamples,name),&text));
    CHECK(a.parse("a",text) == "");
    CHECK(a.check(ALibrary).empty());
    CHECK(b.parse("b",a.toText()) == "");
    CHECK(a.toText() == b.toText());
    CHECK(generate(a,ALibrary) == generate(b,ALibrary));
  }
  std::string before = graph.toText();
  CHECK(contains(graph.parse("f","smie-graph 1\nnode a sine 0 0\nnode a sine 0 0\n"),"f:3:"));
  CHECK(graph.toText() == before);
  CHECK(contains(graph.parse("f","hello\n"),"not a smie graph"));
  CHECK(contains(graph.parse("f","smie-graph 28\n"),"newer"));
  {
    SMIE_Graph late;      // with a container that keeps a param after flatten()
    CHECK(late.parse("f","smie-graph 2\nnode in audio_in 0 0\nnode box container 0 0\npin box in signal a\npin box in param x = 1\npin box out signal b\nnode g gain 0 0 box\nnode l limiter 0 0\nnode out audio_out 0 0\n"
      "wire in.left box.a\nwire box.a g.in\nwire box.x g.gain\nwire g.out box.b\nwire box.b l.left\nwire l.left_out out.left\n") == "");
    CHECK(late.check(ALibrary).empty() && (late.getLatency(ALibrary) == 0.002f));
  }
  {
    SMIE_Graph far;       // a damaged file can say anything, and a wire that long takes forever to draw
    CHECK((far.parse("f","smie-graph 5\nnode a saw 1e30 -1e30\nfront size 100 100\nfront box \"x\" 1e30 0 1e30 5\n") == "") && (far.nodes[0].xpos == 100000.0f) && (far.nodes[0].ypos == -100000.0f) && (far.front_texts[0].place.w == 100000.0f));
  }
  CHECK(contains(graph.parse("f",""),"empty"));

  // presets. a knob that isn't in one stays as it is

  std::string presets = "smie-graph 12\nnode a volume 0 0\nnode b volume 0 0\nknob a.level \"A\"\nknob b.level \"B\"\npreset \"one \\\"1\\\"\" a.level -3 b.level 2\npreset \"two\" b.level 1\n";
  CHECK(graph.parse("f",presets) == "");
  CHECK((graph.presets.size() == 2) && (graph.presets[0] == "one \"1\"") && (graph.knobs[0].getPreset(0) == -3.0f) && std::isnan(graph.knobs[0].getPreset(1)) && (graph.knobs[1].getPreset(1) == 1.0f));
  std::string text = graph.toText();
  SMIE_Graph again;
  CHECK(contains(text,"smie-graph 12\n") && contains(text,"preset \"two\" b.level 1\n"));
  CHECK((again.parse("f",text) == "") && (again.toText() == text));
  graph.removeNode("a");
  CHECK(contains(graph.toText(),"\" b.level 2\n") && !contains(graph.toText(),"a.level"));
  graph.removePreset(0);
  CHECK((graph.presets.size() == 1) && (graph.knobs[0].getPreset(0) == 1.0f));
  CHECK(contains(graph.parse("f",presets + "preset \"two\"\n"),"f:8:"));
  CHECK(graph.parse("f",presets + "front size 300 200\nfront presets 10 20 180 22\n") == "");
  CHECK(graph.front_presets.used && (graph.front_presets.w == 180.0f) && contains(graph.toText(),"front presets 10 20 180 22\n"));
  CHECK(contains(graph.parse("f",presets + "front size 300 200\nfront presets 10 20 180\n"),"expected: front presets"));
  CHECK(contains(graph.parse("f",presets + "preset \"three\" c.level 1\n"),"there is no knob"));
  CHECK(contains(graph.parse("f",presets + "preset \"three\" a.level x\n"),"not a number"));
  CHECK(contains(graph.parse("f",presets + "preset \"three\" a.level\n"),"expected"));

  // a missing module: can be opened and saved, but not compiled

  CHECK(graph.parse("f","smie-graph 1\nnode a something_else 1 2\nset a.x 3\n") == "");
  CHECK(contains(graph.toText(),"node a something_else 1 2\nset a.x 3"));
  CHECK(graph.check(ALibrary).size() == 1);
}

//----------

// which modules run once for each note, and what can't be connected

static void testVoices(const SMIE_Library& ALibrary) {
  SMIE_Graph graph;
  graph.addNode("keys","notes");
  graph.addNode("osc","saw");
  graph.addNode("env","envelope");
  graph.addNode("vca","multiply");
  graph.addNode("all","voices");
  graph.addNode("vol","gain");
  graph.addNode("lfo1","lfo");
  CHECK(graph.connect(ALibrary,{"keys","freq","osc","freq"}) == "");
  CHECK(graph.connect(ALibrary,{"keys","gate","env","gate"}) == "");      // a param to a signal
  CHECK(graph.connect(ALibrary,{"osc","out","vca","a"}) == "");
  CHECK(graph.connect(ALibrary,{"env","out","vca","b"}) == "");
  CHECK(graph.connect(ALibrary,{"vca","out","all","left"}) == "");
  CHECK(graph.connect(ALibrary,{"all","left_out","vol","in"}) == "");
  CHECK(graph.connect(ALibrary,{"lfo1","out","osc","fm"}) == "");
  CHECK(graph.findVoiceNodes(ALibrary) == std::vector<bool>({ true, true, true, true, false, false, false }));
  CHECK(graph.hasNotes(ALibrary));

  // back into the voices, from all of them

  graph.addNode("ring","multiply");
  CHECK(graph.connect(ALibrary,{"keys","velocity","ring","a"}) == "");
  size_t count = graph.wires.size();
  CHECK(contains(graph.connect(ALibrary,{"vol","out","ring","b"}),"put a delay1"));
  CHECK(graph.wires.size() == count);
  graph.addNode("z","delay1");
  CHECK(graph.connect(ALibrary,{"vol","out","z","in"}) == "");
  CHECK(graph.connect(ALibrary,{"z","out","ring","b"}) == "");
  SMIE_Strings errors;
  std::string code = generate(graph,ALibrary,&errors);
  CHECK(errors.empty());
  CHECK(contains(code,"patch_note_on"));
  graph.removeNode("keys");
  CHECK(!contains(generate(graph,ALibrary,&errors),"voice_list"));             // nothing is left without notes

  SMIE_Module module;
  CHECK(parseModule("module a\nvoices start\n",&module) == "");
  CHECK(module.voices == SMIE_VOICES_START);
  CHECK(contains(parseModule("module a\nvoices many\n"),"voices start"));
  CHECK(contains(parseModule("module a\nvoices mix\nin signal in\nout signal out\nearly:\n  out = 0;\n"),"early"));
  CHECK(contains(graph.parse("f","smie-graph 1\nplugin voices 100\n"),"1 to 64"));
  CHECK(contains(graph.parse("f","smie-graph 1\nplugin mode many\n"),"legato"));
}

//----------

static size_t countText(const std::string& AText, const std::string& AWhat) {
  size_t count = 0;
  for (size_t i=0; (i = AText.find(AWhat,i)) != std::string::npos; i++) count++;
  return count;
}

// functions that several modules use are written once, and only when somebody uses them

static void testShared(const SMIE_Library& ALibrary) {
  SMIE_Graph graph;
  graph.addNode("a","freeze",0,0);
  graph.addNode("b","denoise",0,0);
  graph.addNode("c","denoise",0,0);
  std::string code = generate(graph,ALibrary);
  CHECK((countText(code,"static inline void fft(") == 1) && !contains(code,"#line"));
  CHECK(code.find("static inline void fft(") < code.find("struct "));
  CHECK(contains(generate(graph,ALibrary,nullptr,true),"fft.h\""));
  SMIE_Graph without;
  without.addNode("a","sine",0,0);
  CHECK(!contains(generate(without,ALibrary),"fft"));
  SMIE_Library library;
  SMIE_Module module;
  CHECK(module.parse("x.mod","module a\nuses tools\nout signal o\nsample:\n  o = half(1.0f);\n") == "");
  library.add(module);
  SMIE_Graph small;
  small.addNode("n","a",0,0);
  SMIE_Strings errors;
  generate(small,library,&errors);
  CHECK((errors.size() == 1) && contains(errors[0],"x.mod:2: there is no unit called tools"));

  // tables: one for all modules of the same type, and all voices

  SMIE_Module slow;
  CHECK(slow.parse("x.mod","module b\nin param freq\nout signal o\ntables:\n  float wave[4];\nprepare:\n  tables.wave[0] = sr;\nstate:\n  float tables_x;\nsample:\n  o = tables.wave[0] + s.tables_x;\n") == "");
  library.add(slow);
  SMIE_Graph waves;
  waves.addNode("one","b",0,0);
  waves.addNode("two","b",0,0);
  code = generate(waves,library);
  CHECK((countText(code,"float wave[4];") == 1) && (countText(code,"self->module_tables.b.wave[0] = sr;") == 1) && (countText(code,"o = self->module_tables.b.wave[0] + self->") == 2));
  CHECK(contains(parseModule("module a\nout signal o\ntables:\n  float x;\n"),"belong together"));

  // libraries, and giving back what they gave

  SMIE_Module links;
  CHECK((parseModule("module a\nlink one -ltwo\nlink :libthree.a\nout signal o\n",&links) == "") && (links.links.size() == 3) && (links.links[1].name == "two") && (links.links[2].line == 3));
  CHECK(SMIE_LinkFlags::getLibraries(links.links) == "-lone -ltwo -l:libthree.a");
  CHECK(SMIE_CodeGenerator::getNeeded(links.links) == "one, two");
  for (const char* bad : { "", " ../x", " -L/tmp", " \"a b\"", " a;b", " $x", " `x`", " -l", " :" }) CHECK(!parseModule("module a\nlink" + std::string(bad) + "\nout signal o\n").empty());
  SMIE_Module packages;
  CHECK(parseModule("module a\npackage gtk+-3.0 cairo\nlink one\nout signal o\n",&packages) == "");
  CHECK((SMIE_LinkFlags::getPackages(packages.links) == "gtk+-3.0 cairo") && (SMIE_LinkFlags::getLibraries(packages.links) == "-lone") && packages.links[0].is_package);
  CHECK(SMIE_LinkFlags::getPackageCommand(links.links,{}).empty() && contains(SMIE_LinkFlags::getPackageCommand(packages.links,{}),"$(pkg-config --cflags --libs gtk+-3.0 cairo) && "));
  CHECK(SMIE_LinkFlags::getFolders({ "/isn't/there" },true).empty());
  for (const char* bad : { "", " -x", " :a", " a;b", " $x", " `x`" }) CHECK(!parseModule("module a\npackage" + std::string(bad) + "\nout signal o\n").empty());
  library.addShared("tools","tools.h","// package: cairo\nstatic float half(float x) { return x * 0.5f; }\n");
  CHECK(contains(generate(small,library,nullptr,true),"what this says: pkg-config --cflags --libs cairo\n"));
  library.addShared("tools","tools.h","// link the two\nstatic float half(float x) { return x * 0.5f; }\n  // link: one more\n");
  code = generate(small,library,nullptr,true);
  CHECK(contains(code,"link the program with: -lone -lmore\n") && !contains(code,"n_close"));
  library.addShared("tools","tools.h","//\n// link: $x\n");
  errors.clear();
  generate(small,library,&errors);
  CHECK((errors.size() == 1) && contains(errors[0],"tools.h:2: '$x' can't be"));
  CHECK(contains(parseModule("module a\nout signal o\nclose:\n  f();\n"),"there is no prepare:"));
  CHECK(contains(parseModule("module a\nout signal o\ntables:\n  float x;\nprepare:\n  tables.x = sr;\nclose:\n  tables.x = 0;\ngfx:\n  gfx_line(tables.x,0,0,0,0);\n"),"gfx: can't use tables."));

  // a unit can have a type of wires of its own

  CHECK(contains(parseModule("module a\nin chord c\nout signal o\nsample:\n  o = 0;\n"),"unknown pin type 'chord'"));
  SMIE_Library own;
  own.addShared("chords","chords.h","// wire: chord chord_list color 80c0ff\ntypedef struct { float freq[4]; int count; } chord_list;\n");
  SMIE_PinType chord = SMIE_PIN_SIGNAL;
  CHECK(own.findShared("chords")->error.empty() && SMIE_FindPinType("chord",&chord) && (chord >= SMIE_PIN_OWN) && (SMIE_GetPinType(chord).color == 0x80c0ff));
  CHECK(SMIE_CanConnect(chord,chord) && !SMIE_CanConnect(chord,SMIE_PIN_SIGNAL) && !SMIE_CanConnect(SMIE_PIN_VALUES,chord));
  int num_types = SMIE_CountPinTypes();
  own.addShared("chords","chords.h","// wire: chord chord_list color ff0000\ntypedef struct { float freq[4]; int count; } chord_list;\n");
  CHECK((SMIE_CountPinTypes() == num_types) && (SMIE_GetPinType(chord).color == 0xff0000));
  for (const char* bad : { "chord", "signal chord_list", "chord other_list", "a b color", "a b color 12", "a b color 12345g", "a b colour 123456", "a-b c" }) {
    own.addShared("other","other.h","\n// wire: " + std::string(bad) + "\n");
    CHECK(contains(own.findShared("other")->error,"other.h:2: ") && (SMIE_CountPinTypes() == num_types));
  }
  SMIE_Module maker, player;
  CHECK(maker.parse("maker.mod","module maker\nin param freq = 100 min 1 max 1000\nout chord out\nstate:\n  chord_list list;\nsample:\n  s.list.count = 1;\n  s.list.freq[0] = freq;\n  out = &s.list;\n").empty());
  CHECK(player.parse("player.mod","module player\nin chord in like major\nout signal out\nsample:\n  out = in ? in->freq[0] : 0.0f;\n").empty() && player.usesFile("chords") && (player.inputs[0].like == "major"));
  own.add(maker);
  own.add(player);
  for (const char* name : { "audio_out" }) own.add(*ALibrary.find(name));
  SMIE_Graph chords;
  CHECK(chords.parse("test","smie-graph 1\nnode m maker 0 0\nnode box container 0 0\npin box in chord i\npin box out signal o\nnode p player 0 0 box\nnode out audio_out 0 0\n"
    "wire m.out box.i\nwire box.i p.in\nwire p.out box.o\nwire box.o out.left\n").empty() && chords.check(own).empty());
  code = generate(chords,own);
  CHECK(contains(code,"} chord_list;") && contains(code,"const chord_list* ") && contains(chords.toText(),"smie-graph 23\n") && contains(chords.toText(),"pin box in chord i\n"));
  CHECK(contains(chords.connect(own,{ "m", "out", "out", "right" }),"chord only goes to chord"));

  // a unit that needs another one, which comes first

  SMIE_Library units;
  SMIE_Module needy;
  CHECK((parseModule("module needy\nuses upper\nout signal o\nsample:\n  o = upper(1.0f);\n",&needy) == "") && (units.add(needy) == ""));
  units.addShared("upper","upper.h","// uses: lower\nstatic float upper(float x) { return lower(x); }\n");
  units.addShared("lower","lower.h","// uses: upper\nstatic float lower(float x) { return x; }\n");     // around in a ring is fine too
  CHECK(units.getUnits(needy) == SMIE_Strings({ "lower", "upper" }));
  SMIE_Graph one;
  one.addNode("a","needy",0,0);
  errors.clear();
  code = generate(one,units,&errors);
  CHECK(errors.empty() && (code.find("static float lower") < code.find("static float upper")));
  units.addShared("upper","upper.h","// uses: nobody\nstatic float upper(float x) { return x; }\n");
  generate(one,units,&errors);
  CHECK((errors.size() == 1) && contains(errors[0],"no unit called nobody"));

  // wires with a spectrum, and what they can't do

  auto tryGraph = [&](const std::string& AText) {
    SMIE_Graph parsed;
    std::string error = parsed.parse("x","smie-graph 7\nnode in audio_in 0 0\nnode out audio_out 0 0\nnode t to_spectrum 0 0\nnode f from_spectrum 0 0\n" + AText);
    if (!error.empty()) return error;
    SMIE_Strings wrong;
    generate(parsed,ALibrary,&wrong);
    return wrong.empty() ? std::string() : wrong[0];
  };
  CHECK(tryGraph("wire in.left t.in\nwire t.out f.in\nwire f.out out.left\n") == "");
  CHECK(contains(tryGraph("wire t.out out.left\n"),"through from_spectrum first"));
  CHECK(contains(tryGraph("wire in.left f.in\n"),"put a to_spectrum in between"));
  CHECK(contains(tryGraph("node n notes 0 0\nnode s1 sine 0 0\nwire n.freq s1.freq\nwire s1.out t.in\nnode v voices 0 0\nwire t.out v.left\n"),"through from_spectrum first"));
  CHECK(contains(tryGraph("node x spectrum_shift 0 0\nwire t.out x.in\nwire x.out f.in\nnode b container 0 0\npin b in spectrum in\nnode y spectrum_shift 0 0 b\nwire b.in y.in\nwire t.out b.in\noversample b 2\n"),"runs faster"));
  CHECK(contains(tryGraph("node x spectrum_morph 0 0\nwire x.out x.a\n"),"loop"));
  CHECK(contains(parseModule("module a\nin spectrum b = 1\n"),"only a type and a name"));
  SMIE_Module changes;
  CHECK((parseModule("module a\nin spectrum b\nout spectrum c\n",&changes) == "") && (changes.uses.size() == 1) && changes.hasSpectrum());

  // the same for pictures

  auto tryPicture = [&](const std::string& AText) {
    SMIE_Graph parsed;
    std::string error = parsed.parse("x","smie-graph 20\nnode in audio_in 0 0\nnode out audio_out 0 0\nnode p picture_plasma 0 0\nnode l picture_at 0 0\nwire l.light out.left\n" + AText);
    if (!error.empty()) return error;
    SMIE_Strings wrong;
    std::string code = generate(parsed,ALibrary,&wrong);
    return wrong.empty() ? code : wrong[0];
  };
  CHECK(contains(tryPicture("wire p.out l.in\n"),"const moving_picture* "));
  CHECK(contains(tryPicture("wire p.out out.right\n"),"a picture only goes to a picture"));
  CHECK(contains(tryPicture("wire in.left l.in\n"),"wants a picture"));
  CHECK(contains(tryPicture("node t to_spectrum 0 0\nwire t.out l.in\n"),"wants a picture"));
  CHECK(contains(parseModule("module a\nin picture b = 1\n"),"a picture has only a type and a name"));
  CHECK((parseModule("module a\nin picture b\nout picture c\n",&changes) == "") && (changes.uses.size() == 1) && (changes.uses[0] == "moving") && !changes.hasSpectrum());
  const std::string inside = "node b container 0 0\npin b in picture in\npin b out picture out\nnode y picture_blur 0 0 b\nwire b.in y.in\nwire y.out b.out\nwire p.out b.in\nwire b.out l.in\n";
  CHECK(contains(tryPicture(inside),"const moving_picture* "));
  CHECK(contains(tryPicture(inside + "switch b pass\n"),"const moving_picture* "));
  CHECK(contains(tryPicture(inside + "oversample b 2\n"),"a picture can't go in or out of a container that runs faster"));
  SMIE_Graph kept;
  CHECK(kept.parse("x","smie-graph 20\nnode p picture_plasma 0 0\n" + inside.substr(0,inside.find("wire b.out"))) == "");
  CHECK(contains(kept.toText(),"smie-graph 20") && contains(kept.toText(),"in picture in"));

  // and for values

  const std::string values = "node b bars 0 0\nnode v values_at 0 0\nwire v.out out.right\n";
  CHECK(contains(tryPicture(values + "wire b.row v.in\n"),"const values_table* "));
  CHECK(contains(tryPicture(values + "wire b.row l.move_x\n"),"values only go to values"));
  CHECK(contains(tryPicture(values + "wire b.out v.in\n"),"this wants values"));
  CHECK(contains(tryPicture(values + "wire p.out v.in\n"),"this wants values, and that is a picture"));
  CHECK((parseModule("module a\nin values b like path\nout values c\n",&changes) == "") && (changes.uses.size() == 1) && (changes.uses[0] == "values") && (changes.inputs[0].like == "path") && changes.outputs[0].like.empty());
  CHECK(contains(parseModule("module a\nin values b = 1\n"),"values has only a name") && contains(parseModule("module a\nin signal b like path\n"),"unknown word 'like'") && (parseModule("module a\nin values b like\n") != ""));
  const std::string box = values + "node c container 0 0\npin c in values in like bars\npin c out values out\nnode y values_glide 0 0 c\nwire c.in y.in\nwire y.out c.out\nwire b.row c.in\nwire c.out v.in\n";
  CHECK(contains(tryPicture(box),"const values_table* ") && contains(tryPicture(box + "switch c pass\n"),"const values_table* "));
  CHECK(contains(tryPicture(box + "oversample c 2\n"),"values can't go in or out of a container that runs faster"));
  CHECK(contains(tryPicture("node n notes 0 0\nnode b bars 0 0\nwire n.velocity b.place\nnode a voices 0 0\nwire b.out a.left\nnode v values_at 0 0\nwire b.row v.in\nwire a.left_out v.move_x\nwire v.out out.right\n"),"runs once for each voice"));
  CHECK((kept.parse("x","smie-graph 22\nnode out audio_out 0 0\n" + box) == "") && contains(kept.toText(),"smie-graph 22") && contains(kept.toText(),"in values in like bars\n"));
  library.addShared("tools","tools.h","static float half(float x) { return x * 0.5f; }");
  errors.clear();
  CHECK(contains(generate(small,library,&errors),"{ return x * 0.5f; }\n") && errors.empty());
}

//----------

// sound files of all kinds, and broken ones

static std::string makeWav(int AKind, int ABits, int AChannels, const std::string& ASamples) {
  auto number = [](uint32_t AValue, int ABytes) { std::string text; for (int i=0; i<ABytes; i++) text += (char)(AValue >> (i * 8)); return text; };
  std::string format = number(AKind,2) + number(AChannels,2) + number(44100,4) + number(44100 * AChannels * ABits / 8,4) + number(AChannels * ABits / 8,2) + number(ABits,2);
  if (AKind == 0xfffe) format += number(22,2) + number(ABits,2) + number(3,4) + number(1,2) + std::string(14,'x');
  return "RIFF" + number(100,4) + "WAVE" + "LIST" + number(3,4) + "abc" + std::string(1,'\0') + "fmt " + number(format.size(),4) + format + "data" + number(ASamples.size(),4) + ASamples;
}

static std::string makeAiff(const std::string& AKind, int ABits, int AChannels, const std::string& ASamples) {
  auto number = [](uint32_t AValue, int ABytes) { std::string text; for (int i=ABytes; i>0; i--) text += (char)((uint64_t)AValue >> ((i - 1) * 8)); return text; };
  std::string format = number(AChannels,2) + number(ASamples.size() / (AChannels * ABits / 8),4) + number(ABits,2) + number(0x400e,2) + number(44100u << 16,4) + number(0,4) + AKind;
  if (!AKind.empty()) format += number(0,2);
  return "FORM" + number(100,4) + (AKind.empty() ? "AIFF" : "AIFC") + "NAME" + number(3,4) + "abc" + number(0,1) + "COMM" + number(format.size(),4) + format + "SSND" + number(ASamples.size() + 8,4) + number(0,8) + ASamples;
}

static std::string fromHex(const std::string& AText) {
  std::string result;
  for (size_t i=0; i+1<AText.size(); i+=2) result += (char)strtol(AText.substr(i,2).c_str(),nullptr,16);
  return result;
}

static void testSoundFiles() {
  auto read = [](const std::string& AData) { SMIE_Sound sound; std::string error = SMIE_SoundFile::parse(AData,&sound); if (!error.empty()) sound.left.clear(); return sound; };
  const std::string zero(1,'\0');
  SMIE_Sound sound = read(makeWav(1,16,2,zero + "\x40" + zero + "\xc0" + zero + "\x20" + zero + "\x80"));
  CHECK((sound.left == std::vector<float>{ 0.5f, 0.25f }) && (sound.right == std::vector<float>{ -0.5f, -1.0f }) && (sound.rate == 44100.0f));
  sound = read(makeWav(1,24,1,zero + zero + "\x40" + zero + zero + "\xc0"));
  CHECK((sound.left == std::vector<float>{ 0.5f, -0.5f }) && sound.right.empty());
  CHECK(read(makeWav(0xfffe,24,1,zero + zero + "\x40")).left == std::vector<float>{ 0.5f });
  CHECK(read(makeWav(1,8,1,"\xc0" + zero)).left == (std::vector<float>{ 0.5f, -1.0f }));
  CHECK(read(makeWav(1,32,1,zero + zero + zero + "\x40")).left == std::vector<float>{ 0.5f });
  float half = 0.5f;
  double third = 0.25;
  CHECK(read(makeWav(3,32,1,std::string((const char*)&half,4))).left == std::vector<float>{ 0.5f });
  CHECK(read(makeWav(3,64,1,std::string((const char*)&third,8))).left == std::vector<float>{ 0.25f });
  half = NAN;
  CHECK(read(makeWav(3,32,1,std::string((const char*)&half,4))).left == std::vector<float>{ 0.0f });
  std::string good = makeWav(1,16,1,"abcdefgh");
  for (size_t i=0; i<good.size(); i++) read(good.substr(0,i));              // nothing is read outside of it
  for (size_t i=0; i<good.size(); i++) { std::string bad = good; bad[i] = (char)0xff; read(bad); }
  CHECK(read("").left.empty() && read(makeWav(1,12,1,"abcd")).left.empty() && read(makeWav(1,16,0,"abcd")).left.empty() && read(makeWav(1,16,1,"")).left.empty());

  // .aiff, with the largest byte first. sowt has the smallest first

  sound = read(makeAiff("",16,2,"\x40" + zero + "\xc0" + zero + "\x20" + zero + "\x80" + zero));
  CHECK((sound.left == std::vector<float>{ 0.5f, 0.25f }) && (sound.right == std::vector<float>{ -0.5f, -1.0f }) && (sound.rate == 44100.0f));
  CHECK(read(makeAiff("",24,1,"\x40" + zero + zero + "\xc0" + zero + zero)).left == (std::vector<float>{ 0.5f, -0.5f }));
  CHECK(read(makeAiff("",8,1,"\x40\xc0")).left == (std::vector<float>{ 0.5f, -0.5f }));
  CHECK(read(makeAiff("sowt",16,1,zero + "\x40" + zero + "\xc0")).left == (std::vector<float>{ 0.5f, -0.5f }));
  CHECK(read(makeAiff("fl32",32,1,std::string("\x3f\x00\x00\x00",4))).left == std::vector<float>{ 0.5f });
  CHECK(read(makeAiff("ima4",16,1,"abcd")).left.empty() && read(makeAiff("",16,1,"")).left.empty());

  // .flac, with two blocks, and the middle and the difference instead of left and right

  std::string flac = fromHex(
    "664c6143800000220100010000008a0002580ac442f00000012c8a7a6e7d7d139712c46efcbc0263aebefff889a8000b46e4a8e661e81be9d2e6bbf3c9f3ff4ff6c80cd6ceb297ff9f5b74"
    "67c2917af6ef9e15971a1b1e00039d440625e5c625c5858605a525a520012e7c6b10a247b77f88001439509b6e4cd973e7c59b1e2c78f061c587121438d00000f6e2abf554004e918fda0f"
    "743fff537ea0a1a4a5a1a6a4a4a6800386e9d36052b57b97644525e6868211309c60330031ab3e178a00016f3212a242372d98aa48852ede5cfd5252d7595bde48a5b000d1ad6dd5e5b5dd"
    "cdbdf400ed1eef5d7569c39142d6ae5e91800196bc6e5ab66cd9b2f6cd58335ed57b062a592f5ead50f9a3362c183464c59376ac9bb46ce1c3968eddb776e40004145cb271dddbdd254d55"
    "a5bdec92004aeab6fafaeaf2437b218007e8b87cf946fc187df83ef1df741e6bc4bc6e7ff6400088c92afe53d4d554d3d6d3d7dadf6f5f9fa79f8fbfc797fc00090f2f244251991ccf120c"
    "8325c9d2bcb42e8195f97f3f88121481392444100001d77945150f2f6f9fae8544a657b1d3fafad174b53758d6761d8f6cdd306d91747d1d725c00b0ddc1b7ab8398a2b8d0eefa482d1691"
    "dcfc2008b2440496f982c75d3097ac25dad5888b85bad96cb859ae162ab03b34fb5e0f2a076a30b820b1026f3ed9c244cd10345cf1ecaab32e2eaf308000b54da6d7edf71bd4992be1430f"
    "66e787b7e7eff7bcbe7f6f7bd5ebf2fc6e000ac819aa4b0e6e6fc492b190d67d104471710a92b8b9318d436ce63dcf7000d3e6b1170a856a5cf2d1d3f478397da8f42ac58edf7890250953"
    "0a6ada043b4bb9dbec753b1d7e7f6b9fcce97471ab06da392aa753aed84d46cb7c062e2d1c8d4700e090fff869a8012b9146f6c9f883fa3afbf2e62110e2dfde242e680fa5c9c5ddfdec94"
    "4d27144ac6130198d86e0364b61a1dde00a7541350b2b3b435b6b97879bcbc7e3e28546a35180bde059e02a9014139af976f537c560bce116040d7d8f1b230f4727234b4f6600074574770"
    "bc18a1793284d104ff2488722508c23c942409925492278a126c9e005a64");
  sound = read(flac);
  CHECK((sound.left.size() == 300) && (sound.right.size() == 300) && (sound.rate == 44100.0f));
  bool is_same = true;
  auto triangle = [](int i, int ALength, int AHeight) { i %= ALength; return ((i < ALength / 2) ? i : ALength - i) * 4 * AHeight / ALength - AHeight; };
  for (int i=0; i<(int)sound.left.size(); i++) {
    if (sound.left[i] != (float)(triangle(i,80,8000) + i % 5) / 32768.0f) is_same = false;
    if (sound.right[i] != (float)(triangle(i,50,6000) + (i * i) % 7) / 32768.0f) is_same = false;
  }
  CHECK(is_same);
  std::string wrong = flac;
  wrong[wrong.size() - 20] ^= 1;
  SMIE_Sound nothing;
  CHECK(contains(SMIE_SoundFile::parse(wrong,&nothing),"broken") && contains(SMIE_SoundFile::parse("something else",&nothing),"not a .wav, .flac or .aiff"));
  for (const std::string& file : { flac, makeAiff("",16,1,"abcdefgh"), makeAiff("fl32",32,1,"abcdefgh") }) {
    for (size_t i=0; i<file.size(); i++) read(file.substr(0,i));
    for (size_t i=0; i<file.size(); i++) { std::string bad = file; bad[i] = (char)0xff; read(bad); }
  }

  // in the graph, and in the code

  SMIE_Graph graph;
  CHECK(graph.parse("x","smie-graph 8\nnode a sampler 0 0\nfile a sound \"my \\\"best\\\" kick.wav\"\nnode b sampler 0 0\n") == "");
  CHECK((graph.nodes[0].getFile("sound") == "my \"best\" kick.wav") && contains(graph.toText(),"smie-graph 8\n") && contains(graph.toText(),"file a sound \"my \\\"best\\\" kick.wav\"\n"));
  CHECK(contains(graph.parse("x","smie-graph 8\nfile a sound \"b\"\n"),"expected: file"));
}

//----------

static void testCode(const SMIE_Library& ALibrary) {

  // only the name itself is replaced

  std::string to = "self->x";
  std::string result;
  SMIE_CodeGenerator::scanCode("s.a = is.b + p.s + p->s; // s.a\n f(\"s.\"); s.c /* s.d */ + 1.0f*s.e",
    "s",&to,&result);
  CHECK(result == "self->x.a = is.b + p.s + p->s; // s.a\n f(\"s.\"); self->x.c /* s.d */ + 1.0f*self->x.e");

  // names that would collide are found

  SMIE_Graph graph;
  SMIE_Strings errors;
  SMIE_Library library = ALibrary;
  SMIE_Module module;
  CHECK(parseModule("module t\nin signal b_out\nout signal out\nsample:\n  out = b_out;\n",&module) == "");
  CHECK(library.add(module) == "");
  graph.addNode("a","t");
  graph.addNode("b","sine");
  generate(graph,library,&errors);
  CHECK(!errors.empty());

  // values keep their precision

  graph = SMIE_Graph();
  graph.addNode("m","multiply");
  graph.setValue(0,"b",0.0000004f);
  CHECK(contains(generate(graph,library),"4e-07f"));

  // an empty graph is ok

  graph = SMIE_Graph();
  generate(graph,library,&errors);
  CHECK(errors.empty());
}

//----------

// the same code, but with #line (for live use), and one with a mistake in a module

static void writeLive(const SMIE_Library& ALibrary, const std::string& AExamples, const std::string& ATemp) {
  std::string text;
  SMIE_Graph graph;
  SMIE_ReadFile(AExamples + "/instruments/synth.graph",&text);
  graph.parse("synth.graph",text);
  CHECK(SMIE_WriteFile(ATemp + "/synth_live.c",generate(graph,ALibrary,nullptr,true)));
  SMIE_ReadFile(AExamples + "/instruments/lead.graph",&text);
  graph.parse("lead.graph",text);
  CHECK(SMIE_WriteFile(ATemp + "/lead_live.c",generate(graph,ALibrary,nullptr,true)));
  SMIE_ReadFile(AExamples + "/../containers/two_saws.graph",&text);
  graph.parse("two_saws.graph",text);
  CHECK(SMIE_WriteFile(ATemp + "/container_live.c",generate(graph,ALibrary,nullptr,true)));
  SMIE_ReadFile(AExamples + "/../containers/clean_drive.graph",&text);
  graph.parse("clean_drive.graph",text);
  CHECK(SMIE_WriteFile(ATemp + "/fast_live.c",generate(graph,ALibrary,nullptr,true)));
  CHECK(graph.parse("switch",text + "pin clean_drive in param on = 1 min 0 max 1\nswitch clean_drive pass\n") == "");
  CHECK(SMIE_WriteFile(ATemp + "/switch_live.c",generate(graph,ALibrary,nullptr,true)));
  std::string kinds;
  CHECK(SMIE_ReadFile(AExamples + "/instruments/kinds.graph",&kinds) && (graph.parse("kinds",kinds) == ""));
  CHECK(SMIE_WriteFile(ATemp + "/choice_live.c",generate(graph,ALibrary,nullptr,true)));
  std::string pedals;
  CHECK(SMIE_ReadFile(AExamples + "/effects/pedals.graph",&pedals) && (graph.parse("pedals",pedals) == ""));
  CHECK(SMIE_WriteFile(ATemp + "/order_live.c",generate(graph,ALibrary,nullptr,true)));
  std::string swarm;
  CHECK(SMIE_ReadFile(AExamples + "/instruments/swarm.graph",&swarm) && (graph.parse("swarm",swarm) == ""));
  CHECK(SMIE_WriteFile(ATemp + "/copies_live.c",generate(graph,ALibrary,nullptr,true)));
  SMIE_ReadFile(AExamples + "/effects/echo.graph",&text);
  graph.parse("echo.graph",text);
  CHECK(SMIE_WriteFile(ATemp + "/live.c",generate(graph,ALibrary,nullptr,true)));

  SMIE_Library library = ALibrary;
  SMIE_Module module;
  module.parse("broken.mod","module broken\nout signal out\nsample:\n  out = 1.0f;\n  out = oops;\n");
  library.add(module);
  graph = SMIE_Graph();
  graph.addNode("b","broken");
  CHECK(SMIE_WriteFile(ATemp + "/broken.c",generate(graph,library,nullptr,true)));

  // all modules at once, with nothing connected

  graph = SMIE_Graph();
  for (const auto& item : ALibrary.getModules()) graph.addNode("my_" + item.first,item.first);
  SMIE_Strings errors;
  CHECK(SMIE_WriteFile(ATemp + "/all.c",generate(graph,ALibrary,&errors,true)));
  CHECK(errors.empty());
}

//----------------------------------------------------------------------

// containers must never change the sound. the code is exactly the same with and without them

static void testContainers(const SMIE_Library& ALibrary, const std::string& AExamples) {
  SMIE_Graph graph;
  std::string text;
  srand(1);
  for (const char* name : { "drone", "echo", "synth", "lead", "pad", "space" }) {
    SMIE_ReadFile(findExample(AExamples,name),&text);
    for (int round=0; round<30; round++) {
      CHECK(graph.parse(name,text) == "");
      std::string before = graph.toText();
      std::string code = generate(graph,ALibrary);
      SMIE_Strings containers;
      for (int i=0; i<4; i++) {                                 // some of them inside others
        std::string parent = graph.nodes[rand() % graph.nodes.size()].parent;
        SMIE_Strings names;
        for (const SMIE_Node& node : graph.nodes) if ((node.parent == parent) && (rand() % 3 == 0)) names.push_back(node.name);
        if (names.empty()) continue;
        containers.push_back("box" + std::to_string(i));
        SMIE_Containers::pack(&graph,ALibrary,names,containers.back());
      }
      SMIE_Strings errors;
      CHECK(generate(graph,ALibrary,&errors) == code);
      for (const std::string& error : errors) printf("%s\n",error.c_str());
      SMIE_Graph copy;
      std::string packed = graph.toText();
      CHECK((copy.parse("copy",packed) == "") && (copy.toText() == packed));
      while (!containers.empty()) {
        size_t i = rand() % containers.size();
        CHECK(SMIE_Containers::unpack(&graph,ALibrary,containers[i]) == "");
        containers.erase(containers.begin() + i);
      }
      CHECK(graph.toText() == before);
    }
  }

  // values and knobs on a container

  const char* start = "smie-graph 1\nnode a saw 0 0\nset a.freq 50\nnode b saw 100 0\nnode m mix 0 100\nnode out audio_out 0 200\n"
    "wire a.out m.a\nwire b.out m.b\nwire m.out out.left\nknob a.freq \"Pitch\"\n";
  CHECK(graph.parse("start",start) == "");
  CHECK(contains(graph.toText(),"smie-graph 1"));               // older versions can read it
  SMIE_Containers::pack(&graph,ALibrary,{"a","b","m"},"both");
  CHECK(contains(graph.toText(),"smie-graph 2") && contains(graph.toText(),"node a saw 0 0 both"));
  CHECK(SMIE_Containers::exposePin(&graph,ALibrary,"both","a","freq",true) == "freq");
  CHECK((graph.knobs[0].node == "both") && (graph.knobs[0].pin == "freq"));
  CHECK(graph.connect(ALibrary,{"both","freq","b","freq"}) == "");
  CHECK(graph.check(ALibrary).empty());
  graph.setValue(graph.findNode("both"),"freq",70.0f);
  std::string code = generate(graph,ALibrary);
  CHECK(contains(code,"self->params.both_freq = 70.0f") && contains(code,"float freq = both_freq_value;"));
  CHECK(!contains(code,"params.a_freq") && !contains(code,"params.b_freq"));
  CHECK(contains(SMIE_Containers::unpack(&graph,ALibrary,"both"),"Pitch"));       // it controls two things now
  CHECK(SMIE_Containers::renamePin(&graph,"both","freq","out") != "");
  CHECK(SMIE_Containers::renamePin(&graph,"both","freq","pitch") == "");
  CHECK(graph.check(ALibrary).empty() && (graph.knobs[0].pin == "pitch") && contains(graph.toText(),"set both.pitch 70"));

  // wires can't go through the wall

  CHECK(contains(graph.connect(ALibrary,{"a","out","out","right"}),"same container"));
  CHECK(contains(graph.connect(ALibrary,{"both","pitch","out","right"}),"same container"));
  CHECK(contains(graph.connect(ALibrary,{"both","out","m","a"}),"same container"));
  graph.addNode("c","lfo",0,0);
  CHECK(contains(graph.connect(ALibrary,{"c","out","both","nothing"}),"no input"));
  CHECK(contains(graph.connect(ALibrary,{"m","out","m","c"}),"loop"));

  // removing: what is inside keeps the value

  SMIE_Graph before = graph;
  SMIE_Containers::removePin(&graph,ALibrary,"both","pitch");
  CHECK(graph.check(ALibrary).empty() && graph.knobs.empty() && contains(graph.toText(),"set a.freq 70") && contains(graph.toText(),"set b.freq 70"));
  graph = before;
  graph.removeNode("both");
  CHECK((graph.nodes.size() == 2) && graph.wires.empty() && graph.knobs.empty());

  // the ones that come with smie

  for (const auto& entry : std::filesystem::directory_iterator(AExamples + "/../containers")) {
    if (entry.path().extension() != ".graph") continue;
    std::string name = entry.path().stem().string();
    SMIE_ReadFile(entry.path().string(),&text);
    CHECK(graph.parse(name,text) == "");
    int node = graph.findNode(name);
    CHECK((node >= 0) && graph.nodes[node].isContainer() && graph.check(ALibrary).empty());
  }

  // broken files

  CHECK(contains(graph.parse("f","smie-graph 2\nnode a saw 0 0 b\n"),"not a container"));
  CHECK(contains(graph.parse("f","smie-graph 2\nnode a container 0 0 b\nnode b container 0 0 a\n"),"inside itself"));
  CHECK(contains(graph.parse("f","smie-graph 2\nnode a saw 0 0\npin a in signal x\n"),"f:3:"));
  CHECK(graph.parse("f","smie-graph 2\nnode a container 0 0\npin a in signal x\npin a out signal y\nnode w saw 0 0\nwire a.x a.y\nwire a.y a.x\nwire a.y w.fm\n") == "");
  CHECK(!graph.check(ALibrary).empty() && contains(graph.check(ALibrary)[0],"loop"));
  CHECK(parseModule("module container\n") == "");
  SMIE_Module module;
  parseModule("module container\n",&module);
  SMIE_Library library;
  CHECK(library.add(module) != "");
}

//----------------------------------------------------------------------

// loose pins on the wires. they are never in the code

static void testThrus(const SMIE_Library& ALibrary, const std::string& AExamples) {
  SMIE_Graph graph;
  std::string text;
  srand(2);
  for (const char* name : { "drone", "echo", "synth", "space", "mosaic", "draw", "multiband", "kinds", "swarm", "chimes" }) {
    SMIE_ReadFile(findExample(AExamples,name),&text);
    for (int round=0; round<4; round++) {
      CHECK(graph.parse(name,text) == "");
      const std::string before = graph.toText();
      const std::string code = generate(graph,ALibrary);
      SMIE_Strings dots, containers;
      for (int i=0; i<12; i++) {                                // some of them after each other, some in containers, and some on the way out of one
        dots.push_back("dot" + std::to_string(i));
        CHECK(graph.addThru(dots.back(),graph.wires[rand() % graph.wires.size()],9000,9000) == "");
        if ((i % 4 != 3) || contains(before,"\nchoose ")) continue;      // one that is chosen would get another name
        std::string parent = graph.nodes[rand() % graph.nodes.size()].parent;
        SMIE_Strings names;
        for (const SMIE_Node& node : graph.nodes) if ((node.parent == parent) && (rand() % 3 == 0)) names.push_back(node.name);
        if (names.empty()) continue;
        containers.push_back("box" + std::to_string(i));
        SMIE_Containers::pack(&graph,ALibrary,names,containers.back());
      }
      SMIE_Strings errors;
      CHECK(generate(graph,ALibrary,&errors) == code);
      for (const std::string& error : errors) printf("%s: %s\n",name,error.c_str());
      SMIE_Graph copy;
      std::string with = graph.toText();
      CHECK(contains(with,graph.hasCopies() ? "smie-graph 26" : "smie-graph 25") && (copy.parse("copy",with) == "") && (copy.toText() == with));
      CHECK(generate(copy,ALibrary) == code);                   // the types aren't in the file
      for (int i=0; i<5; i++) { graph.removeThru(dots.back()); dots.pop_back(); }
      CHECK(generate(graph,ALibrary) == code);
      while (!containers.empty()) { CHECK(SMIE_Containers::unpack(&graph,ALibrary,containers.back()) == ""); containers.pop_back(); }
      CHECK(generate(graph,ALibrary) == code);
      for (const std::string& dot : dots) graph.removeThru(dot);
      CHECK(graph.toText() == before);
    }
  }

  // it takes the type of what comes in, and what comes after it must fit

  const char* start = "smie-graph 25\nnode a saw 0 0\nnode sp to_spectrum 0 50\nnode f from_spectrum 0 100\nnode o audio_out 0 150\nnode k knob 0 200\nnode g gain 0 250\n"
    "node t thru 5 5\nnode u thru 6 6\nwire u.out f.in\nwire t.out u.in\n";
  CHECK(graph.parse("start",start) == "");
  graph.fitThrus(ALibrary);
  auto getType = [&](const char* AName) { return graph.nodes[graph.findNode(AName)].box.inputs[0].type; };
  CHECK((getType("t") == SMIE_PIN_SPECTRUM) && (getType("u") == SMIE_PIN_SPECTRUM));          // nothing comes in, so it is what it goes to
  CHECK(graph.check(ALibrary).empty());
  CHECK(contains(graph.connect(ALibrary,{"a","out","t","in"}),"to_spectrum") && !graph.findInputWire("t","in"));
  CHECK(graph.connect(ALibrary,{"sp","out","t","in"}) == "");
  CHECK(contains(graph.connect(ALibrary,{"u","out","o","left"}),"from_spectrum"));
  CHECK(contains(graph.connect(ALibrary,{"u","out","t","in"}),"ring") && (graph.findInputWire("t","in")->from_node == "sp"));
  graph.removeThru("t");
  CHECK((graph.findInputWire("u","in")->from_node == "sp") && (getType("u") == SMIE_PIN_SPECTRUM));
  graph.removeNode("f");
  CHECK(graph.connect(ALibrary,{"a","out","u","in"}) == "");
  CHECK((getType("u") == SMIE_PIN_SIGNAL) && (graph.connect(ALibrary,{"u","out","o","left"}) == ""));
  CHECK(graph.connect(ALibrary,{"u","out","nothing","left"}) != "");

  // a loop is a loop, also through dots

  CHECK(graph.connect(ALibrary,{"u","out","g","in"}) == "");
  CHECK(contains(graph.connect(ALibrary,{"g","out","u","in"}),"delay1"));

  // no wire into it: the value of what it goes to is used, and a container uses its own

  CHECK(graph.parse("start","smie-graph 25\nnode a saw 0 0\nset a.freq 50\nnode t thru 0 0\nnode out audio_out 0 200\nwire t.out a.freq\nwire a.out out.left\n") == "");
  CHECK(contains(generate(graph,ALibrary),"self->params.a_freq = 50.0f"));
  graph.knobs.push_back({ "t", "in", "No" });
  CHECK(!graph.check(ALibrary).empty());                        // a dot has no value
  graph.knobs.clear();
  SMIE_Containers::pack(&graph,ALibrary,{"a","t"},"box");
  CHECK(SMIE_Containers::exposePin(&graph,ALibrary,"box","t","in",true) == "freq");             // as what is behind the dot
  const SMIE_Pin pin = graph.nodes[graph.findNode("box")].box.inputs[0];
  CHECK((pin.type == SMIE_PIN_PARAM) && (pin.value == 50.0f) && (pin.max_value > 1000.0f));
  graph.setValue(graph.findNode("box"),"freq",70.0f);
  graph.knobs.push_back({ "box", "freq", "Pitch" });
  CHECK(contains(generate(graph,ALibrary),"self->params.box_freq = 70.0f"));
  CHECK(SMIE_Containers::unpack(&graph,ALibrary,"box") == "");
  CHECK((graph.knobs.size() == 1) && (graph.knobs[0].node == "a") && contains(graph.toText(),"set a.freq 70") && graph.check(ALibrary).empty());

  // a module takes the place of one

  CHECK(graph.parse("start","smie-graph 1\nnode n notes 0 0\nnode e envelope 0 50\nnode sw saw 0 50\nnode m multiply 0 100\nnode out audio_out 0 200\n"
    "wire n.gate e.gate\nwire n.freq sw.freq\nwire sw.out m.a\nwire e.out m.b\nwire m.out out.left\n") == "");
  CHECK(graph.addThru("pin1",{ "sw", "out", "m", "a" },0,0) == "");
  CHECK((SMIE_Drop::findPin(graph,ALibrary,"pin1",{ "sw", "out", "", "" }) == "in") && (SMIE_Drop::findPin(graph,ALibrary,"pin1",{ "", "", "m", "a" }) == "out"));
  SMIE_DropPlace place;
  graph.addNode("h","drive",0,0);
  place.type = SMIE_DROP_MODULE;
  place.node = "pin1";
  CHECK(SMIE_Drop::use(&graph,ALibrary,"h",place).error == "");
  CHECK(!graph.hasThrus() && graph.check(ALibrary).empty() && (graph.findInputWire("m","a")->from_node == "h"));

  // a container that chooses: what is behind the pins is what is chosen

  CHECK(graph.parse("start","smie-graph 24\nnode c container 0 0\npin c in param choice\npin c out signal out\nchoose c saw1 q n\nnode saw1 saw 0 0 c\nnode q pulse 0 0 c\nnode n noise 0 0 c\nnode p saw 0 0 c\n"
    "wire saw1.out c.out\nwire q.out c.out\nwire n.out c.out\nnode o audio_out 0 0\nwire c.out o.left\n") == "");
  const int c = graph.findNode("c");
  auto isChoices = [&](const SMIE_Strings& ANames) {
    SMIE_Graph copy;
    SMIE_Strings errors = graph.check(ALibrary);
    for (const std::string& error : errors) printf("choices: %s\n",error.c_str());
    for (const std::string& name : graph.nodes[c].choices) if (graph.nodes[c].choices != ANames) printf("choices: %s\n",name.c_str());
    return errors.empty() && !generate(graph,ALibrary).empty() && (copy.parse("copy",graph.toText()) == "") && (copy.toText() == graph.toText()) && (graph.nodes[c].choices == ANames);
  };
  graph.setValue(c,"choice",2.0f);
  CHECK((graph.addThru("t",{ "q", "out", "c", "out" },5,5) == "") && (graph.addThru("u",{ "q", "out", "t", "in" },5,5) == "") && isChoices({ "saw1", "q", "n" }));
  CHECK((graph.connect(ALibrary,{ "p", "out", "u", "in" }) == "") && isChoices({ "saw1", "p", "n" }));
  CHECK((graph.connect(ALibrary,{ "p", "out", "c", "out" }) == "") && isChoices({ "saw1", "p", "n" }));                  // two ways from the same one
  CHECK((graph.connect(ALibrary,{ "q", "out", "u", "in" }) == "") && (graph.connect(ALibrary,{ "t", "out", "c", "out" }) == ""));
  CHECK(isChoices({ "saw1", "p", "n", "q" }) || isChoices({ "saw1", "q", "n" }));
  graph.disconnect({ "q", "out", "u", "in" });
  CHECK(graph.findChooser("q") < 0);
  graph.disconnect({ "p", "out", "c", "out" });
  CHECK(isChoices({ "saw1", "n" }) && (SMIE_Choice::getChosen(graph.nodes[c]) == 1));                                 // n is still the one
  CHECK((graph.connect(ALibrary,{ "q", "out", "u", "in" }) == "") && isChoices({ "saw1", "n", "q" }));
  SMIE_Graph before = graph;
  SMIE_Containers::pack(&graph,ALibrary,{ "t" },"box");
  CHECK(isChoices({ "saw1", "n", "box" }) && (SMIE_Containers::unpack(&graph,ALibrary,"box") == "") && isChoices({ "saw1", "n", "q" }));
  SMIE_Containers::pack(&graph,ALibrary,{ "q", "u" },"box");
  CHECK(isChoices({ "saw1", "n", "box" }) && (SMIE_Containers::unpack(&graph,ALibrary,"box") == "") && isChoices({ "saw1", "n", "q" }));
  SMIE_Containers::pack(&graph,ALibrary,{ "q", "saw1" },"box");
  CHECK(isChoices({ "box", "n" }));
  graph = before;
  graph.addNode("h","drive",0,0);
  graph.nodes.back().parent = "c";
  const SMIE_Graph with = graph;
  for (const SMIE_Wire& wire : { SMIE_Wire{ "q", "out", "u", "in" }, SMIE_Wire{ "u", "out", "t", "in" }, SMIE_Wire{ "t", "out", "c", "out" } }) {
    graph = with;
    place.type = SMIE_DROP_WIRE;
    place.wire = wire;
    CHECK((SMIE_Drop::use(&graph,ALibrary,"h",place).error == "") && isChoices({ "saw1", "n", "h" }));
  }
  graph = with;
  place.type = SMIE_DROP_MODULE;
  place.node = "t";
  CHECK((SMIE_Drop::use(&graph,ALibrary,"h",place).error == "") && isChoices({ "saw1", "n", "h" }));
  graph = before;
  SMIE_Choice::turnOff(&graph,ALibrary,"c");
  CHECK(graph.check(ALibrary).empty());
  CHECK((SMIE_Choice::turnOn(&graph,"c") == "") && (graph.nodes[c].choices.size() == 1));
  graph = before;
  graph.removeNode("q");                                    // and the pins are still there, with nothing in them
  CHECK(isChoices({ "saw1", "n" }));
  CHECK(graph.parse("start","smie-graph 25\nnode a saw 0 0\nnode t thru 0 0\nnode f drive 0 0\nnode b noise 50 0\nnode o audio_out 0 0\nwire a.out t.in\nwire t.out f.in\nwire f.out o.left\n") == "");
  CHECK(SMIE_Choice::pack(&graph,ALibrary,{ "a", "f", "b" },"kinds") == "");           // a and f are one thing, with a pin between them
  CHECK(graph.check(ALibrary).empty() && !graph.hasThrus() && (graph.nodes[graph.findNode("kinds")].choices == SMIE_Strings({ "container1", "b" })));
  CHECK(graph.parse("start","smie-graph 25\nnode t thru 0 0\n") == "");
  CHECK(SMIE_Choice::pack(&graph,ALibrary,{ "t" },"kinds") != "");
}

//----------------------------------------------------------------------

// knobs and meters on modules

static void testFaces(const SMIE_Library& ALibrary) {
  SMIE_Module module;
  CHECK(parseModule("module a\nin param x face slider\nin param y\nmeter level\nstate:\n  int other;\n  float level;  // how loud\n",&module) == "");
  CHECK((module.inputs[0].face == "slider") && (module.inputs[1].face == "knob") && (module.meters == SMIE_Strings({ "level" })));
  CHECK(contains(SMIE_Module::pinToText(module.inputs[0],true),"face slider") && !contains(SMIE_Module::pinToText(module.inputs[1],true),"face"));
  CHECK(contains(parseModule("module a\nin param x face nose\n"),"face is"));
  CHECK(contains(parseModule("module a\nin signal x face knob\n"),"only params"));
  CHECK(contains(parseModule("module a\nmeter level\n"),"no 'float level;'"));
  CHECK(contains(parseModule("module a\nmeter level\nstate:\n  int level;\n"),"no 'float level;'"));

  SMIE_Graph graph;
  CHECK(graph.parse("f","smie-graph 2\nnode e envelope 0 0\nshow e\nnode box container 0 0\npin box in param x = 0 min 0 max 1 face switch\n") == "");
  CHECK(graph.nodes[0].show && !graph.nodes[1].show);
  CHECK(contains(graph.toText(),"smie-graph 2") && contains(graph.toText(),"show e\n") && contains(graph.toText(),"max 1 face switch\n"));
  CHECK(contains(graph.parse("f","smie-graph 2\nshow e\n"),"f:2:"));
  for (const char* line : { "show e knobs\n", "show e picture\n", "show e\n" }) {
    SMIE_Graph other;
    CHECK((other.parse("f",std::string("smie-graph 2\nnode e envelope 0 0\n") + line) == "") && contains(other.toText(),line));
    CHECK((other.nodes[0].show == !contains(line,"picture")) && (other.nodes[0].show_picture == !contains(line,"knobs")));
  }
  CHECK(contains(SMIE_Graph().parse("f","smie-graph 2\nnode e envelope 0 0\nshow e face\n"),"f:3:"));
  std::string shown = generate(graph,ALibrary);
  graph.nodes[0].show = false;
  CHECK(!shown.empty() && (generate(graph,ALibrary) == shown) && !contains(shown,"meters"));    // only in the live code
  CHECK(contains(generate(graph,ALibrary,nullptr,true),"\"e.s.value\""));
}

//----------------------------------------------------------------------

// what the browser shows

// not on top of each other, except boxes, and inside the front

static bool isTidy(const SMIE_Front& AFront) {
  for (const SMIE_FrontItem& a : AFront.items) {
    if (a.kind == SMIE_FRONT_PICTURE) continue;
    if ((a.x < 0.0f) || (a.y < 0.0f) || (a.x + a.w > AFront.width) || ((a.y + a.h > AFront.height) && (a.area == 0))) return false;     // or it scrolls
    for (const SMIE_FrontItem& b : AFront.items) {
      if ((a.area != b.area) || (a.page != b.page)) continue;
      if ((&a != &b) && (b.kind == SMIE_FRONT_VIEW) && (a.x >= b.x) && (a.y >= b.y) && (a.x + a.w <= b.x + b.w) && (a.y + a.h <= b.y + b.h)) continue;     // on top of it
      if ((a.kind == SMIE_FRONT_VIEW) && (b.x >= a.x) && (b.y >= a.y) && (b.x + b.w <= a.x + a.w) && (b.y + b.h <= a.y + a.h)) continue;
      if ((&a == &b) || (b.kind == SMIE_FRONT_PICTURE) || ((a.kind == SMIE_FRONT_BOX) != (b.kind == SMIE_FRONT_BOX))) continue;
      if ((a.x < b.x + b.w) && (b.x < a.x + a.w) && (a.y < b.y + b.h) && (b.y < a.y + a.h)) return false;
    }
  }
  return true;
}

static void testFront(const SMIE_Library& ALibrary, const std::string& AExamples) {

  // the module

  SMIE_Module module;
  CHECK(parseModule("module a\nin param x face gfx\nsize 100 50\ngfx:\n  gfx_line(0,0,x,1);\n",&module) == "");
  CHECK(module.hasView() && (module.width == 100.0f) && (module.height == 50.0f) && (module.findDrawnPin() == 0));
  CHECK(!module.isOnlyMath());
  CHECK(contains(parseModule("module a\nin param x face gfx\n"),"no gfx: section"));
  CHECK(contains(parseModule("module a\nsize 100\n"),"expected: size"));
  CHECK(contains(parseModule("module a\nsize 1 100\n"),"from 10 to 2000"));
  CHECK(!SMIE_IsName("gfx_w") && SMIE_IsName("gfxw"));
  CHECK((parseModule("module a\nuses gfx\npicture cat = my cat.png\npicture dog\ngfx:\n  gfx_picture(cat,0,0,1,1);\n",&module) == "") && (module.pictures.size() == 2) && (module.pictures[0].path == "my cat.png") && module.pictures[1].path.empty());
  CHECK(contains(parseModule("module a\npicture cat\n"),"no gfx: section"));
  CHECK(contains(parseModule("module a\npicture cat =\ngfx:\n  gfx_line(0,0,1,1);\n"),"expected: picture"));
  CHECK(contains(parseModule("module a\npicture cat\npicture cat\ngfx:\n  gfx_line(0,0,1,1);\n"),"two pictures"));
  CHECK(contains(parseModule("module a\nin signal cat\npicture cat\ngfx:\n  gfx_line(0,0,1,1);\n"),"both called 'cat'"));

  // made automatically, for all examples

  std::error_code ec;
  int count = 0;
  for (std::filesystem::recursive_directory_iterator it(AExamples,ec); it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
    if (it->is_directory()) continue;
    std::string text;
    SMIE_Graph graph;
    CHECK(SMIE_ReadFile(it->path().string(),&text) && (graph.parse("g",text) == ""));
    CHECK(isTidy(SMIE_FrontLayout::get(graph,ALibrary)));
    SMIE_FrontLayout::arrange(&graph,ALibrary);
    SMIE_Front front = SMIE_FrontLayout::get(graph,ALibrary);
    CHECK(isTidy(front));
    size_t knobs = 0;
    for (const SMIE_FrontItem& item : front.items) if (item.kind == SMIE_FRONT_KNOB) knobs++;
    const std::string stem = it->path().stem().string();
    CHECK((knobs == graph.knobs.size()) || (stem == "dial") || (stem == "film_knob"));      // their picture is the knob
    count++;
  }
  CHECK(count >= 40);
  {                                                     // six knobs are three and three, and not five and one
    SMIE_Graph graph;
    std::string text = "smie-graph 17\nplugin name \"six\"\nplugin id \"six\"\nplugin type effect\n";
    for (int i=0; i<6; i++) text += "node k" + std::to_string(i) + " knob " + std::to_string(i * 100) + " 0\n";
    for (int i=0; i<6; i++) text += "knob k" + std::to_string(i) + ".value \"K" + std::to_string(i) + "\"\n";
    CHECK(graph.parse("six",text) == "");
    SMIE_FrontLayout::arrange(&graph,ALibrary);
    std::map<float,int> rows;
    for (const SMIE_FrontItem& item : SMIE_FrontLayout::get(graph,ALibrary).items) if (item.kind == SMIE_FRONT_KNOB) rows[item.y]++;
    CHECK((rows.size() == 2) && (rows.begin()->second == 3));
  }
  {                                                     // two wide pictures in one container: a row for each
    SMIE_Graph graph;
    CHECK(graph.parse("wide","smie-graph 2\nplugin name \"wide\"\nplugin type effect\nnode two container 0 0\nnode a ladder 0 0 two\nnode b ladder 0 100 two\nshow a picture\nshow b picture\n") == "");
    SMIE_FrontLayout::arrange(&graph,ALibrary);
    std::map<float,int> rows;
    for (const SMIE_FrontItem& item : SMIE_FrontLayout::get(graph,ALibrary).items) if (item.w > 200.0f) rows[item.y]++;
    CHECK(rows.size() >= 2);
  }

  // the file

  SMIE_Graph graph, again;
  std::string text = "smie-graph 3\nnode d dial 0 0\nnode n number 0 0\nknob d.value \"D\"\nknob n.value \"N\"\n";
  std::string front = "front size 300 200\nfront box \"a \\\"box\" 1 2 30 40\nfront text \"\" 5 6 7 8 20\nfront view d 10 20 30 40.5\nfront knob n.value 50 60 70 80 slider\n";
  CHECK(graph.parse("f",text + front) == "");
  CHECK(contains(graph.toText(),"smie-graph 3") && (again.parse("f",graph.toText()) == "") && (again.toText() == graph.toText()));
  SMIE_Front items = SMIE_FrontLayout::get(again,ALibrary);
  CHECK((items.width == 300.0f) && (items.items.size() == 4));
  CHECK((items.items[0].kind == SMIE_FRONT_BOX) && (items.items[0].text == "a \"box"));
  CHECK((items.items[1].kind == SMIE_FRONT_VIEW) && (items.items[1].h == 40.5f) && (items.items[1].knob == 0) && (items.items[1].text == "d"));
  CHECK((items.items[2].kind == SMIE_FRONT_KNOB) && (items.items[2].face == "slider") && (items.items[2].knob == 1));
  CHECK((items.items[3].kind == SMIE_FRONT_TEXT) && (items.items[3].size == 20.0f));
  for (const char* wrong : { "front", "front size 10 10", "front view d 1 2 3 4", "front size 300 200\nfront view e 1 2 3 4", "front size 300 200\nfront knob d.other 1 2 3 4",
    "front size 300 200\nfront box a 1 2 0 4", "front size 300 200\nfront knob n.value 1 2 3 4 none", "front size 300 200\nfront text a 1 2 3 x", "front size nan 100" }) {
    SMIE_Graph bad;
    CHECK(bad.parse("f",text + wrong + "\n") != "");
  }

  // pictures from files. each file is there once, and they are behind the boxes

  std::string pictures = "front size 300 200\nfront picture \"a \\\"b.png\" 0 0 300 200\nfront picture c.jpg 1 2 3 4\nfront box all 0 0 200 200\nfront knob d.value 20 130 40 40\nfront knob n.value 220 10 40 40 slider\n"
    "front knob_picture d.value c.jpg 0\nfront knob_picture n.value k.png 64 bare\n";
  SMIE_Graph pretty;
  CHECK((pretty.parse("f",text + pictures) == "") && contains(pretty.toText(),"smie-graph 16") && contains(pretty.toText(),"front knob_picture n.value \"k.png\" 64 bare\n"));
  CHECK((again.parse("f",pretty.toText()) == "") && (again.toText() == pretty.toText()));
  items = SMIE_FrontLayout::get(pretty,ALibrary);
  CHECK((items.items.size() == 5) && (items.items[0].kind == SMIE_FRONT_PICTURE) && (items.items[1].picture == 1) && (items.items[2].kind == SMIE_FRONT_BOX) && (items.items[2].picture == -1));
  CHECK((items.pictures == SMIE_Strings({ "a \"b.png", "c.jpg", "k.png" })) && (items.items[3].picture == 1) && !items.items[3].bare && (items.items[4].picture == 2) && (items.items[4].frames == 64) && items.items[4].bare);
  pretty.knobs[0].picture = pretty.knobs[1].picture = "";
  pretty.front_pictures.clear();
  CHECK(contains(pretty.toText(),"smie-graph 3\n") && !contains(pretty.toText(),"picture"));
  for (const char* wrong : { "front picture a.png 0 0 10", "front picture \"\" 0 0 10 10", "front knob_picture n.value a.png", "front knob_picture n.value a.png 1.5", "front knob_picture n.value a.png -1", "front knob_picture n.value a.png 1 big", "front knob_picture x.y a.png 0", "front knob_picture n.value \"\" 0" }) {
    SMIE_Graph bad;
    CHECK(bad.parse("f",text + "front size 300 200\n" + wrong + "\n") != "");
  }

  // boxes with their own colors. what is in a box has the colors of the smallest one that has any

  std::string boxes = "front size 300 200\nfront box all 0 0 200 200 warm\nfront box plain 10 10 100 100\nfront box small 10 120 100 70 light\nfront box other 210 0 80 80\n"
    "front text t 20 20 50 20 14\nfront view d 20 40 30 30\nfront knob d.value 20 130 40 40\nfront knob n.value 220 10 40 40\n";
  SMIE_Graph colored;
  CHECK((colored.parse("f",text + boxes) == "") && contains(colored.toText(),"smie-graph 11") && contains(colored.toText(),"front box \"small\" 10 120 100 70 \"light\"\n"));
  CHECK((again.parse("f",colored.toText()) == "") && (again.toText() == colored.toText()) && (again.getBoxThemes() == SMIE_Strings({ "warm", "light" })));
  items = SMIE_FrontLayout::get(colored,ALibrary);
  std::string themes;
  for (const SMIE_FrontItem& item : items.items) themes += std::to_string(item.theme);
  CHECK(themes == "11201201");
  again.front_texts[0].theme = again.front_texts[2].theme = "";
  CHECK(again.getBoxThemes().empty() && contains(again.toText(),"smie-graph 3") && SMIE_FrontLayout::get(again,ALibrary).themes.empty());

  // boxes with pages, and with more in them than there is room for

  {
    std::string pages = "front size 300 200\nfront box all 10 10 200 100 warm\nfront pages 1 \"One\" \"the \\\"second\\\"\"\nfront box in 20 50 100 50 light in 1 2\nfront pages 4\nfront text t 220 20 50 20 14\n"
      "front view d 20 40 30 30 in 1 1\nfront knob d.value 30 80 40 40 in 4 1\nfront knob n.value 20 150 40 40 slider in 1 1\n";
    SMIE_Graph paged;
    CHECK(paged.parse("f",text + pages) == "");
    CHECK(contains(paged.toText(),"smie-graph 21\n") && contains(paged.toText()," slider in 1 1\n") && contains(paged.toText(),"front pages 1 \"One\" \"the \\\"second\\\"\"\n"));
    CHECK((again.parse("f",paged.toText()) == "") && (again.toText() == paged.toText()));
    items = SMIE_FrontLayout::get(paged,ALibrary);
    CHECK((items.items.size() == 6) && (items.items[0].owns == 1) && (items.items[0].tabs.size() == 2) && (items.items.back().area == 4));
    std::string colors;
    for (const SMIE_FrontItem& item : items.items) colors += std::to_string(item.theme);
    CHECK(colors == "102112");                                  // all, t, in, d, n, d.value

    // what is seen, on each page

    SMIE_FrontAreas areas;
    std::vector<SMIE_FrontItem> seen = areas.getSeen(items.items);
    CHECK((seen.size() == 4) && (seen[2].kind == SMIE_FRONT_VIEW) && seen[2].is_clipped && !seen[1].is_clipped && !seen[3].isInClip(30.0,160.0));
    CHECK((areas.findArea(seen,50.0,60.0) == 1) && (areas.findArea(seen,50.0,15.0) == 0) && (areas.findArea(seen,250.0,60.0) == 0));
    CHECK(areas.turn(seen,150.0,60.0,-1.0,true));
    seen = areas.getSeen(items.items);
    CHECK((areas.getShift(1) == 30.0) && (seen[2].y == 10.0f) && (seen[3].y == 120.0f) && (seen[1].y == 20.0f));
    for (int i=0; i<20; i++) areas.turn(seen,150.0,60.0,-1.0,true);
    seen = areas.getSeen(items.items);
    CHECK((areas.getShift(1) == 86.0) && seen[3].isInClip(30.0,80.0));
    double x, y, w, h;
    CHECK(areas.getBar(seen[0],&x,&y,&w,&h) && (areas.press(seen,x + 2.0,y + 2.0) == 0) && areas.isDragging());
    areas.move(seen,-1000.0);
    areas.release();
    CHECK((areas.getSeen(items.items)[2].y == 40.0f) && !areas.isDragging());
    CHECK((SMIE_FrontAreas::findTab(seen[0],120.0,15.0) == 1) && (areas.press(seen,120.0,15.0) == 0) && (areas.getPage(1) == 1));
    seen = areas.getSeen(items.items);
    CHECK((seen.size() == 4) && (seen[3].kind == SMIE_FRONT_KNOB) && (seen[3].clip_h < 40.0f) && (areas.findArea(seen,30.0,80.0) == 4));
    CHECK(areas.turn(seen,150.0,20.0,1.0,false) && (areas.getPage(1) == 0));

    // damaged files: a box that isn't there, boxes in each other, a page too many

    CHECK((paged.parse("f",text + "front size 300 200\nfront knob d.value 1 2 30 40 in 7 1\n") == "") && (SMIE_FrontLayout::get(paged,ALibrary).items[0].area == 0));
    CHECK(paged.parse("f",text + "front size 300 200\nfront box a 0 0 90 90 in 2 1\nfront pages 1\nfront box b 0 0 90 90 in 1 1\nfront pages 2\nfront knob d.value 1 2 30 40 in 2 9\n") == "");
    items = SMIE_FrontLayout::get(paged,ALibrary);
    CHECK((items.items.size() == 3) && (SMIE_FrontAreas().getSeen(items.items).size() == 3) && (items.items[2].page == 0));
    for (const char* wrong : { "front pages 1", "front text t 1 2 3 4 14\nfront pages 1", "front box a 1 2 3 4\nfront pages 0", "front box a 1 2 3 4\nfront pages x", "front box a 1 2 3 4\nfront pages 1\nfront box b 1 2 3 4\nfront pages 1",
      "front view d 1 2 3 4 in 1", "front view d 1 2 3 4 in 0 1", "front view d 1 2 3 4 in 1 0", "front view d 1 2 3 4 in a 1" }) {
      SMIE_Graph bad;
      CHECK(bad.parse("f",text + "front size 300 200\n" + wrong + "\n") != "");
    }
  }

  // a front makes it version 3, and without one older versions can read it

  SMIE_FrontLayout::clear(&again);
  CHECK(!contains(again.toText(),"front") && contains(again.toText(),"smie-graph 1"));

  // the code. nothing is written if nothing is drawn, and it can only look

  std::string code = generate(graph,ALibrary);
  CHECK(contains(code,"void patch_draw_view(const patch* self") && contains(code,"static void patch_draw_d(const patch* self"));
  CHECK(!contains(code,"#define gfx_frame") && !contains(code,"get_picture"));

  // a picture: only its name is in the code, and not where it is on this machine

  SMIE_Graph show;
  CHECK(show.parse("s","smie-graph 1\nnode a picture 0 0\nfile a file \"/home/me/secret/cat.png\"\nnode b picture 0 0\n") == "");
  code = generate(show,ALibrary);
  CHECK(contains(code,"{ \"cat.png\", \"record.png\" }") && !contains(code,"secret") && contains(code,"#define gfx_picture_frame"));
  graph.removeNode("d");
  CHECK(!contains(generate(graph,ALibrary),"gfx"));
}

//----------

static std::string getKeyNames(const std::string& AText, const SMIE_Library& ALibrary, bool AFixed=false) {
  SMIE_Graph graph;
  CHECK(graph.parse("f","smie-graph 2\n" + AText) == "");
  std::string result;
  for (const SMIE_KeyName& item : graph.getKeyNames(ALibrary,AFixed)) result += std::to_string(item.key) + " " + item.name + "\n";
  return result;
}

static void testKeyNames(const SMIE_Library& ALibrary) {
  std::string kick = "node open_hat_key key_range 0 0\nset open_hat_key.low 46\nset open_hat_key.high 47\n";
  CHECK(getKeyNames(kick,ALibrary) == "46 open hat\n47 open hat\n");
  CHECK(getKeyNames(kick + "node bell key_range 0 0\nset bell.low 46\nset bell.high 46\n",ALibrary) == "46 open hat, bell\n47 open hat\n");
  CHECK(getKeyNames("node key_range1 key_range 0 0\n",ALibrary) == "");                                   // nobody has named it
  CHECK(getKeyNames("node key_range1 key_range 0 0\nset key_range1.low 0\n",ALibrary) == "");
  CHECK(getKeyNames("node bass key_range 0 0\nset bass.low 0\n",ALibrary) == "");                         // half of the keyboard
  CHECK(getKeyNames("node tom container 0 0\nnode key_range1 key_range 0 0 tom\n",ALibrary) == "36 tom\n");
  CHECK(getKeyNames("node container1 container 0 0\nnode key_range1 key_range 0 0 container1\n",ALibrary) == "");
  CHECK(getKeyNames("node a number 0 0\nnode b key_range 0 0\nwire a.out b.low\n",ALibrary) == "");
  CHECK((getKeyNames("node b key_range 0 0\nknob b.low \"x\"\n",ALibrary) == "36 b\n") && (getKeyNames("node b key_range 0 0\nknob b.low \"x\"\n",ALibrary,true) == ""));
  CHECK(contains(parseModule("module a\nin signal x\nkey_names x x\n"),"needs a param") && contains(parseModule("module a\nkey_names x\n"),"expected: key_names"));
}

//----------

static void testAbout() {
  SMIE_Module module;
  CHECK(module.parse("a.mod","# one\r\n#  two\n\n# not this\nmodule a\ngroup in and out\nout param x\nblock:\n# or this\n") == "");
  CHECK((module.about == "one two") && (module.group == "in and out"));
  SMIE_Module plain;
  CHECK(plain.parse("b.mod","module b\n# not this\nout param x\nblock:\n  x = 1;\n") == "");
  CHECK((plain.about == "") && (plain.group == ""));
  SMIE_Module wrong;
  CHECK(wrong.parse("c.mod","module c\ngroup\n") != "");
  CHECK(SMIE_GetAbout("smie-graph 2\n\n# a graph\nplugin name x\n") == "a graph");
}

//----------

int main(int argc, char** argv) {
  if (argc != 4) return 1;
  setlocale(LC_ALL,"nb_NO.UTF-8");    // decimal comma, if it is installed
  SMIE_Library library;
  SMIE_Strings errors = library.loadPlaces({ argv[1] },{ std::string(argv[1]) + "/../units" });
  for (const std::string& error : errors) printf("%s\n",error.c_str());
  CHECK(errors.empty());
  CHECK(library.size() > 0);
  testText();
  testModule();
  testMouse();
  testShow();
  testGraph(library,argv[2]);
  testVoices(library);
  testContainers(library,argv[2]);
  testThrus(library,argv[2]);
  testFaces(library);
  testSoundFiles();
  testShared(library);
  testCode(library);
  writeLive(library,argv[2],argv[3]);
  testAbout();
  testKeyNames(library);
  testFront(library,argv[2]);
  printf("core: %i passed, %i failed\n",passed,failed);
  return failed ? 1 : 0;
}
