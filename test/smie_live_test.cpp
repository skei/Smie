/*
  the live engine: compile in memory, change the graph while it plays, listen for clicks.
  smie_live_test <modules dir> <examples dir>
*/

#include <map>
#include <chrono>
#include <cstdio>
#include <thread>
#include "live/smie_engine.h"

static int failed = 0;
static int passed = 0;

static void check(bool AOk, const char* AText) {
  if (AOk) { passed++; return; }
  failed++;
  printf("FAILED: %s\n",AText);
}

#define CHECK(x) check((x),#x)

//----------------------------------------------------------------------

struct Player {

  SMIE_Library      library;
  SMIE_Graph        graph;
  SMIE_SharedValues values;
  SMIE_Engine       engine;
  float             knobs[32] = {0};
  float             last      = 0.0f;
  float             max_step  = 0.0f;   // largest jump between two samples
  float             peak      = 0.0f;

  SMIE_Strings compile() {
    SMIE_Program* program = new SMIE_Program();
    SMIE_Strings errors = program->compile(graph,library,&values,engine.getSampleRate());
    if (errors.empty()) engine.play(program);
    else delete program;
    return errors;
  }

  void load(const std::string& APath) {
    std::string text;
    CHECK(SMIE_ReadFile(APath,&text));
    CHECK(graph.parse(APath,text) == "");
  }

  void setKnobs() {
    for (size_t i=0; i<graph.knobs.size(); i++) {
      const SMIE_Node& node = graph.nodes[graph.findNode(graph.knobs[i].node)];
      const SMIE_Module* module = SMIE_Graph::findModule(library,node);
      SMIE_Pin pin = graph.getShownPin(node.name,module->inputs[SMIE_Module::findPin(module->inputs,graph.knobs[i].pin)]);
      knobs[i] = SMIE_ValueToKnob(pin,SMIE_Graph::getValue(node,pin));
    }
  }

  // the same buffer for input and output, like some hosts do

  void play(int ABlocks, float AInput=0.0f) {
    for (int b=0; b<ABlocks; b++) {
      float left[256], right[256];
      for (int i=0; i<256; i++) left[i] = right[i] = AInput;
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      engine.process(in,out,256,knobs);
      for (int i=0; i<256; i++) {
        max_step = fmaxf(max_step,fabsf(left[i] - last));
        peak = fmaxf(peak,fabsf(left[i]));
        last = left[i];
      }
    }
  }

  void clear() { max_step = peak = 0.0f; }

};

//----------------------------------------------------------------------

// a sine, through gain. the steps between samples are small, so a click is easy to find

static void testSwap(const std::string& AModules) {
  Player p;
  CHECK(p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" }).empty());
  p.graph.addNode("osc","sine");
  p.graph.addNode("vol","gain");
  p.graph.addNode("out","audio_out");
  p.graph.connect(p.library,{"osc","out","vol","in"});
  p.graph.connect(p.library,{"vol","out","out","left"});
  p.engine.activate(48000.0f);
  CHECK(p.compile().empty());
  p.play(100);
  float normal = p.max_step;
  CHECK((p.peak > 0.45f) && (p.peak < 0.51f));
  CHECK(normal < 0.02f);

  // the same graph again: the oscillator continues where it was, nothing is heard

  p.clear();
  for (int i=0; i<20; i++) { CHECK(p.compile().empty()); p.play(7); }
  CHECK(p.max_step < normal * 1.02f);
  CHECK(p.peak < 0.51f);

  // add and remove something in the middle

  p.graph.addNode("lp","filter");
  p.graph.connect(p.library,{"vol","out","lp","in"});
  p.graph.connect(p.library,{"lp","low","out","left"});
  CHECK(p.compile().empty());
  p.play(50);
  p.graph.removeNode("lp");
  CHECK(p.compile().empty());
  p.play(50);                                       // not connected: silence
  CHECK(fabsf(p.last) < 1e-6f);
  CHECK(p.graph.connect(p.library,{"vol","out","out","left"}) == "");
  CHECK(p.compile().empty());
  p.play(50);
  CHECK(p.max_step < normal * 1.5f);

  // turn a knob, all the way in one go. it is heard without compiling

  p.clear();
  p.values["vol.gain"]->store(1.0f);
  p.play(50);
  CHECK(p.peak > 0.95f);
  CHECK(p.max_step < normal * 2.5f);

  // an error doesn't stop the sound

  SMIE_Module module;
  CHECK(module.parse("bad.mod","module bad\nout signal out\nsample:\n  out = oops;\n") == "");
  CHECK(p.library.add(module) == "");
  p.graph.addNode("b","bad");
  SMIE_Strings errors = p.compile();
  CHECK((errors.size() == 1) && (errors[0].find("bad.mod:4:") != std::string::npos));
  p.clear();
  p.play(20);
  CHECK(p.peak > 0.95f);
}

//----------

// modules that go wrong must not reach the speakers

static void testBroken(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  SMIE_Module module;
  module.parse("nan.mod","module nan\nout signal out\nsample:\n  out = 0.0f; out = out / out;\n");
  p.library.add(module);
  SMIE_Module loud;
  loud.parse("loud.mod","module loud\nout signal out\nsample:\n  out = 1000.0f;\n");
  p.library.add(loud);
  p.graph.addNode("n","nan");
  p.graph.addNode("out","audio_out");
  p.graph.connect(p.library,{"n","out","out","left"});
  p.engine.activate(48000.0f);
  CHECK(p.compile().empty());
  p.play(20);
  CHECK(p.peak == 0.0f);
  CHECK(p.engine.getNumBroken() > 0);
  p.graph.addNode("l","loud");
  p.graph.connect(p.library,{"l","out","out","left"});
  CHECK(p.compile().empty());
  p.play(20);
  CHECK(p.peak <= SMIE_ENGINE_LIMIT);
}

//----------

// the echo goes on when something else in the graph is changed

static void testTail(const std::string& AModules, const std::string& AExamples) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  p.load(AExamples + "/effects/echo.graph");
  p.setKnobs();
  p.engine.activate(48000.0f);
  CHECK(p.compile().empty());
  p.play(10,0.5f);            // sound in
  p.play(20,0.0f);
  p.graph.addNode("extra","noise");
  CHECK(p.compile().empty());
  p.clear();
  p.play(60,0.0f);            // the echo after 0.25 s must still come
  CHECK(p.peak > 0.1f);
  CHECK(p.engine.getNumBroken() == 0);

  // knobs from the host are used, and changing them is heard

  p.engine.reset();
  p.knobs[2] = 0.0f;          // feedback left = 0: only the dry sound
  p.play(200,0.0f);
  p.play(10,0.5f);
  p.play(2,0.0f);
  p.clear();
  p.play(150,0.0f);
  CHECK(p.peak < 0.001f);
}

//----------

// mpe: each finger has its own channel

static void testFingers(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  const std::string text = "smie-graph 1\nplugin voices 4\nnode keys notes 0 0\nnode osc sine 0 0\nnode env envelope 0 0\n"
    "set env.attack 0.001\nset env.sustain 1\nset env.release 3\nnode vca multiply 0 0\nnode out audio_out 0 0\nwire keys.freq osc.freq\nwire keys.gate env.gate\n"
    "wire osc.out vca.a\nwire env.out vca.b\nwire vca.out out.left\n";
  CHECK(p.graph.parse("fingers",text) == "");
  p.engine.activate(48000.0f);
  CHECK(p.compile().empty());
  auto midi = [&](int a, int b, int c) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI; event.channel = a; event.key = b; event.what = c;
    p.engine.note(event);
  };
  auto choose = [&](int AChannel, int AWhat, int AValue) { midi(0xb0 + AChannel,101,0); midi(0xb0 + AChannel,100,AWhat); midi(0xb0 + AChannel,6,AValue); };
  auto is = [&](float AWanted) {                  // the pitch, after a little while
    p.play(4);
    int count = 0;
    float before = p.last;
    for (int b=0; b<94; b++) {
      float left[256] = {0}, right[256] = {0};
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,256,p.knobs);
      for (float x : left) { if ((before < 0.0f) && (x >= 0.0f)) count++; before = x; }
    }
    p.last = before;
    const float hz = count * 48000.0f / (94 * 256);
    if (fabsf(hz - AWanted) >= 5.0f) printf("%.1f Hz, and not %.1f\n",hz,AWanted);
    return fabsf(hz - AWanted) < 5.0f;
  };
  auto quiet = [&]() { for (int i=0; i<16; i++) { midi(0xb0 + i,120,0); midi(0xe0 + i,0,64); } p.play(20); return p.engine.getNumPlaying() == 0; };
  p.play(20);
  midi(0xb1,6,30);                                // for nothing that has been chosen
  midi(0x91,69,127);
  midi(0xe1,127,127);
  CHECK(is(493.9f));                              // an ordinary channel
  midi(0xe0,127,127);                             // of another one
  CHECK(is(493.9f));
  CHECK(quiet());

  choose(0,6,15);                                 // 15 fingers
  midi(0x91,69,127);
  midi(0xe1,0,80);                                // a quarter of 48
  CHECK(is(880.0f));
  midi(0xe2,0,127);                               // another finger
  CHECK(is(880.0f));
  midi(0xe0,127,127);                             // all of them, two semitones
  CHECK(is(987.8f));
  midi(0xe0,0,64);
  midi(0x81,69,0);                                // it is up, and rings on. the channel is for another one now
  midi(0xe1,0,64);
  CHECK(is(880.0f));
  CHECK(quiet());

  midi(0xb0,64,127);                              // the pedal is for all
  midi(0x93,69,127);
  midi(0x83,69,0);
  p.play(700);                                    // longer than the release
  CHECK(p.engine.getNumPlaying() == 1);
  midi(0xb0,64,0);
  p.play(2000);
  CHECK(p.engine.getNumPlaying() == 0);

  CHECK(p.graph.parse("fingers","smie-graph 1\nnode in audio_in 0 0\nnode out audio_out 0 0\nwire in.left out.left\n") == "");       // without notes, and back again
  CHECK(p.compile().empty());
  p.play(20);
  CHECK(p.graph.parse("fingers",text) == "");
  CHECK(p.compile().empty());
  p.play(20);
  midi(0x92,69,127);
  midi(0xe2,0,80);
  CHECK(is(880.0f));
  p.engine.reset();                               // the host has stopped
  midi(0x92,69,127);
  midi(0xe2,0,80);
  CHECK(is(880.0f));
  choose(5,0,24);                                 // for all fingers
  CHECK(is(622.3f));
  CHECK(quiet());
  choose(0,6,0);                                  // no fingers any more
  midi(0x91,69,127);
  midi(0xe1,127,127);
  CHECK(is(493.9f));
}

//----------------------------------------------------------------------

// notes: how many are playing, what they sound like, and changing the graph while they are held

static void testNotes(const std::string& AModules, const std::string& AExamples) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  CHECK(p.graph.parse("notes","smie-graph 1\nplugin voices 4\nnode keys notes 0 0\nnode osc sine 0 0\nnode env envelope 0 0\n"
    "set env.attack 0.01\nset env.sustain 1\nset env.release 0.05\nnode vca multiply 0 0\nnode out audio_out 0 0\nwire keys.freq osc.freq\nwire keys.gate env.gate\n"
    "wire osc.out vca.a\nwire env.out vca.b\nwire vca.out out.left\n") == "");
  p.engine.activate(48000.0f);
  CHECK(p.compile().empty());
  auto send = [&](SMIE_NoteEvent::Type type, int channel, int key, int what, float value) {
    SMIE_NoteEvent event;
    event.type = type; event.channel = channel; event.key = key; event.what = what; event.value = value;
    p.engine.note(event);
  };
  auto on = [&](int key) { send(SMIE_NoteEvent::ON,0,key,0,1.0f); };
  auto off = [&](int key) { send(SMIE_NoteEvent::OFF,0,key,0,0.0f); };
  auto midi = [&](int a, int b, int c) { send(SMIE_NoteEvent::MIDI,a,b,c,0.0f); };
  auto frequency = [&]() {                        // half a second, by counting
    int count = 0;
    float before = p.last;
    for (int b=0; b<94; b++) {
      float left[256] = {0}, right[256] = {0};
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,256,p.knobs);
      for (float x : left) { if ((before < 0.0f) && (x >= 0.0f)) count++; before = x; }
    }
    p.last = before;
    return count * 48000.0f / (94 * 256);
  };

  p.play(20);
  CHECK((p.peak == 0.0f) && (p.engine.getNumPlaying() == 0));

  on(69);
  CHECK(fabsf(frequency() - 440.0f) < 3.0f);
  CHECK(p.engine.getNumPlaying() == 1);
  CHECK(p.engine.isKeyDown(69) && !p.engine.isKeyDown(70));
  midi(0xe0,127,127);                             // two semitones up
  CHECK(fabsf(frequency() - 493.9f) < 3.0f);
  midi(0xe0,0,64);
  send(SMIE_NoteEvent::CHANGE,0,69,SMIE_NoteEvent::BEND,12.0f);
  CHECK(fabsf(frequency() - 880.0f) < 3.0f);

  // changing the graph doesn't stop the note, and there is no click

  p.clear();
  p.play(20);
  float normal = p.max_step;
  p.clear();
  for (int i=0; i<5; i++) {
    if (i & 1) p.graph.removeNode("extra");
    else p.graph.addNode("extra","noise");
    CHECK(p.compile().empty());
    p.play(5);
  }
  CHECK(p.max_step < normal * 1.02f);
  CHECK(p.engine.getNumPlaying() == 1);
  CHECK(p.peak > 0.9f);

  // the release is heard, then the voice is free. no clicks here either

  p.clear();
  off(69);
  p.play(2);
  CHECK(p.peak > 0.5f);
  CHECK(p.engine.getNumPlaying() == 1);
  p.play(40);
  CHECK((p.engine.getNumPlaying() == 0) && (p.last == 0.0f));
  CHECK(p.max_step < normal * 1.1f);

  // more notes than voices: the first one ends. a short fade, not a click

  for (int i=0; i<4; i++) on(40 + i);
  p.play(20);
  CHECK(p.engine.getNumPlaying() == 4);
  p.clear();
  on(50);
  p.play(2);
  CHECK(p.engine.getNumPlaying() == 4);
  CHECK(p.max_step < 0.2f);
  off(40);                                        // this one is already gone
  p.play(40);
  CHECK(p.engine.getNumPlaying() == 4);
  for (int i=0; i<200; i++) on(30 + (i % 50));    // all at the same time
  p.play(40);
  CHECK(p.engine.getNumPlaying() == 4);

  // the pedal, and all notes off

  midi(0xb0,64,127);
  midi(0xb0,123,0);
  p.play(40);
  CHECK(p.engine.getNumPlaying() == 4);
  midi(0xb0,64,0);
  p.play(40);
  CHECK(p.engine.getNumPlaying() == 0);
  midi(0x93,60,100);
  p.play(1);
  CHECK(p.engine.getNumPlaying() == 1);
  midi(0x92,60,0);                                // another channel
  p.play(40);
  CHECK(p.engine.getNumPlaying() == 1);
  midi(0x93,60,0);
  p.play(40);
  CHECK(p.engine.getNumPlaying() == 0);

  // from the window

  SMIE_NoteEvent event;
  event.key = 60;
  event.value = 1.0f;
  CHECK(p.engine.sendNote(event));
  p.play(1);
  CHECK(p.engine.getNumPlaying() == 1);
  p.engine.reset();
  int sent = 0;
  while (p.engine.sendNote(event)) sent++;
  CHECK(sent == SMIE_ENGINE_NOTES);
  p.play(1);
  p.engine.reset();

  // the example. with an echo after the voices, it is still heard when they have ended

  Player q;
  q.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  q.load(AExamples + "/instruments/synth.graph");
  q.setKnobs();
  q.engine.activate(48000.0f);
  CHECK(q.compile().empty());
  event.key = 57;
  q.engine.note(event);
  q.play(30);
  CHECK((q.peak > 0.05f) && (q.peak < 1.0f));
  event.type = SMIE_NoteEvent::OFF;
  q.engine.note(event);
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  while (q.engine.getNumPlaying() > 0) q.play(1);
  q.clear();
  q.play(60);
  CHECK(q.peak > 0.002f);
  event.type = SMIE_NoteEvent::ON;
  for (int i=0; i<8; i++) { event.key = 50 + i; q.engine.note(event); }
  start = std::chrono::steady_clock::now();
  q.play(188);
  double ms = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now() - start).count();
  CHECK(q.engine.getNumPlaying() == 8);
  CHECK(q.engine.getNumBroken() == 0);
  printf("live: one second of the synth with 8 notes took %.0f ms\n",ms);
}

//----------

// values on a container are heard at once, by everything that uses them. and by knobs

static void testContainer(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  SMIE_Module as_signal;
  CHECK(as_signal.parse("as_signal.mod","module as_signal\nin param x\nout signal out\nsample:\n  out = x;\n") == "");
  CHECK(p.library.add(as_signal) == "");
  CHECK(p.graph.parse("box","smie-graph 2\nnode box container 0 0\npin box in param amount = 0.25 min 0 max 1\npin box out signal a\npin box out signal b\n"
    "node one as_signal 0 0 box\nnode two as_signal 0 0 box\nnode out audio_out 0 0\n"
    "wire box.amount one.x\nwire box.amount two.x\nwire one.out box.a\nwire two.out box.b\nwire box.a out.left\nwire box.b out.right\n") == "");
  float left[64], right[64];
  auto play = [&]() {
    for (int b=0; b<30; b++) {
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,64,p.knobs);
    }
  };
  p.engine.activate(48000.0f);
  CHECK(p.compile().empty());
  play();
  CHECK((left[63] == 0.25f) && (right[63] == 0.25f));
  p.values["box.amount"]->store(0.5f);
  play();
  CHECK((left[63] == 0.5f) && (right[63] == 0.5f));
  p.graph.knobs.push_back({"box","amount","Amount"});
  CHECK(p.compile().empty());
  p.knobs[0] = 0.75f;
  play();
  CHECK((left[63] == 0.75f) && (right[63] == 0.75f));
}

//----------

// what the window can see

static void testMeters(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  float left[64], right[64];
  auto play = [&](int blocks, float level) {
    for (int b=0; b<blocks; b++) {
      for (int i=0; i<64; i++) left[i] = right[i] = level;
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,64,p.knobs);
    }
  };
  p.engine.activate(48000.0f);
  CHECK(p.graph.parse("m","smie-graph 1\nnode in audio_in 0 0\nnode m meter 0 0\nnode out audio_out 0 0\nwire in.left m.in\nwire m.out out.left\n") == "");
  CHECK(p.compile().empty());
  play(30,0.1f);
  CHECK(fabsf(p.values["m.s.level"]->load() - 2.0f / 3.0f) < 0.01f);      // -20 dB of 60
  CHECK(fabsf(left[63] - 0.1f) < 1e-6f);
  play(30,1.0f);
  CHECK(p.values["m.s.level"]->load() > 0.99f);
  play(5000,0.0f);
  CHECK(p.values["m.s.level"]->load() == 0.0f);

  // in voices: the loudest one, and nothing when there are none

  CHECK(p.graph.parse("m","smie-graph 1\nnode keys notes 0 0\nnode e envelope 0 0\nset e.sustain 0.5\nset e.release 0.01\nnode out audio_out 0 0\nwire keys.gate e.gate\nwire e.out out.left\n") == "");
  CHECK(p.compile().empty());
  play(30,0.0f);
  CHECK(p.values["e.s.value"]->load() == 0.0f);
  SMIE_NoteEvent event;
  event.key = 60;
  event.value = 1.0f;
  p.engine.note(event);
  play(1000,0.0f);
  CHECK(fabsf(p.values["e.s.value"]->load() - 0.5f) < 0.02f);
  event.type = SMIE_NoteEvent::OFF;
  p.engine.note(event);
  play(100,0.0f);
  CHECK(p.values["e.s.value"]->load() == 0.0f);
}

//----------

// signals that go to params, math that becomes a param, and what the window can see

// a canvas that counts, and remembers

struct Drawn {
  int lines = 0, fills = 0, texts = 0, bad = 0;
  float top = 1e9f, bottom = -1e9f;
  std::string text;
  int pushed = 0, curves = 0, gradients = 0, pixels = 0;
  std::vector<int> pictures;

  void check(const float* AValues, int ACount) { for (int i=0; i<ACount; i++) if (!std::isfinite(AValues[i])) bad++; }
};

static SMIE_Canvas makeCanvas(Drawn* ADrawn) {
  SMIE_Canvas c = {};
  c.user   = ADrawn;
  c.color  = [](void*, float, float, float, float) {};
  c.theme  = [](void*, int, float) {};
  c.width  = [](void*, float) {};
  c.begin  = [](void* u) { ((Drawn*)u)->top = 1e9f; ((Drawn*)u)->bottom = -1e9f; };
  c.to     = [](void* u, float x, float y) {
    Drawn* d = (Drawn*)u;
    if (!std::isfinite(x) || !std::isfinite(y)) d->bad++;
    d->top = fminf(d->top,y);
    d->bottom = fmaxf(d->bottom,y);
  };
  c.move   = c.to;
  c.stroke = [](void* u) { ((Drawn*)u)->lines++; };
  c.fill   = [](void* u) { ((Drawn*)u)->fills++; };
  c.text   = [](void* u, float, float, float, int, const char* t) { ((Drawn*)u)->texts++; ((Drawn*)u)->text = t; };
  c.curve  = [](void* u, float a, float b, float c, float d, float e, float f) { const float v[] = { a, b, c, d, e, f }; ((Drawn*)u)->check(v,6); ((Drawn*)u)->curves++; };
  c.close  = c.hole = [](void*) {};
  c.ends   = c.blend = [](void*, int) {};
  c.push   = [](void* u) { ((Drawn*)u)->pushed++; };
  c.pop    = [](void* u) { if (--((Drawn*)u)->pushed < 0) ((Drawn*)u)->bad++; };
  c.shift  = c.scale = [](void* u, float x, float y) { const float v[] = { x, y }; ((Drawn*)u)->check(v,2); };
  c.turn   = c.alpha = [](void* u, float x) { ((Drawn*)u)->check(&x,1); };
  c.clip   = [](void* u, float x, float y, float w, float h) { const float v[] = { x, y, w, h }; ((Drawn*)u)->check(v,4); };
  c.gradient = [](void* u, int, const float* v) { ((Drawn*)u)->check(v,6); ((Drawn*)u)->gradients++; };
  c.text_width = [](void*, float size, const char* t) { return size * 0.5f * (float)strlen(t); };
  c.picture = [](void* u, int which, const float* part, const float* place, int) { ((Drawn*)u)->check(part,4); ((Drawn*)u)->check(place,4); ((Drawn*)u)->pictures.push_back(which); };
  c.picture_size = [](void*, int which, float* w, float* h) { *w = (which < 0) ? 0.0f : 100.0f; *h = (which < 0) ? 0.0f : 400.0f; };
  c.pixels = [](void* u, const unsigned int* p, int w, int h, const float* place, int) { ((Drawn*)u)->check(place,4); if ((p[0] >> 24) == 255) ((Drawn*)u)->pixels += w * h; };
  return c;
}

// the unit gfx, and pictures from files

static void testGfxUnit(const std::string& AModules) {
  char temp[] = "/tmp/smie_gfx_XXXXXX";
  CHECK(mkdtemp(temp) != nullptr);
  const std::string ATemp = temp;
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  p.engine.activate(48000.0f);
  float left[64], right[64];
  auto draw = [&](const char* AName, float ATime, float AWidth=320.0f) {
    Drawn drawn;
    SMIE_Canvas canvas = makeCanvas(&drawn);
    canvas.time = ATime;
    CHECK(p.engine.draw(AName,&canvas,AWidth,200.0f));
    CHECK((drawn.bad == 0) && (drawn.pushed == 0) && (drawn.fills + drawn.lines + (int)drawn.pictures.size() + drawn.pixels > 0));
    return drawn;
  };

  // all the pages of the gallery use all of the functions

  std::string graph = "smie-graph 1\nnode g gallery 0 0\nnode n needle 0 0\nnode w waterfall 0 0\nnode c plasma 0 0\nnode k noise 0 0\nnode out audio_out 0 0\nwire k.out n.in\nwire n.out w.in\nwire w.out c.in\nwire c.out out.left\nset g.page ";
  for (int page=1; page<=6; page++) {
    CHECK(p.graph.parse("p",graph + std::to_string(page) + "\n") == "");
    CHECK(p.compile().empty());
    for (int i=0; i<2000; i++) {
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,64,p.knobs);
    }
    for (float time : { 0.0f, 0.3f, 7.7f, 12345.6f }) {
      Drawn drawn = draw("g",time);
      CHECK((page != 1) || (drawn.curves >= 14));
      CHECK((page != 3) || (drawn.gradients >= 5));
      CHECK((page != 5) || ((drawn.pictures == std::vector<int>({ 0, 0, 0, 0 })) && (drawn.pixels == 512)));
    }
  }
  CHECK(p.engine.getPicture(0) == "record.png");
  CHECK(p.engine.getPicture(1).empty() && p.engine.getPicture(-1).empty());
  for (float width : { 20.0f, 100.0f, 1000.0f }) {
    CHECK(draw("n",1.0f,width).gradients >= 2);
    CHECK(draw("w",1.0f,width).lines == 40);
    CHECK(draw("c",1.0f,width).pixels == 80 * 48);
  }

  // the user chooses another picture, the same one is only there once, and one can be beside the module

  SMIE_Module own, none;
  auto code = [](const std::string& AName) { return "\ninclude:\n  static void " + AName + "(const gfx_canvas* gfx, int a) { gfx_picture(a,0,0,1,1); gfx_line(0,0,1,1); }\ngfx:\n  " + AName + "(gfx,one);\n  " + AName + "(gfx,other);\n"; };
  SMIE_WriteFile(ATemp + "/beside.png","x");
  CHECK(own.parse(ATemp + "/own.mod","module own\npicture one = beside.png\npicture other = \"with a space.png\"" + code("first")) == "");
  CHECK(none.parse(ATemp + "/none.mod","module none\npicture one\npicture other" + code("second")) == "");
  p.library.add(own);
  p.library.add(none);
  CHECK(p.graph.parse("p","smie-graph 1\nnode a own 0 0\nnode b none 0 0\nnode c own 0 0\nfile c one \"mine.jpg\"\nfile b other \"mine.jpg\"\nnode out audio_out 0 0\n") == "");
  CHECK(p.compile().empty());
  CHECK((p.engine.getPicture(0) == ATemp + "/beside.png") && (p.engine.getPicture(1) == "with a space.png") && (p.engine.getPicture(2) == "mine.jpg") && p.engine.getPicture(3).empty());
  CHECK(draw("a",0.0f).pictures == std::vector<int>({ 0, 1 }));
  CHECK(draw("b",0.0f).pictures == std::vector<int>({ -1, 2 }));
  CHECK(draw("c",0.0f).pictures == std::vector<int>({ 2, 1 }));
  std::error_code ec;
  std::filesystem::remove(ATemp + "/beside.png",ec);
  std::filesystem::remove(ATemp,ec);

  // a unit that only draws isn't in the code when nobody looks

  SMIE_Module mute;
  CHECK(mute.parse("mute.mod","module mute\nuses gfx\nout signal out\nsample:\n  out = 0.0f;\n") == "");
  p.library.add(mute);
  CHECK(p.graph.parse("p","smie-graph 1\nnode a mute 0 0\nnode out audio_out 0 0\nwire a.out out.left\n") == "");
  CHECK(p.compile().empty());
}

static void testGfx(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  float left[64], right[64];
  int time = 0;
  auto play = [&](int blocks, float level) {
    for (int b=0; b<blocks; b++) {
      for (int i=0; i<64; i++) left[i] = right[i] = level * sinf(6.2831853f * (float)(time++ % 48) / 48.0f);
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,64,p.knobs);
    }
  };
  auto draw = [&](const char* AName) {
    Drawn drawn;
    SMIE_Canvas canvas = makeCanvas(&drawn);
    CHECK(p.engine.draw(AName,&canvas,200.0f,100.0f));
    CHECK((drawn.bad == 0) && (drawn.lines > 0));
    return drawn;
  };
  p.engine.activate(48000.0f);
  CHECK(p.graph.parse("p","smie-graph 1\nnode in audio_in 0 0\nnode a scope 0 0\nnode b chart 0 0\nset b.low -1\nnode c spectrum 0 0\nnode k number 0 0\nset k.value 0.25\nnode d dial 0 0\nnode g gain 0 0\nnode out audio_out 0 0\n"
    "wire in.left a.in\nwire a.out b.in\nwire b.out c.in\nwire c.out g.in\nwire k.out d.value\nwire d.out g.gain\nwire g.out out.left\n") == "");
  CHECK(p.compile().empty());

  // before anything has been played

  for (const char* name : { "a", "b", "c", "d" }) draw(name);
  Drawn none;
  SMIE_Canvas canvas = makeCanvas(&none);
  CHECK(!p.engine.draw("g",&canvas,100.0f,100.0f) && !p.engine.draw("nobody",&canvas,100.0f,100.0f));

  // a wave of half the height, and 1000 Hz

  play(2000,0.5f);
  Drawn wave = draw("a");
  CHECK((fabsf(wave.top - 26.5f) < 2.5f) && (fabsf(wave.bottom - 73.5f) < 2.5f));
  Drawn chart = draw("b");
  CHECK((fabsf(chart.top - 26.5f) < 2.0f) && (fabsf(chart.bottom - 73.5f) < 2.0f) && (chart.texts == 1));
  Drawn freqs = draw("c");
  CHECK(fabsf(freqs.top - 100.0f * 6.0f / 90.0f) < 2.0f);
  CHECK(draw("d").text == "25");                        // what is connected to it

  // one that tries to change something isn't compiled, and the error is in the .mod file

  SMIE_Module wrong;
  CHECK(wrong.parse("wrong.mod","module wrong\nin signal in\nstate:\n  float x;\nsample:\n  s.x = in;\ngfx:\n  gfx_line(0,0,1,1);\n  s.x = 1.0f;\n") == "");
  p.library.add(wrong);
  p.graph.addNode("w","wrong");
  SMIE_Strings errors = p.compile();
  CHECK(!errors.empty() && (errors[0].find("wrong.mod:9") != std::string::npos));

  // for each note: the one that was played last

  CHECK(p.graph.parse("p","smie-graph 1\nnode keys notes 0 0\nnode b chart 0 0\nset b.high 127\nnode x multiply 0 0\nnode out audio_out 0 0\nwire keys.velocity b.in\nwire b.out x.a\nwire keys.gate x.b\nwire x.out out.left\n") == "");
  CHECK(p.compile().empty());
  play(200,0.0f);
  for (int key : { 60, 64 }) {
    SMIE_NoteEvent event;
    event.id = key;
    event.key = key;
    event.value = (key == 60) ? 0.25f : 0.75f;
    p.engine.note(event);
    play(20,0.0f);
    CHECK(draw("b").text == ((key == 60) ? "0" : "1"));
  }

  // history is there once. it shows the last note, not both together, and goes on when there are new ones

  CHECK(p.graph.parse("p","smie-graph 1\nnode keys notes 0 0\nnode b history 0 0\nset b.time 0.5\nnode out audio_out 0 0\nwire keys.velocity b.in\nwire keys.gate out.left\n") == "");
  CHECK(p.compile().empty());
  auto note = [&](int AKey, float AVelocity) {        // 0 = off
    SMIE_NoteEvent event;
    event.type = (AVelocity > 0.0f) ? SMIE_NoteEvent::ON : SMIE_NoteEvent::OFF;
    event.id = AKey;
    event.key = AKey;
    event.value = AVelocity;
    p.engine.note(event);
  };
  note(60,0.0f);
  note(64,0.0f);
  play(50,0.0f);
  CHECK(draw("b").text == "0.00");
  note(60,1.0f);
  play(100,0.0f);
  CHECK(draw("b").text == "1.00");
  note(64,0.25f);
  play(100,0.0f);
  Drawn both = draw("b");
  CHECK((both.text == "0.25") && (both.top < 5.0f) && (both.bottom > 95.0f));     // 0, 1 and 0.25 are all there
  note(64,0.0f);
  play(50,0.0f);
  CHECK(draw("b").text == "1.00");
}

//----------

static void testSignalToParam(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  float left[64], right[64];
  auto play = [&](int blocks, float level) {
    for (int b=0; b<blocks; b++) {
      for (int i=0; i<64; i++) left[i] = right[i] = level;
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,64,p.knobs);
    }
  };
  auto load = [&](const char* AText) { return (p.graph.parse("p",std::string("smie-graph 1\n") + AText) == "") && p.compile().empty(); };
  SMIE_Module as_signal;
  CHECK(as_signal.parse("as_signal.mod","module as_signal\nin param x min -100 max 100\nout signal out\nsample:\n  out = x;\n") == "");
  p.library.add(as_signal);
  p.engine.activate(48000.0f);

  // the value from the block before, inside min and max

  CHECK(load("node in audio_in 0 0\nnode x as_signal 0 0\nnode k smooth 0 0\nset k.time 1\nnode out audio_out 0 0\nwire in.left k.in\nwire k.out x.x\nwire x.out out.left\n"));
  play(100,0.25f);
  CHECK(fabsf(left[63] - 0.25f) < 1e-4f);
  CHECK(fabsf(p.values["x.v.x"]->load() - 0.25f) < 1e-4f);
  CHECK(load("node in audio_in 0 0\nnode g gain 0 0\nnode big number 0 0\nset big.value 1000\nnode m multiply 0 0\nnode one number 0 0\nset one.value 1\nnode out audio_out 0 0\n"
    "wire in.left m.a\nwire big.out m.b\nwire m.out g.gain\nwire one.out g.in\nwire g.out out.left\n"));
  play(200,0.5f);
  CHECK(p.values["g.v.gain"]->load() == 2.0f);          // 500, but the max is 2
  play(200,-0.5f);
  CHECK(p.values["g.v.gain"]->load() == 0.0f);

  // a loop is ok, because of that

  CHECK(load("node x as_signal 0 0\nnode one number 0 0\nset one.value 0.001\nnode a add 0 0\nnode out audio_out 0 0\nwire one.out a.a\nwire x.out a.b\nwire a.out x.x\nwire x.out out.left\n"));
  play(20,0.0f);
  float first = p.values["x.v.x"]->load();
  play(100,0.0f);
  CHECK(fabsf(p.values["x.v.x"]->load() - first - 0.1f) < 1e-3f);

  // only params in: no waiting, the first sample is right. pressure to detune, the way it was asked for

  CHECK(load("node keys notes 0 0\nnode sc scale 0 0\nset sc.to_low 0.1\nset sc.to_high 0.5\nnode saws1 saws 0 0\nnode x as_signal 0 0\nnode out audio_out 0 0\n"
    "wire keys.pressure sc.in\nwire sc.out saws1.detune\nwire sc.out x.x\nwire keys.freq saws1.freq\nwire saws1.left out.right\nwire x.out out.left\n"));
  play(200,0.0f);
  SMIE_NoteEvent event;
  event.id = 1;
  event.key = 60;
  event.value = 1.0f;
  p.engine.note(event);
  play(1,0.0f);
  CHECK(fabsf(left[0] - 0.1f) < 1e-6f);
  event.type = SMIE_NoteEvent::CHANGE;
  event.what = 1;
  event.value = 0.5f;
  p.engine.note(event);
  play(1,0.0f);
  CHECK(fabsf(left[0] - 0.3f) < 1e-6f);
  CHECK(fabsf(p.values["saws1.v.detune"]->load() - 0.3f) < 1e-6f);

  // without notes: what doesn't need one can still be seen

  event.type = SMIE_NoteEvent::OFF;
  p.engine.note(event);
  play(1000,0.0f);
  CHECK(load("node keys notes 0 0\nnode k knob 0 0\nset k.value 0.25\nnode n number 0 0\nnode saws1 saws 0 0\nnode out audio_out 0 0\n"
    "wire k.out n.value\nwire n.out saws1.detune\nwire keys.freq saws1.freq\nwire saws1.left out.left\n"));
  play(500,0.0f);
  CHECK((p.values["n.v.value"]->load() == 0.25f) && (p.values["saws1.v.detune"]->load() == 0.25f));
  CHECK(std::isnan(p.values["saws1.v.freq"]->load()) && (p.engine.getNumPlaying() == 0));

  // from the voices to something they share: added together

  CHECK(load("node keys notes 0 0\nnode e envelope 0 0\nset e.attack 0.001\nset e.sustain 1\nnode x as_signal 0 0\nnode v voices 0 0\nnode one add 0 0\nnode d as_signal 0 0\nnode out audio_out 0 0\n"
    "wire keys.gate e.gate\nwire e.out v.left\nwire v.left_out one.a\nwire one.out d.x\nwire d.out out.left\n"));
  event.type = SMIE_NoteEvent::ON;
  event.value = 1.0f;
  for (int i=0; i<3; i++) { event.id = 10 + i; event.key = 60 + i; p.engine.note(event); }
  play(300,0.0f);
  float sum = p.values["d.v.x"]->load();
  CHECK((sum > 2.9f) && (sum < 4.1f));
}

//----------

// a knob that is turned for one note, and which notes are finished. low keys are heard to the left

static void testNoteKnobs(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  SMIE_Module pick;
  CHECK(pick.parse("pick.mod","module pick\nin param freq\nin param gate\nin param line = 2 min 0 max 4\nin param curve = 100 min 10 max 1000 scale log\nin param from = 0\nout signal low\nout signal high\nsample:\n"
    "float x = (line + curve * 0.001f + from) * gate; low = (freq < 300.0f) ? x : 0.0f; high = (freq < 300.0f) ? 0.0f : x;\n") == "");
  CHECK(p.library.add(pick) == "");
  float left[64], right[64];
  auto play = [&](int blocks) {
    for (int b=0; b<blocks; b++) {
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      p.engine.process(in,out,64,p.knobs);
    }
  };
  auto note = [&](SMIE_NoteEvent::Type type, int id, int key, int what, float value) {
    SMIE_NoteEvent event;
    event.type = type; event.id = id; event.key = key; event.what = what; event.value = value;
    p.engine.note(event);
  };
  auto ended = [&]() {
    std::string text;
    SMIE_NoteEvent event;
    while (p.engine.getEnded(&event)) text += std::to_string(event.id) + ":" + std::to_string(event.key) + " ";
    return text;
  };
  auto start = [&](const std::string& mode) {
    CHECK(p.graph.parse("k","smie-graph 1\nplugin mode " + mode + "\nnode keys notes 0 0\nnode k knob 0 0\nset k.value 0\nnode pick pick 0 0\nnode all voices 0 0\nnode out audio_out 0 0\nnode vol gain 0 0\nset vol.gain 1\nnode volr gain 0 0\nset volr.gain 1\n"
      "wire keys.freq pick.freq\nwire keys.gate pick.gate\nwire k.out pick.from\nwire pick.low all.left\nwire pick.high all.right\nwire all.left_out vol.in\nwire all.right_out volr.in\nwire vol.out out.left\nwire volr.out out.right\n"
      "knob pick.line \"Line\"\nknob pick.curve \"Curve\"\nknob k.value \"From\"\nknob vol.gain \"Volume\"\n") == "");
    CHECK(p.compile().empty());
    p.setKnobs();
    play(100);
    p.engine.reset();
    ended();
  };
  const SMIE_NoteEvent::Type ON = SMIE_NoteEvent::ON, OFF = SMIE_NoteEvent::OFF, KNOB = SMIE_NoteEvent::KNOB;
  p.engine.activate(48000.0f);

  start("poly");
  note(ON,7,50,0,1.0f);
  note(ON,8,80,0,1.0f);
  play(4);
  CHECK((fabsf(left[63] - 2.1f) < 1e-3f) && (fabsf(right[63] - 2.1f) < 1e-3f));
  note(KNOB,8,80,0,0.25f);                        // a quarter of 0 to 4
  play(4);
  CHECK((fabsf(left[63] - 2.1f) < 1e-3f) && (fabsf(right[63] - 3.1f) < 1e-3f));
  note(KNOB,8,80,0,5.0f);                         // not more than all the way (and no sound is louder than 4)
  play(4);
  CHECK(fabsf(right[63] - 4.0f) < 1e-3f);
  note(KNOB,8,80,0,0.0f);
  note(KNOB,7,50,1,0.5f);                         // 100 * (1000 / 10) ^ 0.5
  play(4);
  CHECK((fabsf(left[63] - 3.0f) < 1e-3f) && (fabsf(right[63] - 2.1f) < 1e-3f));
  note(KNOB,7,50,2,0.5f);                         // a knob module that goes to the voices
  play(4);
  CHECK((fabsf(left[63] - 3.5f) < 1e-3f) && (fabsf(right[63] - 2.1f) < 1e-3f));
  CHECK(ended() == "");
  note(OFF,7,50,0,0.0f);
  play(10);
  CHECK(ended() == "7:50 ");
  note(KNOB,-1,80,0,0.25f);                       // by key
  play(4);
  CHECK(fabsf(right[63] - 3.1f) < 1e-3f);
  note(ON,9,50,0,1.0f);                           // a new note is not turned
  play(4);
  CHECK(fabsf(left[63] - 2.1f) < 1e-3f);
  note(KNOB,9,50,3,-0.25f);                       // not in the voices: the last note decides
  play(200);
  CHECK((fabsf(left[63] - 2.1f * 0.5f) < 0.02f));
  CHECK(p.compile().empty());                     // changing the graph keeps it
  play(200);
  CHECK((fabsf(left[63] - 2.1f * 0.5f) < 0.02f) && (fabsf(right[63] - 3.1f) < 0.02f));
  note(OFF,8,80,0,0.0f);
  note(OFF,9,50,0,0.0f);
  play(10);
  std::string text = ended();
  CHECK((text == "8:80 9:50 ") || (text == "9:50 8:80 "));

  for (const char* mode : { "mono", "legato" }) {
    start(mode);
    note(ON,1,50,0,1.0f);
    note(KNOB,1,50,0,0.25f);
    play(4);
    CHECK(fabsf(left[63] - 3.1f) < 1e-3f);
    note(ON,2,80,0,1.0f);
    play(4);
    CHECK((fabsf(right[63] - 2.1f) < 1e-3f) && (ended() == ""));     // the first is still held
    note(KNOB,1,50,0,-0.25f);                     // it changes while it isn't heard
    note(OFF,2,80,0,0.0f);
    play(4);
    CHECK((fabsf(left[63] - 1.1f) < 1e-3f) && (ended() == "2:80 "));
    note(OFF,1,50,0,0.0f);
    play(10);
    CHECK(ended() == "1:50 ");
  }

  // every note that starts ends exactly once, whatever happens

  srand(2);
  for (const char* mode : { "poly", "mono", "legato" }) {
    start(mode);
    std::map<int,int> count;
    std::vector<std::pair<int,int>> held;
    int wrong = 0;
    auto collect = [&]() {
      SMIE_NoteEvent event;
      while (p.engine.getEnded(&event)) if (--count[event.id] != 0) wrong++;
    };
    for (int i=0; i<5000; i++) {
      int what = rand() % 10;
      if (what < 5) {
        int key = 40 + rand() % 50;
        count[i] = 1;
        note(ON,i,key,0,1.0f);
        held.push_back({i,key});
      }
      else if ((what < 9) && !held.empty()) {
        int h = rand() % held.size();
        note(OFF,(rand() % 4) ? held[h].first : -1,held[h].second,0,0.0f);
        held.erase(held.begin() + h);
      }
      else {
        SMIE_NoteEvent event;
        event.type = SMIE_NoteEvent::MIDI;
        event.channel = 0xb0; event.key = 64; event.what = (rand() & 1) ? 127 : 0;
        p.engine.note(event);
      }
      if (rand() % 3) { play(1); collect(); }
    }
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = 0xb0; event.key = 64; event.what = 0;
    p.engine.note(event);
    for (auto& h : held) note(OFF,h.first,h.second,0,0.0f);
    play(20);
    collect();
    int left_over = 0;
    for (auto& c : count) if (c.second != 0) left_over++;
    CHECK(wrong == 0);
    CHECK(left_over == 0);
    CHECK(p.engine.getNumPlaying() == 0);
    if (wrong || left_over) printf("%s: %d wrong, %d never ended\n",mode,wrong,left_over);
  }
}

//----------

// one note at a time. what is heard is the pitch as a number, and how long since the note started

static void testMono(const std::string& AModules) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  SMIE_Module meter;
  CHECK(meter.parse("heard.mod","module heard\nin signal freq\nin signal gate\nout signal pitch\nout signal age\nstate:\nfloat age;\nsample:\n"
    "pitch = freq * 0.001f; s.age += 1.0f / sr; age = s.age * gate;\n") == "");
  CHECK(p.library.add(meter) == "");
  float left[64], right[64];
  auto play = [&](int blocks) {
    for (int b=0; b<blocks; b++) {
      const float* in[4] = { left, right, left, right };
      float* out[2] = { left, right };
      memset(left,0,sizeof(left));
      memset(right,0,sizeof(right));
      p.engine.process(in,out,64,p.knobs);
    }
  };
  auto pitch = [&]() { return 69.0f + 12.0f * log2f(left[63] / 0.44f); };
  auto age = [&]() { return right[63]; };
  auto note = [&](int key, bool on) {
    SMIE_NoteEvent event;
    event.type = on ? SMIE_NoteEvent::ON : SMIE_NoteEvent::OFF;
    event.key = key;
    event.value = 1.0f;
    p.engine.note(event);
  };
  auto midi = [&](int a, int b, int c) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = a; event.key = b; event.what = c;
    p.engine.note(event);
  };
  auto start = [&](const std::string& mode, float glide) {
    CHECK(p.graph.parse("mono","smie-graph 1\nplugin mode " + mode + "\nnode keys notes 0 0\nset keys.glide " + SMIE_FloatToText(glide) + "\nnode m heard 0 0\nnode out audio_out 0 0\n"
      "wire keys.freq m.freq\nwire keys.gate m.gate\nwire m.pitch out.left\nwire m.age out.right\n") == "");
    CHECK(p.compile().empty());
    play(20);
    p.engine.reset();
  };
  p.engine.activate(48000.0f);

  for (const char* mode : { "mono", "legato" }) {
    bool legato = (mode[0] == 'l');
    start(mode,0.0f);
    note(60,true);
    play(100);                                    // 0.13 seconds
    CHECK(fabsf(pitch() - 60.0f) < 0.01f);
    CHECK(age() > 0.12f);
    note(64,true);
    play(20);
    CHECK(p.engine.getNumPlaying() == 1);
    CHECK(fabsf(pitch() - 64.0f) < 0.01f);
    CHECK(legato ? (age() > 0.15f) : (age() < 0.03f));
    float before = age();
    note(67,true);
    note(64,false);                               // not the one that is heard
    play(20);
    CHECK(fabsf(pitch() - 67.0f) < 0.01f);
    note(67,false);                               // back to the first. it doesn't start again
    before = age();
    play(20);
    CHECK(fabsf(pitch() - 60.0f) < 0.01f);
    CHECK(age() > before);
    note(60,false);
    play(20);
    CHECK(p.engine.getNumPlaying() == 0);
    note(62,true);
    play(20);
    CHECK(age() < 0.03f);                         // a new one, in both
    midi(0xb0,64,127);
    note(62,false);
    play(20);
    CHECK(p.engine.getNumPlaying() == 1);         // the pedal
    note(65,true);
    play(20);
    CHECK((p.engine.getNumPlaying() == 1) && (fabsf(pitch() - 65.0f) < 0.01f));
    midi(0xb0,64,0);
    play(20);
    CHECK(p.engine.getNumPlaying() == 1);         // the key is still down
    note(65,false);
    play(20);
    CHECK(p.engine.getNumPlaying() == 0);
    for (int i=0; i<100; i++) note(20 + i,true);  // more than it can remember
    for (int i=99; i>=0; i--) { note(20 + i,false); play(1); }
    play(20);
    CHECK(p.engine.getNumPlaying() == 0);
  }

  // changing between them while playing. nothing may be left when all keys are up

  srand(1);
  for (int round=0; round<12; round++) {
    bool down[12] = {};
    for (int i=0; i<40; i++) {
      if ((i % 10) == 0) {
        const char* modes[] = { "poly", "mono", "legato" };
        p.graph.info.mode = modes[rand() % 3];
        CHECK(p.compile().empty());
      }
      int key = rand() % 12;
      down[key] = !down[key];
      note(60 + key,down[key]);
      play(rand() % 4);
    }
    for (int key=0; key<12; key++) if (down[key]) note(60 + key,false);
    play(20);
    CHECK(p.engine.getNumPlaying() == 0);
  }

  // glide

  for (const char* mode : { "poly", "mono", "legato" }) {
    start(mode,0.2f);
    note(60,true);
    play(1);
    CHECK(fabsf(pitch() - 60.0f) < 0.01f);        // nowhere to come from
    note(72,true);
    if (mode[0] == 'p') note(60,false);
    play(10);
    if (mode[0] != 'p') CHECK((pitch() > 60.5f) && (pitch() < 71.0f));
    play(300);                                    // 0.4 seconds
    CHECK(fabsf(pitch() - 72.0f) < 0.02f);
    note(60,false);
    note(72,false);
    play(20);
    note(60,true);
    play(1);
    if (mode[0] == 'l') CHECK(fabsf(pitch() - 60.0f) < 0.01f);    // only between notes that overlap
    else CHECK(pitch() > 70.0f);
    play(20);
    float before = pitch();
    CHECK(p.compile().empty());                   // changing the graph on the way
    play(20);
    CHECK(pitch() <= before + 0.001f);
  }
}

//----------

// one thread plays, another one changes the graph all the time

static void testThreads(const std::string& AModules, const std::string& AExamples) {
  Player p;
  p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
  p.load(AExamples + "/other/drone.graph");
  p.setKnobs();
  p.engine.activate(48000.0f);
  std::atomic<bool> stop { false };
  std::thread audio([&]() { while (!stop) { p.play(1); std::this_thread::yield(); } });
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  int count = 50;
  bool ok = true;
  for (int i=0; i<count; i++) {
    if (i & 1) p.graph.removeNode("extra");
    else p.graph.addNode("extra","delay");
    if (!p.compile().empty()) ok = false;
  }
  double ms = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now() - start).count();
  stop = true;
  audio.join();
  CHECK(ok);
  CHECK(p.peak > 0.1f);
  CHECK(p.peak < 1.5f);
  printf("live: compiled the drone %i times while playing, %.1f ms each\n",count,ms / count);
}

//----------------------------------------------------------------------

// a file that is only listened to: beside the graph, at the right speed, and without clicks when it changes

static void testListen() {
  Player p;
  std::shared_ptr<SMIE_Sound> sound = std::make_shared<SMIE_Sound>();
  sound->rate = 24000.0f;
  for (int i=0; i<24000; i++) sound->left.push_back(0.5f * sinf(6.2831853f * 100.0f * i / 24000.0f));
  p.play(4);
  CHECK((p.peak == 0.0f) && (p.engine.getTail() == 0.0f));
  p.engine.listen(sound);
  p.play(4);
  CHECK((p.peak > 0.49f) && (p.peak < 0.51f) && (p.engine.getTail() > 1e8f));
  for (int i=0; i<20; i++) { p.engine.listen(sound); p.play(3); }
  CHECK(p.max_step < 0.01f);                                 // it begins at 0. a sine with 100 Hz has 0.0065
  p.engine.listen(nullptr);
  p.play(2);
  p.peak = 0.0f;
  p.play(4);
  CHECK((p.peak == 0.0f) && (p.max_step < 0.01f) && (p.engine.getTail() == 0.0f));
  p.engine.listen(sound);
  p.play(48000 / 256 - 2);
  CHECK(p.engine.getTail() > 1e8f);
  p.play(4);
  CHECK(p.engine.getTail() == 0.0f);                         // over by itself
  p.engine.listen(sound);
  p.engine.listen(nullptr);
  p.engine.listen(sound);
  CHECK(sound.use_count() <= 4);
}

//----------------------------------------------------------------------

// a library that isn't part of c. test/run.sh has built it, and set LIBRARY_PATH and C_INCLUDE_PATH

static std::string findText(const std::string& AText, const std::string& AFind) {
  size_t pos = AText.find(AFind);
  return (pos == std::string::npos) ? "" : AText.substr(pos);
}

static void testLibrary(const char* AModules, const char* ALibrary) {
  const char* log = getenv("SMIETEST_LOG");
  if (!log) { printf("live: skipped the library\n"); return; }
  std::string text;
  {
    Player p;
    p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" });
    CHECK(p.library.loadDirectory(ALibrary).empty());
    p.load(std::string(ALibrary) + "/library.graph");
    p.setKnobs();
    CHECK(p.compile().empty());
    p.play(20,0.5f);
    CHECK(fabsf(p.last - 0.25f) < 0.001f);
    SMIE_ReadFile(log,&text);
    CHECK(text == "open\nopen\n");                      // one for each module, and not for each type
    CHECK(p.compile().empty());
    p.play(200,0.5f);
    CHECK(fabsf(p.last - 0.25f) < 0.001f);
  }
  SMIE_ReadFile(log,&text);
  int balance = 0, count = 0;
  std::istringstream lines(text);
  for (std::string line; std::getline(lines,line); count++) balance += (line == "open") ? 1 : -1;
  CHECK((count == 8) && (balance == 0));

  // what goes wrong, and where

  struct { const char* module; const char* error; } items[] = {
    { "link smie_isnt_here m\nout signal o\nsample:\n  o = 0.0f;\n",             "x.mod:2: the library smie_isnt_here isn't installed" },
    { "link :libsmie_isnt.a\nout signal o\nsample:\n  o = 0.0f;\n",              "x.mod:2: the library :libsmie_isnt.a isn't installed" },
    { "out signal o\ninclude:\n#include <smie_isnt.h>\nsample:\n  o = 0.0f;\n", "smie_isnt.h isn't there. if it belongs to a library" },
    { "out signal o\ninclude:\nfloat smie_isnt(float x);\nsample:\n  o = smie_isnt(0.0f);\n", "nothing is called smie_isnt." },
    { "package smie_isnt_here\nout signal o\nsample:\n  o = 0.0f;\n",          "x.mod:2: pkg-config can't find the package smie_isnt_here" },
    { "package smieneeds\nout signal o\nsample:\n  o = 0.0f;\n",               "x.mod:2: pkg-config can't find the package smieneeds, or another one" },
    { "package smieodd\nout signal o\ninclude:\n#include <smieodd.h>\ntables:\n  smietest* t;\nprepare:\n  tables.t = smietest_open(1.0f);\nclose:\n  smietest_close(tables.t);\nsample:\n  o = 0.0f;\n", "" },
    { "link smieplace\nout signal o\ninclude:\n#include <smieplace.h>\ntables:\n  smietest* t;\nprepare:\n  tables.t = smietest_open(1.0f);\nclose:\n  smietest_close(tables.t);\nsample:\n  o = 0.0f;\n", "" },
    { "link -lm\nout signal o\nsample:\n  o = sinf(1.0f);\n",                    "" }
  };
  for (const auto& item : items) {
    Player p;
    SMIE_Module module;
    CHECK(module.parse("x.mod","module a\n" + std::string(item.module)) == "");
    p.library.add(module);
    const char* folders = getenv("SMIETEST_FOLDERS");
    if (folders) p.library.link_folders = { std::string(folders) + "/odd place", std::string(folders) + "/odd" };
    p.graph.addNode("n","a");
    SMIE_Strings errors = p.compile();
    if (!item.error[0]) {
      CHECK(errors.empty());
      if (!errors.empty()) printf("got: %s\n",errors[0].c_str());
      continue;
    }
    CHECK((errors.size() == 1) && !findText(errors[0],item.error).empty());
    if (!errors.empty() && findText(errors[0],item.error).empty()) printf("got: %s\n",errors[0].c_str());
  }
}

//----------------------------------------------------------------------

// what is said when gcc, or a part of it, is missing

static bool contains(const std::string& AText, const std::string& APart) { return AText.find(APart) != std::string::npos; }

static void testGccErrors() {
  CHECK(contains(SMIE_Gcc::explain("sh: 1: gcc: not found\n"),"isn't installed"));
  CHECK(contains(SMIE_Gcc::explain("gcc: error trying to exec 'cc1': execvp: No such file or directory\n"),"a part of gcc"));
  CHECK(contains(SMIE_Gcc::explain("/tmp/patch.c:3:10: fatal error: math.h: No such file or directory\n"),"build-essential"));
  CHECK(contains(SMIE_Gcc::explain("/usr/bin/ld: cannot find crti.o: No such file or directory\n"),"build-essential"));
  CHECK(SMIE_Gcc::explain("/tmp/patch.c:3:10: fatal error: curl/curl.h: No such file or directory\n").empty());
  CHECK(SMIE_Gcc::explain("/usr/bin/ld: cannot find -lmagic\n").empty() && SMIE_Gcc::explain("patch.c:3:1: error: expected ';'\n").empty());
}

//----------

// the mod wheel in the examples: there is vibrato when it is up, and nothing else happens when it is down

static void testExpression(const std::string& AModules, const std::string& AExamples) {
  const char* names[] = { "banjo", "clouds", "epiano", "glass", "lead", "mael", "mouth", "pad", "parts", "phases", "players", "reeds", "samples", "saxophone", "singer", "skin", "slow", "sync", "synth", "tubes", "waves", "whistle" };
  auto send = [](Player* APlayer, int a, int b, int c) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = a; event.key = b; event.what = c;
    APlayer->engine.note(event);
  };
  for (const char* name : names) {
    std::vector<float> sound[2];
    for (int wheel=0; wheel<2; wheel++) {
      Player p;
      CHECK(p.library.loadPlaces({ AModules },{ std::string(AModules) + "/../units" }).empty());
      p.library.sound_folders = { AExamples + "/../sounds" };
      p.load(AExamples + "/instruments/" + name + ".graph");
      CHECK(p.graph.findNode("expression") >= 0);
      p.engine.activate(48000.0f);
      SMIE_Strings errors = p.compile();
      if (!errors.empty()) printf("%s: %s\n",name,errors[0].c_str());
      CHECK(errors.empty());
      p.setKnobs();
      p.play(20);
      send(&p,0xb0,1,wheel ? 127 : 0);
      send(&p,0x90,60,100);
      for (int b=0; b<380; b++) {
        float left[256] = {0}, right[256] = {0};
        const float* in[4] = { left, right, left, right };
        float* out[2] = { left, right };
        p.engine.process(in,out,256,p.knobs);
        sound[wheel].insert(sound[wheel].end(),left,left + 256);
      }
    }
    float peak[2] = {0}, step[2] = {0}, difference = 0.0f;
    for (size_t i=1; i<sound[0].size(); i++) {
      for (int w=0; w<2; w++) {
        peak[w] = fmaxf(peak[w],fabsf(sound[w][i]));
        step[w] = fmaxf(step[w],fabsf(sound[w][i] - sound[w][i-1]));
      }
      difference = fmaxf(difference,fabsf(sound[1][i] - sound[0][i]));
    }
    bool ok = (peak[0] > 0.01f) && (peak[1] > peak[0] * 0.5f) && (peak[1] < peak[0] * 2.0f) && (step[1] < step[0] * 2.0f) && (difference > peak[0] * 0.1f);
    if (!ok) printf("%s: peak %f %f, step %f %f, difference %f\n",name,peak[0],peak[1],step[0],step[1],difference);
    CHECK(ok);
  }
}

//----------

int main(int argc, char** argv) {
  if (argc != 4) return 1;
  testGccErrors();
  testSwap(argv[1]);
  testBroken(argv[1]);
  testTail(argv[1],argv[2]);
  testFingers(argv[1]);
  testNotes(argv[1],argv[2]);
  testContainer(argv[1]);
  testMeters(argv[1]);
  testMono(argv[1]);
  testSignalToParam(argv[1]);
  testGfx(argv[1]);
  testGfxUnit(argv[1]);
  testNoteKnobs(argv[1]);
  testListen();
  testLibrary(argv[1],argv[3]);
  testExpression(argv[1],argv[2]);
  testThreads(argv[1],argv[2]);
  printf("live: %i passed, %i failed\n",passed,failed);
  return failed ? 1 : 0;
}
