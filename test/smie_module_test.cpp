/*
  what the modules do to the sound: pitch, loudness, filters, how long a reverb is.
  and all of them with all kinds of values, to see that nothing breaks
  smie_module_test <modules dir> [cost]     cost: how much each module takes, in percent of one core
*/

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <set>
#include <unistd.h>
#include "graph/smie_container.h"
#include "graph/smie_copies.h"
#include "graph/smie_order.h"
#include "live/smie_engine.h"

static int failed = 0;
static int passed = 0;

static void check(bool AOk, const char* AText) {
  if (AOk) { passed++; return; }
  failed++;
  printf("FAILED: %s\n",AText);
}

#define CHECK(x) check((x),#x)

typedef std::vector<float> Sound;

static SMIE_Library library;

//----------------------------------------------------------------------

struct Player {

  SMIE_Graph        graph;
  SMIE_SharedValues values;
  SMIE_Engine       engine;
  float             knobs[32] = {0};
  Sound             left;
  Sound             right;
  Sound             more[14];     // the other outputs, after play(). empty if the graph has none

  // the nodes and wires of a graph. "in" is what comes in, and "out" what goes out

  Player(const std::string& AText, float ARate=48000.0f) {
    std::string error = graph.parse("test","smie-graph 1\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + AText);
    if (!error.empty()) { printf("%s\n",error.c_str()); failed++; }
    engine.activate(ARate);
    SMIE_Program* program = new SMIE_Program();
    SMIE_Strings errors = program->compile(graph,library,&values,ARate);
    for (const std::string& text : errors) { printf("%s\n",text.c_str()); failed++; }
    if (!errors.empty()) { delete program; return; }
    engine.play(program);
    play((int)ARate / 10);                          // it fades in
    engine.reset();
  }

  void set(const std::string& AName, float AValue) {
    if (values[AName]) values[AName]->store(AValue);
    else { printf("there is no %s\n",AName.c_str()); failed++; }
  }

  // the sound is kept in left and right

  void play(int ASamples, std::function<float(int)> AInput=nullptr, std::function<float(int)> ASide=nullptr) {
    std::vector<float> side(ASamples,0.0f);
    if (ASide) for (int i=0; i<ASamples; i++) side[i] = ASide(i);
    left.assign(ASamples,0.0f);
    right.assign(ASamples,0.0f);
    for (Sound& sound : more) if (!sound.empty()) sound.assign(ASamples,1.0f);       // something has to write there
    if (AInput) for (int i=0; i<ASamples; i++) left[i] = right[i] = AInput(i);
    for (int i=0; i<ASamples; i+=256) {
      int size = (ASamples - i < 256) ? ASamples - i : 256;
      const float* in[4] = { &left[i], &right[i], &side[i], &side[i] };
      float* out[16] = { &left[i], &right[i] };
      for (int j=0; j<14; j++) out[2 + j] = more[j].empty() ? nullptr : &more[j][i];
      engine.process(in,out,size,knobs,8);
    }
  }

};

// a hand with a mouse, in the picture of a module

struct Hand {
  Player*           player;
  std::string       node;
  float             w, h;
  SMIE_PictureMouse mouse;

  Hand(Player* APlayer, const std::string& ANode, float AWidth, float AHeight) : player(APlayer), node(ANode), w(AWidth), h(AHeight) {}

  void tell() {
    mouse.user = this;
    mouse.set_param = [](void* AUser, const char* AName, int, float AValue) { ((Hand*)AUser)->player->set(AName,AValue); };
    mouse.set_value = [](void* AUser, const char* AName, int, int AIndex, float AValue) { ((Hand*)AUser)->player->set(std::string(AName) + "." + std::to_string(AIndex),AValue); };
    player->engine.mouse(node,&mouse,w,h);
  }

  void press(float AX, float AY, bool AShift=false) { mouse.press(AX,AY,AShift,false); tell(); }
  void move(float AX, float AY, bool AShift=false)  { mouse.moveTo(AX,AY,AShift,false); tell(); }
  void release()                                    { mouse.release(); tell(); }
  void click(float AX, float AY)                    { press(AX,AY); release(); }
  void twice(float AX, float AY)                    { click(AX,AY); press(AX,AY); mouse.clickAgain(); tell(); release(); }
  void drag(float AX, float AY, float AToX, float AToY, bool AShift=false) { press(AX,AY,AShift); move((AX + AToX) * 0.5f,(AY + AToY) * 0.5f,AShift); move(AToX,AToY,AShift); release(); }
};

//----------------------------------------------------------------------

static double dB(double A) { return 20.0 * log10(A + 1e-12); }

static double loudness(const Sound& A, size_t AFrom=0, size_t ATo=0) {
  if (ATo == 0) ATo = A.size();
  double sum = 0.0;
  for (size_t i=AFrom; i<ATo; i++) sum += (double)A[i] * A[i];
  return sqrt(sum / (ATo - AFrom));
}

static double average(const Sound& A) {
  double sum = 0.0;
  for (float x : A) sum += x;
  return sum / A.size();
}

static float largest(const Sound& A) {
  float most = 0.0f;
  for (float x : A) most = fmaxf(most,fabsf(x));
  return most;
}

static float largestStep(const Sound& A) {
  float most = 0.0f;
  for (size_t i=1; i<A.size(); i++) most = fmaxf(most,fabsf(A[i] - A[i - 1]));
  return most;
}

//----------

static bool isNear(double A, double B, double AMost) {
  if (fabs(A - B) <= AMost) return true;
  printf("%.3f should be %.3f\n",A,B);
  return false;
}

//----------

static double pitch(const Sound& A, double ARate=48000.0) {
  int count = 0;
  size_t first = 0, last = 0;
  for (size_t i=1; i<A.size(); i++) if ((A[i-1] < 0.0f) && (A[i] >= 0.0f)) { if (!count++) first = i; last = i; }
  return (count > 1) ? (count - 1) * ARate / (last - first) : 0.0;
}

// how loud one frequency is. 1 = a sine from -1 to 1

static double partial(const Sound& A, double AFrequency, double ARate=48000.0) {
  double a = 0.0, b = 0.0, total = 0.0;
  for (size_t i=0; i<A.size(); i++) {
    double window = 0.5 - 0.5 * cos(2.0 * M_PI * i / A.size());
    a += window * A[i] * cos(2.0 * M_PI * AFrequency * i / ARate);
    b += window * A[i] * sin(2.0 * M_PI * AFrequency * i / ARate);
    total += window;
  }
  return 2.0 * sqrt(a * a + b * b) / total;
}

static std::function<float(int)> sine(double AFrequency, double ALevel=0.5, double ARate=48000.0) {
  return [=](int i) { return (float)(ALevel * sin(2.0 * M_PI * AFrequency * i / ARate)); };
}

//----------------------------------------------------------------------

// what isn't a multiple of the frequency shouldn't be there: that is aliasing

static double aliasing(const std::string& AModule, const std::string& AOut) {
  Player p("node osc " + AModule + " 0 0\nset osc.freq 2637\nwire osc." + AOut + " out.left\n");
  p.play(4800);
  p.play(48000);
  double worst = 0.0;
  for (int k=8; k<60; k++) {
    double f = fmod(2637.0 * k,48000.0);
    if (f > 24000.0) f = 48000.0 - f;
    if (f < 8000.0) worst = fmax(worst,partial(p.left,f));
  }
  return dB(worst / partial(p.left,2637.0));
}

//----------

static void testWaves() {
  for (const char* name : { "saw", "pulse", "triangle", "sine" }) {
    Player p(std::string("node osc ") + name + " 0 0\nset osc.freq 440\nwire osc.out out.left\n");
    p.play(48000);
    CHECK(fabs(pitch(p.left) - 440.0) < 0.5);
    CHECK(fabs(average(p.left)) < 0.01);
    CHECK((largest(p.left) > 0.9f) && (largest(p.left) < 1.1f));
    printf("%-9s aliasing below 8 kHz at 2637 Hz: %.0f dB\n",name,aliasing(name,"out"));
  }
  CHECK(aliasing("pulse","out") < -30.0);
  CHECK(aliasing("triangle","out") < -60.0);

  // a narrow pulse still has its middle at 0. and width doesn't click

  Player p("node osc pulse 0 0\nset osc.width 0.1\nwire osc.out out.left\n");
  p.play(48000);
  CHECK(fabs(average(p.left)) < 0.01);
  CHECK(largest(p.left) > 1.5f);

  // seven saws, about as loud as one, and different on the two sides

  Player one("node osc saw 0 0\nwire osc.out out.left\n");
  Player seven("node osc saws 0 0\nwire osc.left out.left\nwire osc.right out.right\n");
  one.play(48000 * 5);
  seven.play(48000 * 5);
  double difference = dB(loudness(seven.left) / loudness(one.left));
  printf("saws      %.1f dB louder than saw, at most %.2f\n",difference,largest(seven.left));
  CHECK(fabs(difference) < 2.0);
  CHECK(fabs(dB(loudness(seven.left) / loudness(seven.right))) < 1.0);
  for (size_t i=0; i<one.left.size(); i++) seven.left[i] -= seven.right[i];
  CHECK(loudness(seven.left) > 0.2 * loudness(seven.right));
  Player mono("node osc saws 0 0\nset osc.width 0\nwire osc.left out.left\nwire osc.right out.right\n");
  mono.play(4800);
  CHECK(mono.left == mono.right);
}

//----------

static void testLadder() {
  auto level = [](float AResonance, double AFrequency) {
    Player p("node f ladder 0 0\nset f.resonance " + SMIE_FloatToText(AResonance) + "\nwire in.left f.in\nwire f.out out.left\n");
    p.play(48000,sine(AFrequency,0.01));
    return dB(partial(p.left,AFrequency) / 0.01);
  };
  printf("ladder    cutoff 1000: %.1f dB at 100 Hz, %.1f at 1000, %.1f at 4000, %.1f at 8000\n",level(0,100),level(0,1000),level(0,4000),level(0,8000));
  CHECK(fabs(level(0.0f,100.0)) < 0.5);
  CHECK(fabs(level(0.0f,1000.0) + 12.0) < 0.5);
  CHECK((level(0.0f,4000.0) - level(0.0f,8000.0) > 22.0));
  CHECK(level(0.9f,1000.0) > 6.0);
  CHECK(level(0.9f,100.0) > -10.0);

  // it whistles, at about the cutoff, and never gets loud

  Player p("node f ladder 0 0\nset f.resonance 1\nset f.drive 8\nwire in.left f.in\nwire f.out out.left\n");
  p.play(480,sine(500.0));
  p.play(48000);
  p.play(48000);
  printf("ladder    whistles at %.0f Hz, %.2f\n",pitch(p.left),largest(p.left));
  CHECK(fabs(pitch(p.left) - 1000.0) < 30.0);
  CHECK((largest(p.left) > 0.05f) && (largest(p.left) < 1.1f));
}

//----------

static void testReverb() {
  for (float rate : { 44100.0f, 96000.0f, 192000.0f }) {
    for (float size : { 0.1f, 0.6f, 1.0f }) {
      for (float time : { 0.5f, 2.5f }) {
        Player p("node r reverb 0 0\nset r.mix 1\nset r.damping 0\nset r.size " + SMIE_FloatToText(size) + "\nset r.time " + SMIE_FloatToText(time) +
          "\nwire in.left r.left\nwire r.left_out out.left\nwire r.right_out out.right\n",rate);
        p.play((int)(rate * time),[](int i) { return (i == 0) ? 1.0f : 0.0f; });

        // the time it takes to fall 60 dB, from how fast it falls in the middle

        size_t part = p.left.size() / 10;
        double fall = dB(loudness(p.left,part * 2,part * 3) / loudness(p.left,part * 7,part * 8));
        double found = time * 0.5 * 60.0 / fall;
        if (rate == 96000.0f) printf("reverb    size %.1f, time %.1f: %.2f s\n",size,time,found);
        CHECK(fabs(found / time - 1.0) < 0.2);
        CHECK(p.left != p.right);
      }
    }
  }

  // music through it is about as loud as before. mix = 0 is exactly what came in

  Player p("node n noise 0 0\nnode r reverb 0 0\nset r.mix 1\nwire n.out r.left\nwire r.left_out out.left\nwire r.right_out out.right\n");
  p.play(48000 * 5);
  p.play(48000 * 5);
  printf("reverb    %.1f dB compared to noise coming in\n",dB(loudness(p.left) / 0.577));
  CHECK(fabs(dB(loudness(p.left) / 0.577)) < 4.0);
  for (const char* name : { "reverb", "chorus" }) {
    Player dry(std::string("node r ") + name + " 0 0\nset r.mix 0\nwire in.left r.left\nwire r.left_out out.left\n");
    dry.play(9600,sine(300.0));
    float most = 0.0f;
    for (int i=0; i<9600; i++) most = fmaxf(most,fabsf(dry.left[i] - sine(300.0)(i)));
    CHECK(most < 1e-6f);
  }

  // silence is silence, and doesn't take more time than sound. (very small numbers can be slow)

  Player quiet("node r reverb 0 0\nset r.time 0.1\nwire in.left r.left\nwire r.left_out out.left\n");
  quiet.play(48000,sine(300.0));
  quiet.play(48000 * 10);
  quiet.play(48000);
  CHECK(largest(quiet.left) < 1e-9f);
}

//----------

static void testChorus() {
  Player p("node c chorus 0 0\nset c.mix 1\nwire in.left c.left\nwire c.left_out out.left\nwire c.right_out out.right\n");
  p.play(48000 * 5,sine(440.0));
  p.play(48000 * 5,sine(440.0));
  printf("chorus    %.1f dB, at most %.2f of 0.5\n",dB(loudness(p.left) / 0.35355),largest(p.left));
  CHECK(fabs(dB(loudness(p.left) / 0.35355)) < 4.0);
  CHECK(largestStep(p.left) < 0.1f);
  CHECK(p.left != p.right);
}

//----------

static void testCompressor() {
  auto change = [](float ALevel, const std::string& AMore) {
    Player p("node c compressor 0 0\nset c.release 1\nset c.attack 0.0001\n" + AMore + "wire in.left c.left\nwire c.left_out out.left\nwire c.right_out out.right\n");
    double level = pow(10.0,ALevel / 20.0);
    p.play(48000 * 3,sine(200.0,level));
    p.play(48000,sine(200.0,level));
    CHECK(p.left == p.right);
    return dB(partial(p.left,200.0) / level);
  };
  printf("compressor -40 dB: %.1f, -20 dB: %.1f, -8 dB: %.1f, 0 dB: %.1f\n",change(-40,""),change(-20,""),change(-8,""),change(0,""));
  CHECK(fabs(change(-40.0f,"")) < 0.1);
  CHECK(fabs(change(-8.0f,"") + 9.0) < 0.7);
  CHECK(fabs(change(0.0f,"") + 15.0) < 0.7);
  CHECK(fabs(change(-40.0f,"set c.gain 12\n") - 12.0) < 0.1);
  CHECK(fabs(change(0.0f,"set c.ratio 1\n")) < 0.1);
  CHECK(fabs(change(-21.0f,"set c.knee 0\n")) < 0.05);                    // a sharp corner, and a wide one
  CHECK(fabs(change(-20.0f,"set c.knee 0\n")) < 0.1);
  CHECK(fabs(change(-20.0f,"set c.knee 30\n") + 2.8) < 0.3);
  CHECK(fabs(change(0.0f,"set c.knee 30\n") + 15.0) < 0.7);
}

//----------

// the ones that are dragged in the picture

static void testEqualizer() {
  auto change = [](const std::string& AMore, double AFreq, float ARate=48000.0f) {
    Player p("node x equalizer 0 0\n" + AMore + "wire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n",ARate);
    auto tone = [=](int i) { return (float)(0.1 * sin(6.283185307179586 * AFreq * i / ARate)); };
    p.play((int)ARate,tone);
    p.play((int)ARate,tone);
    CHECK(p.left == p.right);
    return dB(partial(p.left,AFreq * 48000.0 / ARate) / 0.1);
  };
  for (double freq : { 30.0, 300.0, 3000.0, 15000.0 }) CHECK(fabs(change("",freq)) < 0.02);
  CHECK(fabs(change("set x.body 6\n",300.0) - 6.0) < 0.05);
  CHECK(fabs(change("set x.body -18\nset x.body_width 0.1\n",300.0) + 18.0) < 0.1);
  CHECK(fabs(change("set x.body 6\n",3000.0)) < 0.3);
  CHECK(fabs(change("set x.body 12\nset x.body_width 2\n",150.0) - 6.0) < 0.3);         // the width is where half of the dB are left
  CHECK(fabs(change("set x.body 12\nset x.body_width 2\n",600.0) - 6.0) < 0.3);
  CHECK(fabs(change("set x.low 9\n",20.0) - 9.0) < 0.3);
  CHECK(fabs(change("set x.low 9\n",90.0) - 4.5) < 0.1);
  CHECK(fabs(change("set x.high -9\nset x.high_freq 1000\n",15000.0) + 9.0) < 0.1);
  CHECK(fabs(change("set x.high -9\nset x.high_freq 1000\n",1000.0) + 4.5) < 0.1);
  CHECK(fabs(change("set x.low_cut 200\n",200.0) + 3.0) < 0.1);
  CHECK(fabs(change("set x.low_cut 200\n",50.0) + 24.0) < 0.3);
  CHECK(fabs(change("set x.high_cut 1000\n",1000.0) + 3.0) < 0.1);
  CHECK(change("set x.high_cut 1000\n",8000.0) < -36.0);
  CHECK(fabs(change("set x.bright 6\n",3500.0,96000.0f) - 6.0) < 0.05);
}

static void testEchoes() {
  auto click = [](const std::string& AMore, Player** AOut) {              // 120 beats in a minute, so a beat is 24000 samples
    Player* p = new Player("node x echoes 0 0\nset x.tone 20000\n" + AMore + "wire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p->play(96000,[](int i) { return (i == 100) ? 0.8f : 0.0f; });
    *AOut = p;
  };
  auto at = [](const Sound& ASound, int APlace) { return largest(Sound(ASound.begin() + APlace - 2,ASound.begin() + APlace + 3)); };
  Player* p;
  click("",&p);
  CHECK(isNear(at(p->left,100),0.8,0.001) && isNear(at(p->right,100),0.8,0.001));
  CHECK(isNear(at(p->left,18100),0.4,0.001) && (at(p->right,18100) < 0.0001f));         // left, right, left
  CHECK(isNear(at(p->right,36100),0.2,0.001) && (at(p->left,36100) < 0.0001f));
  CHECK(isNear(at(p->left,54100),0.1,0.001));
  CHECK(at(p->left,9100) < 0.0001f);
  delete p;
  click("set x.sides 0\nset x.beats 0.5\nset x.loud 1\nset x.again 0.25\nset x.dry 0\n",&p);
  CHECK((at(p->left,100) < 0.0001f) && (p->left == p->right));
  CHECK(isNear(at(p->left,12100),0.8,0.001) && isNear(at(p->left,24100),0.2,0.001) && isNear(at(p->left,36100),0.05,0.001));
  delete p;
  click("set x.again 1\n",&p);                                            // forever, but never louder
  CHECK(p->engine.getTail() > 1e8f);
  for (int i=0; i<20; i++) p->play(48000);
  CHECK((largest(p->left) < 0.41f) && (largest(p->left) + largest(p->right) > 0.39f));
  delete p;
  click("set x.tone 500\n",&p);
  CHECK(at(p->left,18100) < 0.1f);
  delete p;
}

static void testWhistleStops() {                                           // nobody blows any more while the pea is up, and the tone goes all the way down
  Player p("node x whistle 0 0\nset x.bend 1\nset x.pea 1\nset x.freq 10000\nset x.weight 0\nwire in.left x.breath\nwire x.out out.left\n");
  for (int i=0; i<40; i++) p.play(4800 + i * 200,[=](int j) { return (j < 2400 + i * 100) ? 1.5f : 0.0f; });
  CHECK((p.engine.getNumBroken() == 0) && (largest(p.left) < 3.0f));
}

static void testShaper() {
  auto shaped = [](const std::string& AMore, float ALevel) {
    Player p("node x shaper 0 0\n" + AMore + "wire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p.play(48000,sine(100.0,ALevel));
    p.play(48000,sine(100.0,ALevel));
    CHECK(p.left == p.right);
    return p.left;
  };
  CHECK(fabs(dB(partial(shaped("",0.001f),100.0) / 0.001) - 12.0) < 0.1);                // soft sounds only get louder
  CHECK(isNear(largest(shaped("set x.drive 36\nset x.hard 1\n",1.0f)),0.8,0.02));
  CHECK(largest(shaped("set x.drive 36\n",1.0f)) < 0.85f);
  Sound uneven = shaped("set x.top 1\nset x.bottom 0.2\nset x.drive 24\n",1.0f);        // different corners: the middle is still 0
  double sum = 0.0;
  for (float value : uneven) sum += value;
  CHECK(fabs(sum / uneven.size()) < 0.001);
  CHECK(partial(uneven,200.0) > 3.0 * partial(shaped("set x.drive 24\n",1.0f),200.0) + 0.001);
  Sound same = shaped("set x.mix 0\n",0.5f);
  CHECK(isNear(largest(same),0.5,0.0001) && (partial(same,300.0) < 0.0001));
  CHECK(partial(shaped("set x.hard 1\n",1.0f),700.0) > partial(shaped("set x.hard 0\n",1.0f),700.0));
}

//----------

// what a finger does with a sound. nothing, when the keyboard can't tell

static void testTouch() {
  Player p("plugin type generator\nplugin voices 1\nnode n notes 0 0\nnode a sine 0 0\nnode b sine 0 0\nset b.freq 6000\nnode m mix 0 0\nnode t touch 0 0\nwire a.out m.a\nwire b.out m.b\nwire m.out t.left\n"
    "wire t.left_out out.left\nwire m.out out.right\nwire n.freq a.freq\n");
  auto send = [&](SMIE_NoteEvent::Type AType, int AWhat, float AValue) {
    SMIE_NoteEvent event;
    event.type = AType; event.channel = 0; event.key = 57; event.what = AWhat; event.value = AValue;
    p.engine.note(event);
  };
  auto much = [&](double AFreq) { return dB(partial(p.left,AFreq) / partial(p.right,AFreq)); };
  send(SMIE_NoteEvent::ON,0,1.0f);
  p.play(48000);
  CHECK((largest(p.left) > 0.5f) && (p.left == p.right));
  send(SMIE_NoteEvent::CHANGE,SMIE_NoteEvent::PRESSURE,1.0f);
  p.play(48000); p.play(48000);
  CHECK(fabs(much(220.0) - 6.0) < 0.3);
  CHECK(fabs(much(6000.0) - 8.6) < 0.3);
  send(SMIE_NoteEvent::CHANGE,SMIE_NoteEvent::PRESSURE,0.0f);
  send(SMIE_NoteEvent::CHANGE,SMIE_NoteEvent::TIMBRE,0.3f);               // where the finger is at first is how it should sound
  p.play(48000); p.play(48000);
  CHECK((fabs(much(220.0)) < 0.05) && (fabs(much(6000.0)) < 0.05));
  send(SMIE_NoteEvent::CHANGE,SMIE_NoteEvent::TIMBRE,0.8f);
  p.play(48000); p.play(48000);
  CHECK((fabs(much(220.0)) < 1.0) && (fabs(much(6000.0) - 11.0) < 0.5));
  send(SMIE_NoteEvent::CHANGE,SMIE_NoteEvent::TIMBRE,0.05f);
  p.play(48000); p.play(48000);
  CHECK((fabs(much(220.0)) < 0.5) && (much(6000.0) < -4.5));
}

//----------

// lanes with blocks. a step is 6000 samples, and the wave is different everywhere, so it is easy to see where a sound comes from

static std::string blocks(int ALanes, const std::vector<std::array<float,4>>& ABlocks) {     // lane, step, length, amount
  std::vector<float> list(ALanes * 64,0.0f);
  for (const auto& b : ABlocks) for (int i=0; i<(int)b[2]; i++) list[(int)b[0] * 64 + (int)b[1] + i] = (i == 0) ? 0.1f + 0.9f * b[3] : 0.02f;
  std::string text = "values x block";
  for (float value : list) text += " " + SMIE_FloatToText(value);
  return text + "\n";
}

static void testTimeline() {
  auto wave = [](double i) { return (float)(0.4 * sin(i * 0.011 + i * i * 0.0000002)); };
  auto through = [&](const std::vector<std::array<float,4>>& ABlocks, std::function<float(int)> AInput, const std::string& AMore="") {
    auto p = std::make_shared<Player>("node x timeline 0 0\nset x.steps 16\n" + AMore + blocks(10,ABlocks) + "wire in.left x.left\nwire in.right x.right\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p->engine.setSong(120.0f,0.0,true);
    p->play(96000,AInput);
    CHECK(p->engine.getNumBroken() == 0);
    return p;
  };
  auto same = [&](const Sound& ASound, int AFrom, int ACount, std::function<double(double)> AWhere) {        // the first ms are soft
    double most = 0.0;
    for (int i=600; i<ACount-10; i++) most = fmax(most,fabs(ASound[AFrom + i] - wave(AWhere(i))));
    if (most > 0.02) printf("timeline: wrong by %.3f\n",most);
    return most < 0.02;
  };
  auto input = [&](int i) { return wave(i); };
  auto live = [](double i) { return i; };
  const int at = 24000;                                                   // step 4
  CHECK(same(through({},input)->left,0,96000,live));
  Sound sound = through({{0,4,3,0.6f}},input)->left;                      // the first step of it is live, and then it comes again
  CHECK(same(sound,0,at,live) && same(sound,at,6000,[=](double i) { return at + i; }) && same(sound,at + 6000,6000,[=](double i) { return at + i; }));
  CHECK(same(sound,at + 12000,6000,[=](double i) { return at + i; }) && same(sound,at + 18000,20000,[=](double i) { return at + 18000 + i; }));
  CHECK(largestStep(sound) < 0.05f);
  CHECK(same(through({{1,4,2,0}},input)->left,at,12000,[=](double i) { return at - i; }));
  CHECK(same(through({{3,4,2,0}},input)->left,at,12000,[=](double i) { return at + i * 0.5; }));
  CHECK(same(through({{4,4,2,0}},input)->left,at,12000,[=](double i) { return at - 12000 + i * 2.0; }));
  sound = through({{2,4,2,1}},input)->left;
  CHECK(same(sound,at,12000,[=](double i) { return at + i - i * i / 24000.0; }));
  CHECK(fabsf(sound[at + 11900] - sound[at + 11990]) < 0.006f);           // it stands still at the end
  CHECK(same(through({{0,4,3,0.6f},{1,4,3,0}},input)->left,at + 6000,6000,[=](double i) { return at - i; }));       // two at once: a piece that is backwards, again and again
  CHECK(same(through({{0,4,2,0.6f},{0,6,2,0.6f}},input)->left,at + 18000,6000,[=](double i) { return at + 12000 + i; }));       // two beside each other
  CHECK(same(through({{0,4,3,0.6f}},input,"values x mute 1\n")->left,0,96000,live));
  sound = through({{6,4,1,0.35f}},[](int) { return 0.5f; })->left;        // twice in the step
  CHECK(isNear(sound[at + 1400],0.5,0.001) && isNear(sound[at + 2900],0.0,0.001) && isNear(sound[at + 4400],0.5,0.001) && isNear(sound[at + 5900],0.0,0.001) && isNear(sound[at + 7000],0.5,0.001));
  sound = through({{7,4,4,0}},sine(3000.0,0.5))->left;                    // the filter closes
  auto part = [&](int AFrom) { return largest(Sound(sound.begin() + AFrom,sound.begin() + AFrom + 500)); };
  CHECK((part(at + 100) > 0.4f) && (part(at + 23000) < 0.01f) && (part(at + 26000) > 0.49f));
  sound = through({{5,4,2,0.5f}},input)->left;
  int still = 0;
  for (int i=at+1000; i<at+11000; i++) if (fabsf(sound[i] - sound[i + 1]) < 0.001f) still++;
  CHECK((still > 8500) && (still < 9900));
  for (int lane : { 8, 9 }) {                                             // only what is in the block rings on
    auto click = [=](int APlace) { return through({{(float)lane,4,1,1}},[=](int i) { return (i >= APlace) && (i < APlace + 20) ? 0.5f : 0.0f; }); };
    auto p = click(at + 3000);
    const int late = (lane == 8) ? at + 3000 + 18000 - 10 : at + 6000;
    CHECK(largest(Sound(p->left.begin() + late,p->left.end())) + largest(Sound(p->right.begin() + late,p->right.end())) > 0.01f);
    p = click(at + 9000);
    CHECK(largest(Sound(p->left.begin() + at + 9100,p->left.end())) < 0.0001f);
  }

  // everything at once, with all kinds of blocks

  srand(5);
  for (float rate : { 22050.0f, 48000.0f, 192000.0f }) for (int turn=0; turn<4; turn++) {
    std::vector<std::array<float,4>> list;
    for (int lane=0; lane<10; lane++) for (int step=rand()%4; step<30; step+=rand()%6+4) list.push_back({ (float)lane, (float)step, (float)(rand() % 4 + 1), (rand() % 11) * 0.1f });
    Player p("node x timeline 0 0\nset x.steps 32\nset x.peak 1\nset x.again 0.95\nset x.beats 0.125\n" + blocks(10,list) + "wire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n",rate);
    p.play((int)rate * 5,[](int) { return (float)rand() / RAND_MAX * 2.0f - 1.0f; });
    CHECK((p.engine.getNumBroken() == 0) && (largest(p.left) < 20.0f) && (largest(p.right) < 20.0f));
  }

  Player lanes("node x lanes 0 0\nset x.steps 16\n" + blocks(8,{{0,4,2,0.5f},{7,0,16,1}}) + "wire x.gate1 out.left\nwire x.ramp1 out.right\n");
  lanes.engine.setSong(120.0f,0.0,true);
  lanes.play(48000);
  CHECK((lanes.left[at - 10] == 0.0f) && isNear(lanes.left[at + 10],0.5,0.0001) && isNear(lanes.left[at + 11990],0.5,0.0001) && (lanes.left[at + 12010] == 0.0f));
  CHECK(isNear(lanes.right[at + 6000],0.5,0.001) && isNear(lanes.right[at + 11990],1.0,0.002) && (lanes.right[at + 12010] == 0.0f));

  // several patterns: the one that is chosen, also in the middle of a step, and some of them after each other. a pattern is 96000 samples here

  auto other = [](int APattern, float AAmount) {
    std::string text = blocks(8,{{0,0,16,AAmount}});
    return text.replace(text.find(" block ") + 6,0,std::to_string(APattern));
  };
  const std::string three = "node x lanes 0 0\nset x.steps 16\n" + blocks(8,{{0,0,16,0.2f}}) + other(2,0.4f) + other(8,0.8f) + "wire x.gate1 out.left\nwire x.ramp1 out.right\n";
  Player many(three);
  many.engine.setSong(120.0f,0.0,true);
  many.play(9000);
  CHECK(isNear(many.left[8990],0.2,0.0001));
  many.set("x.pattern",8.0f);
  many.play(9000);
  CHECK(isNear(many.left[8990],0.8,0.0001) && isNear(many.right[8990],18000.0 / 96000.0,0.001));
  many.set("x.pattern",3.0f);
  many.play(9000);
  CHECK(many.left[8990] == 0.0f);
  Player chain(three + "set x.pattern 8\nset x.chain 3\n");             // 8, 1, 2, and again
  chain.engine.setSong(120.0f,0.0,true);
  chain.play(96000 * 4);
  CHECK(isNear(chain.left[50000],0.8,0.0001) && isNear(chain.left[146000],0.2,0.0001) && isNear(chain.left[242000],0.4,0.0001) && isNear(chain.left[338000],0.8,0.0001));
  CHECK(isNear(chain.right[146000],50000.0 / 96000.0,0.001) && (chain.right[96010] < 0.01f));
  // one knob goes through them, and not the song. what the outputs give can be chosen

  Player knob("node x lanes 0 0\nset x.steps 16\nset x.follow 1\n" + blocks(8,{{0,4,4,0.5f},{1,15,1,1},{7,0,16,1}}) + "wire x.gate1 out.left\nwire x.ramp1 out.right\nnode y gain 0 0\nset y.gain 1\nwire x.gate2 y.in\n");
  auto at_place = [&](float APlace, float AGate, float ARamp) { knob.set("x.place",APlace); knob.play(4800); return isNear(knob.left[4790],AGate,0.0001) && isNear(knob.right[4790],ARamp,0.0001); };
  knob.engine.setSong(120.0f,0.0,true);
  CHECK(at_place(0.0f,0.0f,0.0f) && at_place(0.375f,0.5f,0.5f) && at_place(0.3125f,0.5f,0.25f) && at_place(0.51f,0.0f,0.0f) && at_place(1.0f,0.0f,0.0f));
  knob.set("x.gates",1.0f);
  knob.set("x.ramps",1.0f);
  CHECK(at_place(0.3125f,1.0f,0.75f));
  knob.set("x.ramps",2.0f);
  CHECK(at_place(0.3125f,1.0f,0.5f) && at_place(0.9f,0.0f,0.0f));
  knob.set("x.ramps",3.0f);
  CHECK(at_place(0.3125f,1.0f,0.5f) && at_place(0.9f,0.0f,0.5f));

  // keys: 36 is the lane at the top. with a controller for how much

  auto press = [](Player& APlayer, int AKey, float AVelocity) {
    SMIE_NoteEvent event;
    event.type = (AVelocity > 0.0f) ? SMIE_NoteEvent::ON : SMIE_NoteEvent::OFF; event.channel = 0; event.key = AKey; event.value = AVelocity;
    APlayer.engine.note(event);
  };
  Player hand("plugin type effect\nnode x lanes 0 0\nset x.steps 16\nset x.keys 1\n" + blocks(8,{{0,0,16,0.25f}}) + "wire x.gate1 out.left\nwire x.gate2 out.right\n");
  hand.engine.setSong(120.0f,0.0,true);
  hand.play(4800);
  CHECK(isNear(hand.left[4000],0.25,0.0001) && (hand.right[4000] == 0.0f));
  press(hand,36,0.75f);
  press(hand,37,0.5f);
  hand.play(4800);
  CHECK(isNear(hand.left[4000],0.75,0.01) && isNear(hand.right[4000],0.5,0.01));
  press(hand,36,0.0f);
  hand.play(4800);
  CHECK(isNear(hand.left[4000],0.25,0.0001) && isNear(hand.right[4000],0.5,0.01));
  hand.set("x.keys",2.0f);
  hand.play(4800);
  CHECK((hand.left[4000] == 0.0f) && isNear(hand.right[4000],0.5,0.01));
  hand.set("x.keys",0.0f);
  hand.play(4800);
  CHECK(isNear(hand.left[4000],0.25,0.0001) && (hand.right[4000] == 0.0f));

  // a key in the timeline: backwards from when it was hit. and the double one, for so long that it has to begin again

  Player glitch("plugin type effect\nnode x timeline 0 0\nset x.steps 16\nset x.keys 1\nwire in.left x.left\nwire x.left_out out.left\n");
  glitch.engine.setSong(120.0f,0.0,true);
  glitch.play(24064,input);
  press(glitch,37,1.0f);
  glitch.play(12000,[&](int i) { return wave(24064 + i); });
  CHECK(same(glitch.left,0,12000,[](double i) { return 24064.0 - i; }));
  press(glitch,37,0.0f);
  press(glitch,40,1.0f);
  glitch.play(96000,[&](int i) { return wave(i); });
  CHECK(same(glitch.left,48000,24000,[](double i) { return 24000.0 + 2.0 * i; }));

  // random blocks with the mouse. a lane that is off is left alone, and none at all takes them away

  Player dice("node x lanes 0 0\nset x.steps 32\n" + blocks(8,{{2,3,5,1}}) + "values x mute 0 0 1\nwire x.gate1 out.left\n");
  Hand mouse(&dice,"x",420,198);
  auto filled = [&](int ALane) { int n = 0; for (int i=0; i<64; i++) if (dice.values["x.block." + std::to_string(ALane * 64 + i)]->load() > 0.0f) n++; return n; };
  mouse.click(340,190);
  CHECK((filled(2) == 5) && (dice.values["x.seed.0"]->load() > 0.0f));
  int sum = 0;
  for (int turn=0; turn<40; turn++) { mouse.click(340,190); for (int lane=0; lane<8; lane++) if (lane != 2) sum += filled(lane); }
  CHECK((sum > 40 * 7 * 32 * 0.2) && (sum < 40 * 7 * 32 * 0.32));
  mouse.drag(340,190,420,190);
  CHECK(dice.values["x.chance.0"]->load() == 1.0f);
  mouse.click(7,5);                                                       // only the first one
  CHECK((filled(0) == 32) && (filled(1) < 32));
  mouse.click(40,5);
  CHECK((dice.values["x.mute.0"]->load() == 1.0f) && (filled(0) == 32));
  mouse.drag(340,190,200,190);
  mouse.click(340,190);
  CHECK((filled(0) == 32) && (filled(1) == 0) && (filled(7) == 0) && (filled(2) == 5));
  dice.play(96000);
  CHECK(dice.engine.getNumBroken() == 0);

  std::string text = blocks(10,{{0,4,3,0.6f}});
  text.replace(text.find(" block ") + 6,0,"2");
  Player second("node x timeline 0 0\nset x.steps 16\nset x.pattern 2\n" + text + "wire in.left x.left\nwire x.left_out out.left\n");
  second.engine.setSong(120.0f,0.0,true);
  second.play(96000,input);
  CHECK(same(second.left,at + 6000,6000,[=](double i) { return at + i; }));
}

//----------

// how long is it really heard, compared to what it says?

static void testTail() {
  struct Item { const char* text; const char* out; double least, most; };       // how much longer than it says is fine
  const Item items[] = {
    { "delay 0 0\nset x.time 0.4", "out", 0.99, 1.01 },
    { "reverb 0 0\nset x.time 1.5", "left_out", 0.7, 1.1 },
    { "reverb 0 0\nset x.time 4\nset x.damping 0", "left_out", 0.7, 1.1 },
    { "comb 0 0\nset x.feedback 0.95\nset x.damping 0", "out", 0.9, 1.1 },
    { "comb 0 0\nset x.feedback -0.5\nset x.freq 50\nset x.damping 0", "out", 0.8, 1.2 },
    { "resonator 0 0\nset x.ring 0.5", "out", 0.8, 1.1 },
    { "string 0 0\nset x.ring 1\nset x.bright 1", "out", 0.6, 1.1 },
    { "modal 0 0\nset x.ring 1", "out", 0.6, 1.1 },
    { "tuned_delay 0 0\nset x.ring 0.6\nset x.damping 0", "out", 0.6, 1.1 },
    { "tuned_delay 0 0\nset x.ring 0.6\nset x.damping 0\nset x.push 0.01", "out", 0.5, 1.1 },
    { "follower 0 0\nset x.release 200", "out", 0.8, 1.1 },
    { "smooth 0 0\nset x.time 100", "out", 0.7, 1.1 }
  };
  for (const Item& item : items) {
    std::string text = item.text;
    bool is_reverb = (text.compare(0,6,"reverb") == 0);
    Player p("node x " + text + "\nwire in.left x." + (is_reverb ? "left" : "in") + "\nwire x." + item.out + " out.left\n");
    float tail = p.engine.getTail();
    p.play(4800,[](int i) { return sinf(i * 0.0288f) * 0.0003f + sinf(i * 0.4f) * 0.0003f; });
    float loudest = largest(p.left);
    p.play((int)(48000 * tail * 2.0f) + 4800);
    int last = 0;
    for (size_t i=0; i<p.left.size(); i++) if (fabsf(p.left[i]) > 0.001f * loudest) last = i;
    double part = last / 48000.0 / tail;
    printf("tail      %-12s says %.3f s, heard for %.3f\n",text.substr(0,text.find(' ')).c_str(),tail,last / 48000.0);
    CHECK((part > item.least) && (part < item.most));
  }

  auto tail = [](const std::string& AText) { return Player(AText).engine.getTail(); };
  auto near = [](float A, float B) { return fabsf(A - B) < 1e-3f; };
  const std::string two = "node a delay 0 0\nset a.time 0.3\nnode b reverb 0 0\nset b.time 2\nnode c delay 0 0\nset c.time 1\n";
  CHECK(tail("wire in.left out.left\n") == 0.0f);
  CHECK(near(tail(two + "wire in.left a.in\nwire a.out b.left\nwire b.left_out out.left\n"),2.3f));                               // one after the other
  CHECK(near(tail(two + "wire in.left a.in\nwire in.left c.in\nwire a.out out.left\nwire c.out out.right\n"),1.0f));              // the longest one
  CHECK(near(tail(two + "wire in.left a.in\nwire a.out out.left\n"),0.3f));                                                       // the others aren't heard
  CHECK(near(tail(two + "set b.mix 0\nwire in.left b.left\nwire b.left_out out.left\n"),0.0f));
  CHECK(tail(two + "node m mix 0 0\nwire in.left m.a\nwire a.out m.b\nwire m.out a.in\nwire m.out out.left\n") >= 1e9f);          // a loop
  CHECK(tail("node osc saw 0 0\nwire osc.out out.left\n") == 0.0f);                                                                   // there is an audio_in
  CHECK(near(tail("node k number 0 0\nset k.value 0.7\nnode a delay 0 0\nwire k.out a.time\nwire in.left a.in\nwire a.out out.left\n"),0.7f));
  CHECK(near(tail("node n notes 0 0\nnode e envelope 0 0\nset e.release 1.5\nwire n.gate e.gate\nwire e.out out.left\n"),1.5f));
  CHECK(near(tail("node n notes 0 0\nnode e envelope 0 0\nwire n.gate e.gate\nwire n.velocity e.release\nwire e.out out.left\n"),0.3f));   // no notes yet
  Player notes("node n notes 0 0\nnode k knob 0 0\nset k.value 0.8\nnode e envelope 0 0\nwire n.gate e.gate\nwire k.out e.release\nwire e.out out.left\n");
  SMIE_NoteEvent on;
  on.type = SMIE_NoteEvent::ON;
  on.key = 60;
  on.value = 1.0f;
  notes.engine.note(on);
  notes.play(1000);
  CHECK(near(notes.engine.getTail(),0.8f));

  SMIE_Module m;
  CHECK((m.parse("a.mod","module a\ntail 2 * x\nin param x\nout signal o\nsample:\no = x;\n") == "") && (m.tail.code == "2 * x"));
  CHECK(m.parse("a.mod","module a\ntail\nout signal o\nsample:\no = 1;\n") != "");
  CHECK(m.parse("a.mod","module a\ntail 1; exit(1)\nout signal o\nsample:\no = 1;\n") != "");
}

//----------

static float biggestStep(const Sound& A) {
  float result = 0.0f;
  for (size_t i=1; i<A.size(); i++) result = fmaxf(result,fabsf(A[i] - A[i-1]));
  return result;
}


// midi controllers, and how fast a key is let go

// a number instead of a wire, also when it goes into containers

static void testSignalValues() {
  auto constant = [](int) { return 0.5f; };
  Player p("node m mix 0 0\nset m.b 0.25\nset m.c 4\nnode z number 0 0\nset z.value 0\nnode a multiply 0 0\nset a.b -2\nwire in.left m.a\nwire z.out m.c\nwire in.left a.a\nwire m.out out.left\nwire a.out out.right\n");
  p.play(4800,constant);
  CHECK((fabsf(p.left[4799] - 0.75f) < 1e-4f) && (fabsf(p.right[4799] + 1.0f) < 1e-4f));      // the wire counts, and not the 4
  Player c("node box container 0 0\npin box in signal i\npin box in signal j\npin box out signal o\nset box.i 0.25\nset box.j 0.5\nnode inner container 0 0 box\npin inner in signal k\npin inner out signal q\n"
    "node m mix 0 0 inner\nwire inner.k m.a\nwire inner.k m.b\nwire m.out inner.q\nwire box.i inner.k\nwire inner.q box.o\nwire box.o out.left\nwire in.left box.j\n");
  c.play(4800,constant);
  CHECK(fabsf(c.left[4799] - 0.5f) < 1e-4f);
  Player o("node box container 0 0\npin box in signal i\npin box in param on = 1 min 0 max 1\npin box out signal o\nswitch box pass\nset box.i 0.25\nnode g gain 0 0 box\nset g.gain 2\nwire box.i g.in\nwire g.out box.o\nwire box.o out.left\n");
  o.play(4800,constant);
  CHECK(fabsf(o.left[4799] - 0.5f) < 1e-4f);
}

//----------

static void testOutputs() {
  auto listen = [](Player* p) { for (Sound& sound : p->more) sound.assign(1,0.0f); };
  auto only = [](Player* p, int AOutput, float ALevel) {              // nothing in the others
    bool result = true;
    for (int i=2; i<=8; i++) {
      for (int side=0; side<2; side++) result = result && (fabsf(largest(p->more[(i - 2) * 2 + side]) - ((i == AOutput) ? ALevel : 0.0f)) < 1e-4f);
    }
    return result;
  };
  auto constant = [](int) { return 0.5f; };

  Player p("node x extra_out 0 0\nnode y extra_out 0 0\nset y.number 8\nnode g gain 0 0\nset g.gain 0.5\nwire in.left x.left\nwire in.left g.in\nwire g.out y.right\nwire in.right out.right\n");
  p.play(1000,constant);                                              // longer than a block, and nobody takes the others
  CHECK((largest(p.left) == 0.0f) && (p.right[999] == 0.5f));
  listen(&p);
  p.play(1000,constant);
  for (int i : { 0, 63, 64, 255, 256, 999 }) CHECK((p.more[0][i] == 0.5f) && (p.more[1][i] == 0.5f) && (p.more[12][i] == 0.0f) && (p.more[13][i] == 0.25f));
  p.set("x.number",5.0f);
  p.play(4800,constant);
  CHECK((largest(p.more[0]) == 0.0f) && (p.more[6][4799] == 0.5f));

  Player none("wire in.left out.left\n");                             // a graph without: they are silent
  listen(&none);
  none.play(1000,constant);
  CHECK(only(&none,0,0.0f) && (none.left[999] == 0.5f));

  // in containers that can be turned off, or run faster

  const std::string box = "node box container 0 0\npin box in signal i\nnode x extra_out 0 0 box\nset x.number 3\nwire in.left box.i\nwire box.i x.left\n";
  Player off(box + "pin box in param on = 1 min 0 max 1\nswitch box silent\n");
  listen(&off);
  off.play(4800,constant);
  CHECK(only(&off,3,0.5f));
  off.set("box.on",0.0f);
  off.play(4800,constant);
  off.play(4800,constant);
  CHECK(only(&off,0,0.0f));
  Player fast(box + "node d drive 0 0 box\nwire box.i d.in\noversample box 4\n");
  listen(&fast);
  fast.play(4800,constant);
  fast.play(4800,constant);
  CHECK(only(&fast,3,0.5f));

  // notes: the keys go to different outputs, and what comes after voices too

  Player keys("node n notes 0 0\nnode low key_range 0 0\nset low.low 0\nset low.high 59\nnode high key_range 0 0\nset high.low 60\nset high.high 127\n"
    "node a envelope 0 0\nset a.sustain 1\nset a.release 0.01\nnode b envelope 0 0\nset b.sustain 1\nset b.release 0.01\nnode x extra_out 0 0\nnode y extra_out 0 0\nset y.number 4\n"
    "node v voices 0 0\nnode z extra_out 0 0\nset z.number 6\n"
    "wire n.gate low.gate\nwire n.gate high.gate\nwire low.out a.gate\nwire high.out b.gate\nwire a.out x.left\nwire b.out y.left\nwire b.out v.left\nwire v.left_out z.left\nwire v.left_out z.right\n");
  listen(&keys);
  auto note = [&](int AKey, bool AIsOn) {
    SMIE_NoteEvent event;
    event.type = AIsOn ? SMIE_NoteEvent::ON : SMIE_NoteEvent::OFF;
    event.channel = 0;
    event.key = AKey;
    event.value = 1.0f;
    keys.engine.note(event);
    for (int i=0; i<4; i++) keys.play(4800);
  };
  auto now = [&](float A2, float A4) {
    const float expected[14] = { A2, A2, 0, 0, A4, A4, 0, 0, A4, A4, 0, 0, 0, 0 };
    bool result = true;
    for (int i=0; i<14; i++) result = result && (fabsf(largest(keys.more[i]) - expected[i]) < 1e-3f);
    return result;
  };
  note(59,true);  CHECK(now(1,0));
  note(60,true);  CHECK(now(1,1));
  note(72,true);  CHECK(now(1,2));
  note(59,false); CHECK(now(0,2));
  note(60,false);
  note(72,false); CHECK(now(0,0) && (keys.engine.getNumPlaying() == 0));

  // in exported code there are only as many as the graph uses, unless the number can change

  auto count = [](const std::string& AText) {
    SMIE_Graph graph;
    CHECK(graph.parse("g","smie-graph 1\nnode in audio_in 0 0\nnode out audio_out 0 0\nwire in.left out.left\n" + AText) == "");
    SMIE_CodeGenerator generator(graph,library,SMIE_CodeOptions());
    CHECK(generator.generate().empty());
    return generator.getNumOutputs();
  };
  const std::string x = "node x extra_out 0 0\nwire in.left x.left\nset x.number ";
  CHECK(count("") == 1);
  CHECK(count(x + "2\n") == 2);
  CHECK(count(x + "4\n") == 4);
  CHECK(count(x + "2\nknob x.number \"Where\"\n") == 8);
  CHECK(count(x + "2\nnode k number 0 0\nwire k.out x.number\n") == 8);
}

//----------

// what a graph sends, as text: "on channel key velocity at time", for all of it

struct MidiPlayer : public Player {

  std::string text;
  std::map<int,int> open;           // how many of each note that are on
  int most = 0;

  MidiPlayer(const std::string& AText) : Player(AText) {}

  void midi(int AStatus, int AData1, int AData2) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = AStatus;
    event.key = AData1;
    event.what = AData2;
    engine.note(event);
  }

  std::string run(int ABlocks=20, int ASize=256) {
    text = "";
    Sound sound(ASize,0.0f);
    float* out[2] = { sound.data(), sound.data() };
    const float* in[4] = { sound.data(), sound.data(), sound.data(), sound.data() };
    for (int block=0; block<ABlocks; block++) {
      engine.process(in,out,ASize,knobs);
      int before = 0;
      for (int i=0; i<engine.getNumSent(); i++) {
        const SMIE_MidiMessage& m = engine.getSent(i);
        CHECK((m.time >= before) && (m.time < ASize));
        before = m.time;
        char line[64];
        if (m.status >= 256) {
          const char* what[] = { "", "bend", "pressure", "timbre" };
          snprintf(line,sizeof(line),"%s %i %i %.2f;",what[m.status >> 8],(m.status & 15) + 1,m.data1,m.data2 / 10000.0);
          text += line;
          CHECK(open[(m.status & 15) * 128 + m.data1] == 1);
          continue;
        }
        int type = m.status & 0xf0;
        snprintf(line,sizeof(line),"%s %i %i %i;",(type == 0x90) ? "on" : (type == 0x80) ? "off" : "cc",(m.status & 15) + 1,m.data1,(type == 0x80) ? 0 : m.data2);
        text += line;
        int id = (m.status & 15) * 128 + m.data1;
        if (type == 0x90) { open[id]++; CHECK(open[id] == 1); }
        if (type == 0x80) { open[id]--; CHECK(open[id] == 0); }
      }
      most = std::max(most,getOpen());
    }
    return text;
  }

  int getOpen() const { int sum = 0; for (const auto& item : open) sum += item.second; return sum; }

  void change(const std::string& AText) { changeAll("smie-graph 1\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + AText); }

  void changeAll(const std::string& AText) {
    SMIE_Graph next;
    CHECK(next.parse("test",AText) == "");
    SMIE_Program* program = new SMIE_Program();
    CHECK(program->compile(next,library,&values,48000.0f).empty());
    engine.play(program);
  }

};

// fft.h, and the modules that use it

static void testFft() {
  auto run = [](const std::string& AText) { return AText + "\nwire in.left x.in\nwire x.out out.left\n"; };

  // nothing is changed: the same sound comes out, 0.05 s later

  for (float rate : { 8000.0f, 44100.0f, 48000.0f, 96000.0f, 192000.0f }) {
    Player p(run("node x denoise 0 0\nset x.reduce 0"),rate);
    std::vector<float> noise((size_t)rate);
    for (float& x : noise) x = (float)rand() / RAND_MAX - 0.5f;
    p.play((int)rate,[&](int i) { return noise[i]; });
    int late = (int)(0.05f * rate);
    CHECK(p.graph.getLatency(library) == 0.05f);
    float worst = 0.0f;
    for (int i=late*3; i<(int)rate; i++) worst = fmaxf(worst,fabsf(p.left[i] - noise[i - late]));
    CHECK(worst < 0.0001f);
  }

  // the same with the other latencies

  for (const char* late : { "0.025", "0.1" }) {
    for (const char* name : { "denoise 0 0\nset x.reduce 0", "pitch_shift 0 0", "freeze 0 0" }) {
      Player p(run(std::string("node x ") + name + "\nlatency x " + late),96000.0f);
      Sound noise(96000);
      for (float& x : noise) x = (float)rand() / RAND_MAX - 0.5f;
      p.play(96000,[&](int i) { return noise[i]; });
      float seconds = (float)atof(late), worst = 0.0f;
      int samples = (int)(seconds * 96000.0f);
      CHECK(p.graph.getLatency(library) == seconds);
      for (int i=samples*3; i<96000; i++) worst = fmaxf(worst,fabsf(p.left[i] - noise[i - samples]));
      CHECK(worst < 0.001f);
    }
  }

  // two tones that are close: the longer one can remove what is between them. here, a soft one 60 Hz from a loud one

  auto between = [&](const char* ALate) {
    Player p(run(std::string("node x denoise 0 0\nset x.threshold -40\nset x.reduce 60\nlatency x ") + ALate));
    p.play(96000,[](int i) { return 0.5f * sinf(2.0f * 3.14159265f * 1000.0f * i / 48000.0f) + 0.002f * sinf(2.0f * 3.14159265f * 1060.0f * i / 48000.0f); });
    return partial(Sound(p.left.begin() + 48000,p.left.end()),1060.0);
  };
  CHECK(between("0.1") < 0.3 * between("0.025"));

  // a strong tone stays, and soft noise goes away

  Player d(run("node x denoise 0 0\nset x.threshold -40\nset x.reduce 60"));
  auto noise = [](int) { return 0.02f * ((float)rand() / RAND_MAX - 0.5f); };
  d.play(48000,noise);
  CHECK(dB(loudness(d.left,24000)) < dB(0.02 / sqrt(12.0)) - 50.0);
  d.play(48000,[&](int i) { return 0.5f * sinf(2.0f * 3.14159265f * 1000.0f * i / 48000.0f) + noise(i); });
  CHECK(isNear(loudness(d.left,24000),0.5 / sqrt(2.0),0.005));

  // the right pitch, and as loud as before

  for (float shift : { -12.0f, -5.0f, 0.0f, 7.0f, 12.0f }) {
    Player p(run("node x pitch_shift 0 0\nset x.shift " + SMIE_FloatToText(shift)));
    p.play(48000,sine(440.0));
    Sound late(p.left.begin() + 12000,p.left.end());
    CHECK(isNear(pitch(late) / (440.0 * pow(2.0,shift / 12.0)),1.0,0.002));
    if (!isNear(dB(loudness(late) / (0.5 / sqrt(2.0))),0.0,1.5)) printf("pitch_shift %.0f: %.2f dB\n",shift,dB(loudness(late) / (0.5 / sqrt(2.0))));
    CHECK(isNear(dB(loudness(late) / (0.5 / sqrt(2.0))),0.0,1.5));
  }

  // what was heard goes on after the sound has stopped, also with drift

  for (float drift : { 0.0f, 0.3f, 1.0f }) {
    Player f(run("node x freeze 0 0\nset x.drift " + SMIE_FloatToText(drift)));
    f.play(48000,sine(440.0));
    f.set("x.freeze",1.0f);
    f.play(4800,sine(440.0));
    f.play(48000 * 10);
    Sound end(f.left.begin() + 48000 * 9,f.left.end());
    if (drift < 0.5f) CHECK(isNear(pitch(end),440.0,3.0));
    double level = dB(loudness(end) / (0.5 / sqrt(2.0)));
    if (!isNear(level,(drift == 0.0f) ? 0.0 : -3.0,(drift == 0.0f) ? 1.0 : 4.0)) printf("freeze %.1f: %.2f dB\n",drift,level);
    CHECK(isNear(level,(drift == 0.0f) ? 0.0 : -3.0,(drift == 0.0f) ? 1.0 : 4.0));
    f.set("x.freeze",0.0f);
    f.play(48000);
    CHECK(largest(Sound(f.left.begin() + 24000,f.left.end())) < 0.0001f);
  }

  // speech at 300 Hz lets only that part of the saw through, and silence lets nothing through

  Player v("node o saw 0 0\nset o.freq 100\nnode x vocoder 0 0\nset x.detail 1\nwire o.out x.tone\nwire in.left x.speech\nwire x.out out.left\n");
  v.play(48000,sine(300.0));
  Sound now(v.left.begin() + 12000,v.left.end());
  CHECK(partial(now,300.0) > 30.0 * partial(now,2000.0));
  CHECK(isNear(dB(loudness(now) / (0.5 / sqrt(2.0))),0.0,3.0));
  v.play(48000);
  CHECK(largest(Sound(v.left.begin() + 24000,v.left.end())) < 0.0001f);
}

//----------

// instruments that are blown, bowed and shaken: in tune, at several sample rates

static void testClouds() {
  auto rest = [](const Player& p, float ARate) { return Sound(p.left.begin() + (int)ARate,p.left.end()); };
  auto step = [](const Sound& ASound) { float most = 0.0f; for (size_t i=1; i<ASound.size(); i++) most = fmaxf(most,fabsf(ASound[i] - ASound[i - 1])); return most; };
  for (float rate : { 48000.0f, 192000.0f }) {

    // about as loud as a sine, begins at once, without clicks, and the sides are different

    std::string out = "wire in.left x.gate\nwire x.left out.left\nwire x.right out.right\n";
    Player p("node x padsynth 0 0\nset x.bright 0.2\nset x.width 20\n" + out,rate);
    p.play((int)rate * 4,[](int) { return 1.0f; });
    Sound pad = rest(p,rate);
    CHECK((loudness(pad) > 0.2) && (loudness(pad) < 0.5) && (loudness(Sound(p.left.begin(),p.left.begin() + (int)(rate * 0.06f))) > 0.05));
    CHECK((step(p.left) < 0.15f * 48000.0f / rate) && (loudness(p.left) != loudness(p.right)));
    double at = 0.0, away = 0.0;
    for (int i=-24; i<=24; i++) { at += partial(pad,220.0 + i * 0.5,rate); away += partial(pad,300.0 + i * 0.5,rate); }
    CHECK((at > 0.1) && (at > 30.0 * away));

    // the same loudness with and without the high ones

    Player q("node x padsynth 0 0\nset x.bright 1\nset x.width 300\nset x.freq 55\n" + out,rate);
    q.play((int)rate * 4,[](int) { return 1.0f; });
    CHECK((loudness(rest(q,rate)) > 0.2) && (loudness(rest(q,rate)) < 0.5));

    // the file is a second or so, and still heard after 20. without the loop it ends

    for (int loop=0; loop<2; loop++) {
      Player s("node x paulstretch 0 0\nfile x sound \"bell.wav\"\nset x.stretch 30\nset x.window 0.1\nset x.loop " + std::to_string(loop) + "\n" + out,rate);
      s.play((int)rate * 6,[](int) { return 1.0f; });
      CHECK((loudness(rest(s,rate)) > 0.02) && (step(s.left) < 0.3f));
      if (rate < 50000.0f) {
        Player f("node x paulstretch 0 0\nfile x sound \"bell.wav\"\nset x.stretch 2\nset x.window 0.1\nset x.loop " + std::to_string(loop) + "\n" + out,rate);
        f.play((int)rate * 10,[](int) { return 1.0f; });
        CHECK((loudness(f.left,(int)rate * 9) > 0.005) == (loop == 1));
      }
    }

    // what comes in keeps its tone, and is heard after it has stopped

    Player r("node x stretch 0 0\nset x.window 0.1\nwire in.left x.left\nwire x.left_out out.left\n",rate);
    r.play((int)rate * 3,[&](int i) { return (float)(0.5 * sin(2.0 * M_PI * 440.0 * i / rate)); });
    double tone = 0.0, other = 0.0;
    Sound now = rest(r,rate);
    for (int i=-8; i<=8; i++) { tone += partial(now,440.0 + i,rate); other += partial(now,600.0 + i,rate); }
    CHECK((tone > 0.1) && (tone > 20.0 * other));
    r.play((int)rate / 2);
    CHECK(loudness(r.left,(int)rate / 4) > 0.1);
    r.play((int)rate * 5);
    CHECK(loudness(r.left,(int)rate * 4) < 0.001);
  }
}

static void testRooms() {
  auto click = [](int i) { return (i == 0) ? 1.0f : 0.0f; };
  auto from = [](const Sound& ASound, int AStart, int AEnd) { return Sound(ASound.begin() + AStart,ASound.begin() + AEnd); };
  const std::string out = "wire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n";
  for (float rate : { 48000.0f, 192000.0f }) {

    // without walls there is only the sound itself, as late as it is far away: from 0.3 * 7, 0.75 * 11 to the middle, 3.6 m

    Player a("node x room 0 0\nset x.bounce 0\n" + out,rate);
    a.play((int)rate,click);
    int at = 0;
    for (int i=0; i<(int)rate; i++) if (fabsf(a.left[i]) > fabsf(a.left[at])) at = i;
    CHECK((fabs(at / rate - 0.0105) < 0.0006) && (loudness(a.left,(int)(rate * 0.02f)) < 1e-6));

    // hard walls sound longer, and it always ends

    Player b("node x room 0 0\nset x.bounce 0.9\n" + out,rate), c("node x room 0 0\nset x.bounce 0.98\n" + out,rate);
    b.play((int)rate * 4,click);
    c.play((int)rate * 4,click);
    CHECK(loudness(from(c.left,(int)rate,(int)rate * 2)) > 30.0 * loudness(from(b.left,(int)rate,(int)rate * 2)));
    CHECK((loudness(from(b.left,(int)rate * 3,(int)rate * 4)) < 1e-6) && (largest(c.left) < 1.5f));

    // walls that move change the tone, but nothing clicks

    Player d("node x room 0 0\nnode l lfo 0 0\nset l.rate 1\nset l.depth 1\nwire l.out x.move\n" + out,rate);
    d.play((int)rate * 3,[&](int i) { return (float)(0.3 * sin(2.0 * M_PI * 440.0 * i / rate)); });
    float step = 0.0f;
    for (size_t i=(size_t)(rate * 0.1f); i<d.left.size(); i++) step = fmaxf(step,fabsf(d.left[i] - d.left[i - 1]));
    CHECK((step < 0.2f * 48000.0f / rate) && (largest(d.left) < 3.0f) && (loudness(d.left) > 0.05));

    // the speaker is one short sound, so a click gives the file back, 1536 samples later

    Player e("node x convolution_move 0 0\nfile x room \"speaker.wav\"\nset x.mix 1\nset x.fade 0\nset x.length 0.2\n" + out,rate);
    e.play((int)rate / 2);
    e.play((int)rate / 2,[](int i) { return (i == 1000) ? 1.0f : 0.0f; });
    CHECK((loudness(from(e.left,0,1000 + 1536 - 8)) < 1e-5) && (largest(from(e.left,1000 + 1536 - 8,1000 + 1536 + (int)(rate * 0.02f))) > 0.05f));

    // no clicks while it changes, and never very loud

    Player f("node x convolution_move 0 0\nfile x room \"hall.wav\"\nfile x other \"bell.wav\"\nset x.mix 1\nnode l lfo 0 0\nset l.depth 0.5\nnode y add 0 0\nset y.b 0.5\nwire l.out y.a\nwire y.out x.to_other\nwire y.out x.start\n" + out,rate);
    f.play((int)rate * 3,[&](int i) { return (float)(0.3 * sin(2.0 * M_PI * 440.0 * i / rate)); });
    step = 0.0f;
    for (size_t i=1; i<f.left.size(); i++) step = fmaxf(step,fabsf(f.left[i] - f.left[i - 1]));
    CHECK((step < 0.15f * 48000.0f / rate) && (largest(f.left) < 3.0f) && (loudness(f.left) > 0.02));

    // backwards, with a length that doesn't end between two samples, and with wires that go too far

    for (const char* more : { "set x.length 0.0123457\nset x.size 0.1\nset x.backwards 1\n", "node y number 0 0\nset y.value -3\nwire y.out x.to_other\nwire y.out x.start\nwire y.out x.size\n",
                              "node y number 0 0\nset y.value 5\nwire y.out x.to_other\nwire y.out x.start\n" }) {
      Player z(std::string("node x convolution_move 0 0\nfile x room \"hall.wav\"\nfile x other \"bell.wav\"\nset x.mix 1\n") + more + out,rate);
      z.play((int)rate,[](int i) { return (i & 64) ? 0.3f : -0.3f; });
      CHECK(std::isfinite(loudness(z.left)) && (largest(z.left) < 3.0f));
    }

    // two sounds with the same tone aren't louder than one, and with nothing in the room nothing is heard

    Player g("node x convolution_live 0 0\nwire in.left x.room_left\n" + out,rate);
    g.play((int)rate * 3,[&](int i) { return (float)(0.3 * sin(2.0 * M_PI * 440.0 * i / rate)); });
    CHECK((loudness(g.left,(int)rate) > 0.05) && (loudness(g.left,(int)rate) < 0.3) && (largest(g.left) < 1.5f));
    Player h("node x convolution_live 0 0\n" + out,rate);
    h.play((int)rate,[&](int i) { return (float)(0.3 * sin(2.0 * M_PI * 440.0 * i / rate)); });
    CHECK(loudness(h.left) < 1e-6);
  }
}

static void testPhysical() {
  auto isInTune = [&](const char* AName, const char* AInput, float ALevel) {
    for (float rate : { 44100.0f, 192000.0f }) for (double freq : { 110.0, 220.0, 440.0, 880.0 }) {
      std::string text = std::string("node x ") + AName + " 0 0\nset x.freq " + SMIE_FloatToText((float)freq) + "\nwire in.left x." + AInput + "\nwire x.out out.left\n";
      Player p(text,rate);
      p.play((int)(rate * 1.5f),[&](int i) { return ALevel * fminf(1.0f,(float)i / (0.05f * rate)); });
      Sound sound(p.left.begin() + (int)rate,p.left.end());
      double best = 0.0, at = 0.0;
      for (double cents=-60; cents<=60; cents+=4) {
        double level = partial(sound,freq * pow(2.0,cents / 1200.0),rate);
        if (level > best) { best = level; at = cents; }
      }
      if ((fabs(at) > 12.0) || (best < 0.03)) printf("%s %.0f Hz, rate %.0f: %.0f cents, level %.3f\n",AName,freq,rate,at,best);
      CHECK((fabs(at) <= 12.0) && (best > 0.03) && (largest(sound) < 1.5f));
    }
  };
  isInTune("bowed_string","bow",0.6f);
  isInTune("clarinet","breath",0.9f);
  isInTune("flute","breath",0.9f);
  isInTune("brass","breath",0.8f);
  isInTune("bottle","breath",0.9f);
  isInTune("saxophone","breath",0.8f);

  isInTune("bowed_bar","speed",0.7f);

  // all kinds of bars, with a bow and when they are hit, with everything at its ends: never too loud, and quiet after ring

  for (float rate : { 44100.0f, 192000.0f }) for (int kind=0; kind<4; kind++) for (const char* more : { "set x.pressure 1\nset x.bright 1\n", "set x.pressure 0\nset x.bright 0\n", "set x.freq 5000\nset x.pressure 1\nset x.bright 1\n", "set x.freq 20\n" }) {
    Player b("node x bowed_bar 0 0\nset x.ring 0.5\nset x.kind " + std::to_string(kind) + "\n" + more + "wire in.left x.speed\nwire in.left x.gate\nwire in.right x.in\nwire x.out out.left\n",rate);
    b.play((int)rate,[&](int i) { return (i < rate * 0.8f) ? 1.0f : 0.0f; });
    CHECK((largest(b.left) > 0.05f) && (largest(b.left) < 3.0f));
    b.play((int)rate);
    CHECK(largest(Sound(b.left.begin() + (int)rate * 3 / 4,b.left.end())) < 0.01f);
  }

  // the pea in the whistle goes around when there is enough air, as fast at all sample rates, and lies still without

  for (float rate : { 44100.0f, 192000.0f }) for (float air : { 0.4f, 1.0f }) {
    Player w("node x whistle 0 0\nwire in.left x.breath\nwire x.out out.left\nwire x.place out.right\n",rate);
    w.play((int)rate * 2,[=](int) { return air; });
    int turns = 0;
    bool is_up = false;
    for (float place : w.right) {
      if (!is_up && (place > 0.6f)) { turns++; is_up = true; }
      if (place < 0.3f) is_up = false;
    }
    CHECK((air < 0.5f) ? (turns == 0) : ((turns > 30) && (turns < 55)));
    CHECK((largest(w.left) > 0.02f) && (largest(w.left) < 1.2f));
  }

  // strings and a skin: in tune, not too loud, and quiet after ring. with everything at its ends too

  for (float rate : { 44100.0f, 192000.0f }) for (double freq : { 55.0, 110.0, 220.0, 440.0 }) for (int skin=0; skin<2; skin++) {
    const std::string wires = std::string("wire in.left x.gate\nwire x.") + (skin ? "out" : "left") + " out.left\n";
    const std::string node = std::string("node x ") + (skin ? "skin" : "string_pair") + " 0 0\nset x.ring 1\nset x.freq " + SMIE_FloatToText((float)freq) + "\n";
    Player p(node + (skin ? "set x.bend 0\n" : "set x.apart 0\n") + wires,rate);
    p.play((int)rate,[&](int i) { return (i < rate / 10) ? 1.0f : 0.0f; });
    Sound sound(p.left.begin() + (int)(rate * 0.1f),p.left.begin() + (int)(rate * 0.6f));
    double best = 0.0, at = 0.0;
    for (double cents=-60; cents<=60; cents+=4) {
      double level = partial(sound,freq * pow(2.0,cents / 1200.0),rate);
      if (level > best) { best = level; at = cents; }
    }
    if ((fabs(at) > 20.0) || (best < 0.002)) printf("%s %.0f Hz, rate %.0f: %.0f cents, level %.3f\n",skin ? "skin" : "string_pair",freq,rate,at,best);
    CHECK((fabs(at) <= 20.0) && (best > 0.002) && (largest(p.left) > 0.2f) && (largest(p.left) < 2.0f));
    p.play((int)rate);
    CHECK(largest(Sound(p.left.begin() + (int)rate / 2,p.left.end())) < 0.005f);
    const std::vector<std::string> far = skin ? std::vector<std::string>{ "set x.bright 1\nset x.hard 1\nset x.shape 6\nset x.bend 1\nset x.x 0\nset x.y 1\n", "set x.bright 0\nset x.hard 0\nset x.ring 0.05\n", "set x.bright 0\nset x.ring 20\nset x.bend 1\n" }
                                              : std::vector<std::string>{ "set x.bright 20000\nset x.hard 1\nset x.ring 40\n", "set x.bright 500\nset x.hard 0\nset x.ring 0.05\n", "set x.buzz 1\nset x.apart 100\nset x.place 0.01\n" };
    for (const std::string& more : far) {
      Player q(node + more + wires + "wire in.right x.in\n",rate);
      q.play((int)rate * 2,[](int i) { return (i & 512) ? 0.6f : 0.0f; });
      if ((largest(q.left) > 3.9f) || !std::isfinite(loudness(q.left))) printf("%s %.0f Hz, rate %.0f: %.2f with %s",skin ? "skin" : "string_pair",freq,rate,largest(q.left),more.c_str());
      CHECK((largest(q.left) < 3.9f) && std::isfinite(loudness(q.left)));
      q.play((int)rate / 4);
      double before = loudness(q.left,(int)rate / 8);
      q.play((int)rate);
      CHECK(loudness(q.left,(int)rate * 7 / 8) <= before);                    // it doesn't grow by itself
    }
  }

  // clicking on the skin is a hit

  Player k("node x skin 0 0\nwire x.out out.left\n");
  k.play(4800);
  CHECK(largest(k.left) == 0.0f);
  k.set("x.tap.0",1.0f);
  k.play(4800);
  CHECK(largest(k.left) > 0.2f);

  // from parts: a pipe with a reed is half as long as the period

  Player r("node x pipe 0 0\nset x.part 0.5\nset x.bounce -0.95\nset x.freq 220\nnode y reed 0 0\nwire in.left y.breath\nwire x.out y.back\nwire y.out x.in\nwire y.out out.left\n");
  r.play(72000,[](int i) { return 0.9f * fminf(1.0f,i / 2400.0f); });
  Sound reed(r.left.begin() + 48000,r.left.end());
  CHECK((partial(reed,220.0) > 0.1) && (partial(reed,220.0) > 10.0 * partial(reed,233.0)));

  // a bow makes a cymbal sing, and it is quiet some time after

  Player c("node x cymbal 0 0\nset x.ring 1\nnode y bow 0 0\nset y.pressure 0.3\nwire in.left y.speed\nwire x.out y.string\nwire y.out x.in\nwire x.out out.left\n");
  c.play(96000,[](int i) { return 0.6f * fminf(1.0f,i / 48000.0f); });
  CHECK((loudness(c.left,72000) > 0.03) && (largest(c.left) < 2.0f));
  c.play(48000 * 4);
  CHECK(loudness(c.left,48000 * 3) < 0.001);

  // all the shakers can be heard, at about the same level, and stop

  for (float rate : { 48000.0f, 192000.0f }) for (int kind=0; kind<18; kind++) {
    Player s("node x shaker 0 0\nset x.kind " + std::to_string(kind) + "\nwire in.left x.gate\nwire x.out out.left\n",rate);
    s.play((int)rate * 2,[&](int i) { return (i % (int)(rate / 4) < 100) ? 1.0f : 0.0f; });
    if ((largest(s.left) < 0.1f) || (largest(s.left) > 1.5f)) printf("shaker %i, rate %.0f: %.2f\n",kind,rate,largest(s.left));
    CHECK((largest(s.left) > 0.1f) && (largest(s.left) < 1.5f));
    s.play((int)rate * 6);
    CHECK(largest(Sound(s.left.begin() + (int)rate * 5,s.left.end())) < 0.001f);
  }
}

//----------

// the throat has the tones that make a, e, i, o and u, at all rates, and moves them with its size

static void testVoice() {
  const double tones[5][2] = { { 720, 1160 }, { 430, 2060 }, { 280, 2240 }, { 440, 790 }, { 310, 810 } };
  for (float rate : { 44100.0f, 48000.0f, 192000.0f }) for (float size : { 1.0f, 0.6f, 2.0f }) for (int v=0; v<5; v++) {
    Player p("node v vowel_shape 0 0\nset v.vowel " + std::to_string(v) + "\nnode x vocal_tract 0 0\nset x.noise 0\nset x.size " + SMIE_FloatToText(size) + "\nwire v.tongue x.tongue\nwire v.height x.height\nwire v.lips x.lips\nwire in.left x.in\nwire x.out out.left\n",rate);
    p.play((int)rate / 4,[](int i) { return (i < 4) ? 1.0f : 0.0f; });
    for (double tone : tones[v]) {                                // louder than a little beside it
      auto level = [&](double AFreq) {
        double a = 0.0, b = 0.0, w = 2.0 * M_PI * AFreq / size / rate;
        for (size_t i=0; i<p.left.size(); i++) { a += p.left[i] * cos(w * i); b += p.left[i] * sin(w * i); }
        return sqrt(a * a + b * b);
      };
      double here = fmax(level(tone),fmax(level(tone * 0.97),level(tone * 1.03)));
      if ((here < 1.1 * level(tone * 0.88)) || (here < 1.1 * level(tone * 1.12))) printf("vowel %i, rate %.0f, size %.1f: %.0f Hz\n",v,rate,size,tone);
      CHECK((here > 1.1 * level(tone * 0.88)) && (here > 1.1 * level(tone * 1.12)));
    }
  }

  // someone sings. closed lips are quiet, but not with the nose open. s is only noise

  const std::string text = "node c vocal_cords 0 0\nset c.freq 200\nset c.human 0\nset c.vibrato 0\nnode x vocal_tract 0 0\nwire in.left c.breath\nwire c.out x.in\nwire c.hiss x.air\nwire x.out out.left\n";
  auto sing = [&](const std::string& AText, float ARate) {
    Player p(text + AText,ARate);
    p.play((int)ARate,[](int i) { return 1.0f; });
    Sound sound(p.left.begin() + (int)ARate / 2,p.left.end());
    CHECK((largest(sound) < 1.0f) && (fabs(average(sound)) < 0.02));
    return sound;
  };
  for (float rate : { 44100.0f, 192000.0f }) {
    Sound a = sing("set x.tongue 0\nset x.height 0.6\nset x.lips 0.9\n",rate);
    Sound closed = sing("set x.tongue 0\nset x.height 0.6\nset x.lips 0\n",rate);
    Sound m = sing("set x.tongue 0\nset x.height 0.6\nset x.lips 0\nset x.nose 1\n",rate);
    Sound s = sing("set x.tongue 1\nset x.height 0.95\nset x.noise 1\nset c.air 1\n",rate);
    CHECK((loudness(a) > 0.03) && (loudness(closed) < 0.03 * loudness(a)) && (loudness(m) > 0.1 * loudness(a)));
    CHECK((partial(a,200.0,rate) > 0.01) && (loudness(s) > 0.003) && (partial(s,200.0,rate) < 0.1 * loudness(s)));
  }

  // everything moves quickly, and too far

  Player p("node n noise 0 0\nnode b amount 0 0\nset b.amount 4\nwire n.out b.in\nnode l lfo 0 0\nset l.rate 20\nset l.depth 3\nnode x vocal_tract 0 0\nset x.noise 1\nwire b.out x.in\nwire l.out x.tongue\nwire l.out x.height\nwire l.out x.lips\nwire l.out x.nose\nwire l.out x.size\nwire x.out out.left\n");
  p.play(48000 * 4);
  CHECK((largest(p.left) < 20.0f) && (loudness(p.left) > 0.001));
  for (float x : p.left) if (!std::isfinite(x)) { CHECK(false); break; }
}

//----------

// a buzz with the shape of a mouth, moved to another tone, made larger and smaller, and taken away

static void testMouth() {
  struct Vowel {                                                   // a pulse for each period, and two resonances
    double a[2][2] = {{0}}, phase = 0.0;
    float next(double APitch, double AFirst, double ASecond, double ARate) {
      phase += APitch / ARate;
      double x = 0.0;
      if (phase >= 1.0) { phase -= 1.0; x = 1.0; }
      const double freq[2] = { AFirst, ASecond };
      for (int i=0; i<2; i++) {
        const double r = exp(-3.14159265 * 90.0 / ARate), y = x * (1.0 - r) * 4.0 + 2.0 * r * cos(6.2831853 * freq[i] / ARate) * a[i][0] - r * r * a[i][1];
        a[i][1] = a[i][0]; a[i][0] = y; x = y;
      }
      return (float)(x * 2.0 * 48000.0 / ARate);
    }
  };
  auto rest = [](const Sound& ASound) { return Sound(ASound.begin() + ASound.size() / 2,ASound.end()); };
  auto near_hz = [](const Sound& ASound, double AHz, double AWide, double ARate) {
    double sum = 0.0;
    for (double hz=AHz-AWide; hz<=AHz+AWide; hz+=10.0) { const double x = partial(ASound,hz,ARate); sum += x * x; }
    return sqrt(sum);
  };
  const std::string run = "wire in.left x.in\nwire x.out out.left\n";
  for (float rate : { 8000.0f, 44100.0f, 48000.0f, 96000.0f, 192000.0f }) {

    // nothing is done to it: the same sound, not late, also while the mouth moves

    Vowel one;
    Sound was;
    Player same("node x voice_size 0 0\n" + run,rate);
    same.play((int)rate,[&](int i) { was.push_back(one.next(120.0,500.0 + 300.0 * sin(i * 20.0 / rate),1500.0,rate)); return was.back(); });
    float most = 0.0f;
    for (size_t i=0; i<was.size(); i++) most = fmaxf(most,fabsf(was[i] - same.left[i]));
    if (most > 0.002f * largest(was)) printf("voice_size at %.0f: %f wrong of %f\n",rate,most,largest(was));
    CHECK(most <= 0.002f * largest(was));

    if (getenv("SHOW")) printf("largest %f\n",largest(was));
    // the pitch stays, and what was at 700 goes to 1400. about as loud

    if (rate > 40000.0f) {
      Vowel two;
      Player high("node x voice_size 0 0\nset x.size 12\n" + run,rate);
      was.clear();
      high.play((int)rate,[&](int) { was.push_back(two.next(100.0,700.0,2600.0,rate)); return was.back(); });
      const Sound before = rest(was), after = rest(high.left);
      const double low_was = near_hz(before,700.0,150.0,rate), low = near_hz(after,700.0,150.0,rate), top = near_hz(after,1400.0,150.0,rate), top_was = near_hz(before,1400.0,150.0,rate);
      if ((top < 3.0 * low) || (low_was < 3.0 * top_was)) printf("size at %.0f: %f %f, was %f %f\n",rate,low,top,low_was,top_was);
      CHECK((top > 3.0 * low) && (low_was > 3.0 * top_was));
      if (getenv("SHOW")) printf("%f %f\n",partial(after,1400.0,rate),partial(after,1450.0,rate));
      CHECK(partial(after,1400.0,rate) > 20.0 * partial(after,1450.0,rate));
      if (!isNear(dB(loudness(after) / loudness(before)),0.0,3.0)) printf("size at %.0f: %.2f dB\n",rate,dB(loudness(after) / loudness(before)));
      CHECK(isNear(dB(loudness(after) / loudness(before)),0.0,3.0));

      // a whisper has the same shape, and no pitch

      Vowel three;
      Player soft("node x voice_size 0 0\nset x.whisper 1\n" + run,rate);
      soft.play((int)rate,[&](int) { return three.next(100.0,700.0,2600.0,rate); });
      const Sound breath = rest(soft.left);
      CHECK(partial(breath,700.0,rate) < 0.3 * partial(before,700.0,rate));
      CHECK(near_hz(breath,700.0,150.0,rate) > 3.0 * near_hz(breath,1500.0,150.0,rate));
      if (!isNear(dB(loudness(breath) / loudness(before)),0.0,3.0)) printf("whisper at %.0f: %.2f dB\n",rate,dB(loudness(breath) / loudness(before)));
      CHECK(isNear(dB(loudness(breath) / loudness(before)),0.0,3.0));
    }

    // a saw gets the shape: its own pitch, the loudness of the voice, and silence when that is silent. hold goes on

    Vowel four;
    Player saw("node o saw 0 0\nset o.freq 140\nnode x voice_shape 0 0\nwire o.out x.tone\nwire in.left x.speech\nwire x.out out.left\n",rate);
    was.clear();
    saw.play((int)rate,[&](int) { was.push_back(four.next(100.0,700.0,2600.0,rate)); return was.back(); });
    Sound now = rest(saw.left);
    if (!isNear(dB(loudness(now) / loudness(rest(was))),0.0,3.0)) printf("voice_shape at %.0f: %.2f dB\n",rate,dB(loudness(now) / loudness(rest(was))));
    CHECK(isNear(dB(loudness(now) / loudness(rest(was))),0.0,3.0));
    CHECK((partial(now,700.0,rate) > 3.0 * partial(now,1400.0,rate)) && (partial(now,700.0,rate) > 20.0 * partial(now,600.0,rate)));
    saw.set("x.hold",1.0f);
    saw.play((int)rate);
    CHECK(isNear(dB(loudness(rest(saw.left)) / loudness(now)),0.0,1.0));
    saw.set("x.hold",0.0f);
    saw.play((int)rate);
    CHECK(largest(rest(saw.left)) < 0.0001f);
  }

  // an s becomes noise, and not a tone

  Player hiss("node o saw 0 0\nset o.freq 200\nnode x voice_shape 0 0\nset x.hiss 1\nwire o.out x.tone\nwire in.left x.speech\nwire x.out out.left\n");
  float before = 0.0f;
  hiss.play(48000,[&](int) { const float x = 0.2f * ((float)rand() / RAND_MAX * 2.0f - 1.0f), y = x - before; before = x; return y; });
  CHECK((loudness(hiss.left) > 0.05) && (partial(rest(hiss.left),2000.0) < 0.005));
}

//----------

// wires with a spectrum, and the modules that change it

static void testSpectrum() {
  const std::string begin = "node t to_spectrum 0 0\nnode f from_spectrum 0 0\nwire in.left t.in\nwire f.out out.left\n";
  auto through = [&](const std::string& AText) { return begin + "node x " + AText + "\nwire t.out x.in\nwire x.out f.in\n"; };
  auto isSame = [](const Sound& A, const Sound& AInput, int ALate) {
    float worst = 0.0f;
    for (size_t i=ALate*3; i<A.size(); i++) worst = fmaxf(worst,fabsf(A[i] - AInput[i - ALate]));
    return worst < 0.0001f;
  };

  // the same sound comes out, 0.05 s later, also through several modules, and through a container

  for (float rate : { 8000.0f, 44100.0f, 48000.0f, 192000.0f }) {
    Sound noise((size_t)rate);
    for (float& x : noise) x = (float)rand() / RAND_MAX - 0.5f;
    for (const std::string& text : {
      begin + "wire t.out f.in\n",
      begin + "node x spectrum_shift 0 0\nset x.shift 0\nnode y spectrum_smear 0 0\nset y.mix 0\nwire t.out x.in\nwire x.out y.in\nwire y.out f.in\n",
      begin + "node b container 0 0\npin b in spectrum in\npin b out spectrum out\nnode x spectrum_shift 0 0 b\nset x.shift 0\nwire b.in x.in\nwire x.out b.out\nwire t.out b.in\nwire b.out f.in\n"
    }) {
      Player p(text,rate);
      CHECK(p.graph.getLatency(library) == 0.05f);
      p.play((int)rate,[&](int i) { return noise[i]; });
      CHECK(isSame(p.left,noise,(int)(0.05f * rate)));
    }
  }

  // the latency is chosen in to_spectrum, and from_spectrum follows it

  for (float rate : { 8000.0f, 44100.0f, 48000.0f, 96000.0f, 192000.0f }) {
    Sound noise((size_t)rate);
    for (float& x : noise) x = (float)rand() / RAND_MAX - 0.5f;
    for (float late : { 0.0125f, 0.025f, 0.1f }) {
      Player p(begin + "latency t " + SMIE_FloatToText(late) + "\nnode x spectrum_shift 0 0\nset x.shift 0\nwire t.out x.in\nwire x.out f.in\n",rate);
      CHECK(p.graph.getLatency(library) == late);
      p.play((int)rate,[&](int i) { return noise[i]; });
      CHECK(isSame(p.left,noise,(int)(late * rate)));
    }
  }

  // two that meet must have the same

  const std::string two = "smie-graph 13\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + begin + "node u to_spectrum 0 0\nwire in.right u.in\nnode x spectrum_morph 0 0\nwire t.out x.a\nwire u.out x.b\nwire x.out f.in\nlatency t 0.1\n";
  SMIE_Graph meet;
  CHECK(meet.parse("test",two) == "");
  SMIE_Strings errors = meet.check(library);
  CHECK(!errors.empty() && (errors[0].find("t and u meet in x") != std::string::npos));
  CHECK((meet.parse("test",two + "latency u 0.1\n") == "") && meet.check(library).empty());
  CHECK((meet.toText().find("smie-graph 13\n") == 0) && (meet.toText().find("latency t 0.1\n") != std::string::npos));

  // a container that is off: silent, or what comes in goes on

  for (const char* how : { "silent", "pass" }) {
    Player p(begin + "node b container 0 0\npin b in spectrum in\npin b in param on = 0 min 0 max 1\npin b out spectrum out\nswitch b " + how
      + "\nnode x spectrum_band 0 0 b\nset x.high 100\nwire b.in x.in\nwire x.out b.out\nwire t.out b.in\nwire b.out f.in\n");
    p.play(48000,sine(1000.0));
    Sound late(p.left.begin() + 12000,p.left.end());
    CHECK(isNear(loudness(late),(how[0] == 's') ? 0.0 : 0.5 / sqrt(2.0),0.001));
    p.set("b.on",1.0f);
    p.play(48000,sine(1000.0));
    CHECK(loudness(Sound(p.left.begin() + 12000,p.left.end())) < 0.001);
  }

  // one in each voice, where the sum is made after from_spectrum

  Player v("node n notes 0 0\nnode o sine 0 0\nwire n.freq o.freq\nnode t to_spectrum 0 0\nnode x spectrum_shift 0 0\nset x.shift 100\nnode f from_spectrum 0 0\nwire o.out t.in\nwire t.out x.in\nwire x.out f.in\nnode l voices 0 0\nwire f.out l.left\nwire l.left_out out.left\n");
  SMIE_NoteEvent event;
  event.type = SMIE_NoteEvent::MIDI;
  event.channel = 0x90;
  event.what = 100;
  for (int key : { 57, 69 }) { event.key = key; v.engine.note(event); }        // 220 and 440 Hz
  v.play(48000);
  Sound notes(v.left.begin() + 12000,v.left.end());
  CHECK((partial(notes,320.0) > 0.1) && (partial(notes,540.0) > 0.1) && (partial(notes,220.0) < 0.01) && (partial(notes,440.0) < 0.01));

  // the band is steep

  auto band = [&](double AFrequency, bool AInside) {
    Player p(through(std::string("spectrum_band 0 0\nset x.low 500\nset x.high 2000\nset x.inside ") + (AInside ? "1" : "0")));
    p.play(48000,sine(AFrequency));
    return dB(loudness(p.left,12000) / (0.5 / sqrt(2.0)));
  };
  CHECK(isNear(band(1000.0,false),0.0,0.1) && (band(400.0,false) < -60.0) && (band(2200.0,false) < -60.0));
  CHECK((band(1000.0,true) < -60.0) && isNear(band(400.0,true),0.0,0.1) && isNear(band(2200.0,true),0.0,0.1));

  // as many Hz as it says, and as loud

  for (float shift : { -333.0f, -50.0f, 7.0f, 100.0f, 1234.5f }) {
    Player p(through("spectrum_shift 0 0\nset x.shift " + SMIE_FloatToText(shift)));
    p.play(48000,sine(700.0));
    Sound late(p.left.begin() + 12000,p.left.end());
    CHECK(isNear(pitch(late),700.0 + shift,0.5));
    CHECK(isNear(dB(loudness(late) / (0.5 / sqrt(2.0))),0.0,1.5));
  }

  // it is 60 dB softer after the time, and as loud as the sound while it plays

  Player s(through("spectrum_smear 0 0\nset x.time 1\nset x.mix 1"));
  auto noise = [](int) { return 0.5f * ((float)rand() / RAND_MAX - 0.5f); };
  s.play(48000 * 4,noise);
  CHECK(isNear(dB(loudness(s.left,96000) / (0.25 / sqrt(12.0) * 2.0)),0.0,1.5));
  double before = loudness(s.left,96000);
  s.play(72000);
  CHECK(isNear(dB(loudness(s.left,48000,55000) / before),-60.0,6.0));

  // at both ends it is one of the sounds

  for (float morph : { 0.0f, 1.0f }) {
    Player p(begin + "node o sine 0 0\nset o.freq 300\nnode u to_spectrum 0 0\nwire o.out u.in\nnode x spectrum_morph 0 0\nset x.morph " + SMIE_FloatToText(morph) + "\nwire t.out x.a\nwire u.out x.b\nwire x.out f.in\n");
    p.play(48000,sine(1000.0));
    CHECK(isNear(pitch(Sound(p.left.begin() + 12000,p.left.end())),(morph == 0.0f) ? 1000.0 : 300.0,0.5));
  }
}

//----------

// the modules that change a spectrum: tones, contrast, robot, whisper, slow, pick, paint, echo and tune

static void testSpectral() {
  const std::string begin = "node t to_spectrum 0 0\nnode f from_spectrum 0 0\nwire in.left t.in\nwire f.out out.left\n";
  auto one = [&](const std::string& AText, const char* AIn, const char* AOut) { return begin + "node x " + AText + "\nwire t.out x." + AIn + "\nwire x." + AOut + " f.in\n"; };
  auto noise = [](int) { return 0.5f * ((float)rand() / RAND_MAX * 2.0f - 1.0f); };
  const double level = 0.5 / sqrt(2.0), noisy = 0.5 / sqrt(3.0);
  auto late = [](const Player& A) { return Sound(A.left.begin() + 24000,A.left.end()); };

  // those that can do nothing: the same sound, 0.05 s later

  for (const char* text : { "spectrum_contrast 0 0\nset x.contrast 1|in|out", "spectrum_robot 0 0\nset x.mix 0|in|out", "spectrum_whisper 0 0\nset x.amount 0|in|out",
      "spectrum_slow 0 0\nset x.fall 0|in|out", "spectrum_pick 0 0|a|out", "spectrum_paint 0 0|left|left_out", "spectrum_paint 0 0|right|right_out",
      "spectrum_echo 0 0\nset x.mix 0|left|left_out", "spectrum_tune 0 0\nset x.amount 0|right|right_out",
      "spectrum_pieces 0 0\nset x.mix 0|left|left_out", "spectrum_swap 0 0\nset x.mix 0|right|right_out", "spectrum_swap 0 0\nset x.balance 0\nvalues x made 1|left|left_out" }) {
    std::string line = text;
    const size_t b = line.rfind('|'), a = line.rfind('|',b - 1);
    for (float rate : { 44100.0f, 192000.0f }) {
      Player p(one(line.substr(0,a),line.substr(a + 1,b - a - 1).c_str(),line.substr(b + 1).c_str()),rate);
      Sound in((size_t)rate);
      for (float& x : in) x = noise(0);
      p.play((int)rate,[&](int i) { return in[i]; });
      const int wait = (int)(0.05f * rate);
      float worst = 0.0f;
      for (size_t i=wait*3; i<in.size(); i++) worst = fmaxf(worst,fabsf(p.left[i] - in[i - wait]));
      if (worst > 0.001f) printf("%s: %f\n",text,worst);
      CHECK(worst < 0.001f);
    }
  }

  // tones and noise go different ways, and together they are what came in

  auto both = [&](int i) { return sine(1000.0,0.2)(i) + 0.2f * noise(i); };
  Player tones(one("spectrum_tones 0 0","in","tones")), rest(one("spectrum_tones 0 0","in","rest"));
  tones.play(96000,both);
  rest.play(96000,both);
  const double sung = partial(late(tones),1000.0), left = partial(late(rest),1000.0);
  const double hiss = 0.1 / sqrt(3.0);
  const double other = sqrt(fmax(pow(loudness(late(tones)),2.0) - sung * sung * 0.5,0.0));
  printf("tones: %.1f dB of the tone, and %.1f dB of the noise. the rest: %.1f dB of the tone, %.1f dB in all\n",dB(sung / 0.2),dB(other / hiss),dB(left / 0.2),dB(loudness(late(rest)) / hiss));
  CHECK((dB(sung / 0.2) > -1.0) && (dB(left / 0.2) < -20.0) && (dB(other / hiss) < -12.0) && isNear(dB(loudness(late(rest)) / hiss),0.0,1.0));

  // contrast: the soft tone is softer, or just as loud, and all of it as loud as before

  for (float contrast : { 0.5f, 2.0f, 3.0f }) {
    Player p(one("spectrum_contrast 0 0\nset x.contrast " + SMIE_FloatToText(contrast),"in","out"));
    p.play(96000,[](int i) { return sine(500.0,0.4)(i) + sine(3000.0,0.04)(i); });
    const double apart = dB(partial(late(p),500.0) / partial(late(p),3000.0));
    CHECK(isNear(apart,20.0 * contrast,3.0) && isNear(dB(loudness(late(p)) / (0.402 / sqrt(2.0))),0.0,1.5));
  }
  Player wall(one("spectrum_contrast 0 0\nset x.contrast 0","in","out"));
  wall.play(96000);
  CHECK(loudness(wall.left) == 0.0);

  // the robot has one pitch, also from noise, and is as loud

  for (float freq : { 60.0f, 110.0f, 440.0f }) {
    Player p(one("spectrum_robot 0 0\nset x.freq " + SMIE_FloatToText(freq),"in","out"));
    p.play(96000,noise);
    const double loud = loudness(late(p));
    double on = 0.0, off = 0.0;
    for (int k=1; k<8; k++) { on += pow(partial(late(p),freq * k),2.0); off += pow(partial(late(p),freq * (k + 0.5)),2.0); }
    if ((on < 20.0 * off) || !isNear(dB(loud / noisy),0.0,1.5)) printf("robot at %.0f: on %f, off %f, %.1f dB\n",freq,on,off,dB(loud / noisy));
    CHECK((on > 20.0 * off) && isNear(dB(loud / noisy),0.0,1.5));
  }

  // a whisper has no tone, and is as loud

  for (float amount : { 0.5f, 1.0f }) {
    Player p(one("spectrum_whisper 0 0\nset x.amount " + SMIE_FloatToText(amount),"in","out"));
    p.play(192000,sine(1000.0));
    CHECK(isNear(dB(loudness(late(p)) / level),0.0,1.5));
    if (amount == 1.0f) CHECK(partial(late(p),1000.0) < 0.1);
    else CHECK(partial(late(p),1000.0) > 0.25);
  }

  // slow: it rings on with the same pitch, 60 dB in the time, and it takes the time to come

  Player slow(one("spectrum_slow 0 0\nset x.fall 2","in","out"));
  slow.play(48000,sine(987.0));
  const double before = loudness(late(slow));
  slow.play(96000);
  const Sound ring(slow.left.begin() + 24000,slow.left.begin() + 48000);
  CHECK(isNear(dB(before / level),0.0,0.5) && isNear(pitch(ring),987.0,3.0));
  CHECK(isNear(dB(loudness(slow.left,72000 - 4800,72000 + 4800) / loudness(slow.left,24000 - 4800,24000 + 4800)),-30.0,3.0));
  Player rise(one("spectrum_slow 0 0\nset x.rise 1","in","out"));
  rise.play(96000,sine(987.0));
  CHECK((loudness(rise.left,2400,7200) < 0.3 * level) && isNear(dB(loudness(rise.left,72000) / level),0.0,1.0));

  // pick: the louder one, the softer one, or without

  for (int kind=0; kind<3; kind++) {
    Player p(begin + "node o sine 0 0\nset o.freq 3000\nnode n sine 0 0\nset n.freq 1000\nnode m mix 0 0\nwire o.out m.a\nwire n.out m.b\nnode u to_spectrum 0 0\nwire m.out u.in\nnode x spectrum_pick 0 0\nset x.level -20\nset x.kind "
      + std::to_string(kind) + "\nwire t.out x.a\nwire u.out x.b\nwire x.out f.in\n");
    p.play(96000,sine(1000.0,0.5));
    const double a = partial(late(p),1000.0), b = partial(late(p),3000.0);
    if (kind == 0) CHECK(isNear(a,0.5,0.02) && (b > 0.02));
    if (kind == 1) CHECK((a < 0.12) && (a > 0.02) && (b < 0.01));
    if (kind == 2) CHECK((a < 0.48) && (a > 0.3) && (b < 0.01));
  }

  // paint: off to the right of the middle, 632 Hz, and slid an octave

  {
    Player p(one("spectrum_paint 0 0","left","left_out"));
    p.play(4800,noise);
    Hand hand(&p,"x",420,150);
    hand.drag(215,149.9f,419,149.9f);
    p.play(96000,[](int i) { return sine(300.0,0.3)(i) + sine(900.0,0.3)(i); });
    CHECK(isNear(partial(late(p),300.0),0.3,0.01) && (partial(late(p),900.0) < 0.001));
    p.set("x.shift",1.0f);
    p.play(96000,[](int i) { return sine(300.0,0.3)(i) + sine(900.0,0.3)(i); });
    CHECK(isNear(partial(late(p),300.0),0.3,0.01) && isNear(partial(late(p),900.0),0.3,0.01));
    p.set("x.shift",0.0f);
    p.play(4800,noise);
    hand.drag(0,10,419,10,true);                              // back on the line
    p.play(96000,sine(900.0,0.3));
    CHECK(isNear(partial(late(p),900.0),0.3,0.005));
  }

  // echo: a click is spread out, low before high, and shift moves each more than the one before

  {
    Player p(one("spectrum_echo 0 0\nset x.time 1\nset x.feedback 0\nset x.mix 1","left","left_out"));
    auto tone = [&](double f) { return [f](int i) { return ((i >= 4800) && (i < 9600)) ? sine(f,0.5)(i) : 0.0f; }; };
    double last = 0.0;
    for (double f : { 100.0, 1000.0, 8000.0 }) {
      p.engine.reset();
      p.play(96000,tone(f));
      double sum = 0.0, all = 0.0;
      for (size_t i=0; i<p.left.size(); i++) { sum += (double)i * p.left[i] * p.left[i]; all += p.left[i] * p.left[i]; }
      const double at = sum / all / 48000.0 - 0.15 - 0.05, want = log10(f / 20.0) / 3.0;
      if (!isNear(at,want,0.03)) printf("the echo at %.0f Hz comes after %.3f s, and should be %.3f\n",f,at,want);
      CHECK(isNear(at,want,0.03) && (at > last));
      last = at;
    }
    Player q(one("spectrum_echo 0 0\nset x.time 0.5\nset x.feedback 0.8\nset x.shift 100\nset x.mix 1\nvalues x points 2\nvalues x point_x 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0\nvalues x point_y 1 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0","left","left_out"));
    q.play(120000,tone(1000.0));
    for (int k=1; k<4; k++) {
      const Sound part(q.left.begin() + 24000 * k + 2400 + 4800,q.left.begin() + 24000 * k + 2400 + 9600);
      const double got = partial(part,1000.0 + 100.0 * (k - 1)), next = partial(part,1000.0 + 100.0 * k);
      if ((got < 0.49 * pow(0.7,k - 1)) || (next > 0.01)) printf("echo %i: %.3f and %.3f\n",k,got,next);
      CHECK((got > 0.49 * pow(0.7,k - 1)) && (next < 0.01));
    }
  }

  // pieces: backwards is the last piece in a mirror, again is the last one again, and each octave is for itself

  {
    auto list = [](const std::string& AKind) { std::string text = "\nvalues x made 1\nvalues x cell"; for (int i=0; i<128; i++) text += " " + ((AKind == "low") ? std::string((i < 64) ? "3" : "0") : ((AKind == "2") && (i % 16 == 0)) ? std::string("0") : AKind); return text; };
    const int length = 12000, wait = 2400;                    // half a beat is 0.25 s
    Sound in(length * 12);
    for (float& x : in) x = noise(0);
    auto close = [&](const Player& A, int AFrom, std::function<int(int)> AWhere) {        // how much of it is the same, 1 = all
      double both = 0.0, a = 0.0, b = 0.0;
      for (int i=AFrom+2000; i<AFrom+length-2000; i++) { const double x = A.left[i + wait], y = in[AWhere(i)]; both += x * y; a += x * x; b += y * y; }
      return both / sqrt(a * b + 1e-12);
    };
    auto best = [&](const Player& A, int AFrom, std::function<int(int)> AWhere) { double most = 0.0; for (int late=-1100; late<=1100; late++) most = fmax(most,close(A,AFrom,[&](int i) { return AWhere(i) + late; })); return most; };
    Player p(one("spectrum_pieces 0 0" + list("1"),"left","left_out"));
    p.engine.setSong(120.0f,0.0,true);
    p.play(length * 11,[&](int i) { return in[i]; });
    for (int k=4; k<8; k++) CHECK(best(p,length * k,[&](int i) { return 2 * length * k - i; }) > 0.98);
    Player q(one("spectrum_pieces 0 0" + list("2"),"left","left_out"));
    q.engine.setSong(120.0f,0.0,true);
    q.play(length * 11,[&](int i) { return in[i]; });
    for (int k=1; k<4; k++) CHECK(best(q,length * k,[&](int i) { return i - length * k; }) > 0.98);             // all of them are the first one
    Player r(one("spectrum_pieces 0 0" + list("low"),"left","left_out"));
    r.play(96000,sine(440.0));
    CHECK(loudness(late(r)) < 0.001 * level);
    r.play(96000,sine(3000.0));
    CHECK(isNear(dB(loudness(late(r)) / level),0.0,0.1));
    Hand hand(&r,"x",420,170);
    hand.click(40,5);                                         // the first step of the highest one: from as it is to backwards
    CHECK((r.values["x.cell.112"]->load() == 1.0f) && (r.values["x.cell.113"]->load() == 0.0f));
    hand.twice(10,5);
    CHECK(r.values["x.made.0"]->load() == 0.0f);
  }

  // swap: a tone is still a tone, in another octave

  {
    Player p(one("spectrum_swap 0 0","left","left_out"));
    p.play(96000,sine(1000.0));
    CHECK(isNear(pitch(late(p)),500.0,0.5));                  // 800 to 1600 goes one down
    p.set("x.move",0.5f);
    p.play(96000,sine(1000.0));
    CHECK(isNear(pitch(late(p)),707.1,0.7));
    p.set("x.move",1.0f);
    Hand hand(&p,"x",420,170);
    hand.press(420 * 4.5f / 8.0f,160);                        // to where 3.2k is, and that one comes here
    hand.move(420 * 6.5f / 8.0f,60);
    hand.release();
    CHECK((p.values["x.to.4"]->load() == 2.0f) && (p.values["x.to.6"]->load() == -3.0f));
    p.play(96000,sine(1000.0));
    CHECK(isNear(pitch(late(p)),4000.0,4.0));
    hand.twice(100,100);
    p.play(96000,sine(1000.0));
    CHECK(isNear(pitch(late(p)),1000.0,0.5) && isNear(dB(loudness(late(p)) / level),0.0,0.5));
    p.set("x.move",0.0f);
    float most = 0.0f;
    srand(3);
    for (int k=0; k<6; k++) { p.set("x.move",k * 0.2f); p.play(48000,[&](int i) { return (i % 12000 < 2000) ? 2.0f * noise(i) : 0.0f; }); most = fmaxf(most,largest(p.left)); }
    CHECK(most < 5.0f);
  }

  // tune: the closest note, in tune, and as loud

  {
    Player p(one("spectrum_tune 0 0","left","left_out"));
    p.play(96000,sine(450.0));
    CHECK(isNear(pitch(late(p)),440.0,0.7) && isNear(dB(loudness(late(p)) / level),0.0,1.5));
    Hand hand(&p,"x",280,110);
    hand.click(4 + 272.0f * 5.5f / 7.0f,100);                 // a is off, so it is a sharp
    p.play(96000,sine(450.0));
    CHECK(isNear(pitch(late(p)),466.16,0.7));
    p.set("x.keys",1.0f);
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = 0x90;
    event.what = 100;
    event.key = 60;
    p.engine.note(event);
    p.play(96000,sine(450.0));
    CHECK(isNear(pitch(late(p)),523.25,0.7));
    p.set("x.octave",1.0f);
    p.play(96000,sine(450.0));
    CHECK(isNear(pitch(late(p)),261.63,0.7));
  }
}

//----------

// all the waves are clean, in tune and as loud as a sine, from the lowest notes to the highest

static void testWavetable() {
  for (int set=0; set<4; set++) {
    double worst = -200.0;
    for (float position : { 0.0f, 0.3f, 0.5f, 1.0f }) {
      std::string text = "node osc wavetable 0 0\nset osc.set " + std::to_string(set) + "\nset osc.position " + SMIE_FloatToText(position) + "\nwire osc.out out.left\n";
      for (double f : { 41.0, 220.0, 2637.0, 9000.0 }) {
        Player p(text + "set osc.freq " + SMIE_FloatToText(f) + "\n");
        p.play(4800);
        p.play(48000);
        CHECK(loudness(p.left) > ((f < 300.0) ? 0.3 : 0.02));      // high notes only have the first overtones, and they can be soft
        CHECK(loudness(p.left) < 0.75);
        if ((position == 0.0f) || (position == 1.0f)) if (f < 300.0) CHECK(isNear(dB(loudness(p.left) / sqrt(0.5)),0.0,0.7));
        CHECK(fabs(average(p.left)) < 0.002);
        if (f < 2000.0) continue;
        for (int k=2; k<60; k++) {                     // where the overtones above 24 kHz would be
          if (f * k < 24000.0) continue;
          double folded = fmod(f * k,48000.0);
          if (folded > 24000.0) folded = 48000.0 - folded;
          if (fabs(remainder(folded,f)) > 20.0) worst = fmax(worst,dB(partial(p.left,folded)));
        }
      }
    }
    printf("wavetable set %i: aliasing %.0f dB\n",set,worst);
    CHECK(worst < -60.0);
  }
  Player p("node l lfo 0 0\nset l.rate 3\nnode osc wavetable 0 0\nset osc.freq 100\nset osc.position 0.5\nset osc.set 1.5\nwire l.out osc.move\nwire osc.out out.left\n");
  p.play(96000);
  CHECK((largest(p.left) > 0.5f) && (largest(p.left) < 4.0f));
}

//----------

// sound files, live

static void testFiles() {
  std::string error;
  SMIE_SoundPtr bell = SMIE_SoundFile::load(library.findSound("bell.wav"),&error);
  CHECK(bell && error.empty() && (bell == SMIE_SoundFile::load(library.findSound("bell.wav"),&error)));
  const std::string begin = "node x sampler 0 0\nfile x sound \"bell.wav\"\nset x.freq 261.6256\nwire in.left x.gate\nwire x.left out.left\nwire x.right out.right\n";
  auto gate = [](int) { return 1.0f; };

  // the same samples come out, when the pitch and the sample rate are as in the file

  Player p(begin,44100);
  p.play(44100,gate);
  float worst = 0.0f;
  for (int i=0; i<44100; i++) worst = fmaxf(worst,fabsf(p.left[i] - bell->left[i]));
  CHECK((worst < 0.001f) && (p.left == p.right));

  // the same tone at another sample rate, and an octave up is twice as fast

  for (float rate : { 44100.0f, 96000.0f }) {
    for (float times : { 1.0f, 2.0f }) {
      Player q(begin + "set x.root " + ((times > 1.0f) ? "48" : "60") + "\n",rate);
      q.play((int)rate,gate);
      double hz = 261.6256 * times;
      CHECK(partial(q.left,hz,rate) > 20.0 * partial(q.left,hz * 0.9,rate));
      q.play((int)(rate * 3),gate);
      CHECK(largest(Sound(q.left.end() - 1000,q.left.end())) == 0.0f);       // it is over
      q.play(1000);
      q.play(1000,gate);
      CHECK(largest(q.left) > 0.05f);                                        // and starts again
    }
  }

  // a loop goes on, without clicks

  Player l(begin + "set x.loop 1\nset x.loop_start 0.3\n",44100);
  l.play(44100 * 10,gate);
  CHECK(largest(Sound(l.left.end() - 44100 * 3,l.left.end())) > 0.02f);
  CHECK(biggestStep(Sound(l.left.begin() + 44100,l.left.end())) < 0.03f);

  // no file, and one that isn't there. it plays anyway

  Player none("node x sampler 0 0\nwire in.left x.gate\nwire x.left out.left\nnode w wavetable_file 0 0\nset w.freq 440\nwire w.out out.right\n");
  none.play(48000,gate);
  CHECK((largest(none.left) == 0.0f) && isNear(pitch(none.right),440.0,0.5));
  SMIE_Graph gone;
  gone.addNode("x","sampler",0,0);
  gone.nodes[0].setFile("sound","not_here.wav");
  SMIE_Program program;
  CHECK(program.compile(gone,library,&none.values,48000).empty() && (program.getWarnings().size() == 1));

  // a wavetable, and the tables of two modules with their own files are different

  Player w("node a wavetable_file 0 0\nset a.freq 220\nfile a waves \"growl.wav\"\nnode b wavetable_file 0 0\nset b.freq 220\nwire a.out out.left\nwire b.out out.right\n");
  w.play(48000);
  CHECK(isNear(dB(partial(w.right,440.0) / partial(w.right,220.0)),-100.0,60.0) && (partial(w.left,440.0) > 0.02) && (partial(w.left,220.0) > 0.02));
}

//----------

// a wav file with floating point

static std::string writeSound(const std::string& AName, const Sound& ALeft, const Sound& ARight, int ARate) {
  std::string data = "RIFF";
  auto number = [&](uint32_t AValue, int ABytes) { for (int i=0; i<ABytes; i++) data += (char)((AValue >> (8 * i)) & 255); };
  uint32_t size = (uint32_t)ALeft.size() * 8;
  number(size + 36,4); data += "WAVEfmt "; number(16,4); number(3,2); number(2,2); number(ARate,4); number(ARate * 8,4); number(8,2); number(32,2);
  data += "data"; number(size,4);
  for (size_t i=0; i<ALeft.size(); i++) { data.append((const char*)&ALeft[i],4); data.append((const char*)&ARight[i],4); }
  std::string path = (std::filesystem::temp_directory_path() / (AName + std::to_string(getpid()) + ".wav")).string();
  SMIE_WriteFile(path,data);
  return path;
}

// convolution is the same as doing it the slow way

static void testConvolution() {
  unsigned seed = 1;
  auto noise = [&]() { seed = seed * 1664525u + 1013904223u; return (float)(int)seed / 2147483648.0f; };
  for (int length : { 1, 64, 65, 1000, 4096, 4097, 9000, 30000 }) {
    Sound room[2], in;
    double loud = 0.0;
    for (int c=0; c<2; c++) {
      double sum = 0.0;
      for (int i=0; i<length; i++) { room[c].push_back(noise() * expf(-3.0f * i / length) * (c ? 0.5f : 1.0f)); sum += room[c][i] * room[c][i]; }
      loud = fmax(loud,sum);
    }
    std::string path = writeSound("smie_room",room[0],room[1],48000);
    Player p("node c convolution 0 0\nfile c room \"" + path + "\"\nset c.mix 1\nnode n gain 0 0\nset n.gain 0.7\nwire in.left c.left\nwire in.left n.in\nwire n.out c.right\nwire c.left_out out.left\nwire c.right_out out.right\n");
    const int size = 45000;
    for (int i=0; i<size; i++) in.push_back(((i < 5000) || (i > 14000)) ? noise() : 0.0f);
    p.play(size,[&](int i) { return in[i]; });
    double worst = 0.0;
    for (int i=0; i<size; i+=(i < 300) ? 1 : 97) {
      double sum[2] = { 0.0, 0.0 };
      for (int j=0; (j<length) && (j<=i); j++) for (int c=0; c<2; c++) sum[c] += (double)in[i-j] * room[c][j];
      worst = fmax(worst,fmax(fabs(p.left[i] - sum[0] / sqrt(loud)),fabs(p.right[i] - 0.7 * sum[1] / sqrt(loud))));
    }
    CHECK(worst < 2e-5);
    if (worst >= 2e-5) printf("convolution with %i samples: %f\n",length,worst);
    std::filesystem::remove(path);
  }

  // the file has another sample rate: the same room, and no less loud. and it is over when tail says so

  double level[3];
  int number = 0;
  for (float rate : { 44100.0f, 48000.0f, 96000.0f }) {
    Player p("node c convolution 0 0\nfile c room \"speaker.wav\"\nset c.mix 1\nwire in.left c.left\nwire c.left_out out.left\nwire c.right_out out.right\n",rate);
    p.play((int)rate,[&](int i) { return sinf(6.2831853f * 1000.0f * i / rate); });
    level[number++] = dB(partial(p.left,1000.0,rate));
    for (size_t i=0; i<p.left.size(); i++) if (fabsf(p.left[i] - p.right[i]) > 1e-5f) level[number - 1] = 1000.0;
    p.play((int)(rate * 0.06f));
    p.play(1000);
    CHECK(largest(p.left) < 1e-5f);
  }
  CHECK((fabs(level[0] - level[1]) < 0.05) && (fabs(level[2] - level[1]) < 0.05));

  // no file: nothing happens to the sound

  Player none("node c convolution 0 0\nset c.mix 1\nwire in.left c.left\nwire c.left_out out.left\n");
  none.play(1000,[](int i) { return (float)i * 0.001f; });
  CHECK(none.left[500] == 0.5f);
}

//----------

static void testMidi() {

  // the last key, in an effect

  auto midi = [](Player* AP, int AStatus, int AKey, int AValue) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = AStatus;
    event.key = AKey;
    event.what = AValue;
    AP->engine.note(event);
  };
  Player f("node last_note last_note 0 0\nnode z scale 0 0\nset z.to_high 0.001\nwire last_note.freq z.in\nwire z.out out.left\nwire last_note.gate out.right\n");
  auto at = [&](float AFreq, float AGate) { f.play(512); return (fabsf(f.left[511] - AFreq * 0.001f) < 1e-4f) && (f.right[511] == AGate); };
  CHECK(at(261.63f,0));
  midi(&f,0x90,69,100);  CHECK(at(440,1) && (f.right[0] == 0.0f) && (f.right[64] == 1.0f));
  midi(&f,0x90,81,100);  CHECK(at(880,1) && (f.right[0] == 0.0f));
  midi(&f,0x80,81,0);    CHECK(at(440,1) && (f.right[0] == 1.0f));       // back to the one that is still down
  midi(&f,0xe0,0,127);   CHECK(at(440.0f * powf(2.0f,(8064.0f / 4096.0f) / 12.0f),1));
  midi(&f,0xe0,0,64);
  midi(&f,0x80,69,0);    CHECK(at(440,0));
  for (int i=0; i<40; i++) midi(&f,0x90,40 + i,100);
  CHECK(at(440.0f * powf(2.0f,10.0f / 12.0f),1));
  midi(&f,0xb0,123,0);
  f.play(512);
  CHECK(f.right[511] == 0.0f);

  // a controller, in an effect

  Player c("node c control 0 0\nset c.number 7\nwire c.out out.left\n");
  midi(&c,0xb0,7,127);
  c.play(9600);
  CHECK(fabsf(c.left[9599] - 1.0f) < 1e-3f);

  // chords, from single notes

  const std::string chords = "node n notes 0 0\nnode a note_out 0 0\nnode b note_out 0 0\nset b.transpose 12\nset b.channel 3\nwire n.gate a.gate\nwire n.gate b.gate\nwire n.velocity a.velocity\n";
  MidiPlayer m(chords);
  CHECK(m.run() == "");
  m.midi(0x90,60,100);   CHECK(m.run() == "on 3 72 102;on 1 60 100;");
  m.midi(0x90,64,1);     CHECK(m.run() == "on 3 76 102;on 1 64 1;");
  m.midi(0x90,60,50);    m.run();                                       // the same key again
  CHECK(m.getOpen() == 4);
  m.midi(0x80,60,0);     m.run();
  CHECK(m.getOpen() == 2);
  m.change(chords + "node g gain 0 0\n");                               // the graph is changed, but not the notes
  CHECK((m.run() == "") && (m.getOpen() == 2));
  m.midi(0x80,64,0);     m.run();
  CHECK(m.getOpen() == 0);
  for (int i=0; i<100; i++) { m.midi(0x90,20 + i,90); m.run(1,64); }    // more than there are voices
  CHECK((m.most > 10) && (m.getOpen() > 0));
  m.change("node g gain 0 0\n");                                        // now nobody knows about them
  m.run();
  CHECK(m.getOpen() == 0);
  m.change(chords);
  m.run();
  for (int i=0; i<5; i++) m.midi(0x90,50 + i,90);
  m.run();
  CHECK(m.getOpen() > 0);
  m.engine.reset();
  m.run();
  CHECK(m.getOpen() == 0);

  // two that play the same key: it ends with the last

  MidiPlayer s("node n notes 0 0\nnode a note_out 0 0\nnode b note_out 0 0\nwire n.gate a.gate\nwire n.gate b.gate\n");
  s.midi(0x90,60,100);  s.run();
  CHECK(s.getOpen() == 1);
  s.midi(0x80,60,0);
  CHECK((s.run() == "off 1 60 0;") && (s.getOpen() == 0));

  // a sequence, that also can be turned off

  MidiPlayer q("node box container 0 0\npin box in param on = 1 min 0 max 1\nswitch box silent\nnode c clock 0 0 box\nnode t steps 0 0 box\nset t.length 2\nset t.step1 0\nset t.step2 0.25\nset t.depth 12\nnode a note_out 0 0 box\nset a.key 48\n"
    "wire c.gate t.clock\nwire c.gate a.gate\nwire t.exact a.semitones\n");
  std::string text = q.run(200,256);
  CHECK((text.find("on 1 48 102;off 1 48 0;on 1 51 102;off 1 51 0;on 1 48 102;") != std::string::npos) && (q.most == 1));
  while (q.getOpen() == 0) q.run(1,64);
  q.set("box.on",0.0f);
  q.run(40);
  CHECK((q.getOpen() == 0) && (q.run(200) == ""));

  // from the pitch of something, and controllers

  MidiPlayer h("node k number 0 0\nset k.value 1\nnode v number 0 0\nset v.value 450\nnode a note_out 0 0\nset a.follow 1\nwire k.out a.gate\nwire v.out a.freq\nnode w control_out 0 0\nset w.number 11\nset w.value 0.5\n");
  h.open[69] = 1;                                                      // while it was faded in
  h.run();
  h.set("v.value",885.0f);
  h.set("w.value",1.0f);
  CHECK(h.run() == "cc 1 11 127;off 1 69 0;on 1 81 102;");
  h.set("w.value",1.0f);
  CHECK(h.run() == "");

  // bend, pressure and timbre for each note

  MidiPlayer e("node n notes 0 0\nnode a note_out 0 0\nset a.exact 1\nwire n.gate a.gate\nwire n.freq a.freq\nwire n.pressure a.pressure\nwire n.timbre a.timbre\n");
  auto change = [&](int AWhat, int AKey, float AValue) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::CHANGE;
    event.channel = 0;
    event.key = AKey;
    event.what = AWhat;
    event.value = AValue;
    e.engine.note(event);
  };
  e.midi(0x90,60,100); e.midi(0x90,64,100);
  CHECK(e.run().find("bend") == std::string::npos);
  change(SMIE_NoteEvent::BEND,64,1.5f);
  CHECK(e.run() == "bend 1 64 1.50;");
  change(SMIE_NoteEvent::PRESSURE,60,0.25f);
  CHECK(e.run() == "pressure 1 60 0.25;");
  change(SMIE_NoteEvent::TIMBRE,60,0.75f);
  CHECK(e.run() == "timbre 1 60 0.75;");
  CHECK(e.run() == "");                                                // only when they change
  e.midi(0x80,64,0);
  CHECK(e.run() == "off 1 64 0;");
  e.midi(0xe0,0,127);                                                  // for all of them
  CHECK(e.run() == "bend 1 60 1.97;");

  // what nothing uses goes through, once

  MidiPlayer t("node k last_note 0 0\nnode a note_out 0 0\nset a.channel 2\nwire k.gate a.gate\nwire k.freq a.freq\nnode c control 0 0\nset c.number 7\n");
  auto pass = [&](int AStatus, int AData1, int AData2) { t.midi(AStatus,AData1,AData2); return t.run(); };
  CHECK(pass(0xe3,0,96) == "");                                        // not when there is sound in the graph
  const std::string arp = "node r arp 0 0\nnode a note_out 0 0\nwire r.gate a.gate\nnode c control 0 0\nset c.number 7\n";
  t.changeAll("smie-graph 1\n" + arp);
  t.run();
  CHECK(pass(0xe3,0,96) == "cc 4 0 96;");
  CHECK(pass(0xd0,50,0) == "cc 1 50 0;");
  CHECK(pass(0xb0,1,33) == "cc 1 1 33;");
  CHECK(pass(0xb0,7,33) == "");                                        // control has it
  CHECK(pass(0xb0,123,0) == "");
  t.set("c.number",1.0f); t.run();
  CHECK((pass(0xb0,7,33) == "cc 1 7 33;") && (pass(0xb0,1,33) == ""));
  t.set("a.exact",1.0f); t.run();
  CHECK((pass(0xe0,0,96) == "") && (pass(0xd0,50,0) == "cc 1 50 0;"));
  t.changeAll("smie-graph 9\nplugin pass no\n" + arp);
  t.run();
  CHECK((pass(0xe0,0,96) == "") && (pass(0xb0,20,33) == ""));
  t.changeAll("smie-graph 1\nnode n notes 0 0\nnode a note_out 0 0\nset a.exact 1\nwire n.gate a.gate\nwire n.pressure a.pressure\n");
  t.run();
  CHECK((pass(0xe0,0,96) == "") && (pass(0xd0,50,0) == "") && (pass(0xb0,64,127) == "") && (pass(0xb0,74,9) == "cc 1 74 9;"));

  // glide, as one note that is bent

  MidiPlayer g("node k number 0 0\nset k.value 1\nnode v number 0 0\nset v.value 440\nnode a note_out 0 0\nset a.exact 1\nwire k.out a.gate\nwire v.out a.freq\n");
  g.open[69] = 1;
  g.run();
  g.set("v.value",880.0f);
  CHECK(g.run() == "bend 1 69 12.00;");

  // an arpeggio. the clock is a number here, so it goes up when we say so

  auto play = [](const std::string& ASettings, const std::vector<int>& AKeys, int ASteps, bool ALift=false) {
    MidiPlayer p("node k number 0 0\nset k.value 0\nnode r arp 0 0\nnode a note_out 0 0\nwire k.out r.clock\nwire r.freq a.freq\nwire r.gate a.gate\nwire r.velocity a.velocity\n" + ASettings);
    p.run();
    for (int key : AKeys) p.midi(0x90,key,key);
    p.run();
    if (ALift) for (int key : AKeys) p.midi(0x80,key,0);
    std::string keys;
    for (int i=0; i<ASteps; i++) {
      p.set("k.value",1.0f);
      std::string text = p.run();
      int channel = 0, key = 0, velocity = 0;
      if (sscanf(text.c_str(),"on %i %i %i;",&channel,&key,&velocity) == 3) keys += std::to_string(key) + " ";
      CHECK(!key || (std::find(AKeys.begin(),AKeys.end(),velocity) != AKeys.end()));
      CHECK(!key || ((key - velocity) % 12 == 0));                       // the velocity belongs to the key
      p.set("k.value",0.0f);
      p.run();
      CHECK(p.getOpen() == 0);
    }
    return keys;
  };
  CHECK(play("",{ 64, 60, 67 },4) == "60 64 67 60 ");
  CHECK(play("set r.octaves 2\n",{ 64, 60 },5) == "60 64 72 76 60 ");
  CHECK(play("set r.order 2\n",{ 64, 60, 67 },4) == "67 64 60 67 ");
  CHECK(play("set r.order 3\n",{ 64, 60, 67 },6) == "60 64 67 64 60 64 ");
  CHECK(play("set r.order 3\n",{ 64 },3) == "64 64 64 ");
  CHECK(play("set r.order 4\n",{ 64, 60, 67 },4) == "64 60 67 64 ");
  CHECK(play("set r.octaves 4\n",{ 120 },4) == "120 120 120 120 ");      // there is nothing higher
  CHECK(play("",{},3) == "");
  CHECK(play("",{ 64, 60 },3,true) == "");
  CHECK(play("set r.hold 1\n",{ 64, 60 },3,true) == "60 64 60 ");
  std::string any = play("set r.order 5\n",{ 60, 64, 67 },40);
  for (const char* key : { "60 ", "64 ", "67 " }) CHECK(any.find(key) != std::string::npos);

  // new keys after hold, and a key that is let go while it plays

  MidiPlayer r("node k number 0 0\nset k.value 0\nnode r arp 0 0\nset r.hold 1\nnode a note_out 0 0\nwire k.out r.clock\nwire r.freq a.freq\nwire r.gate a.gate\nwire r.velocity a.velocity\n");
  r.midi(0x90,60,100); r.midi(0x80,60,0); r.midi(0x90,50,90); r.run();
  r.set("k.value",1.0f);
  CHECK((r.run() == "on 1 50 90;") && (r.getOpen() == 1));
  r.set("r.hold",0.0f); r.midi(0x80,50,0);
  CHECK(r.run() == "off 1 50 0;");
  r.midi(0x90,55,90);                                                  // waits for the clock
  CHECK(r.run() == "");

  // what kind of plugin it is

  auto kind = [](const std::string& AText) {
    SMIE_Graph graph;
    CHECK(graph.parse("g","smie-graph 1\n" + AText) == "");
    return std::string(graph.isNoteEffect(library) ? "notes" : graph.isSynth(library) ? "synth" : "effect") + (graph.hasMidiIn(library) ? " in" : "") + (graph.hasMidiOut(library) ? " out" : "");
  };
  CHECK(kind("node n notes 0 0\nnode a note_out 0 0\n") == "notes in out");
  CHECK(kind("node c clock 0 0\nnode a note_out 0 0\n") == "notes out");
  CHECK(kind("node n notes 0 0\nnode a note_out 0 0\nnode o audio_out 0 0\n") == "synth in out");
  CHECK(kind("node i audio_in 0 0\nnode k last_note 0 0\nnode o audio_out 0 0\n") == "effect in");
  CHECK(kind("node k last_note 0 0\nnode o audio_out 0 0\n") == "synth in");
}

//----------

static void testKeyboard() {
  Player p("node n notes 0 0\nnode e envelope 0 0\nset e.release 0.2\nset e.sustain 1\nnode k key_up 0 0\nnode c control 0 0\nset c.number 7\nset c.start 0.25\nnode v voices 0 0\nnode g gain 0 0\nset g.gain 1\nnode m multiply 0 0\nnode x add 0 0\n"
    "wire n.gate e.gate\nwire e.out m.a\nwire n.gate k.gate\nwire k.speed x.a\nset x.b 0.001\nwire x.out m.b\nset m.b 1\nwire m.out v.left\nwire v.left_out out.left\nwire c.out out.right\n");
  auto midi = [&](int AStatus, int AKey, int AValue) {
    SMIE_NoteEvent event;
    event.type = SMIE_NoteEvent::MIDI;
    event.channel = AStatus;
    event.key = AKey;
    event.what = AValue;
    p.engine.note(event);
  };
  p.play(4800);
  CHECK(fabsf(p.right[4799] - 0.25f) < 1e-5f);
  midi(0xb3,7,127);
  midi(0xb0,8,0);
  p.play(4800);
  CHECK((p.right[0] < 0.5f) && (biggestStep(p.right) < 0.15f) && (fabsf(p.right[4799] - 1.0f) < 1e-3f));
  for (int speed : { 127, 32 }) {
    midi(0x90,60,100);
    p.play(4800);
    CHECK(fabsf(p.left[4799]) < 0.01f);
    midi(0x80,60,speed);
    p.play(4800);
    CHECK(p.left[100] > 0.5f * speed / 127.0f);
    CHECK(p.left[100] < 1.1f * speed / 127.0f);
    p.play(48000);
  }
  Player alone("node c control 0 0\nset c.start 0.5\nnode k key_up 0 0\nwire c.out out.left\nwire k.speed out.right\n");    // without notes
  alone.play(4800);
  CHECK((fabsf(alone.left[4799] - 0.5f) < 1e-5f) && (alone.right[4799] == 0.0f));
}

//----------------------------------------------------------------------

// containers that can be turned off

static void testSwitch() {
  const std::string pins = "node box container 0 0\npin box in signal i\npin box in param on = 1 min 0 max 1\npin box out signal o\nwire box.o out.left\nwire in.left box.i\n";
  const std::string gain = "node x gain 0 0 box\nset x.gain 0.25\nwire box.i x.in\nwire x.out box.o\n";
  for (bool pass : { false, true }) {
    for (int times : { 1, 4 }) {
      Player p(pins + "switch box " + (pass ? "pass" : "silent") + "\noversample box " + std::to_string(times) + "\n" + gain);
      p.play(4800,sine(100.0,0.8));
      CHECK(fabs(partial(p.left,100.0) - 0.2) < 0.01);
      p.set("box.on",0.0f);
      p.play(4800,sine(100.0,0.8));
      CHECK(biggestStep(p.left) < 0.02f);
      p.play(4800,sine(100.0,0.8));
      CHECK(fabs(partial(p.left,100.0) - (pass ? 0.8 : 0.0)) < 1e-4);
      p.set("box.on",1.0f);
      p.play(4800,sine(100.0,0.8));
      CHECK(biggestStep(p.left) < 0.02f);
      p.play(4800,sine(100.0,0.8));
      CHECK(fabs(partial(p.left,100.0) - 0.2) < 0.01);
    }
  }

  // an echo from before it was turned off isn't heard when it is turned on

  Player echo(pins + "switch box silent\nnode x reverb 0 0 box\nset x.time 4\nwire box.i x.left\nwire x.left_out box.o\n");
  for (int i=0; i<2; i++) {
    echo.play(48000,sine(300.0,0.5));
    if (i == 0) echo.play(4800);
    CHECK(loudness(echo.left,2400) > 0.01);           // it is still heard
  }
  echo.set("box.on",0.0f);
  echo.play(4800);
  echo.set("box.on",1.0f);
  echo.play(96000);
  CHECK(loudness(echo.left) < 1e-9);

  // off from the start, one inside another, and a loop that goes through a delay1

  const std::string two = pins + "node y container 0 0 box\npin y in signal i\npin y in param on = 1 min 0 max 1\npin y out signal o\nswitch y pass\nwire box.i y.i\nwire y.o box.o\n"
    "node m mix 0 0 y\nnode d delay1 0 0 y\nnode g gain 0 0 y\nset g.gain 0.5\nwire y.i m.a\nwire g.out m.b\nwire m.out d.in\nwire d.out g.in\nwire m.out y.o\nswitch box silent\n";
  for (int i=0; i<4; i++) {
    Player p(two + "set box.on " + std::to_string(i & 1) + "\nset y.on " + std::to_string(i >> 1) + "\n");
    p.play(9600,[](int) { return 0.2f; });
    CHECK(fabsf(p.left[9599] - ((i & 1) ? ((i >> 1) ? 0.4f : 0.2f) : 0.0f)) < 0.001f);
  }

  // in a voice, around a whole synth with the way out inside, and turned on by the note itself

  const std::string notes = "node n notes 0 0\nnode w sine 0 0 box\nnode e envelope 0 0\nset e.sustain 1\nnode a multiply 0 0\nwire n.gate e.gate\nwire e.out a.b\nwire a.out out.left\n"
    "node box container 0 0\npin box in param freq = 440 min 1 max 20000\npin box in param on = 1 min 0 max 1\npin box out signal o\nswitch box silent\nwire n.freq box.freq\nwire box.freq w.freq\nwire w.out box.o\nwire box.o a.a\n";
  const std::string whole = "node box container 0 0\npin box in param on = 1 min 0 max 1\nswitch box silent\nnode n notes 0 0 box\nnode w sine 0 0 box\nnode e envelope 0 0 box\nset e.sustain 1\nnode a multiply 0 0 box\nnode r reverb 0 0 box\nnode o audio_out 0 0 box\n"
    "wire n.freq w.freq\nwire n.gate e.gate\nwire w.out a.a\nwire e.out a.b\nwire a.out r.left\nwire r.left_out o.left\n";
  auto play = [](Player* APlayer, int AKey) {
    SMIE_NoteEvent on;
    on.type = SMIE_NoteEvent::ON;
    on.value = 1.0f;
    on.key = AKey;
    APlayer->engine.note(on);
    APlayer->play(24000);
    return loudness(APlayer->left,12000);
  };
  for (const std::string& text : { notes, whole }) {
    Player p(text);
    CHECK(play(&p,57) > 0.02);
    p.set("box.on",0.0f);
    p.play(24000);
    CHECK((biggestStep(p.left) < 0.05f) && (loudness(p.left,12000) == 0.0));
    CHECK(play(&p,60) == 0.0);
    p.set("box.on",1.0f);
    p.play(4800);
    CHECK(play(&p,64) > 0.02);
  }
  Player high(notes + "node c scale 0 0\nnode k compare 0 0\nset k.b 300\nwire n.freq k.a\nwire k.out box.on\n");
  CHECK((play(&high,57) == 0.0) && (play(&high,69) > 0.02));

  // what each note turns off must be in the note

  SMIE_Graph wrong;
  CHECK(wrong.parse("g","smie-graph 5\nnode n notes 0 0\nnode b sine 0 0\nnode o audio_out 0 0\nnode box container 0 0\npin box in param freq\npin box in param on = 1 min 0 max 1\npin box out signal o\nswitch box silent\nnode w sine 0 0 box\nnode v voices 0 0 box\nnode g gain 0 0 box\n"
    "wire n.freq box.freq\nwire box.freq w.freq\nwire w.out v.left\nwire v.left_out g.in\nwire g.out box.o\nwire box.o o.left\nwire n.gate box.on\n") == "");
  SMIE_Strings errors = wrong.check(library);
  CHECK((errors.size() == 1) && (errors[0].find("only once") != std::string::npos));
  std::string text = wrong.toText();
  SMIE_Graph again;
  CHECK((text.find("smie-graph 5\n") == 0) && (text.find("\nswitch box silent\n") != std::string::npos) && (again.parse("g",text) == "") && (again.toText() == text));
}

//----------------------------------------------------------------------

// containers that choose between what is inside

static void testChoice() {
  const std::string pins = "node box container 0 0\npin box in signal i\npin box out signal o\nwire box.o out.left\nwire in.left box.i\n";
  const std::string three = pins + "node low gain 0 0 box\nset low.gain 0.25\nnode y container 0 0 box\npin y in signal i\npin y out signal o\nnode high gain 0 0 y\nset high.gain 0.5\nnode echo reverb 0 0 box\nset echo.time 4\n"
    "choose box low y echo\nwire box.i low.in\nwire low.out box.o\nwire box.i y.i\nwire y.i high.in\nwire high.out y.o\nwire y.o box.o\nwire box.i echo.left\nwire echo.left_out box.o\n";
  for (int times : { 1, 4 }) {
    Player p(three + "oversample box " + std::to_string(times) + "\n");
    const double levels[4] = { 0.2, 0.4, 0.2, 0.4 };
    for (int i=0; i<4; i++) {
      p.set("box.choice",(float)(i & 1));
      p.play(4800,sine(100.0,0.8));
      CHECK(biggestStep(p.left) < 0.02f);
      p.play(4800,sine(100.0,0.8));
      CHECK(fabs(partial(p.left,100.0) - levels[i]) < 0.01);
    }
  }

  // the echo is gone when it is chosen again, and a number that is too high is silent

  Player echo(three + "set box.choice 2\n");
  echo.play(48000,sine(300.0,0.5));
  echo.play(4800);
  CHECK(loudness(echo.left,2400) > 0.01);
  echo.set("box.choice",0.0f);
  echo.play(4800);
  CHECK(loudness(echo.left,2400) == 0.0);
  echo.set("box.choice",2.0f);
  echo.play(96000);
  CHECK(loudness(echo.left) < 1e-9);

  // values, not only sound. and something that two of them use isn't turned off, but what only one uses is

  Player values("node box container 0 0\npin box out param o\nnode a number 0 0 box\nset a.value 0.25\nnode b number 0 0 box\nset b.value 0.75\nchoose box a b\nwire a.out box.o\nwire b.out box.o\nnode g gain 0 0\nset g.in 1\nwire box.o g.gain\nwire g.out out.left\n");
  values.play(4800);
  CHECK(fabsf(values.left[4799] - 0.25f) < 0.001f);
  values.set("box.choice",1.0f);
  values.play(4800);
  CHECK(fabsf(values.left[4799] - 0.75f) < 0.001f);

  const std::string helpers = pins + "node a gain 0 0 box\nnode b gain 0 0 box\nnode both gain 0 0 box\nnode one gain 0 0 box\nchoose box a b\nwire box.i both.in\nwire both.out a.in\nwire both.out one.in\nwire one.out b.in\nwire a.out box.o\nwire b.out box.o\n";
  SMIE_Graph graph, flat;
  CHECK(graph.parse("g","smie-graph 24\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + helpers) == "");
  CHECK(graph.check(library).empty() && graph.flatten(library,&flat).empty());
  auto getSwitches = [&](const char* AName) { return flat.nodes[flat.findNode(AName)].switches; };
  CHECK((getSwitches("a") == SMIE_Strings{ "a_picked" }) && (getSwitches("one") == SMIE_Strings{ "b_picked" }) && (getSwitches("b") == SMIE_Strings{ "b_picked" }) && getSwitches("both").empty());

  // in a voice: both kinds of sound, and the other one when a note is playing. a string that is chosen again is silent until then

  const std::string synth = "node n notes 0 0\nnode osc container 0 0\npin osc in param freq = 440 min 20 max 5000\npin osc in signal gate\npin osc out signal o\nnode w sine 0 0 osc\nnode pluck string 0 0 osc\nset pluck.ring 20\nchoose osc w pluck\n"
    "wire osc.freq w.freq\nwire osc.freq pluck.freq\nwire osc.gate pluck.gate\nwire w.out osc.o\nwire pluck.out osc.o\nwire n.freq osc.freq\nwire n.gate osc.gate\nnode e envelope 0 0\nset e.sustain 1\nnode a multiply 0 0\nwire n.gate e.gate\nwire osc.o a.a\nwire e.out a.b\nwire a.out out.left\n";
  auto play = [](Player* APlayer, int AKey) {
    SMIE_NoteEvent on;
    on.type = SMIE_NoteEvent::ON;
    on.value = 1.0f;
    on.key = AKey;
    APlayer->engine.note(on);
    APlayer->play(12000);
    return loudness(APlayer->left,6000);
  };
  Player v(synth);
  CHECK((play(&v,57) > 0.02) && (partial(v.left,220.0) > 0.05) && (partial(v.left,660.0) < 0.001));
  v.set("osc.choice",1.0f);
  v.play(24000);
  CHECK((loudness(v.left,12000) > 0.001) && (partial(v.left,660.0) > 1e-5));
  v.set("osc.choice",0.0f);
  v.play(24000);
  CHECK((biggestStep(v.left) < 0.3f) && (partial(v.left,660.0) < 0.001));

  // the way out of the plugin inside one of them, and a choice in a choice, in one that is turned off

  Player ends("node box container 0 0\npin box in signal i\nwire in.left box.i\nnode a container 0 0 box\npin a in signal i\nnode g gain 0 0 a\nset g.gain 0.5\nnode o audio_out 0 0 a\nnode b container 0 0 box\npin b in signal i\nnode h gain 0 0 b\nset h.gain 0.25\nnode q audio_out 0 0 b\nchoose box a b\n"
    "wire box.i a.i\nwire box.i b.i\nwire a.i g.in\nwire g.out o.left\nwire b.i h.in\nwire h.out q.left\n");
  for (int i=0; i<2; i++) {
    ends.set("box.choice",(float)i);
    ends.play(4800,sine(100.0,0.8));
    CHECK(biggestStep(ends.left) < 0.02f);
    ends.play(4800,sine(100.0,0.8));
    CHECK(fabs(partial(ends.left,100.0) - (i ? 0.2 : 0.4)) < 0.01);
  }
  const std::string nested = pins + "pin box in param on = 1 min 0 max 1\nswitch box pass\nnode x gain 0 0 box\nset x.gain 0.5\nnode y container 0 0 box\npin y in signal i\npin y out signal o\npin y in param on = 1 min 0 max 1\nswitch y silent\nnode c gain 0 0 y\nset c.gain 0.25\nnode d gain 0 0 y\nset d.gain 0.75\nchoose y c d\nchoose box x y\n"
    "wire box.i x.in\nwire x.out box.o\nwire box.i y.i\nwire y.i c.in\nwire y.i d.in\nwire c.out y.o\nwire d.out y.o\nwire y.o box.o\n";
  for (int i=0; i<16; i++) {
    Player p(nested + "set box.on " + std::to_string(i & 1) + "\nset box.choice " + std::to_string((i >> 1) & 1) + "\nset y.on " + std::to_string((i >> 2) & 1) + "\nset y.choice " + std::to_string(i >> 3) + "\n");
    p.play(4800,[](int) { return 0.4f; });
    float hope = !(i & 1) ? 1.0f : !(i & 2) ? 0.5f : !(i & 4) ? 0.0f : (i & 8) ? 0.75f : 0.25f;
    CHECK(fabsf(p.left[4799] - 0.4f * hope) < 0.001f);
  }

  // spectrums and pictures go through it too

  Player s("node t to_spectrum 0 0\nnode f from_spectrum 0 0\nnode box container 0 0\npin box in spectrum i\npin box out spectrum o\nnode a spectrum_whisper 0 0 box\nnode b spectrum_shift 0 0 box\nchoose box a b\nset box.choice 1\n"
    "wire in.left t.in\nwire t.out box.i\nwire box.i a.in\nwire box.i b.in\nwire a.out box.o\nwire b.out box.o\nwire box.o f.in\nwire f.out out.left\n");
  s.play(48000,sine(1000.0,0.5));
  CHECK(loudness(s.left,24000) > 0.01);

  // the file, and what is wrong in one

  std::string text = graph.toText();
  SMIE_Graph again;
  CHECK((text.find("smie-graph 24\n") == 0) && (text.find("\nchoose box a b\n") != std::string::npos) && (text.find("show \"a/b\"") != std::string::npos) && (again.parse("g",text) == "") && (again.toText() == text));
  CHECK(again.parse("g","smie-graph 24\nnode b container 0 0\nnode x gain 0 0\nchoose b x\n").find("isn't inside") != std::string::npos);
  CHECK(again.parse("g","smie-graph 24\nnode b container 0 0\npin b out signal o\nnode x gain 0 0 b\nnode y gain 0 0 b\nchoose b x\nwire x.out b.o\nwire y.out b.o\n") == "");
  SMIE_Strings errors = again.check(library);
  CHECK((errors.size() == 1) && (errors[0].find("y isn't one of") != std::string::npos));

  // changing it: what is chosen stays chosen, also in a preset

  CHECK(again.parse("g","smie-graph 24\nnode b container 0 0\npin b out signal o\nnode x1 gain 0 0 b\nnode y1 gain 0 0 b\nnode z1 gain 0 0 b\nnode z2 gain 0 0 b\nchoose b x1 y1 z1\nset b.choice 2\nknob b.choice \"Kind\"\npreset \"One\" b.choice 1\n") == "");
  const SMIE_Node& b = again.nodes[0];
  CHECK((b.box.inputs[0].show == "x/y/z") && (SMIE_Graph::getValue(b,b.box.inputs[0]) == 2.0f) && (b.box.inputs[0].face == "list"));
  again.setChoices("b",{ "z1", "x1", "y1" });
  CHECK((b.box.inputs[0].show == "z/x/y") && (SMIE_Graph::getValue(b,b.box.inputs[0]) == 0.0f) && (again.knobs[0].getPreset(0) == 2.0f));
  CHECK((again.connect(library,{ "z2", "out", "b", "o" }) == "") && (again.connect(library,{ "x1", "out", "b", "o" }) == "") && (again.wires.size() == 2) && (b.box.inputs[0].show == "z1/x/y/z2"));
  again.removeNode("x1");
  again.renameNode("y1","bright_bell");
  again.updateChoices();
  CHECK((b.choices == SMIE_Strings{ "z1", "bright_bell", "z2" }) && (b.box.inputs[0].show == "z1/bright bell/z2") && (again.knobs[0].getPreset(0) == 1.0f) && (b.box.inputs[0].max_value == 2.0f));
}

//----------------------------------------------------------------------

// containers where the effects can come in any order

static void testOrder() {

  // the numbers: one for each order, and a new one that comes last doesn't change them

  int list[SMIE_MAX_ORDER];
  std::set<std::string> seen;
  for (int i=0; i<24; i++) {
    SMIE_GetOrder(i,4,list);
    std::string text;
    for (int j=0; j<4; j++) text += std::to_string(list[j]);
    seen.insert(text);
    CHECK(SMIE_GetOrderNumber(list,4) == i);
    if (i < 6) CHECK(list[3] == 3);
  }
  CHECK((seen.size() == 24) && (*seen.begin() == "0123") && (SMIE_CountOrders(8) == 40320));
  SMIE_GetOrder(0,4,list);
  CHECK((list[0] == 0) && (list[3] == 3));

  // every order sounds the same as ordinary wires do, sample for sample. one of them runs faster, and one only has the left side

  const std::string pins = "node box container 0 0\npin box in signal l\npin box in signal r\npin box out signal lo\npin box out signal ro\nwire in.left box.l\nwire in.right box.r\nwire box.lo out.left\nwire box.ro out.right\n";
  auto makeEffects = [](const std::string& AParent) {
    return "node a filter 0 0" + AParent + "\nset a.cutoff 700\nnode b container 0 0" + AParent + "\npin b in signal i\npin b out signal o\noversample b 4\nnode d drive 0 0 b\nset d.drive 6\nwire b.i d.in\nwire d.out b.o\nnode c reverb 0 0" + AParent + "\nset c.time 1\n";
  };
  const std::string three = pins + makeEffects(" box") + "order box a b c\nwire box.l a.in\nwire a.low box.lo\nwire box.l b.i\nwire b.o box.lo\nwire box.l c.left\nwire box.r c.right\nwire c.left_out box.lo\nwire c.right_out box.ro\n";
  const char* in[3] = { "a.in", "b.i", "c.left" };
  const char* out[3] = { "a.low", "b.o", "c.left_out" };
  auto input = [](int i) { return 0.5f * sinf((float)i * 0.03f) + ((i % 3000) < 20 ? 0.4f : 0.0f); };
  for (int i=0; i<6; i++) {
    SMIE_GetOrder(i,3,list);
    std::string text = makeEffects("") + "wire in.right c.right\nwire c.right_out out.right\n", from = "in.left";
    for (int j=0; j<3; j++) { text += "wire " + from + " " + in[list[j]] + "\n"; from = out[list[j]]; }
    Player hand(text + "wire " + from + " out.left\n"), any(three + "set box.order " + std::to_string(i) + "\n");
    hand.play(9600,input);
    any.play(9600,input);
    float most = 0.0f;
    for (size_t j=0; j<hand.left.size(); j++) most = fmaxf(most,fmaxf(fabsf(hand.left[j] - any.left[j]),fabsf(hand.right[j] - any.right[j])));
    CHECK(most < 1e-5f);
    CHECK(loudness(any.left) > 0.02);
  }

  // the modulation matrix moves the order from where it is

  const std::string matrix = three + "node half number 0 0\nset half.value 1\nset c.time 0.1\nnode m mod_matrix 0 0\nvalues m amount 0.4 0.5\nwire half.out m.in1\nwire m.out1 box.order\n";
  for (int i=0; i<4; i++) {
    Player any(three + "set c.time 0.1\nset box.order " + std::to_string(i + 2) + "\n"), moved(matrix + "set box.order " + std::to_string(i) + "\n");
    any.play(9600,input);
    moved.play(9600,input);
    any.play(48000,input);
    moved.play(48000,input);
    float most = 0.0f;
    for (size_t j=40000; j<any.left.size(); j++) most = fmaxf(most,fabsf(any.left[j] - moved.left[j]));
    CHECK(most < 0.001f);
  }

  // it can change while it plays, without a click, and then it is the other one

  const std::string one = "node box container 0 0\npin box in signal i\npin box out signal o\nwire in.left box.i\nwire box.o out.left\n";
  const std::string two = one + "node loud gain 0 0 box\nset loud.gain 4\nnode hard drive 0 0 box\nset hard.drive 1\norder box loud hard\nwire box.i loud.in\nwire loud.out box.o\nwire box.i hard.in\nwire hard.out box.o\n";
  for (int times : { 1, 4 }) {
    Player p(two + "oversample box " + std::to_string(times) + "\n");
    double level[2];
    for (int i=0; i<6; i++) {
      p.set("box.order",(float)(i & 1));
      p.play(4800,sine(100.0,0.2));
      CHECK(biggestStep(p.left) < 0.05f);
      p.play(4800,sine(100.0,0.2));
      if (i < 2) level[i] = partial(p.left,100.0);
      else CHECK(fabs(partial(p.left,100.0) - level[i & 1]) < 0.001);
    }
    CHECK(level[1] > level[0] * 1.1);                     // drive first: it isn't loud enough there to get much of it
  }

  // many changes at once, as when somebody drags

  Player drag(three);
  for (int i=0; i<200; i++) {
    drag.set("box.order",(float)((i * 7) % 6));
    drag.play(100 + i * 5,sine(100.0,0.3));
    CHECK((biggestStep(drag.left) < 0.1f) && (largest(drag.left) < 2.0f));
  }

  // nothing inside, one thing, and something that only makes a sound

  Player none(one + "order box\n"), single(one + "node g gain 0 0 box\nset g.gain 0.5\norder box g\nwire box.i g.in\nwire g.out box.o\n");
  none.play(4800,[](int) { return 0.4f; });
  single.play(4800,[](int) { return 0.4f; });
  CHECK((fabsf(none.left[4799] - 0.4f) < 0.001f) && (fabsf(single.left[4799] - 0.2f) < 0.001f));

  // it can be turned off, be in another one, or in one of several, and have several copies

  const std::string nested = one + "pin box in param on = 1 min 0 max 1\nswitch box pass\nnode x container 0 0 box\npin x in signal i\npin x out signal o\nnode x1 gain 0 0 x\nset x1.gain 3\nnode x2 drive 0 0 x\nset x2.drive 1\norder x x1 x2\nwire x.i x1.in\nwire x1.out x.o\nwire x.i x2.in\nwire x2.out x.o\n"
    "node y gain 0 0 box\nset y.gain 0.5\norder box x y\nwire box.i x.i\nwire x.o box.o\nwire box.i y.in\nwire y.out box.o\n";
  auto isFlat = [](Player* APlayer, double AHope) { APlayer->play(4800,[](int) { return 0.4f; }); return isNear(APlayer->left[4799],AHope,0.001); };
  for (int i=0; i<8; i++) {
    Player p(nested + "set box.on " + std::to_string(i & 1) + "\nset box.order " + std::to_string((i >> 1) & 1) + "\nset x.order " + std::to_string(i >> 2) + "\n");
    const double x = (i & 2) ? 0.2 : 0.4, y = (i & 4) ? 3.0 * tanh(x) : tanh(3.0 * x);
    CHECK(isFlat(&p,!(i & 1) ? 0.4 : (i & 2) ? y : y * 0.5));
  }
  Player copies(two + "copies box 4\nset box.copies 4\nset box.order 1\n");
  copies.play(4800);
  CHECK(isFlat(&copies,4.0 * tanh(0.4) * 2.0));
  Player chosen("node some container 0 0\npin some in signal i\npin some out signal o\nwire in.left some.i\nwire some.o out.left\nnode g gain 0 0 some\nset g.gain 0.1\nnode box container 0 0 some\npin box in signal i\npin box out signal o\nnode loud gain 0 0 box\nset loud.gain 4\nnode hard drive 0 0 box\nset hard.drive 1\norder box loud hard\nwire box.i loud.in\nwire loud.out box.o\nwire box.i hard.in\nwire hard.out box.o\n"
    "choose some g box\nwire some.i g.in\nwire some.i box.i\nwire g.out some.o\nwire box.o some.o\nset some.choice 1\nset box.order 1\n");
  CHECK(isFlat(&chosen,4.0 * tanh(0.4)));
  chosen.set("some.choice",0.0f);
  CHECK(isFlat(&chosen,0.04));

  // what moves a knob is made before all of them, and works in every order

  Player helped(two + "node n number 0 0 box\nset n.value 2\nwire n.out loud.gain\n");
  for (int i=0; i<2; i++) {
    helped.set("box.order",(float)i);
    helped.play(4800,[](int) { return 0.4f; });
    CHECK(isFlat(&helped,i ? 2.0 * tanh(0.4) : tanh(0.8)));
  }

  // in a voice, each note has its own

  Player v("node n notes 0 0\nnode w saw 0 0\nnode e envelope 0 0\nset e.sustain 1\nnode a multiply 0 0\nnode box container 0 0\npin box in signal i\npin box out signal o\nnode f filter 0 0 box\nset f.cutoff 300\nnode d drive 0 0 box\nset d.drive 8\norder box f d\n"
    "wire n.freq w.freq\nwire n.gate e.gate\nwire w.out box.i\nwire box.i f.in\nwire f.low box.o\nwire box.i d.in\nwire d.out box.o\nwire box.o a.a\nwire e.out a.b\nwire a.out out.left\n");
  SMIE_NoteEvent on;
  on.type = SMIE_NoteEvent::ON;
  on.value = 1.0f;
  for (int key : { 57, 64 }) { on.key = key; v.engine.note(on); }
  v.play(24000);
  const double bright = partial(v.left,1100.0);
  v.set("box.order",1.0f);
  v.play(24000);
  v.play(24000);
  CHECK((bright > 0.01) && (partial(v.left,1100.0) < bright * 0.5) && (partial(v.left,220.0) > 0.05));

  // spectrums change places too

  Player s("node t to_spectrum 0 0\nnode f from_spectrum 0 0\nnode box container 0 0\npin box in spectrum i\npin box out spectrum o\nnode a spectrum_whisper 0 0 box\nnode b spectrum_shift 0 0 box\norder box a b\n"
    "wire in.left t.in\nwire t.out box.i\nwire box.i a.in\nwire box.i b.in\nwire a.out box.o\nwire b.out box.o\nwire box.o f.in\nwire f.out out.left\n");
  for (int i=0; i<2; i++) {
    s.set("box.order",(float)i);
    s.play(48000,sine(1000.0,0.5));
    CHECK(loudness(s.left,24000) > 0.01);
  }

  // the file, and what is wrong in one

  SMIE_Graph graph, again;
  CHECK(graph.parse("g","smie-graph 27\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + two) == "");
  const std::string text = graph.toText();
  CHECK((text.find("smie-graph 27\n") == 0) && (text.find("\norder box loud hard\n") != std::string::npos) && (again.parse("g",text) == "") && (again.toText() == text) && again.check(library).empty());
  CHECK(again.parse("g","smie-graph 27\nnode b container 0 0\nnode x gain 0 0\norder b x\n").find("isn't inside") != std::string::npos);
  CHECK((again.parse("g","smie-graph 27\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + two + "node x gain 0 0 box\nwire x.out box.o\n") == "") && (again.check(library).size() == 1));
  CHECK((again.parse("g","smie-graph 27\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + one + "node x gain 0 0 box\nnode y compressor 0 0 box\norder box x y\nwire box.i x.in\nwire x.out box.o\nwire box.i y.left\nwire y.left_out box.o\nwire x.out y.listen_left\n") == ""));
  SMIE_Strings errors = again.check(library);
  CHECK((errors.size() == 1) && (errors[0].find("can't change places") != std::string::npos));

  // the same order when the list changes, also in a preset

  CHECK(again.parse("g","smie-graph 27\nnode b container 0 0\npin b in signal i\npin b out signal o\nnode x gain 0 0 b\nnode y gain 0 0 b\nnode z gain 0 0 b\nnode w gain 0 0 b\norder b x y z\nset b.order 5\nknob b.order \"Order\"\npreset \"One\" b.order 1\n") == "");
  const SMIE_Node& b = again.nodes[0];
  CHECK((b.box.inputs[0].show == "x>y>z") && (b.box.inputs[0].face == "order"));
  const SMIE_Strings before = SMIE_Graph::getOrder(b);
  again.addChoice("w");
  SMIE_Strings longer = before;
  longer.push_back("w");
  CHECK((SMIE_Graph::getOrder(b) == longer) && (b.box.inputs[0].max_value == 23.0f));
  again.setChoices("b",{ "w", "z", "y", "x" });
  CHECK(SMIE_Graph::getOrder(b) == longer);
  again.removeNode("y");
  again.updateChoices();
  longer.erase(std::find(longer.begin(),longer.end(),"y"));
  CHECK((SMIE_Graph::getOrder(b) == longer) && (b.box.inputs[0].max_value == 5.0f));
}

//----------------------------------------------------------------------

// making one from effects that are connected already, and back again. it sounds as it did before

static void testOrderPack() {
  auto input = [](int i) { return 0.4f * sinf((float)i * 0.03f) + ((i % 3000) < 20 ? 0.3f : 0.0f); };
  auto getSound = [&](const SMIE_Graph& AGraph) {
    std::string text = AGraph.toText();
    text = text.substr(text.find("\n\nnode") + 2);
    for (const char* line : { "node in audio_in 0 0\n", "node out audio_out 900 0\n" }) if (text.find(line) != std::string::npos) text.erase(text.find(line),strlen(line));
    Player p(text);
    p.play(4800,input);
    Sound both = p.left;
    both.insert(both.end(),p.right.begin(),p.right.end());
    return both;
  };
  auto isSame = [](const Sound& a, const Sound& b) {
    float most = (a.size() == b.size()) ? 0.0f : 1.0f;
    for (size_t i=0; (most < 1.0f) && (i<a.size()); i++) most = fmaxf(most,fabsf(a[i] - b[i]));
    return most < 1e-5f;
  };
  auto getGraph = [](const std::string& AText) {
    SMIE_Graph graph;
    CHECK(graph.parse("g","smie-graph 27\nplugin name \"T\"\nnode in audio_in 0 0\nnode out audio_out 900 0\n" + AText) == "");
    return graph;
  };
  auto getShow = [](const SMIE_Graph& AGraph, const char* AName) { const SMIE_Node& node = AGraph.nodes[AGraph.findNode(AName)]; return node.box.inputs[SMIE_Module::findPin(node.box.inputs,"order")].show; };

  // what is selected, and what there is to move afterwards

  const std::string mono = "node d drive 200 0\nset d.drive 5\nnode r reverb 400 0\nknob d.drive \"Drive\"\nwire in.left d.in\nwire d.out r.left\nwire r.left_out out.left\nwire r.right_out out.right\n";
  const std::string twins = "node d1 drive 200 0\nnode d2 drive 200 100\nset d2.drive 6\nnode f1 filter 400 0\nnode f2 filter 400 100\nnode r reverb 600 0\nnode l lfo 200 200\nwire in.left d1.in\nwire in.right d2.in\nwire d1.out f1.in\nwire d2.out f2.in\nwire l.out f1.mod\nwire l.out f2.mod\n"
    "wire f1.low r.left\nwire f2.low r.right\nwire r.left_out out.left\nwire r.right_out out.right\n";
  const std::string dry = "node d drive 200 0\nset d.drive 9\nnode m mix 400 0\nnode f filter 600 0\nwire in.left d.in\nwire in.left m.a\nwire d.out m.b\nwire m.out f.in\nwire f.low out.left\n";
  const std::string side = "node g gain 100 0\nset g.gain 2\nnode c compressor 300 0\nset c.threshold -40\nnode d drive 500 0\nwire in.left g.in\nwire g.out c.left\nwire in.right c.listen_left\nwire c.left_out d.in\nwire d.out out.left\n";
  const std::string spectrums = "node t to_spectrum 100 0\nnode a spectrum_shift 200 0\nnode b spectrum_shift 300 0\nset a.shift 300\nset b.shift -120\nnode f from_spectrum 400 0\nwire in.left t.in\nwire t.out a.in\nwire a.out b.in\nwire b.out f.in\nwire f.out out.left\n";
  struct Case { const std::string& text; SMIE_Strings names; std::string show; };
  const Case cases[] = {
    { mono, { "d", "r" }, "d>r" }, { mono, { "r", "d" }, "d>r" }, { mono, { "d" }, "d>none" },
    { twins, { "d1", "d2", "f1", "f2", "r", "l" }, "drives>filters>r" }, { twins, { "d1", "d2", "f1", "f2" }, "drives>filters" }, { twins, { "d1", "f1", "r" }, "d>f>r" }, { twins, { "d2", "f2" }, "d>f" },
    { dry, { "d", "m", "f" }, "container>f" }, { dry, { "m", "f" }, "m>f" }, { side, { "g", "c", "d" }, "g>c>d" },
    { spectrums, { "a", "b" }, "a>b" },
  };
  for (const Case& one : cases) {
    SMIE_Graph graph = getGraph(one.text), before = graph;
    const std::string error = SMIE_Order::pack(&graph,library,one.names,"any");
    SMIE_Strings errors = graph.check(library);
    if (!error.empty() || !errors.empty()) printf("%s: %s\n",one.show.c_str(),errors.empty() ? error.c_str() : errors[0].c_str());
    CHECK(error.empty() && errors.empty());
    if (!error.empty() || !errors.empty()) continue;
    if (getShow(graph,"any") != one.show) printf("%s should be %s\n",getShow(graph,"any").c_str(),one.show.c_str());
    CHECK(getShow(graph,"any") == one.show);
    const Sound sound = getSound(before);
    CHECK((loudness(sound) > 0.001) && isSame(getSound(graph),sound));
    SMIE_Graph back = graph;
    SMIE_Order::turnOff(&back,library,"any");
    CHECK(back.check(library).empty() && isSame(getSound(back),sound));
    CHECK((SMIE_Order::turnOn(&back,library,"any") == "") && back.check(library).empty() && (getShow(back,"any") == one.show) && isSame(getSound(back),sound));
    if (graph.nodes[graph.findNode("any")].choices.size() < 2) continue;
    SMIE_Graph moved = graph;                                       // the last one comes first, and then it is turned off
    moved.setValue(moved.findNode("any"),"order",(float)SMIE_CountOrders((int)graph.nodes[graph.findNode("any")].choices.size()) - 1.0f);
    const Sound other = getSound(moved);
    SMIE_Order::turnOff(&moved,library,"any");
    CHECK(moved.check(library).empty() && isSame(getSound(moved),other));
    if (isSame(other,sound)) printf("%s: no difference\n",one.show.c_str());
    CHECK(!isSame(other,sound));
    CHECK(SMIE_Order::turnOn(&moved,library,"any") == "");
    CHECK(moved.check(library).empty());
  }

  // not connected: from left to right. and what can't be done

  SMIE_Graph loose = getGraph("node b drive 300 0\nnode c reverb 100 0\nnode a filter 200 0\nnode o sine 0 0\nnode n notes 0 0\nnode l lfo 0 0\n");
  SMIE_Graph graph = loose;
  CHECK((SMIE_Order::pack(&graph,library,{ "a", "b", "c" },"any") == "") && graph.check(library).empty() && (getShow(graph,"any") == "c>a>b"));
  graph = loose;
  CHECK(SMIE_Order::pack(&graph,library,{ "a", "n" },"any").find("always on") != std::string::npos);
  CHECK(SMIE_Order::pack(&graph,library,{ "l", "o" },"any").find("nothing here has sound") != std::string::npos);
  CHECK((graph.connect(library,{ "o", "out", "a", "in" }) == "") && (SMIE_Order::pack(&graph,library,{ "o", "a" },"any").find("no sound in") != std::string::npos));

  // a knob on something deep inside is for both sides when it gets two of them

  graph = getGraph("node box container 200 0\npin box in signal in\npin box out signal out\nnode d drive 0 0 box\nset d.drive 3\nwire box.in d.in\nwire d.out box.out\nknob d.drive \"Drive\"\nnode r reverb 400 0\nwire in.left box.in\nwire box.out r.left\nwire r.left_out out.left\nwire r.right_out out.right\n");
  const Sound deep = getSound(graph);
  CHECK((SMIE_Order::pack(&graph,library,{ "box", "r" },"any") == "") && graph.check(library).empty() && (graph.knobs.size() == 1) && (graph.knobs[0].node == "box") && isSame(getSound(graph),deep));

  // more comes in: it gets the last place, and two sides if the others have that. an lfo is only there

  graph = getGraph(mono);
  CHECK(SMIE_Order::pack(&graph,library,{ "d", "r" },"any") == "");
  auto add = [&](const char* AName, const char* AModule) { graph.addNode(AName,AModule,600.0f,0.0f); graph.nodes.back().parent = "any"; return SMIE_Order::join(&graph,library,AName); };
  SMIE_Order::setOrder(&graph,"any",{ "r", "d" });
  CHECK(add("f","filter") && !add("l","lfo") && graph.check(library).empty() && (SMIE_Graph::getOrder(graph.nodes[graph.findNode("any")]) == SMIE_Strings{ "r", "d", "f" }) && graph.nodes[graph.findNode("f")].isContainer());
  CHECK(loudness(getSound(graph)) > 0.01);

  // an empty one gets its pins from the first one

  graph = getGraph("node any container 200 0\norder any\n");
  CHECK(add("f","filter") && (graph.nodes[graph.findNode("any")].box.outputs.size() == 1) && add("d","drive") && graph.check(library).empty() && (getShow(graph,"any") == "f>d"));

  // two of them become one thing, and any order in any order

  graph = getGraph("node a gain 100 0\nset a.gain 3\nnode b drive 200 0\nset b.drive 1\nnode c filter 300 0\nset c.cutoff 500\nnode d gain 400 0\nset d.gain 0.5\nwire in.left a.in\nwire a.out b.in\nwire b.out c.in\nwire c.low d.in\nwire d.out out.left\n");
  CHECK(SMIE_Order::pack(&graph,library,{ "a", "b", "c", "d" },"any") == "");
  SMIE_Order::setOrder(&graph,"any",{ "c", "b", "a", "d" });
  const Sound four = getSound(graph);
  SMIE_Graph two = graph;
  CHECK((SMIE_Order::pack(&two,library,{ "a", "b" },"in_it") == "") && two.check(library).empty() && (getShow(two,"any") == "in it>c>d") && (getShow(two,"in_it") == "b>a") && isSame(getSound(two),four));
  two = graph;
  CHECK((SMIE_Order::putTogether(&two,library,{ "a", "b" },"both") == "") && two.check(library).empty() && (SMIE_Graph::getOrder(two.nodes[two.findNode("any")]) == SMIE_Strings{ "c", "both", "d" }) && isSame(getSound(two),four));
  two = graph;
  CHECK((SMIE_Choice::pack(&two,library,{ "a", "b" },"some") == "") && two.check(library).empty() && (getShow(two,"any") == "some>c>d"));
}

//----------------------------------------------------------------------

// containers with several copies of what is inside

static void testCopies() {
  const std::string pins = "node box container 0 0\npin box in signal i\npin box out signal o\nwire box.o out.left\nwire in.left box.i\n";

  // copies that are the same are as many times louder as the square root says, and the number can change while it plays

  for (int times : { 1, 4 }) {
    Player p(pins + "node g gain 0 0 box\nset g.gain 0.1\ncopies box 9\nwire box.i g.in\nwire g.out box.o\noversample box " + std::to_string(times) + "\n");
    for (float count : { 9.0f, 4.0f, 1.0f, 9.0f }) {
      p.set("box.copies",count);
      p.play(4800,sine(100.0,0.8));
      CHECK(biggestStep(p.left) < 0.02f);
      p.play(4800,sine(100.0,0.8));
      CHECK(fabs(partial(p.left,100.0) - 0.08 * sqrt(count)) < 0.002);
    }
    p.set("g.gain",0.2f);                                 // one knob for all of them
    p.play(4800);
    p.play(4800,sine(100.0,0.8));
    CHECK(fabs(partial(p.left,100.0) - 0.48) < 0.01);
  }

  // each has its own number, and they know how many there are. a param out of it is the middle of them

  Player n("node box container 0 0\npin box out param side\npin box out param number\npin box out param part\npin box out param count\ncopies box 4\nnode c copy 0 0 box\nwire c.side box.side\nwire c.number box.number\nwire c.part box.part\nwire c.count box.count\n"
    "node a gain 0 0\nset a.in 1\nnode b gain 0 0\nset b.in 1\nwire box.number a.gain\nwire box.count b.gain\nwire a.out out.left\nwire b.out out.right\n");
  for (int count : { 4, 2, 1, 3 }) {
    n.set("box.copies",(float)count);
    n.play(4800);
    CHECK((fabsf(n.left[4799] - 0.5f * (float)(count - 1)) < 0.01f) && (fabsf(n.right[4799] - (float)count) < 0.01f));
  }

  // overtones, one for each. and the ones that are off are gone

  const std::string bank = "node box container 0 0\npin box in param freq = 200 min 20 max 2000\npin box out signal o\ncopies box 4\nnode t copy_tones 0 0 box\nset t.fall 0\nnode w sine 0 0 box\nwire box.freq t.freq\nwire t.out w.freq\nwire w.out box.o\nwire box.o out.left\n";
  Player b(bank);
  b.play(48000);
  for (int i=1; i<=5; i++) CHECK((i < 5) ? (fabs(partial(b.left,200.0 * i) - 0.5) < 0.01) : (partial(b.left,1000.0) < 0.001));
  b.set("box.copies",2.0f);
  b.play(4800);
  b.play(48000);
  CHECK((fabs(partial(b.left,400.0) - 0.7071) < 0.01) && (partial(b.left,600.0) < 0.001));

  // noise isn't the same in all of them, so it isn't louder. and one that is turned on again begins from nothing

  Player noise("node box container 0 0\npin box out signal o\ncopies box 16\nnode w noise 0 0 box\nwire w.out box.o\nwire box.o out.left\n");
  noise.play(48000);
  CHECK(fabs(loudness(noise.left) - 0.577) < 0.03);
  Player echo(pins + "node r reverb 0 0 box\nset r.time 4\ncopies box 2\nnode c copy 0 0 box\nnode v volume 0 0 box\nnode g gain 0 0 box\nwire c.number g.gain\nwire box.i r.left\nwire r.left_out g.in\nwire g.out box.o\n");
  echo.play(48000,sine(300.0,0.5));
  echo.play(4800);
  CHECK(loudness(echo.left,2400) > 0.01);
  echo.set("box.copies",1.0f);
  echo.play(4800);
  echo.set("box.copies",2.0f);
  echo.play(9600);
  CHECK(loudness(echo.left) < 1e-9);

  // notes: out of tune, in stereo, with an envelope in each, and the number can come from the note

  const std::string synth = "node n notes 0 0\nnode osc container 0 0\npin osc in param freq = 440 min 20 max 5000\npin osc in signal gate\npin osc out signal l\npin osc out signal r\ncopies osc 7\nnode t copy_tune 0 0 osc\nset t.cents 50\nnode w saw 0 0 osc\nnode e envelope 0 0 osc\nset e.sustain 1\nnode a multiply 0 0 osc\nnode p copy_pan 0 0 osc\n"
    "wire osc.freq t.freq\nwire t.out w.freq\nwire osc.gate e.gate\nwire w.out a.a\nwire e.out a.b\nwire a.out p.in\nwire p.left osc.l\nwire p.right osc.r\nwire n.freq osc.freq\nwire n.gate osc.gate\nwire osc.l out.left\nwire osc.r out.right\n";
  auto play = [](Player* APlayer, int AKey, bool AIsOn=true) {
    SMIE_NoteEvent on;
    on.type = AIsOn ? SMIE_NoteEvent::ON : SMIE_NoteEvent::OFF;
    on.value = 1.0f;
    on.key = AKey;
    APlayer->engine.note(on);
    APlayer->play(48000);
  };
  Player v(synth);
  play(&v,57);
  CHECK((partial(v.left,220.0 * pow(2.0,-50.0 / 1200.0)) > 0.1) && (partial(v.right,220.0 * pow(2.0,50.0 / 1200.0)) > 0.1) && (fabs(loudness(v.left) - loudness(v.right)) < 0.1));
  CHECK(partial(v.left,220.0 * pow(2.0,50.0 / 1200.0)) < 0.5 * partial(v.right,220.0 * pow(2.0,50.0 / 1200.0)));
  play(&v,57,false);
  v.play(48000);
  CHECK(loudness(v.left) == 0.0);
  Player inside(synth + "knob t.cents \"Detune\"\nknob osc.copies \"Copies\"\n");      // the daw can change these for each note, also inside
  inside.knobs[0] = inside.knobs[1] = 1.0f;              // 100 cents, and all 7
  play(&inside,57);
  CHECK((partial(inside.left,220.0 * pow(2.0,-100.0 / 1200.0)) > 0.1) && (partial(inside.right,220.0 * pow(2.0,100.0 / 1200.0)) > 0.1));
  Player keys(synth + "node k compare 0 0\nset k.b 300\nnode many scale 0 0\nset many.to_low 1\nset many.to_high 7\nwire n.freq k.a\nwire k.out many.in\nwire many.out osc.copies\n");
  play(&keys,57);
  double low = partial(keys.left,220.0);

  // copies inside copies, something that is chosen in each, and both can be turned off

  const std::string nested = pins + "copies box 3\npin box in param on = 1 min 0 max 1\nswitch box silent\npin box in param choice = 0 min 0 max 1\nnode y container 0 0 box\npin y in signal i\npin y out signal o\ncopies y 4\nnode c gain 0 0 y\nset c.gain 0.25\nnode d gain 0 0 box\nset d.gain 0.125\nchoose box y d\n"
    "wire box.i y.i\nwire y.i c.in\nwire c.out y.o\nwire y.o box.o\nwire box.i d.in\nwire d.out box.o\n";
  for (int i=0; i<16; i++) {
    const int outer = 1 + (i & 2), inner = (i & 4) ? 4 : 1;
    Player p(nested + "set box.on " + std::to_string(i & 1) + "\nset box.copies " + std::to_string(outer) + "\nset y.copies " + std::to_string(inner) + "\nset box.choice " + std::to_string(i >> 3) + "\n");
    p.play(4800,[](int) { return 0.4f; });
    float hope = 0.4f * (float)(i & 1) * sqrtf((float)outer) * ((i & 8) ? 0.125f : 0.25f * sqrtf((float)inner));
    CHECK(fabsf(p.left[4799] - hope) < 0.001f);
  }
  Player starts("node box container 0 0\npin box out signal o\ncopies box 4\nnode y container 0 0 box\npin y out signal o\ncopies y 4\nnode w noise 0 0 y\nwire w.out y.o\nwire y.o box.o\nwire box.o out.left\n");
  starts.play(48000);
  CHECK(fabs(loudness(starts.left) - 0.577) < 0.03);      // 16 different ones

  Player deep("node n notes 0 0\nnode box container 0 0\npin box in param freq = 440 min 20 max 5000\npin box out signal o\ncopies box 2\nnode y container 0 0 box\npin y in param freq = 440 min 20 max 5000\npin y out signal o\ncopies y 3\nnode w sine 0 0 y\n"
    "wire n.freq box.freq\nwire box.freq y.freq\nwire y.freq w.freq\nwire w.out y.o\nwire y.o box.o\nwire box.o out.left\nknob y.copies \"Inner\"\nknob box.copies \"Outer\"\n");
  deep.knobs[0] = deep.knobs[1] = 1.0f;
  play(&deep,57);
  CHECK(partial(deep.left,220.0) > 0.05);

  // the way out of the plugin inside each

  Player ends(pins + "copies box 4\nnode g gain 0 0 box\nset g.gain 0.25\nnode o audio_out 0 0 box\nwire box.i g.in\nwire g.out o.right\n");
  ends.play(4800,sine(100.0,0.8));
  ends.play(4800,sine(100.0,0.8));
  CHECK(fabs(partial(ends.right,100.0) - 0.4) < 0.01);

  // the file, and what is wrong in one

  SMIE_Graph graph, again, flat;
  CHECK(graph.parse("g","smie-graph 26\nnode b container 0 0\npin b out signal o\nnode x sine 0 0 b\nwire x.out b.o\ncopies b 8\nknob b.copies \"Voices\"\npreset \"One\" b.copies 8\n") == "");
  std::string text = graph.toText();
  CHECK((text.find("smie-graph 26\n") == 0) && (text.find("\ncopies b 8\n") != std::string::npos) && (again.parse("g",text) == "") && (again.toText() == text) && graph.check(library).empty());
  CHECK(graph.flatten(library,&flat).empty() && (flat.findNode("x") >= 0) && (flat.findNode("x_copy8") >= 0) && (flat.findNode("x_copy9") < 0) && (flat.nodes[flat.findNode("x_copy3")].copy_of == "x"));
  graph.setCopies("b",4);
  CHECK((graph.nodes[0].box.inputs[0].max_value == 4.0f) && (graph.knobs[0].getPreset(0) == 4.0f));
  graph.setCopies("b",16);
  CHECK((graph.knobs[0].getPreset(0) == 16.0f) && (SMIE_Graph::getValue(graph.nodes[0],graph.nodes[0].box.inputs[0]) == 16.0f));
  for (const char* wrong : { "0", "17", "2.5", "many" }) CHECK(!again.parse("g",std::string("smie-graph 26\nnode b container 0 0\ncopies b ") + wrong + "\n").empty());
  CHECK(again.parse("g","smie-graph 26\nnode a container 0 0\nnode b container 0 0 a\nnode c container 0 0 b\ncopies a 8\ncopies b 8\ncopies c 2\n") == "");
  CHECK((again.check(library).size() == 1) && (again.check(library)[0].find("64") != std::string::npos));
  CHECK(low > 0.1);
}

//----------------------------------------------------------------------

// containers that run faster. ATimes 1 is an ordinary container

static std::string makeFast(int ATimes, const std::string& AModule) {
  return "node box container 0 0\npin box in signal i\npin box out signal o\noversample box " + std::to_string(ATimes) + "\nnode x " + AModule +
    "\nwire in.left box.i\nwire box.i x.in\nwire x.out box.o\nwire box.o out.left\n";
}

static std::string inBox(std::string AModule) { return AModule + " 0 0 box\n"; }

// how loud everything is that isn't the tone or its overtones

static double getDirt(int ATimes, double AFreq) {
  Player p(makeFast(ATimes,inBox("drive") + "set x.drive 6"));
  p.play(48000,sine(AFreq,0.8));
  p.play(48000,sine(AFreq,0.8));
  Sound rest = p.left;
  for (int i=1; i*AFreq<24000.0; i+=1) {
    double a = 0.0, b = 0.0, w = 2.0 * M_PI * i * AFreq / 48000.0;
    for (int j=0; j<48000; j++) { a += rest[j] * sin(w * j); b += rest[j] * cos(w * j); }
    for (int j=0; j<48000; j++) rest[j] -= (a * sin(w * j) + b * cos(w * j)) / 24000.0;
  }
  return dB(loudness(rest) / loudness(p.left));
}

static void testFast() {
  double dirt[4];
  for (int i=0; i<4; i++) dirt[i] = getDirt(1 << i,5001.0);
  printf("fast      a tone of 5001 Hz with drive. dirt: %.1f dB, 2x: %.1f, 4x: %.1f, 8x: %.1f\n",dirt[0],dirt[1],dirt[2],dirt[3]);
  CHECK((dirt[1] < dirt[0] - 10.0) && (dirt[2] < dirt[1] - 10.0) && (dirt[3] < -60.0));

  // what goes through is the same, and only a little late

  for (int times : { 2, 4, 8 }) {
    Player p(makeFast(times,"gain 0 0 box\nset x.gain 1"));
    for (double freq : { 50.0, 1000.0, 10000.0, 19000.0 }) {
      p.play(9600,sine(freq,0.5));
      p.play(48000,sine(freq,0.5));
      CHECK(fabs(dB(partial(p.left,freq) / 0.5)) < 0.05);
    }
    p.play(48000,[](int) { return 0.5f; });
    CHECK(fabsf(p.left[47999] - 0.5f) < 1e-4f);
    p.play(1000);
    p.play(1000,[](int i) { return (i == 100) ? 1.0f : 0.0f; });
    double sum = 0.0, middle = 0.0;
    for (int i=0; i<1000; i++) { sum += p.left[i]; middle += p.left[i] * i; }
    printf("fast      %ix: %.1f samples late\n",times,middle / sum - 100.0);
    CHECK((middle / sum - 100.0 > 0.0) && (middle / sum - 100.0 < 8.0));
  }

  // modules inside know that there are more samples in a second

  auto cut = [](int ATimes) {
    Player p(makeFast(ATimes,"ladder 0 0 box\nset x.cutoff 1000"));
    p.play(9600,sine(2000.0,0.5));
    p.play(48000,sine(2000.0,0.5));
    return dB(partial(p.left,2000.0) / 0.5);
  };
  CHECK(fabs(cut(1) - cut(4)) < 0.3);
  auto late = [](int ATimes) {
    Player p(makeFast(ATimes,"delay 0 0 box\nset x.time 0.02"));
    p.play(4800);
    p.play(4800,[](int i) { return (i == 0) ? 1.0f : 0.0f; });
    int at = 0;
    for (int i=0; i<4800; i++) if (fabsf(p.left[i]) > fabsf(p.left[at])) at = i;
    return at;
  };
  CHECK((late(1) == 960) && (late(8) > 960) && (late(8) < 972));

  // a loop inside, something that is off to the side, and values that go to params

  const std::string box = "node box container 0 0\npin box in signal i\npin box in param p\npin box out signal o\noversample box 4\nwire in.left box.i\nwire box.o out.left\n";
  Player loop(box + "set box.p 0.5\nnode m mix 0 0 box\nnode g gain 0 0 box\nnode d delay1 0 0 box\nwire box.i m.a\nwire d.out g.in\nwire box.p g.gain\nwire g.out m.b\nwire m.out d.in\nwire m.out box.o\n");
  loop.play(48000,[](int) { return 0.2f; });
  CHECK(fabsf(loop.left[47999] - 0.4f) < 0.01f);

  // around everything a note is made of, with the sound going in and out of the voices

  auto synth = [](int ATimes) {
    Player p("node n notes 0 0 box\nnode w sine 0 0 box\nnode e envelope 0 0 box\nset e.sustain 1\nnode a multiply 0 0 box\nnode l lfo 0 0 box\nnode v voices 0 0 box\nnode g gain 0 0 box\n"
      "node box container 0 0\npin box out signal o\noversample box " + std::to_string(ATimes) + "\n"
      "wire n.freq w.freq\nwire n.gate e.gate\nwire w.out a.a\nwire e.out a.b\nwire a.out v.left\nwire v.left_out g.in\nwire g.out box.o\nwire box.o out.left\n");
    SMIE_NoteEvent on;
    on.type = SMIE_NoteEvent::ON;
    on.value = 1.0f;
    for (int key : { 57, 64 }) { on.key = key; p.engine.note(on); }
    p.play(48000);
    p.play(48000);
    CHECK(p.engine.getNumPlaying() == 2);
    return std::pair<double,double>(partial(p.left,220.0),partial(p.left,329.6276));
  };
  std::pair<double,double> slow = synth(1), fast = synth(4);
  printf("fast      two notes: %.3f %.3f, 4x: %.3f %.3f\n",slow.first,slow.second,fast.first,fast.second);
  CHECK((slow.first > 0.01) && (fabs(slow.first - fast.first) < 0.01 * slow.first) && (fabs(slow.second - fast.second) < 0.01 * slow.second));

  // out, and in again

  SMIE_Graph graph;
  const std::string head = "smie-graph 4\nnode in audio_in 0 0\nnode out audio_out 0 0\nnode box container 0 0\npin box in signal i\npin box in signal j\npin box out signal o\npin box out signal q\n";
  const std::string tail = "node a gain 0 0 box\nnode b gain 0 0 box\nnode c gain 0 0\nwire in.left box.i\nwire box.i a.in\nwire a.out box.o\nwire box.o c.in\nwire c.out box.j\nwire box.j b.in\nwire b.out box.q\nwire box.q out.left\n";
  CHECK((graph.parse("g",head + tail) == "") && graph.check(library).empty());
  CHECK((graph.parse("g",head + "oversample box 2\n" + tail) == "") && !graph.check(library).empty());
  SMIE_Graph again;
  CHECK((again.parse("g",graph.toText()) == "") && (again.nodes[again.findNode("box")].fast == 2) && (again.toText() == graph.toText()));
  CHECK(graph.parse("g",head + "oversample box 3\n" + tail) != "");
  CHECK(graph.parse("g",head + "oversample in 2\n" + tail) != "");
}

//----------

// the compressor and the gate can listen to another sound than the one they change

static void testSide() {
  auto change = [](const std::string& AModule, const std::string& AMore, float ALevel, float ASide) {
    Player p("node side side_in 0 0\nnode x " + AModule + "\nwire in.left x.left\nwire x.left_out out.left\n" + AMore);
    p.play(48000,sine(200.0,ALevel),sine(3000.0,ASide));
    p.play(48000,sine(200.0,ALevel),sine(3000.0,ASide));
    return dB(partial(p.left,200.0) / ALevel + 1e-6);
  };
  const std::string both = "wire side.left x.listen_left\nwire side.right x.listen_right\n";
  const std::string comp = "compressor 0 0\nset x.attack 0.0001\nset x.release 1";
  printf("side      nothing %.1f dB, loud %.1f, only one side %.1f, not connected %.1f\n",
    change(comp,both,1.0f,0.0f),change(comp,both,0.01f,1.0f),change(comp,"wire side.left x.listen_left\n",1.0f,0.0f),change(comp,"",0.01f,1.0f));
  CHECK(fabs(change(comp,both,1.0f,0.0f)) < 0.1);
  CHECK(fabs(change(comp,both,0.01f,1.0f) + 15.0) < 0.7);
  CHECK(fabs(change(comp,"wire side.left x.listen_left\n",1.0f,0.0f)) < 0.1);      // it doesn't listen to the right side of what it changes
  CHECK(fabs(change(comp,"wire in.right x.right\n",1.0f,0.0f) + 15.0) < 0.7);    // as before
  CHECK(fabs(change("gate 0 0",both,0.001f,0.5f)) < 0.1);
  CHECK(change("gate 0 0",both,0.5f,0.0f) < -60.0);
  CHECK(fabs(change("gate 0 0\nset x.closed -12",both,0.5f,0.0f) + 12.0) < 0.1);

  Player p("node side side_in 0 0\nwire side.left out.left\nwire in.right out.right\n");
  p.play(1000,[](int i) { return i * 0.001f; },[](int i) { return -i * 0.001f; });        // longer than a block
  for (int i : { 0, 1, 63, 64, 255, 256, 999 }) CHECK((p.left[i] == -i * 0.001f) && (p.right[i] == i * 0.001f));

  SMIE_Module m;
  CHECK(m.parse("a.mod","module a\nin signal x\nin signal y\nin signal z = x or y\nout signal o\nsample:\no = z;\n") == "");
  CHECK(m.parse("a.mod","module a\nin signal x\nin signal z = 1 or x\nout signal o\nsample:\no = z;\n") != "");
  CHECK(m.parse("a.mod","module a\nin signal x\nin signal z = x or w\nout signal o\nsample:\no = z;\n") != "");
}

//----------

static void testSmall() {
  auto pan = [](float APlace) {
    Player p("node x pan 0 0\nset x.place " + SMIE_FloatToText(APlace) + "\nwire in.left x.in\nwire x.left out.left\nwire x.right out.right\n");
    p.play(480,[](int) { return 0.5f; });
    return std::pair<float,float>(p.left[479],p.right[479]);
  };
  CHECK((pan(0.0f).first == 0.5f) && (pan(0.0f).second == 0.5f));
  CHECK((pan(-1.0f).second == 0.0f) && (fabsf(pan(-1.0f).first - 0.70711f) < 1e-4f));
  CHECK((pan(1.0f).first == 0.0f) && (fabsf(pan(1.0f).second - 0.70711f) < 1e-4f));

  auto volume = [](float ALevel) {
    Player p("node x volume 0 0\nset x.level " + SMIE_FloatToText(ALevel) + "\nwire in.left x.left\nwire x.right_out out.left\n");
    p.play(480,[](int) { return 0.5f; });
    return p.left[479];
  };
  CHECK((volume(0.0f) == 0.5f) && (volume(-60.0f) == 0.0f));
  CHECK(fabsf(volume(-20.0f) - 0.05f) < 1e-4f);

  auto blend = [](float ABlend) {
    Player p("node a gain 0 0\nset a.gain 0.5\nnode x blend 0 0\nset x.blend " + SMIE_FloatToText(ABlend) + "\nwire in.left x.a\nwire in.left a.in\nwire a.out x.b\nwire x.out out.left\n");
    p.play(480,[](int) { return 0.8f; });
    return p.left[479];
  };
  CHECK((fabsf(blend(0.0f) - 0.8f) < 1e-6f) && (fabsf(blend(1.0f) - 0.4f) < 1e-6f) && (fabsf(blend(0.5f) - 0.6f) < 1e-6f));

  // math

  auto math = [](const std::string& AText, float AInput) {
    Player p(AText + "\nwire x.out out.left\n");
    p.play(9600,[=](int) { return AInput; });
    return p.left[9599];
  };
  CHECK(math("node x add 0 0\nwire in.left x.a\nwire in.left x.b",0.2f) == 0.4f);
  CHECK(fabsf(math("node x scale 0 0\nset x.to_low 0.1\nset x.to_high 0.3\nwire in.left x.in",0.5f) - 0.2f) < 1e-6f);
  CHECK(fabsf(math("node x scale 0 0\nset x.from_low -1\nset x.to_low 1\nset x.to_high 0\nwire in.left x.in",0.5f) - 0.25f) < 1e-6f);
  CHECK(math("node x scale 0 0\nset x.from_low 1\nset x.to_low 0.7\nwire in.left x.in",0.5f) == 0.7f);
  CHECK((math("node x limit 0 0\nset x.high 0.25\nwire in.left x.in",0.5f) == 0.25f) && (math("node x limit 0 0\nwire in.left x.in",-0.5f) == 0.0f));
  CHECK((math("node x curve 0 0\nwire in.left x.in",0.5f) == 0.25f) && (math("node x curve 0 0\nwire in.left x.in",-0.5f) == -0.25f));
  CHECK(fabsf(math("node x smooth 0 0\nwire in.left x.in",0.5f) - 0.5f) < 1e-3f);

  // random: 50 steps in a second, on both sides of 0. smooth has no jumps

  Player jumps("node r random 0 0\nset r.rate 50\nwire r.out out.left\n");
  jumps.play(48000 * 4);
  int count = 0;
  for (size_t i=1; i<jumps.left.size(); i++) if (jumps.left[i] != jumps.left[i-1]) count++;
  CHECK(abs(count - 200) <= 2);
  CHECK((largest(jumps.left) <= 1.0f) && (largest(jumps.left) > 0.8f) && (fabs(average(jumps.left)) < 0.15));
  Player glides("node r random 0 0\nset r.rate 50\nset r.smooth 1\nwire r.out out.left\n");
  glides.play(48000 * 4);
  CHECK(largestStep(glides.left) < 0.005f);

  // lfo: the shapes go from -1 to 1, begin the same way as a sine (up), and are as fast

  for (float shape : { 0.0f, 0.5f, 1.0f, 2.0f, 2.5f, 3.0f }) {
    Player p("node l lfo 0 0\nset l.rate 4\nset l.shape " + SMIE_FloatToText(shape) + "\nwire l.out out.left\n");
    p.play(48000);
    CHECK(largest(p.left) <= 1.0f);
    CHECK(largest(p.left) > 0.9f);
    CHECK(p.left[1000] > 0.0f);
    CHECK(fabs(average(p.left)) < 0.01);
    CHECK(fabs(pitch(p.left) - 4.0) < 0.01);
  }

  // crush: 2 bits are the five steps -1, -0.5, 0, 0.5 and 1

  Player c("node c crush 0 0\nset c.bits 2\nset c.rate 48000\nwire in.left c.in\nwire c.out out.left\n");
  c.play(4800,sine(100.0,1.0));
  bool ok = true;
  for (float x : c.left) if (x * 2.0f != floorf(x * 2.0f)) ok = false;
  CHECK(ok && (largest(c.left) == 1.0f));
}

//----------------------------------------------------------------------

// the gain of one module at a frequency, in dB

static double response(const std::string& AText, const std::string& AIn, const std::string& AOut, double AFrequency) {
  Player p("node x " + AText + "\nwire in.left x." + AIn + "\nwire x." + AOut + " out.left\n");
  p.play(24000,sine(AFrequency));
  p.play(48000,sine(AFrequency));
  return dB(partial(p.left,AFrequency) / 0.5);
}

static void testFilters() {
  std::string eq = "eq 0 0\nset x.low 6\nset x.mid -9\nset x.high 12";
  CHECK(isNear(response(eq,"in","out",20),6.0,0.3));
  CHECK(isNear(response(eq,"in","out",1000),-9.0,0.8));
  CHECK(isNear(response(eq,"in","out",20000),12.0,0.5));
  for (double f : { 30.0, 1000.0, 9000.0 }) CHECK(isNear(response("eq 0 0","in","out",f),0.0,0.01));
  CHECK(response("notch 0 0","in","out",1000) < -50.0);
  CHECK(isNear(response("notch 0 0","in","out",100),0.0,0.1));
  for (double f : { 30.0, 500.0, 9000.0 }) CHECK(isNear(response("allpass 0 0","in","out",f),0.0,0.01));
  CHECK(isNear(response("dc_blocker 0 0","in","out",100),0.0,0.1));
  Player dc("node x dc_blocker 0 0\nwire in.left x.in\nwire x.out out.left\n");
  dc.play(48000,[](int) { return 0.5f; });
  CHECK(fabsf(dc.left[47999]) < 0.001f);
  std::string comb = "comb 0 0\nset x.freq 400\nset x.damping 0";
  CHECK(isNear(response(comb,"in","out",400),-20.0 * log10(0.2),0.3) && isNear(response(comb,"in","out",600),-20.0 * log10(1.8),0.3));

  // the three bands: each has its own part, half at the split, and together they are as loud as what came in

  std::string three = "node x bands 0 0\nnode m mix 0 0\nwire in.left x.in\nwire x.low m.a\nwire x.middle m.b\nwire x.high m.c\nwire m.out out.left\n";
  for (double f : { 40.0, 250.0, 800.0, 2500.0, 9000.0 }) {
    Player b(three);
    b.play(48000,sine(f));
    CHECK(isNear(dB(loudness(b.left,24000) / (0.5 / sqrt(2.0))),0.0,0.1));
  }
  CHECK(isNear(response("bands 0 0","in","low",250),-6.0,0.2) && isNear(response("bands 0 0","in","high",2500),-6.0,0.2));
  CHECK((response("bands 0 0","in","low",2500) < -70.0) && isNear(response("bands 0 0","in","middle",800),0.0,0.6) && (response("bands 0 0","in","high",250) < -70.0));
  CHECK(response("vowel 0 0\nset x.vowel 2","in","out",280) > response("vowel 0 0\nset x.vowel 2","in","out",900) + 15.0);
  Player s("node x select 0 0\nset x.which 2.5\nwire in.left x.b\nwire x.out out.left\n");
  s.play(4800,[](int) { return 0.5f; });
  CHECK(isNear(s.left[4799],0.25,0.001));
  Player bell("node x modal 0 0\nset x.freq 440\nset x.ring 0.5\nset x.bright 0\nwire in.left x.in\nwire x.out out.left\n");
  bell.play(48000,[](int i) { return (i == 0) ? 1.0f : 0.0f; });
  CHECK(isNear(pitch(Sound(bell.left.begin() + 4800,bell.left.begin() + 20000)),440.0,0.5) && (largest(bell.left) < 1.0f));
  CHECK(isNear(dB(loudness(bell.left,28800,29280) / loudness(bell.left,4800,5280)),-60.0,2.0));

  // a resonator is 60 dB softer after the time, and has the right tone

  Player r("node x resonator 0 0\nset x.freq 440\nset x.ring 0.5\nwire in.left x.in\nwire x.out out.left\n");
  r.play(48000,[](int i) { return (i < 48) ? 1.0f : 0.0f; });
  CHECK(isNear(pitch(Sound(r.left.begin() + 100,r.left.begin() + 20000)),440.0,0.5));
  CHECK(isNear(dB(loudness(r.left,24000,24480) / loudness(r.left,480,960)),-58.8,1.0));
}

//----------

static void testSources() {
  for (float f : { 55.0f, 440.0f, 1760.0f }) {
    Player p("node x string 0 0\nset x.freq " + SMIE_FloatToText(f) + "\nset x.ring 3\nwire in.left x.gate\nwire x.out out.left\n");
    p.play(48000,[](int i) { return (i < 100) ? 0.0f : 1.0f; });
    double best = 0.0, where = 0.0;
    for (double c=-30.0; c<=30.0; c+=1.0) {
      double here = partial(p.left,f * pow(2.0,c / 1200.0));
      if (here > best) { best = here; where = c; }
    }
    if (fabs(where) > 3.0) printf("string %.0f Hz: %.0f cents wrong\n",f,where);
    CHECK((best > 0.002) && (fabs(where) <= 3.0));
    CHECK(largest(p.left) < 1.5f);
  }
  Player fm("node x fm 0 0\nset x.freq 200\nset x.amount 1\nwire x.out out.left\n");
  fm.play(48000);
  CHECK(isNear(partial(fm.left,600.0),0.3251,0.01));                // bessel: J1(1) - J2(1)
  CHECK((largest(fm.left) <= 1.0f) && (partial(fm.left,400.0) < 0.001));
  Player h("node x harmonics 0 0\nset x.freq 200\nset x.bright 0.5\nwire x.out out.left\n");
  h.play(48000);
  CHECK(isNear(partial(h.left,400.0) / partial(h.left,200.0),0.5,0.01) && isNear(partial(h.left,800.0) / partial(h.left,200.0),0.125,0.01));
  Player n("node x pink_noise 0 0\nwire x.out out.left\n");
  n.play(48000 * 4);
  CHECK((loudness(n.left) > 0.05) && (largest(n.left) < 1.0f) && (fabs(average(n.left)) < 0.05));
  CHECK(aliasing("harmonics","out") < -90.0);
}

//----------

static void testAnalysis() {
  auto measure = [](const std::string& AText, std::function<float(int)> AInput) {
    Player p("node x " + AText + "\nwire in.left x.in\nnode g gain 0 0\nset g.gain 0.001\nwire x." + ((AText.compare(0,5,"pitch") == 0) ? "freq" : "out") + " g.in\nwire g.out out.left\n");
    p.play(48000,AInput);
    return p.left[47999] * 1000.0f;
  };
  CHECK(isNear(measure("rms 0 0\nset x.time 100",sine(1000.0)),0.3536,0.005));
  CHECK(isNear(measure("follower 0 0",[](int) { return -0.5f; }),0.5,0.001));
  for (double f : { 82.4, 220.0, 440.0, 880.0 }) {
    CHECK(isNear(measure("pitch 0 0",sine(f)) / f,1.0,0.003));
    CHECK(isNear(measure("pitch 0 0",[=](int i) { float t = fmod(i * f / 48000.0,1.0); return t - 0.5f; }) / f,1.0,0.003));    // a saw
  }

  // drums: the gate opens once for each of them, and not for a tone that only goes on

  for (double rate : { 44100.0, 48000.0, 96000.0 }) {
    const double beat = rate * 0.5;                          // 120 beats per minute
    auto drums = [=](int i) {
      double t = fmod(i,beat) / rate;
      int number = (int)(i / beat);
      float hiss = (float)(rand() & 0xffff) / 32768.0f - 1.0f;
      return (float)((number & 1) ? 0.4 * hiss * exp(-t * 20.0) : 0.8 * sin(6.2832 * (50.0 * t + 8.0 * (1.0 - exp(-t * 30.0)))) * exp(-t * 14.0));
    };
    auto countGates = [](const Sound& ASound) { int count = 0; for (size_t i=1; i<ASound.size(); i++) if ((ASound[i] > 0.5f) && (ASound[i - 1] <= 0.5f)) count++; return count; };
    const int size = (int)(rate * 8.0);
    Player h("node a hits 0 0\nnode b hits 0 0\nset b.low 5000\nwire in.left a.in\nwire in.left b.in\nwire a.gate out.left\nwire b.gate out.right\n",rate);
    h.play(size,drums);
    CHECK((countGates(h.left) == 16) && (countGates(h.right) == 8));
    for (int i=1; i<size; i++) if ((h.left[i] > 0.5f) && (h.left[i - 1] <= 0.5f)) CHECK(fmod(i,beat) / rate < 0.02);
    h.play(size,[](int i) { return 0.5f * sinf(i * 0.03f) + 0.2f * sinf(i * 0.0701f); });
    CHECK(countGates(h.left) <= 1);

    Player b("node a beat 0 0\nwire in.left a.in\nwire a.gate out.left\nnode g gain 0 0\nset g.gain 0.001\nwire a.bpm g.in\nwire g.out out.right\n",rate);
    b.play(size,drums);
    CHECK(isNear(b.right[size - 1] * 1000.0,120.0,0.5));
    int count = 0;
    for (int i=size/2; i<size; i++) {
      if ((b.left[i] <= 0.5f) || (b.left[i - 1] > 0.5f)) continue;
      double place = fmod(i,beat) / beat;
      CHECK(fabs(place - floor(place + 0.5)) * 0.5 < 0.012);
      count++;
    }
    CHECK((count >= 7) && (count <= 9));
    b.play(size);                                            // it goes on when it is silent
    CHECK((countGates(b.left) >= 15) && (countGates(b.left) <= 17));
  }

  // six steps in 0.3 s, where there are four different ones

  Player s("node c lfo 0 0\nset c.rate 20\nset c.shape 3\nnode x steps 0 0\nset x.length 4\nset x.step1 0.1\nset x.step2 0.2\nset x.step3 0.3\nset x.step4 0.4\nwire c.out x.clock\nwire x.out out.left\n");
  s.play(48000);
  for (int i=0; i<20; i++) CHECK(isNear(s.left[i * 2400 + 1200],0.1 + 0.1 * (i % 4),0.001));
  Player t("node x trigger 0 0\nwire in.left x.gate\nwire x.out out.left\n");
  t.play(4800,[](int i) { return ((i / 1000) & 1) ? 1.0f : 0.0f; });
  int count = 0;
  for (float x : t.left) if (x > 0.5f) count++;
  CHECK(count == 48 * 2);
}

//----------

// 120 beats per minute, until somebody says something else. it goes on when the song stands still

static void testMael() {
  for (float shape : { 0.0f, 1.0f, 2.0f, 3.0f }) {
    Player p("node x morph 0 0\nset x.freq 440\nset x.shape " + SMIE_FloatToText(shape) + "\nwire x.out out.left\n");
    p.play(48000);
    CHECK(isNear(pitch(p.left),440.0,0.5) && (largest(p.left) > 0.9f) && (largest(p.left) < 1.15f) && (fabs(average(p.left)) < 0.01));
  }
  for (double f : { 55.0, 440.0, 1760.0 }) {
    for (const char* damping : { "0", "0.3", "0.6" }) {
      Player p("node x tuned_delay 0 0\nset x.freq " + SMIE_FloatToText(f) + "\nset x.ring 0.98\nset x.damping " + damping + "\nwire in.left x.in\nwire x.out out.left\n");
      p.play(48000,[&](int i) { return (i < 48000.0 / f) ? sine(f)(i) : 0.0f; });
      CHECK(isNear(pitch(Sound(p.left.begin() + (int)(192000.0 / f),p.left.begin() + (int)(48000.0 * 24.0 / f))) / f,1.0,0.004) && (largest(p.left) < 1.1f));
    }
  }
  Player loud("node x tuned_delay 0 0\nset x.ring 1\nset x.push 1\nset x.drum 0.1\nwire in.left x.in\nwire x.out out.left\n");
  loud.play(48000,sine(220.0));
  CHECK(largest(loud.left) < 2.0f);
  Player two("node x tuned_delay 0 0\nnode y tuned_delay 0 0\nnode more gain 0 0\nset more.gain 2\nnode m mix 0 0\nset y.freq 330\nwire in.left m.a\nwire x.out y.in\nwire y.out more.in\n"
    "wire more.out m.b\nwire m.out x.in\nwire x.out out.left\n");
  two.play(96000,sine(220.0));
  CHECK((largest(two.left) < 4.0f) && (two.engine.getNumBroken() == 0));
}

//----------

static void testSong() {
  auto count = [](const Sound& A) { int n = 0; for (size_t i=1; i<A.size(); i++) if ((A[i] > 0.5f) && (A[i-1] < 0.5f)) n++; return n; };
  Player p("node x clock 0 0\nset x.beats 0.5\nwire x.gate out.left\nwire x.start out.right\n");
  p.play(48000 * 4);
  CHECK((count(p.left) == 16) && (count(p.right) >= 2) && (count(p.right) <= 3));
  p.engine.setSong(60.0f,0.0,true);
  p.play(48000 * 4);
  CHECK(count(p.left) == 7);                                        // the first one is open from the start
  CHECK((p.left[0] == 1.0f) && (p.left[11999] == 1.0f) && (p.left[12001] == 0.0f) && (p.left[24001] == 1.0f));
  p.engine.setSong(60.0f,0.3,true);
  p.play(480);
  CHECK(p.left[100] == 0.0f);
  p.engine.setSong(60.0f,100.0,false);
  p.play(480);
  CHECK(p.left[100] == 0.0f);

  Player l("node x beat_lfo 0 0\nset x.beats 1\nset x.shape 2\nwire x.out out.left\n");
  l.engine.setSong(120.0f,8.25,true);
  l.play(4800);
  CHECK(isNear(l.left[0],0.5,0.001) && isNear(l.left[2400],0.3,0.001));
  // the ones you can draw in

  Player s("node x sequencer 0 0\nset x.root 57\nvalues x note 0 12 7\nvalues x on 1 0 1 1\nset x.steps 4\nwire x.gate out.left\nnode y gain 0 0\nset y.gain 0.001\nwire x.freq y.in\nwire y.out out.right\n");
  s.engine.setSong(60.0f,0.0,true);
  s.play(48000);                                                      // four steps of 12000, open for the first half
  CHECK((s.left[100] == 1.0f) && (s.left[6100] == 0.0f) && (s.left[12100] == 0.0f) && (s.left[24100] == 1.0f) && (s.left[36100] == 1.0f));
  CHECK(isNear(s.right[100],0.22,0.0001) && isNear(s.right[12100],0.22,0.0001) && isNear(s.right[24100],0.22 * pow(2.0,7.0 / 12.0),0.0001) && isNear(s.right[36100],0.22,0.0001));
  s.set("x.note.3",24.0f);
  s.set("x.free",0.0f);
  s.play(48000);
  CHECK(isNear(s.right[36100],0.88,0.0001));
  s.engine.setSong(60.0f,0.0,false);
  s.play(48000);
  CHECK(largest(s.left) == 0.0f);
  s.set("x.free",1.0f);
  s.set("x.length",1.0f);
  s.set("x.on.1",1.0f);
  s.play(48000 * 2);
  CHECK(average(s.left) == 1.0);

  Player g("node x drum_grid 0 0\nvalues x hit 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1 0 1\nwire x.gate1 out.left\nwire x.gate2 out.right\n");
  g.engine.setSong(60.0f,0.0,true);
  g.play(48000 * 4);
  CHECK((count(g.left) == 1) && (g.left[100] == 1.0f) && (g.left[12000 * 15 + 100] == 1.0f) && (count(g.right) == 1) && (g.right[12100] == 1.0f) && (g.right[100] == 0.0f));
  g.engine.setSong(60.0f,-4.0,true);
  g.play(48000);
  CHECK((g.left[100] == 1.0f) && (g.right[12100] == 1.0f));

  Player t("node x beat_time 0 0\nset x.beats 1\nwire x.time out.left\n");
  t.engine.setSong(150.0f,0.0,false);
  t.play(480);
  CHECK(isNear(t.left[100],0.4,0.0001));
}

//----------

// pieces of the sound: stutter, grains, tape. and an envelope that repeats

static void testPieces() {
  auto stutter = [](const std::string& ASettings, double ABeat=0.0) {
    Player p("node x stutter 0 0\nset x.reverse 0\nset x.speed 0\n" + ASettings + "wire in.left x.left\nwire in.right x.right\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p.engine.setSong(120.0f,ABeat + 3.5,true);
    p.play(12000);                                                  // to the beginning of a step
    p.play(96000,[](int i) { return (float)(0.5 * sin(i * 0.05 + i * (i % 24000) * 1e-7)); });
    return p.left;
  };
  auto difference = [](const Sound& A, size_t AFrom, const Sound& B, size_t BFrom, size_t ACount, bool AReverse=false) {
    float most = 0.0f;
    for (size_t i=0; i<ACount; i++) most = std::max(most,fabsf(A[AFrom + i] - B[AReverse ? BFrom - i : BFrom + i]));
    return most;
  };
  Sound dry = stutter("set x.chance 0\n");
  CHECK(isNear(dry[1000],0.5 * sin(50.0 + 0.1),0.001));              // nothing happens to it
  Sound cut = stutter("set x.chance 1\nset x.repeats 2\n");
  CHECK(difference(cut,1000,dry,1000,10000) < 0.001f);               // the first half as it was, and then the same again
  CHECK(difference(cut,13000,dry,1000,10000) < 0.01f);
  CHECK(difference(cut,24000 + 13000,dry,24000 + 1000,10000) < 0.01f);
  CHECK(largestStep(Sound(cut.begin() + 100,cut.end())) < 0.08f);
  Sound back = stutter("set x.chance 1\nset x.repeats 2\nset x.reverse 1\n");
  CHECK(difference(back,13000,dry,11000,10000,true) < 0.05f);
  Sound some = stutter("set x.chance 0.5\nset x.pattern 7\n");
  CHECK(difference(some,0,stutter("set x.chance 0.5\nset x.pattern 7\n"),0,96000) == 0.0f);
  CHECK(difference(some,0,stutter("set x.chance 0.5\nset x.pattern 8\n"),0,96000) > 0.1f);
  int count = 0;
  for (int i=0; i<40; i++) if (difference(stutter("set x.chance 0.3\n",i * 4.0),2000,dry,2000,90000) > 0.1f) count++;
  CHECK((count > 20) && (count < 38));                               // 1 - 0.7^4 is 76 %

  // held down by hand

  Player hand("node x stutter 0 0\nset x.chance 0\nset x.repeats 8\nset x.reverse 0\nset x.speed 0\nwire in.left x.left\nwire in.right x.right\nwire x.left_out out.left\n");
  hand.engine.setSong(120.0f,0.1,true);
  hand.play(1000,sine(300.0,0.5));
  hand.set("x.now",1.0f);
  hand.play(48000,[](int i) { return (i < 24000) ? 0.5f * sinf(i * 0.05f) : 0.0f; });
  CHECK(loudness(hand.left,40000) > 0.3);
  hand.set("x.now",0.0f);
  hand.play(4800);
  CHECK(largest(Sound(hand.left.begin() + 1000,hand.left.end())) < 0.0001f);

  // one octave up, about as loud as before. and frozen

  Player g("node x grains 0 0\nset x.pitch 12\nset x.mix 1\nset x.width 0\nwire in.left x.left\nwire in.right x.right\nwire x.left_out out.left\nwire x.right_out out.right\n");
  g.play(96000,sine(500.0,0.5));
  int up = 0;
  for (size_t i=48001; i<96000; i++) if ((g.left[i] >= 0.0f) && (g.left[i-1] < 0.0f)) up++;
  CHECK((up > 900) && (up < 1100));
  CHECK((loudness(g.left,48000) > 0.15) && (loudness(g.left,48000) < 0.6));
  CHECK(largestStep(g.left) < 0.15f);
  g.set("x.freeze",1.0f);
  g.play(48000);
  CHECK(loudness(g.left,24000) > 0.15);
  g.set("x.freeze",0.0f);
  g.play(96000);
  CHECK(loudness(g.left,72000) < 0.001);

  // as late as it says, and as loud. then it moves the pitch

  Player t("node x tape 0 0\nset x.wow 0\nset x.flutter 0\nset x.wear 0\nset x.drive 1\nwire in.left x.left\nwire in.right x.right\nwire x.left_out out.left\n");
  t.play(2000,[](int i) { return (i == 100) ? 0.1f : 0.0f; });
  size_t top = std::max_element(t.left.begin(),t.left.end()) - t.left.begin();
  CHECK((top >= 339) && (top <= 342));
  t.play(9600,sine(500.0,0.1));
  CHECK(isNear(loudness(t.left,4800),0.0707,0.004));
  t.play(48000,sine(500.0,0.1));
  Sound still = t.left;
  t.set("x.wow",1.0f);
  t.play(48000,sine(500.0,0.1));
  CHECK(difference(still,10000,t.left,10000,30000) > 0.05f);

  Player c("node x contour 0 0\nset x.attack 0.01\nset x.decay 0.05\nset x.sustain 0.4\nset x.release 0.1\nwire in.left x.gate\nwire x.out out.left\n");
  c.play(9600,[](int) { return 1.0f; });
  CHECK((c.left[240] > 0.6f) && (c.left[470] < 1.0f) && (c.left[486] > 0.98f));
  CHECK(isNear(c.left[9500],0.4,0.01));
  c.play(9600);
  CHECK((c.left[2400] > 0.02f) && (c.left[2400] < 0.1f) && (c.left[9599] < 0.0001f));
  c.set("x.loop",1.0f);
  c.play(48000,[](int) { return 1.0f; });
  count = 0;
  for (size_t i=1; i<c.left.size(); i++) if ((c.left[i] > 0.8f) && (c.left[i-1] <= 0.8f)) count++;
  CHECK((count > 10) && (count < 25));
}

//----------

// a filter that is another one for each step

static void testChanceFilter() {
  auto play = [](const std::string& ASettings, double AHz, int ASeconds=2) {
    Player p("node x chance_filter 0 0\n" + ASettings + "wire in.left x.left\nwire in.right x.right\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p.engine.setSong(120.0f,0.0,true);
    p.play(48000 * ASeconds,sine(AHz,0.5));
    return p.left;
  };
  auto only = [](const char* AName) {
    std::string text = "set x.chance 1\nset x.move 0\nset x.resonance 0.3\nset x.cutoff 1000\n";
    for (const char* name : {"low","high","band","fold"}) text += std::string("set x.") + name + ((strcmp(name,AName) == 0) ? " 1\n" : " 0\n");
    return text;
  };
  const double same = 0.35355;
  CHECK(isNear(loudness(play("set x.chance 0\n",1000.0)),same,0.001));
  CHECK(isNear(loudness(play(only("low"),60.0)),same,0.02) && (loudness(play(only("low"),12000.0),500) < 0.02));
  CHECK(isNear(loudness(play(only("high"),12000.0)),same,0.03) && (loudness(play(only("high"),60.0),500) < 0.02));
  CHECK((loudness(play(only("band"),1000.0)) > 0.25) && (loudness(play(only("band"),60.0),500) < 0.06) && (loudness(play(only("band"),16000.0),500) < 0.06));
  CHECK(isNear(loudness(play(only("fold"),60.0)),same * sqrt(2.0),0.02));               // up to 1 it is only louder
  CHECK(isNear(loudness(play("set x.chance 1\nset x.low 0\nset x.high 0\nset x.band 0\nset x.fold 0\n",1000.0)),same,0.001));

  // it moves during the step: a tone at 1000 Hz isn't as loud all the way

  Sound moved = play(only("low") + "set x.move 8\n",1000.0,8);
  int up = 0, down = 0;
  for (int i=0; i<16; i++) {
    const double a = loudness(Sound(moved.begin() + i * 24000 + 1000,moved.begin() + i * 24000 + 5000));
    const double b = loudness(Sound(moved.begin() + i * 24000 + 19000,moved.begin() + i * 24000 + 23000));
    if (b > a * 2.0) up++;
    if (a > b * 2.0) down++;
  }
  CHECK((up > 2) && (down > 2) && (up + down == 16));

  // the same number gives the same, and about as many as it says. nothing clicks

  Sound some = play("set x.pattern 7\n",300.0,30);
  CHECK(some == play("set x.pattern 7\n",300.0,30));
  CHECK(some != play("set x.pattern 8\n",300.0,30));
  Player often("node x chance_filter 0 0\nset x.chance 0.3\nset x.low 0\nset x.high 0\nset x.band 0\nset x.fold 1\nset x.move 0\nwire in.left x.left\nwire x.left_out out.left\n");
  often.engine.setSong(120.0f,0.0,true);
  often.play(24000 * 200,[](int) { return 0.25f; });
  int count = 0;
  for (int i=0; i<200; i++) if (often.left[i * 24000 + 12000] > 0.3f) count++;
  CHECK((count > 40) && (count < 80));
  Sound soft = play("set x.chance 1\nset x.fold 0\nset x.resonance 0\n",100.0,20);
  CHECK(largestStep(soft) < 0.05f);

  // only when it is told to, and from a stutter

  Player told("node x chance_filter 0 0\n" + only("low") + "wire in.left x.left\nwire in.right x.on\nwire x.left_out out.left\n");
  told.play(4800,[](int) { return 0.0f; });
  CHECK(largest(told.left) == 0.0f);
  Player cut("node a stutter 0 0\nset a.chance 0.5\nset a.pattern 3\nnode x chance_filter 0 0\nset x.chance 1\nset x.low 0\nset x.high 0\nset x.band 0\nset x.fold 1\nset x.move 0\n"
    "wire in.left x.left\nwire a.cut x.on\nwire x.left_out out.left\nwire a.cut out.right\n");
  cut.engine.setSong(120.0f,0.0,true);
  cut.play(24000 * 40,[](int) { return 0.25f; });
  int right = 0;
  count = 0;
  for (int i=0; i<40; i++) {
    const int at = i * 24000 + 12000;
    if (cut.right[at] > 0.5f) count++;
    if ((cut.right[at] > 0.5f) == (cut.left[at] > 0.3f)) right++;
  }
  CHECK((right == 40) && (count > 8) && (count < 32));
}

//----------

// an arpeggio that is drawn

static void testPatternArp() {
  const std::string head = "node a pattern_arp 0 0\nset a.wait 0\n";
  (void)head;
  auto row = [](const std::string& AName, std::vector<std::array<float,4>> ABlocks) {        // from the bottom, step, length, how hard (0 to 1)
    std::vector<float> list(512,0.0f);
    for (const auto& b : ABlocks) for (int i=0; i<(int)b[2]; i++) list[(7 - (int)b[0]) * 64 + (int)b[1] + i] = i ? 0.02f : 0.1f + 0.9f * b[3];
    std::string text = "values a " + AName;
    for (float x : list) text += " " + SMIE_FloatToText(x);
    return text + "\n";
  };
  const std::string drawn = "values a drawn 1\nset a.touch 0\nset a.length 1\n" + row("block",{ { 0,0,2,1.0f }, { 1,1,1,0.5f }, { 2,1,1,0.5f }, { 3,3,1,0.5f } }) + row("block2",{ { 1,0,1,1.0f } });
  // a step is 6000 samples at 120 bpm, and there are four of them
  auto play = [&](MidiPlayer* APlayer, int AStep) { APlayer->engine.setSong(120.0f,AStep * 0.25,true); return APlayer->run(24,250); };

  MidiPlayer p("node a pattern_arp 0 0\nset a.steps 4\n" + drawn);
  p.midi(0x90,67,100);
  p.midi(0x90,60,100);
  p.midi(0x90,64,100);
  CHECK(play(&p,0) == "on 1 60 127;");
  CHECK(play(&p,1) == "on 1 67 64;on 1 64 64;");
  std::string text = play(&p,2);
  CHECK(text.find("off 1 60") != std::string::npos && text.find("off 1 64") != std::string::npos && text.find("off 1 67") != std::string::npos && p.getOpen() == 0);
  CHECK(play(&p,3) == "on 1 72 64;");                                   // an octave up
  CHECK(play(&p,4) == "off 1 72 0;on 1 60 127;" || p.text == "on 1 60 127;off 1 72 0;");
  p.midi(0x80,60,0);
  p.midi(0x80,64,0);
  p.midi(0x80,67,0);
  CHECK((play(&p,5) == "off 1 60 0;") && (p.getOpen() == 0));
  CHECK(play(&p,8) == "");
  p.midi(0x90,50,100);                                                 // in the middle of a block: it isn't too late
  CHECK(play(&p,9).find("on 1 50 127") != std::string::npos);
  p.midi(0x80,50,0);
  play(&p,10);
  CHECK(p.getOpen() == 0);

  // hold, silent rows, another channel, another pattern, and in the order they were hit

  MidiPlayer h("node a pattern_arp 0 0\nset a.steps 4\nset a.hold 1\nset a.above 0\nset a.channel 3\nset a.order 1\nset a.transpose 12\n" + drawn);
  h.midi(0x90,67,100);
  h.midi(0x90,60,100);
  h.engine.setSong(120.0f,0.75,true);
  h.run(1);
  h.midi(0x80,67,0);
  h.midi(0x80,60,0);
  CHECK(play(&h,0) == "on 3 79 127;");
  CHECK(play(&h,1) == "on 3 72 64;");
  play(&h,2);
  CHECK((play(&h,3) == "") && (h.getOpen() == 0));
  h.set("a.pattern",2.0f);
  CHECK(play(&h,4) == "on 3 72 127;");
  h.set("a.hold",0.0f);
  play(&h,5);
  CHECK((play(&h,8) == "") && (h.getOpen() == 0));

  // without drawing anything it goes up and down, and one click makes that pattern yours

  MidiPlayer s("node a pattern_arp 0 0\n");
  s.midi(0x90,60,127);
  s.midi(0x90,64,127);
  s.midi(0x90,67,127);
  std::string keys;
  for (int i=0; i<16; i++) { std::istringstream lines(play(&s,i)); for (std::string line; std::getline(lines,line,';'); ) if (line.compare(0,2,"on") == 0) keys += line.substr(5,line.rfind(' ') - 5) + " "; }
  CHECK(keys == "60 64 67 72 76 79 84 88 88 84 79 76 72 67 64 60 ");
  Hand hand(&s,"a",420,198);
  hand.click(400,5);
  CHECK((s.values["a.drawn.0"]->load() == 1.0f) && (s.values["a.block." + std::to_string(7 * 64)]->load() == 1.0f) && (s.values["a.block.15"]->load() > 0.5f));

  // as an instrument: freq and gate, one at a time

  Player t("node a pattern_arp 0 0\nset a.steps 4\n" + drawn + "node z scale 0 0\nset z.to_high 0.001\nwire a.freq z.in\nwire z.out out.left\nwire a.gate out.right\n");
  t.engine.setSong(120.0f,0.0,true);
  SMIE_NoteEvent event;
  event.type = SMIE_NoteEvent::MIDI;
  event.channel = 0x90;
  event.key = 69;
  event.what = 100;
  t.engine.note(event);
  t.play(24000);
  CHECK(isNear(t.left[3000],0.44,0.001) && (t.right[3000] == 1.0f) && (t.right[15000] == 0.0f) && (average(t.right) > 0.7));

  // anything at once: no note is left hanging. run and midi check the rest

  srand(3);
  MidiPlayer w("node a pattern_arp 0 0\n");
  Hand wild(&w,"a",420,198);
  for (int i=0; i<400; i++) {
    const int what = rand() % 6, key = 40 + rand() % 40;
    if (what == 0) w.midi(0x90,key,1 + rand() % 126);
    if (what == 1) w.midi(0x80,key,0);
    if (what == 2) wild.drag((float)(rand() % 420),(float)(rand() % 198),(float)(rand() % 420),(float)(rand() % 198));
    if (what == 3) { const char* names[] = { "a.steps", "a.pattern", "a.chain", "a.rows", "a.above", "a.order", "a.start", "a.swing", "a.length", "a.hold" }; const float most[] = { 64, 8, 8, 8, 2, 1, 1, 0.6f, 1, 1 }; const int n = rand() % 10; w.set(names[n],fmaxf(most[n] * (float)(rand() % 100) / 99.0f,(n < 4) ? 2.0f : 0.0f)); }
    if (what == 4) w.engine.setSong(60.0f + rand() % 100,(double)(rand() % 64) * 0.25,(rand() % 4) > 0);
    w.run(8,200);
  }
  w.set("a.hold",0.0f);
  for (int key=0; key<128; key++) w.midi(0x80,key,0);
  w.run(10,200);
  CHECK((w.getOpen() == 0) && (w.most > 1));
}

//----------------------------------------------------------------------

// lines to drag between low and high parts, and a filter with several kinds

static void testCrossover() {
  auto wave = [](double AHz) { return [=](int i) { return (float)(0.3 * sin(6.283185307179586 * AHz * i / 48000.0)); }; };
  auto gain = [&](Player* APlayer, double AHz) {                       // in dB
    APlayer->play(9600,wave(AHz));
    APlayer->play(9600,wave(AHz));
    return dB(loudness(APlayer->left) / (0.3 * sqrt(0.5)));
  };
  const std::string wires = "wire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n";
  const float w = 420, h = 200;
  auto across = [&](double AHz) { return (float)(6.0 + (w - 12.0) * log10(AHz / 20.0) / 3.0); };
  auto up = [&](double ADb) { return (float)(6.0 + (h - 12.0) * (12.0 - ADb) / 48.0); };

  // nothing changed: as loud everywhere, however many there are

  for (int count=0; count<=8; count++) {
    std::string values = "values x bands " + std::to_string(count) + "\nvalues x edges 0.1 0.2 0.35 0.5 0.6 0.8 0.95\n";
    Player p("node x band_levels 0 0\n" + values + wires);
    double most = 0.0;
    for (double hz : { 25.0, 100.0, 200.0, 632.0, 2500.0, 5000.0, 15000.0 }) most = fmax(most,fabs(gain(&p,hz)));
    if (most > 0.05) printf("band_levels %i: %.3f dB wrong\n",count,most);
    CHECK(most < 0.05);
  }

  // the mouse: lines, levels, mute, solo, more and fewer

  Player p("node x band_levels 0 0\n" + wires);
  Hand hand(&p,"x",w,h);
  auto value = [&](const char* AName) { return p.values[std::string("x.") + AName]->load(); };
  hand.drag(across(500),up(0),across(500),up(-20));
  CHECK((value("bands.0") == 3.0f) && isNear(value("level.1"),-20.0,0.5) && isNear(gain(&p,700),-20.0,1.0) && isNear(gain(&p,30),0.0,0.1) && isNear(gain(&p,15000),0.0,0.1));
  hand.drag(6 + (w - 12) * 0.333f,50,across(1000),50);
  CHECK(isNear(value("edges.0"),(across(1000) - 6) / (w - 12),0.01) && isNear(gain(&p,300),0.0,0.3));
  hand.drag(across(1000),50,across(15000),50);                          // not over the next one
  CHECK((value("edges.0") < value("edges.1") - 0.04f) && (value("edges.0") > value("edges.1") - 0.06f));
  hand.twice(across(100),40);                                           // a new line
  CHECK((value("bands.0") == 4.0f) && isNear(value("edges.0"),(across(100) - 6) / (w - 12),0.001) && isNear(value("level.2"),-20.0,0.5));
  hand.twice(6 + (w - 12) * value("edges.1") + 12,up(value("level.2")));
  CHECK((value("bands.0") == 4.0f) && (value("level.2") == 0.0f) && isNear(gain(&p,2300),0.0,0.1));
  hand.drag(across(400),up(0),across(400),up(12) - 50);
  CHECK((value("level.1") == 12.0f) && isNear(gain(&p,400),12.0,0.2));
  const float row = h - 6 - 12;                   // the buttons of the second part, 100 to 2000 Hz
  const float center = 6 + (w - 12) * 0.5f * (value("edges.0") + value("edges.1"));
  hand.click(center - 17,row);
  CHECK((value("off.1") == 1.0f) && (gain(&p,400) < -40.0) && isNear(gain(&p,30),0.0,0.2));
  hand.click(center,row);
  CHECK((value("off.1") == 2.0f) && isNear(gain(&p,400),12.0,0.2) && (gain(&p,20) < -30.0) && (gain(&p,15000) < -40.0));
  hand.click(center,row);
  hand.click(center + 17,row);
  CHECK((value("bands.0") == 3.0f) && (value("off.1") == 0.0f) && (value("level.0") == 0.0f) && (value("level.1") == 0.0f) && isNear(gain(&p,400),0.0,0.1));
  hand.twice(6 + (w - 12) * value("edges.0"),60);
  hand.twice(6 + (w - 12) * value("edges.0"),60);
  CHECK((value("bands.0") == 1.0f) && isNear(gain(&p,400),0.0,0.1));
  for (int i=0; i<20; i++) hand.twice(20 + i * 20,40);                  // never more than eight
  CHECK((value("bands.0") <= 8.0f) && (value("bands.0") >= 7.0f));
  srand(5);
  bool fine = true;
  for (int i=0; i<600; i++) {
    const float x = (float)(rand() % 420), y = (float)(rand() % 200), x2 = (float)(rand() % 500 - 40), y2 = (float)(rand() % 260 - 30);
    if (i % 3) hand.drag(x,y,x2,y2,i & 8); else hand.twice(x,y);
    for (int j=1; j<(int)value("bands.0"); j++) {
      const float edge = p.values["x.edges." + std::to_string(j - 1)]->load(), next = (j < (int)value("bands.0") - 1) ? p.values["x.edges." + std::to_string(j)]->load() : 1.0f;
      if (!(edge > 0.04f) || !(next > edge + 0.04f)) fine = false;
    }
    if ((value("bands.0") < 1.0f) || (value("bands.0") > 8.0f)) fine = false;
    if (i % 20 == 0) { p.play(480,wave(200)); if (!(largest(p.left) < 4.0f)) fine = false; }
  }
  CHECK(fine);

  // other levels, other numbers of parts: no clicks

  Player c("node x band_levels 0 0\n" + wires);
  c.play(9600,wave(150));
  c.set("x.level.0",-30.0f);
  c.play(4800,[&](int i) { return wave(150)(9600 + i); });
  CHECK(largestStep(c.left) < 0.01f);
  c.set("x.level.0",0.0f);
  c.play(4800,[&](int i) { return wave(150)(14400 + i); });
  c.set("x.bands.0",1.0f);
  c.play(4800,[&](int i) { return wave(150)(19200 + i); });
  CHECK(largestStep(c.left) < 0.015f);

  // each part with its own outputs, and together again

  Player s("node x band_split 0 0\nvalues x bands 4\nvalues x edges 0.2 0.4 0.8 0 0 0 0\nnode a add 0 0\nnode b add 0 0\nnode c add 0 0\nwire in.left x.left\nwire x.left_1 a.a\nwire x.left_2 a.b\nwire x.left_3 b.a\nwire x.left_4 b.b\nwire a.out c.a\nwire b.out c.b\nwire c.out out.left\n");
  double wrong = 0.0;
  for (double hz : { 40.0, 79.6, 300.0, 1500.0, 5023.0, 12000.0 }) wrong = fmax(wrong,fabs(gain(&s,hz)));
  if (wrong > 0.05) printf("band_split: %.3f dB wrong\n",wrong);
  CHECK(wrong < 0.05);
  const double where[4] = { 30, 178, 1260, 14000 };
  for (int i=0; i<4; i++) {
    Player one("node x band_split 0 0\nvalues x bands 4\nvalues x edges 0.2 0.4 0.8 0 0 0 0\nwire in.left x.left\nwire x.left_" + std::to_string(i + 1) + " out.left\n");
    for (int j=0; j<4; j++) CHECK((i == j) ? (gain(&one,where[j]) > -1.5) : (gain(&one,where[j]) < -18.0));
  }

  // the compressor: -10.5 dB in, and the threshold at -30.5

  auto press = [&](const std::string& ASets, double AHz, double ALevel=0.3) {
    Player k("node x band_compressor 0 0\nset x.automatic 0\nvalues x threshold -30.4576 -30.4576 -30.4576 0 0 0 0 0\n" + ASets + wires);
    auto quiet = [&](int i) { return (float)(wave(AHz)(i) * ALevel / 0.3); };
    k.play(48000,quiet);
    k.play(48000,quiet);
    return dB(loudness(k.left) / (ALevel * sqrt(0.5)));
  };
  CHECK(isNear(press("set x.down 0\n",800),0.0,0.05));
  CHECK(isNear(press("set x.down 1\n",800),-20.0,1.5) && isNear(press("set x.down 0.5\n",800),-10.0,0.7));
  CHECK(isNear(press("set x.down 1\n",40),-20.0,1.5) && isNear(press("set x.down 1\n",10000),-20.0,1.5));
  CHECK(isNear(press("set x.down 1\nset x.mix 0\n",800),0.0,0.05));
  CHECK(isNear(press("set x.down 0\nset x.up 1\n",800,0.003),14.0,1.0) && isNear(press("set x.down 0\nset x.up 1\n",800,0.00005),0.0,1.0));
  CHECK(isNear(press("set x.down 0\nvalues x gain 0 6 0 0 0 0 0 0\n",800),6.0,0.2));
  Player k("node x band_compressor 0 0\n" + wires);
  k.play(48000,wave(800));
  Hand knob(&k,"x",w,h);
  knob.mouse.turn(across(800),60,2.0f,false,false);
  knob.tell();
  CHECK(k.values["x.gain.1"]->load() == 1.0f);

  // the filter with several kinds

  auto filter = [&](int AKind, double AHz, const std::string& AMore="set x.resonance 0\n") {
    Player f("node x multi_filter 0 0\nset x.kind " + std::to_string(AKind) + "\n" + AMore + wires);
    return gain(&f,AHz);
  };
  CHECK(isNear(filter(0,100),0.0,0.1) && isNear(filter(0,1000),-3.0,0.2) && isNear(filter(0,4000),-24.5,1.5));
  CHECK(isNear(filter(1,100),0.0,0.1) && isNear(filter(1,1000),-3.0,0.3) && (filter(1,4000) < -46.0));
  CHECK(isNear(filter(2,1000),0.0,0.1) && (filter(2,100) < -12.0) && (filter(2,10000) < -12.0));
  CHECK(isNear(filter(3,10000),0.0,0.1) && isNear(filter(3,250),-24.0,1.5));
  CHECK(isNear(filter(4,10000),0.0,0.1) && isNear(filter(4,250),-48.0,2.0));
  CHECK((filter(5,1000) < -40.0) && isNear(filter(5,50),0.0,0.4) && isNear(filter(6,1000),12.0,0.2) && isNear(filter(6,30),0.0,0.4));
  CHECK(filter(1,1000,"set x.resonance 0.98\n") > 20.0);
  Player g("node x multi_filter 0 0\n" + wires);
  float step = 0.0f;
  for (int i=0; i<14; i++) { g.set("x.kind",(float)(i * 3 % 7)); g.play(4800,[&](int j) { return wave(150)(i * 4800 + j); }); step = fmaxf(step,largestStep(g.left)); }
  if (step > 0.08f) printf("multi_filter: a step of %.3f\n",step);
  CHECK(step < 0.08f);
}

//----------------------------------------------------------------------

// a landscape: the right pitch, about as loud everywhere, larger is brighter, and nothing between the overtones

// widgets: xy_pad, range, bend and curve_points

// what comes in can fit so well with the room or the mouth that far too much comes out

static void testNotTooLoud() {
  Player p("node a saw 0 0\nset a.freq 130.8\nnode b saw 0 0\nset b.freq 196\nnode m mix 0 0\nwire a.out m.a\nwire b.out m.b\nnode g gain 0 0\nset g.gain 0.1\nwire m.out g.in\n"
           "node x convolution_move 0 0\nfile x room \"bell.wav\"\nset x.mix 1\nwire g.out x.left\nwire g.out out.left\nwire x.left_out out.right\n");
  p.play(48000 * 4);
  CHECK((loudness(p.right) < loudness(p.left) * 2.0f) && (loudness(p.right) > loudness(p.left) * 0.3f));
  Player v("node o saws 0 0\nset o.freq 60\nnode x voice_shape 0 0\nwire o.left x.tone\nwire in.left x.speech\nwire x.out out.left\n");
  v.play(48000 * 2,[](int i) {
    const float t = fmodf((float)i / 48000.0f,0.5f);
    return 0.5f * sinf(6.2831853f * (50.0f * t + 4.0f * (1.0f - expf(-t * 30.0f)))) * expf(-t * 9.0f);
  });
  CHECK((largest(v.left) < 1.5f) && (largest(v.left) > 0.1f));
}

//----------

static void testSurface() {
  auto run = [](const std::string& AValues, float AX, float AY) {
    Player p("node f surface 0 0\nset f.glide 0\nset f.low -1\nset f.high 3\n" + AValues + "\nset f.x " + std::to_string(AX) + "\nset f.y " + std::to_string(AY) + "\nwire f.out out.left\n");
    p.play(960);
    return p.left[900];
  };
  CHECK(isNear(run("set f.start 1",0,0),-1,1e-4) && isNear(run("set f.start 1",1,1),3,1e-4) && isNear(run("set f.start 1",1,0),1,1e-3));
  CHECK(isNear(run("set f.start 2",1,0),-1,1e-4) && isNear(run("set f.start 2",0,1),-1,1e-4) && isNear(run("set f.start 2",1,1),3,1e-4));
  CHECK(isNear(run("set f.start 6",0.3f,0.9f),1,1e-4) && isNear(run("set f.start 1",7,-3),1,1e-3));                     // outside is at the edge
  for (int start=0; start<8; start++) for (int points=2; points<=8; points+=3) for (int soft=0; soft<2; soft++) {
    Player p("node f surface 0 0\nset f.glide 0\nset f.start " + std::to_string(start) + "\nset f.points " + std::to_string(points) + "\nset f.soft " + std::to_string(soft) +
             "\nnode l lfo 0 0\nset l.rate 3\nset l.shape 0\nnode m scale 0 0\nset m.from_low -1\nset m.from_high 1\nset m.to_low 0\nset m.to_high 1\nwire l.out m.in\nwire m.out f.x\nset f.y 0.37\nwire f.out out.left\n");
    p.play(48000);
    CHECK((largest(p.left) <= 1.0001f) && (largestStep(p.left) < 0.01f));                                    // no edges to fall over
    for (float x : p.left) if (x < -0.0001f) { CHECK(!"below the bottom"); break; }
  }

  // pull in it, a double-click beside the points begins again

  Player p("node f surface 0 0\nset f.glide 0\nset f.start 6\nset f.x 0\nset f.y 0\nwire f.out out.left\n");
  Hand hand(&p,"f",240,170);
  p.play(480);
  float px = -1.0f;
  for (float y=169.0f; (px < 0.0f) && (y>0.0f); y-=2.0f) for (float x=1.0f; x<240.0f; x+=2.0f) {              // find the one at the front, to the left
    hand.press(x,y);
    hand.move(x,y - 30.0f);
    hand.release();
    p.play(480);
    if (p.left[400] > 0.55f) { px = x; break; }
  }
  CHECK((px >= 0.0f) && (p.values["f.made.0"]->load() == 4.0f));
  p.set("f.points",7.0f);                                                                                     // the corner is as high with more points
  const float before = p.left[400];
  p.play(480);
  CHECK(isNear(p.left[400],before,0.001));
  hand.twice(120,2);
  p.play(480);
  CHECK((p.values["f.made.0"]->load() == 0.0f) && isNear(p.left[400],0.5,1e-3));

  // films. they work the same without a picture

  Player k("node k film_knob 0 0\nset k.value 0.25\nset k.low 0.1\nset k.high 0.5\nwire k.out out.left\nnode m film_meter 0 0\nwire k.out m.in\nwire m.out out.right\n");
  k.play(480);
  CHECK(isNear(k.left[400],0.2,1e-6) && isNear(k.right[400],0.2,1e-6));
}

//----------

static void testWidgets() {
  auto value = [](Player& APlayer, const std::string& AName) { return APlayer.values[AName]->load(); };

  Player p("node x xy_pad 0 0\nset x.glide 0\nset x.free 0\nwire x.x_out out.left\nwire x.y_out out.right\nnode g gain 0 0\nset g.gain 0.5\nwire x.gate g.in\n");
  Hand pad(&p,"x",200,100);
  p.play(480);
  CHECK((p.left[400] == 0.5f) && (p.right[400] == 0.5f));
  pad.press(50,20);
  CHECK((value(p,"x.touch.0") == 1.0f) && (value(p,"x.x") == 0.25f) && isNear(value(p,"x.y"),0.8,1e-6));
  pad.move(400,-20);                                                  // outside of it
  p.play(480);
  CHECK((p.left[400] == 1.0f) && (p.right[400] == 1.0f));
  pad.release();
  CHECK((value(p,"x.touch.0") == 0.0f) && (value(p,"x.x") == 1.0f));
  p.set("x.let_go",1.0f);
  pad.click(20,20);
  CHECK((value(p,"x.x") == 0.5f) && (value(p,"x.y") == 0.5f));

  // a path with straight lines around a square, with the same time for each side

  std::string square = "node x xy_pad 0 0\nset x.glide 0\nset x.play 1\nset x.round 0\nset x.beats 4\nvalues x path_x 0.2 0.8 0.8 0.2\nvalues x path_y 0.2 0.2 0.8 0.8\nvalues x points 4\nwire x.x_out out.left\nwire x.y_out out.right\n";
  Player q(square);
  q.engine.setSong(60.0f,0.0,true);
  q.play(48000 * 4);
  CHECK(isNear(q.left[1],0.2,0.001) && isNear(q.left[24000],0.5,0.002) && isNear(q.right[24000],0.2,0.001) && isNear(q.left[72000],0.8,0.001) && isNear(q.right[72000],0.5,0.002) && isNear(q.right[168000],0.5,0.002));
  q.set("x.way",1.0f);                                                // there and back: three sides in 2 beats
  q.engine.setSong(60.0f,0.0,true);
  q.play(48000 * 4);
  CHECK(isNear(q.right[48000],0.5,0.003) && isNear(q.left[48000],0.8,0.003) && isNear(q.left[95990],0.2,0.003) && isNear(q.right[95990],0.8,0.003) && isNear(q.right[144000],0.5,0.003));
  q.set("x.way",0.0f);
  q.set("x.clock",1.0f);
  q.set("x.seconds",1.0f);
  q.play(48000);
  const Sound once = q.left;
  q.play(48000);
  CHECK((largestStep(once) < 0.001f) && (largest(once) > 0.79f) && isNear(once[30000],q.left[30000],0.001));
  for (float round : { 0.0f, 0.5f, 1.0f }) for (float pace : { 0.0f, 1.0f }) {
    q.set("x.round",round);
    q.set("x.pace",pace);
    q.play(480);
    q.play(48000);
    CHECK((largestStep(q.left) < 0.001f) && (largestStep(q.right) < 0.001f) && (largest(q.left) <= 1.0f));
    float slow = 1.0f, fast = 0.0f;
    for (int i=0; i<48000-480; i+=480) {
      const float far = hypotf(q.left[i + 480] - q.left[i],q.right[i + 480] - q.right[i]);
      slow = fminf(slow,far);
      fast = fmaxf(fast,far);
    }
    if (pace == 0.0f) CHECK(slow > fast * 0.65f);                     // the corners are cut a little
  }

  // points with the mouse

  Hand path(&q,"x",100,100);
  path.press(80,50);                                                  // on the right side of the square, so between the second and the third
  path.move(90,50);
  path.release();
  CHECK((value(q,"x.points.0") == 5.0f) && isNear(value(q,"x.path_x.2"),0.9,1e-6) && isNear(value(q,"x.path_y.2"),0.5,1e-6) && isNear(value(q,"x.path_y.3"),0.8,1e-6) && isNear(value(q,"x.path_x.4"),0.2,1e-6));
  path.twice(90,50);
  CHECK((value(q,"x.points.0") == 4.0f) && isNear(value(q,"x.path_x.2"),0.8,1e-6) && isNear(value(q,"x.path_y.3"),0.8,1e-6));
  path.drag(20,20,30,10);
  CHECK((value(q,"x.points.0") == 4.0f) && isNear(value(q,"x.path_x.3"),0.3,1e-6) && isNear(value(q,"x.path_y.3"),0.9,1e-6));
  for (int i=0; i<4; i++) path.twice(100.0f * value(q,"x.path_x.0"),100.0f * (1.0f - value(q,"x.path_y.0")));
  CHECK(value(q,"x.points.0") == 2.0f);                               // two must be left
  for (int i=0; i<40; i++) path.click(3.0f + 13.0f * (float)(i % 8),5.0f + 18.0f * (float)(i / 8));
  CHECK(value(q,"x.points.0") == 32.0f);
  q.play(4800);
  CHECK(q.engine.getNumBroken() == 0);

  // the first change of the path it begins with

  Player f("node x xy_pad 0 0\nset x.play 1\nwire x.x_out out.left\n");
  Hand first(&f,"x",100,100);
  first.drag(50,88,60,88);
  CHECK((value(f,"x.points.0") == 5.0f) && isNear(value(f,"x.path_x.4"),0.6,1e-6) && isNear(value(f,"x.path_x.0"),0.15,1e-6) && isNear(value(f,"x.path_y.1"),0.85,1e-6));

  // range

  Player r("node x range 0 0\nnode a gain 0 0\nset a.gain 0.0001\nnode b gain 0 0\nset b.gain 0.0001\nwire x.low a.in\nwire x.high b.in\nwire a.out out.left\nwire b.out out.right\n");
  Hand bar(&r,"x",208,40);                                            // 200 between the edges
  auto both = [&](double ALow, double AHigh) { r.play(9600); return isNear(r.left[9599] * 10.0,ALow,0.0002 + ALow * 0.001) && isNear(r.right[9599] * 10.0,AHigh,0.0002 + AHigh * 0.001); };
  CHECK(both(0.02 * pow(1000.0,0.25),0.02 * pow(1000.0,0.75)));
  bar.drag(104,10,124,10);
  CHECK(isNear(value(r,"x.from"),0.35,1e-5) && isNear(value(r,"x.to"),0.85,1e-5));
  bar.drag(104,10,504,10);                                            // it stops at the edge, and is as wide as before
  CHECK(isNear(value(r,"x.from"),0.5,1e-5) && isNear(value(r,"x.to"),1.0,1e-5));
  bar.drag(104,10,64,10);
  CHECK(isNear(value(r,"x.from"),0.3,1e-5) && isNear(value(r,"x.to"),1.0,1e-5));
  bar.drag(204,10,24,10);                                             // an end can't go past the other one
  CHECK(isNear(value(r,"x.from"),0.3,1e-5) && isNear(value(r,"x.to"),0.3,1e-5));
  bar.click(184,10);
  CHECK(isNear(value(r,"x.to"),0.9,1e-5));
  bar.twice(100,10);
  CHECK((value(r,"x.from") == 0.0f) && (value(r,"x.to") == 1.0f) && both(0.02,20.0));
  r.set("x.kind",2.0f);
  r.set("x.lowest",1.0f);
  r.set("x.highest",16.0f);
  r.set("x.from",0.3f);
  CHECK(both(0.006,0.016));

  // bend

  Player b("node ph phasor 0 0\nset ph.freq 1\nnode x bend 0 0\nwire ph.phase x.in\nwire x.out out.left\n");
  Hand up(&b,"x",90,70);
  for (float bend : { -1.0f, -0.4f, 0.0f, 0.004f, 0.4f, 1.0f }) for (float way : { 0.0f, 1.0f }) {
    b.set("x.bend",bend);
    b.set("x.way",way);
    b.play(480);
    b.play(47000);
    float most = 0.0f, least = 1.0f;
    for (float x : b.left) { most = fmaxf(most,x); least = fminf(least,x); }
    CHECK((least >= 0.0f) && (most <= 1.0f) && (most - least > 0.8f));
    int wrong = 0;                                                    // it only goes one way, until it begins again
    for (int i=1; i<47000; i++) if ((b.left[i] - b.left[i - 1]) * ((way > 0.5f) ? -1.0f : 1.0f) < -1e-6f) wrong++;
    CHECK(wrong <= 1);
  }
  b.set("x.way",0.0f);
  up.drag(40,30,40,60);                                               // down: slow at the start
  CHECK(isNear(value(b,"x.bend"),1.0,1e-5));
  up.twice(40,30);
  CHECK(value(b,"x.bend") == 0.0f);

  // a curve

  Player c("node ph phasor 0 0\nset ph.freq 1\nnode x curve_points 0 0\nset x.low -1\nwire ph.phase x.in\nwire x.out out.left\n");
  Hand pen(&c,"x",212,112);                                           // 200 x 100 inside of the edges
  c.engine.setSong(60.0f,0.0,true);
  c.play(48000);
  CHECK(isNear(c.left[24000],0.0,0.001) && isNear(c.left[36000],0.5,0.001));
  pen.press(106,16);                                                  // a new point in the middle, up
  pen.release();
  CHECK((value(c,"x.points.0") == 3.0f) && isNear(value(c,"x.point_x.1"),0.5,1e-5) && isNear(value(c,"x.point_y.1"),0.9,1e-5) && (value(c,"x.point_y.2") == 1.0f));
  c.play(48000);
  CHECK(isNear(c.left[12000],-0.1,0.003) && isNear(c.left[24000],0.8,0.002) && isNear(c.left[36000],0.9,0.002));
  pen.press(56,61);                                                   // the line before it
  pen.move(56,81);
  pen.release();
  CHECK((value(c,"x.points.0") == 3.0f) && isNear(value(c,"x.bend.0"),0.16,1e-5));
  c.play(48000);
  CHECK((c.left[12000] < -0.2f) && isNear(c.left[24000],0.8,0.002));
  pen.drag(106,16,500,56);                                            // no further than the next point
  CHECK((value(c,"x.point_x.1") == 1.0f) && isNear(value(c,"x.point_y.1"),0.5,1e-5));
  c.play(48000);
  CHECK(c.engine.getNumBroken() == 0);
  for (int i=0; i<30; i++) pen.click(15.0f + 6.0f * (float)i,(i & 1) ? 10.0f : 100.0f);
  CHECK(value(c,"x.points.0") == 16.0f);
  for (float line : { 0.0f, 1.0f }) {
    c.set("x.line",line);
    c.play(48000);
    float most = -9.0f, least = 9.0f;
    for (float x : c.left) { most = fmaxf(most,x); least = fminf(least,x); }
    CHECK((c.engine.getNumBroken() == 0) && (most <= 1.0f) && (least >= -1.0f) && (most > 0.8f) && (least < -0.8f));
  }
  for (int i=0; i<20; i++) pen.twice(6.0f + 200.0f * value(c,"x.point_x.1"),6.0f + 100.0f * (1.0f - value(c,"x.point_y.1")));
  CHECK(value(c,"x.points.0") == 2.0f);
}

// squares, bars, keys and an envelope: the widgets that came out of drum_grid, sequencer and spectrum_tune, and the modules that use them

// how loud the curve in the picture says a filter is, and how loud it is. and the dot

static void testFilterCurves() {
  struct Case { const char* node; const char* curve; };
  const Case cases[] = {
    { "filter 0 0\nset x.cutoff 1500\nset x.resonance 0.8\nwire x.low out.left\n",           "filter_look_two(freq,1500,0.4f,0,0,1,sr)" },
    { "filter 0 0\nset x.cutoff 1500\nset x.resonance 0.8\nwire x.high out.left\n",          "filter_look_two(freq,1500,0.4f,1,-0.4f,-1,sr)" },
    { "filter 0 0\nset x.cutoff 1500\nset x.resonance 0.8\nwire x.band out.left\n",          "filter_look_two(freq,1500,0.4f,0,1,0,sr)" },
    { "ladder 0 0\nset x.cutoff 1500\nset x.resonance 0.6\nwire x.out out.left\n",           "20.0f * log10f(1.0f + 2.2f * 0.6f) + filter_look_four(freq,1500,4.4f * 0.6f,sr)" },
  };
  const SMIE_Library without_probes = library;
  for (const Case& c : cases) {
    SMIE_Module module;
    CHECK(module.parse("probe.mod",std::string("module probe\nuses filter_look\nin param freq = 1 min 0 max 20000\nout signal out\nsample:\n  out = 0.01f * (") + c.curve + ");\n") == "");
    module.name = "probe" + std::to_string(&c - cases);
    CHECK(library.add(module) == "");
    for (float hz : { 100.0f, 700.0f, 1500.0f, 1800.0f, 4000.0f, 9000.0f }) {
      const std::string freq = std::to_string(hz);
      Player p(std::string("node tone sine 0 0\nset tone.freq ") + freq + "\nnode g gain 0 0\nset g.gain 0.01\nwire tone.out g.in\nwire g.out x.in\nnode x " + c.node + "node p " + module.name + " 0 0\nset p.freq " + freq + "\nwire p.out out.right\n");
      p.play(48000);
      const double is = dB(loudness(p.left,24000) * sqrt(2.0) / 0.01), says = 100.0 * p.right[47000];
      CHECK(fabs(is - says) < 0.35);
      if (fabs(is - says) >= 0.35) printf("  %s %.0f Hz: is %.2f dB, the picture says %.2f\n",c.curve,hz,is,says);
    }
  }
  library = without_probes;
  for (const char* name : { "filter", "ladder", "multi_filter" }) {
    Player p(std::string("node x ") + name + " 0 0\nset x.cutoff 1000\nset x.resonance 0.5\nwire x." + ((name[0] == 'f') ? "low" : (name[0] == 'l') ? "out" : "left_out") + " out.left\n");
    Hand hand(&p,"x",240,100);
    hand.drag(120,50,200,29);                                          // an octave is 24 wide, and 84 is all of the resonance
    CHECK(isNear(p.values["x.cutoff"]->load(),10000.0,20.0) && isNear(p.values["x.resonance"]->load(),0.75,1e-3));
    hand.drag(120,50,20,50,true);                                      // shift is slower
    CHECK(isNear(p.values["x.cutoff"]->load(),10000.0 / pow(1000.0,20.0/240.0),20.0));
    hand.twice(30,30);
    CHECK(isNear(p.values["x.cutoff"]->load(),1000.0,0.1) && isNear(p.values["x.resonance"]->load(),0.3,1e-5));
  }

  // a gate that opens over a line

  Player g("node a sine 0 0\nset a.freq 1000\nnode x level_gate 0 0\nset x.threshold -20\nset x.hold 50\nnode g gain 0 0\nset g.gain 0.05\nwire a.out g.in\nwire g.out x.in\nwire x.gate out.left\nwire x.over out.right\n");
  g.play(9600);
  CHECK((largest(g.left) == 0.0f) && (largest(g.right) < 1e-4f));
  g.set("g.gain",0.4f);                                                // -8 dB, 12 over
  g.play(9600);
  CHECK((g.left[9599] == 1.0f) && isNear(g.right[9500],0.5,0.03));
  Hand line(&g,"x",240,100);
  line.drag(100,50,100,20);                                            // 30 of 100 is 19.8 dB
  CHECK(isNear(g.values["x.threshold"]->load(),-0.2,0.01));
  g.play(9600);
  CHECK((g.left[1000] == 1.0f) && (g.left[9599] == 0.0f));
  line.twice(20,20);
  CHECK(g.values["x.threshold"]->load() == -24.0f);
}

// effects after each other, in an order that can be dragged. half of it, and never over 0.4: in one order 0.3, and in the other 0.2

static void testEffectOrder() {
  auto value = [](Player& APlayer, const std::string& AName) { return APlayer.values[AName]->load(); };
  Player p("node n number 0 0\nset n.value 0.8\nnode x effect_order 0 0\nnode half gain 0 0\nset half.gain 0.5\nnode most limit 0 0\nset most.high 0.4\nwire n.out x.left\n"
           "wire x.send1_left most.in\nwire most.out x.back1_left\nwire x.send3_left half.in\nwire half.out x.back3_left\nwire x.left_out out.left\nwire x.right_out out.right\n");
  Hand hand(&p,"x",360,54);
  p.play(4800);
  CHECK(isNear(p.left[4700],0.2,1e-4) && isNear(p.right[4700],0.2,1e-4));
  hand.press(100,27);                                                  // the first to the right of the other
  hand.move(200,27);
  hand.move(290,27);
  hand.release();
  CHECK((value(p,"x.made.0") == 1.0f) && (value(p,"x.order.0") == 2.0f) && (value(p,"x.order.1") == 0.0f) && (value(p,"x.off.0") == 0.0f));
  p.play(9600);
  CHECK(isNear(p.left[9500],0.4,1e-4) && (largestStep(p.left) < 0.006f));
  hand.click(7 + 15,27);                                               // the dot on the first, which is half
  CHECK(value(p,"x.off.2") == 1.0f);
  p.play(9600);
  CHECK(isNear(p.left[9500],0.4,1e-4) && (largestStep(p.left) < 0.006f));
  p.set("n.value",0.1f);
  p.play(9600);
  CHECK(isNear(p.left[9500],0.1,1e-4));
  hand.twice(100,27);                                                  // and on again
  CHECK(value(p,"x.off.2") == 0.0f);
  p.play(9600);
  CHECK(isNear(p.left[9500],0.05,1e-4));

  Player none("node tone sine 0 0\nnode x effect_order 0 0\nwire tone.out x.left\nwire x.left_out out.left\nwire tone.out out.right\n");
  none.play(4800);
  float away = 0.0f;
  for (size_t i=1; i<4800; i++) away = fmaxf(away,fabsf(none.left[i] - none.right[i-1]));
  CHECK((away < 1e-6f) && (largest(none.left) > 0.5f));                // nothing connected: as it is, one sample later
  Hand(&none,"x",360,54).click(100,27);
}

static void testMoreWidgets() {
  auto value = [](Player& APlayer, const std::string& AName) { return APlayer.values[AName]->load(); };

  // matrix: straight through, until somebody clicks

  Player m("node x matrix 0 0\nset x.fade 1\nnode a number 0 0\nset a.value 0.3\nnode b number 0 0\nset b.value 0.5\nwire a.out x.in1\nwire b.out x.in2\nwire x.out1 out.left\nwire x.out2 out.right\n");
  Hand square(&m,"x",178,178);                                        // 40 for each square
  m.play(4800);
  CHECK(isNear(m.left[4700],0.3,1e-4) && isNear(m.right[4700],0.5,1e-4));
  square.click(36,76);                                                // the second goes to the first out too
  m.play(4800);
  CHECK(isNear(m.left[4700],0.8,1e-4) && isNear(m.right[4700],0.5,1e-4) && (largestStep(m.left) < 0.05f));
  square.press(36,36);                                                // off, and a drag takes away more
  square.move(36,176);
  square.release();
  m.play(4800);
  CHECK((fabsf(m.left[4700]) < 1e-4f) && isNear(m.right[4700],0.5,1e-4));
  square.click(5,5);                                                  // the numbers do nothing
  CHECK(value(m,"x.on.0") == 0.0f);

  // bars, in time with the song

  Player b("node x bars 0 0\nset x.steps 4\nset x.beats 1\nset x.glide 0\nset x.low -10\nset x.high 10\nset x.whole 1\nnode a gain 0 0\nset a.gain 0.1\nwire x.out a.in\nwire a.out out.left\nwire x.step out.right\n");
  Hand pen(&b,"x",160,100);
  pen.press(20,100);
  pen.move(140,0);                                                    // a line from the bottom to the top, with one fast move
  pen.release();
  CHECK((value(b,"x.made.0") == 1.0f) && (value(b,"x.bar.0") == 0.0f) && isNear(value(b,"x.bar.1"),1.0/3.0,1e-5) && isNear(value(b,"x.bar.2"),2.0/3.0,1e-5) && (value(b,"x.bar.3") == 1.0f));
  b.engine.setSong(60.0f,0.0,true);
  b.play(48000 * 5);
  CHECK(isNear(b.left[24000],-1.0,1e-5) && isNear(b.left[72000],-0.3,1e-5) && isNear(b.left[120000],0.3,1e-5) && isNear(b.left[168000],1.0,1e-5) && isNear(b.left[216000],-1.0,1e-5) && (b.right[168000] == 3.0f));
  pen.click(140,50);
  CHECK(isNear(value(b,"x.bar.3"),0.5,1e-5));
  pen.press(140,20,true);                                             // shift: the lowest
  pen.release();
  CHECK(value(b,"x.bar.3") == 0.0f);
  b.set("x.follow",1.0f);
  for (float place : { 0.0f, 0.3f, 0.7f, 1.0f }) {
    b.set("x.place",place);
    b.play(4800);
    CHECK(b.right[4700] == fminf(floorf(place * 4.0f),3.0f));
  }
  b.set("x.follow",0.0f);
  b.set("x.whole",0.0f);
  b.set("x.soft",1.0f);
  b.engine.setSong(60.0f,0.0,true);
  b.play(48000 * 4);
  CHECK(largestStep(b.left) < 0.002f);

  // overtones: only the first is a sine, and it is as loud as many

  Player o("node x overtones 0 0\nset x.freq 100\nvalues x bar 1\nvalues x made 1\nwire x.out out.left\n");
  o.play(48000);
  double worst = 0.0;
  for (int i=0; i<47000; i++) worst = fmax(worst,fabs(o.left[i] + o.left[i + 240]));
  CHECK((worst < 0.01) && isNear(largest(o.left),0.5,0.005));
  const double one = loudness(o.left);
  Hand all(&o,"x",320,100);
  all.drag(5,1,315,1);
  o.play(9600);
  o.play(48000);
  CHECK(isNear(loudness(o.left),one,0.02) && (value(o,"x.bar.31") > 0.9f));
  for (float freq : { 20.0f, 3000.0f, 10000.0f }) for (float stretch : { 0.0f, 1.0f }) {
    o.set("x.freq",freq);
    o.set("x.stretch",stretch);
    o.set("x.bright",24.0f);
    o.play(24000);
    CHECK((o.engine.getNumBroken() == 0) && (largest(o.left) < 4.0f) && (loudness(o.left) > 0.02));
  }

  // in_key: the white keys, and then the ones that are clicked on

  Player k("node l number 0 0\nnode x in_key 0 0\nnode a gain 0 0\nset a.gain 0.01\nnode b gain 0 0\nset b.gain 0.001\nwire l.out x.up\nwire x.number a.in\nwire x.out b.in\nwire a.out out.left\nwire b.out out.right\n");
  Hand key(&k,"x",148,58);                                            // 20 for each white key
  auto note = [&](float AUp) { k.set("l.value",AUp); k.play(4800); return roundf(k.left[4700] * 1000.0f) * 0.1f; };
  CHECK((note(0) == 60.0f) && isNear(k.right[4700],0.2616256,1e-5) && (note(3.9f) == 64.0f) && (note(12) == 72.0f) && (note(-1.2f) == 59.0f) && (note(6.2f) == 65.0f || note(6.2f) == 67.0f));
  for (float up=-60.0f; up<60.0f; up+=0.7f) { const int n = (int)note(up) % 12; CHECK((n != 1) && (n != 3) && (n != 6) && (n != 8) && (n != 10)); }
  key.press(14,50);                                                   // all of the white ones off
  key.move(34,50); key.move(54,50); key.move(74,50); key.move(94,50); key.move(114,50); key.move(134,50);
  key.release();
  CHECK((note(0.4f) == 60.0f) && (note(1.0f) == 61.0f));              // none is on, so all are
  key.click(24,10);                                                   // c sharp
  CHECK((note(0) == 61.0f) && (note(5) == 61.0f) && (note(8) == 73.0f) && (value(k,"x.key.1") == 1.0f));
  k.set("x.root",2.0f);
  CHECK(note(0) == 63.0f);

  // life: a blinker goes back and forth, and then it begins again. nothing comes out of an empty one

  Player g("node x life 0 0\nset x.again 0\nset x.every 16\nset x.beats 0.25\nvalues x cell 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1 1 1\nvalues x made 1\nwire x.gate2 out.left\nwire x.gate1 out.right\n");
  g.engine.setSong(60.0f,0.0,true);
  g.play(48000 * 8);
  auto open = [&](const Sound& ASound, int AFrom, int AUntil) { int count = 0; for (int i=AFrom+1; i<AUntil; i++) if ((ASound[i] > 0.5f) && (ASound[i - 1] < 0.5f)) count++; return count; };
  CHECK((open(g.left,0,191000) == 3) && (open(g.right,0,191000) == 0) && (open(g.left,193000,383000) == 1) && (open(g.right,193000,383000) == 1));
  Hand cell(&g,"x",320,160);
  cell.click(10,10);
  CHECK((value(g,"x.cell.112") == 1.0f) && (value(g,"x.cell.20") + value(g,"x.cell.5") >= 1.0f));

  // an envelope: the times are right, and the corners can be dragged

  Player e("node t knob 0 0\nset t.value 0\nnode x bent_envelope 0 0\nset x.attack 0.1\nset x.hold 0.1\nset x.decay 0.2\nset x.sustain 0.5\nset x.release 0.1\nset x.bend_attack 0\nwire t.out x.gate\nwire x.out out.left\n");
  e.play(480);
  e.set("t.value",1.0f);
  e.play(48000);
  CHECK(isNear(e.left[2400],0.5,0.02) && (e.left[4900] > 0.99f) && (e.left[9400] > 0.99f) && (e.left[10500] < 0.99f) && isNear(e.left[20000],0.5,0.001) && isNear(e.left[47000],0.5,0.001) && (largestStep(e.left) < 0.002f));
  e.set("t.value",0.0f);
  e.play(9600);
  CHECK((e.left[4000] < 0.2f) && (e.left[4000] > 0.0f) && (e.left[5400] == 0.0f));
  Hand corner(&e,"x",264,116);                                        // the longest time is 55 wide, and it is 100 high
  const float top = 7.0f + 55.0f * cbrtf(0.01f);
  corner.drag(top,8,top + 11.0f,30);
  CHECK(isNear(value(e,"x.attack"),10.0 * pow(cbrt(0.01) + 0.2,3.0),0.002) && (value(e,"x.sustain") == 0.5f));
  const float bend = value(e,"x.bend_attack");
  corner.drag(10,100,10,75);                                          // the line, up: it begins faster
  CHECK((bend == 0.0f) && isNear(value(e,"x.bend_attack"),-0.5,1e-4));
  corner.twice(top + 11.0f,8);
  CHECK(isNear(value(e,"x.attack"),0.01,1e-6));
  for (const char* name : { "envelope", "contour" }) {
    Player a(std::string("node x ") + name + " 0 0\nset x.sustain 0.5\nset x.decay 1\nwire x.out out.left\n");
    Hand hand(&a,"x",264,116);
    const float wide = 250.0f * 0.28f, at = 7.0f + wide * (cbrtf(value(a,"x.attack") / 10.0f) + cbrtf(0.1f));
    hand.drag(at,58,at,33);
    CHECK(isNear(value(a,"x.sustain"),0.75,1e-4) && isNear(value(a,"x.decay"),1.0,1e-4));
  }
}

// what was played some beats ago: buffer and time_curve. and a file where the place is moved: scrub

static void testBuffers() {
  auto wave = [](double i) { return (float)(0.4 * sin(i * 0.011 + i * i * 0.0000002)); };
  auto input = [&](int i) { return wave(i); };
  auto same = [&](const Sound& ASound, int AFrom, int ACount, std::function<double(double)> AWhere) {
    double most = 0.0;
    for (int i=600; i<ACount-10; i++) most = fmax(most,fabs(ASound[AFrom + i] - wave(AWhere(i))));
    if (most > 0.02) printf("buffer: wrong by %.3f\n",most);
    return most < 0.02;
  };

  // 4 beats of 24000, with two slices in each. nothing is held: as it was

  Player p("node x buffer 0 0\nwire in.left x.left\nwire x.left_out out.left\nwire x.active out.right\n");
  Hand hand(&p,"x",400,100);
  p.engine.setSong(120.0f,0.0,true);
  p.play(96000,input);
  CHECK(same(p.left,0,96000,[](double i) { return i; }) && (largest(p.right) == 0.0f));
  hand.press(75,50);                                                  // the slice from 12000 to 24000
  p.play(48000,[&](int i) { return wave(96000 + i); });
  CHECK(same(p.left,0,12000,[](double i) { return 12000 + i; }) && same(p.left,12000,12000,[](double i) { return 12000 + i; }) && same(p.left,24000,12000,[](double i) { return 12000 + i; }) && (average(p.right) == 1.0));
  hand.move(175,50);                                                  // and the two after it
  p.play(480);
  hand.release();
  p.play(4800,input);
  CHECK(same(p.left,0,4800,[](double i) { return i; }));
  CHECK(isNear(p.values["x.from"]->load(),0.125,1e-6) && isNear(p.values["x.until"]->load(),0.5,1e-6));

  // the gate, with other speeds

  for (float speed : { 0.5f, 1.0f, 2.0f }) for (float back : { 0.0f, 1.0f }) {
    Player q("node x buffer 0 0\nset x.from 0.5\nset x.until 0.75\nset x.speed " + std::to_string(speed) + "\nset x.reverse " + std::to_string(back) + "\nnode k knob 0 0\nset k.value 0\nwire k.out x.gate\nwire in.left x.left\nwire x.left_out out.left\n");
    q.engine.setSong(120.0f,0.0,true);
    q.play(96000,input);
    q.set("k.value",1.0f);
    q.play(48000,input);
    const int turn = (int)(24000.0f / speed);
    CHECK(same(q.left,0,(turn < 48000) ? turn : 48000,[=](double i) { return (back > 0.5f) ? 71999.0 - speed * i : 48000.0 + speed * i; }));
    CHECK(largestStep(q.left) < 0.1f);
  }

  // chance: other slices, but always some that were there

  Player c("node x buffer 0 0\nset x.chance 1\nset x.backwards 0.5\nwire in.left x.left\nwire x.left_out out.left\nwire x.active out.right\n");
  c.engine.setSong(120.0f,0.0,true);
  c.play(96000 * 4,[](int) { return 0.5f; });
  CHECK((c.right[5000] == 0.0f) && (c.right[20000] == 1.0f) && (average(c.right) > 0.95));
  float least = 1.0f;
  for (float x : c.left) least = fminf(least,x);
  CHECK(least > 0.49f);
  for (float tempo : { 20.0f, 90.0f, 200.0f }) for (float rate : { 44100.0f, 192000.0f }) {
    Player r("node x buffer 0 0\nset x.chance 0.7\nset x.backwards 0.5\nset x.beats 16\nset x.slices 3\nset x.speed 3\nwire in.left x.left\nwire x.left_out out.left\n",rate);
    r.engine.setSong(tempo,3.0,true);
    r.play((int)rate * 4,sine(200.0,0.5,rate));
    r.engine.setSong(tempo * 1.3f,-7.0,true);
    r.play((int)rate * 4,sine(200.0,0.5,rate));
    CHECK((r.engine.getNumBroken() == 0) && (largest(r.left) < 1.1f) && (loudness(r.left) > 0.2));
  }

  // a curve: as it is, half as fast, and again

  const std::string wires = "wire in.left x.left\nwire x.left_out out.left\nwire x.back out.right\n";
  Player t("node x time_curve 0 0\n" + wires);
  t.engine.setSong(120.0f,0.0,true);
  t.play(96000,input);
  CHECK((largest(t.right) == 0.0f) && same(t.left,0,96000,[](double i) { return i; }));
  Player slow("node x time_curve 0 0\nvalues x point_x 0 1\nvalues x point_y 1 0.5\n" + wires);
  slow.engine.setSong(120.0f,0.0,true);
  slow.play(96000,input);
  CHECK(same(slow.left,0,96000,[](double i) { return i * 0.5; }));
  Player again("node x time_curve 0 0\nvalues x point_x 0 0.5 0.5 1\nvalues x point_y 1 1 0.75 0.75\nvalues x points 4\n" + wires);
  again.engine.setSong(120.0f,0.0,true);
  again.play(96000,input);
  CHECK(same(again.left,0,48000,[](double i) { return i; }) && same(again.left,48000,48000,[](double i) { return 24000 + i; }) && (largestStep(again.left) < 0.05f));
  Player down("node x time_curve 0 0\nvalues x point_x 0 0.5 1\nvalues x point_y 1 1 0\nvalues x points 3\n" + wires);       // backwards
  down.engine.setSong(120.0f,0.0,true);
  down.play(96000,input);
  CHECK(same(down.left,48000,48000,[](double i) { return 48000 - i; }));

  // points on sixteenths, and a pattern that is copied

  Hand pen(&t,"x",412,234);                                           // 400 x 200 inside of the edges
  pen.drag(110,60,113,108);
  CHECK((t.values["x.points.0"]->load() == 3.0f) && isNear(t.values["x.point_x.1"]->load(),0.25,1e-6) && isNear(t.values["x.point_y.1"]->load(),0.5,1e-6));
  pen.drag(20,220,80,220);                                            // 1 to 3
  CHECK((t.values["x.pattern"]->load() == 3.0f) && (t.values["x.points.2"]->load() == 3.0f) && isNear(t.values["x.point_x.33"]->load(),0.25,1e-6));
  pen.click(20,220);
  CHECK((t.values["x.pattern"]->load() == 1.0f) && (t.values["x.points.0"]->load() == 3.0f));
  t.play(96000,input);
  CHECK(isNear(t.right[24000],0.5,0.001) && (t.engine.getNumBroken() == 0));

  // a file, and a place that stands still or moves

  const std::string file = "node x scrub 0 0\nfile x sound \"bell.wav\"\nset x.freq 261.6256\nset x.place 0.1\nset x.spray 0\nwire x.left out.left\nwire x.right out.right\n";
  Player still(file);
  still.play(48000);
  still.play(48000);
  CHECK((loudness(still.left,0,24000) > 0.01) && isNear(dB(loudness(still.left,0,24000) / loudness(still.left,24000,48000)),0.0,1.0) && (largestStep(still.left) < 0.3f));
  Player tape(file + "set x.kind 1\n");
  tape.play(48000);
  tape.play(48000);
  CHECK(loudness(tape.left) < 0.0001);                                // it is silent when it isn't moved
  tape.set("x.place",0.3f);
  tape.play(4800);
  CHECK((loudness(tape.left) > 0.005) && (tape.engine.getNumBroken() == 0));
  Hand mouse(&tape,"x",100,50);
  mouse.click(75,10);
  CHECK(tape.values["x.place"]->load() == 0.75f);
  Player none("node x scrub 0 0\nwire x.left out.left\n");
  none.play(4800);
  CHECK(largest(none.left) == 0.0f);
}

static void testTerrain() {
  auto play = [](double AHz, const std::string& ASettings) {
    Player p("node x terrain 0 0\nset x.freq " + std::to_string(AHz) + "\n" + ASettings + "wire x.left_out out.left\nwire x.right_out out.right\n");
    p.play(48000);
    p.play(48000);
    return p.left;
  };
  auto listen = [](const Sound& ASound, int AHz, double* ABright) {      // how much isn't an overtone, compared to all of it
    double all = 0.0, right = 0.0, high = 0.0;
    for (float x : ASound) all += 2.0 * x * x / 48000.0;
    for (int hz=AHz; hz<24000; hz+=AHz) {
      double a = 0.0, b = 0.0;
      for (int i=0; i<48000; i++) { const double w = 6.283185307179586 * (double)((long long)hz * i % 48000) / 48000.0; a += ASound[i] * cos(w); b += ASound[i] * sin(w); }
      const double power = (a * a + b * b) * 4.0 / 48000.0 / 48000.0;
      right += power;
      high += power * hz / AHz;
    }
    *ABright = high / fmax(right,1e-12);
    return (all - right) / fmax(all,1e-12);
  };
  for (int land=0; land<4; land++) {
    double before = 0.0;
    for (const char* size : { "0.1", "0.35", "0.8" }) for (int hz : { 110, 1234, 5000 }) {
      Sound sound = play(hz,"set x.land " + std::to_string(land) + "\nset x.size " + size + "\n");
      double bright = 0.0;
      const double wrong = listen(sound,hz,&bright), loud = loudness(sound);
      if (getenv("SHOW")) printf("land %d, size %s, %d Hz: loud %.3f, wrong %.5f, bright %.2f\n",land,size,hz,loud,wrong,bright);
      CHECK((wrong < 0.003) && (loud > 0.03) && (loud < 0.3) && (largest(sound) < 1.0f));
      if (hz != 110) continue;
      CHECK(bright > before);
      before = bright;
    }
  }
  CHECK(largestStep(play(110,"set x.size 0.1\n")) < 0.02f);
}

//----------

// how much of a sound isn't an overtone of so many Hz. it must be 48000 samples

static double notOvertones(const Sound& ASound, int AHz) {
  double all = 0.0, right = 0.0;
  for (float x : ASound) all += 2.0 * x * x / 48000.0;
  for (int hz=AHz; hz<24000; hz+=AHz) {
    double a = 0.0, b = 0.0;
    for (int i=0; i<48000; i++) { const double w = 6.283185307179586 * (double)((long long)hz * i % 48000) / 48000.0; a += ASound[i] * cos(w); b += ASound[i] * sin(w); }
    right += (a * a + b * b) * 4.0 / 48000.0 / 48000.0;
  }
  return (all - right) / fmax(all,1e-12);
}

static void testPictures() {
  // 4 x 2 points: black at the top, and red, green, blue and white below it

  static const unsigned char png[] = "\x89\x50\x4e\x47\x0d\x0a\x1a\x0a\x00\x00\x00\x0d\x49\x48\x44\x52\x00\x00\x00\x04\x00\x00\x00\x02\x08\x02\x00\x00\x00\xf0\xca\xea\x34\x00\x00\x00\x11\x49\x44\x41\x54\x78\xda\x63\x60\x40\x06\xff\x61\xf8\xff\xff\xff\x00\x1d\xfc\x05\xfb\x0e\x15\xf4\x21\x00\x00\x00\x00\x49\x45\x4e\x44\xae\x42\x60\x82";
  const std::string data((const char*)png,74);
  std::vector<float> list;
  int width = 0;
  CHECK((SMIE_ReadImage(data,&list,&width) == "") && (width == 4) && (list.size() == 32));
  const float want[32] = { 0,0,0,0, 0.299f,0.587f,0.114f,1, 0,0,0,0, 1,0,0,1, 0,0,0,0, 0,1,0,1, 0,0,0,0, 0,0,1,1 };
  for (int i=0; (i<32) && (list.size() == 32); i++) CHECK(isNear(list[i],want[i],0.002));
  for (size_t cut : { 0, 5, 20, 50 }) CHECK(SMIE_ReadImage(data.substr(0,cut),&list,&width) != "");
  CHECK(SMIE_ReadImage("RIFF1234WAVEfmt ",&list,&width) == "this is not a .png or .jpg file");
  char folder[] = "/tmp/smie_picture_XXXXXX";
  if (!mkdtemp(folder)) { CHECK(false); return; }
  const std::string file = std::string(folder) + "/four.png";
  SMIE_WriteFile(file,data);

  // as a landscape: only overtones, about as loud everywhere, and larger is brighter

  const std::string wires = "wire x.left_out out.left\nwire x.right_out out.right\n";
  for (const char* module : { "picture_land", "plasma_land" }) for (int hz : { 110, 1234, 5000 }) for (const char* size : { "0.1", "0.45", "0.9" }) for (const char* more : { "", "coast.png" }) {
    const bool is_picture = !strcmp(module,"picture_land");
    if (!is_picture && *more) continue;
    Player p("node x " + std::string(module) + " 0 0\n" + (*more ? "file x image \"coast.png\"\n" : "") + "set x.freq " + std::to_string(hz) + "\nset x.size " + size + "\n" + (is_picture ? "" : "set x.speed 0\n") + wires);
    p.play(48000);
    p.play(48000);
    const double wrong = notOvertones(p.left,hz), loud = loudness(p.left);
    if (getenv("SHOW") || (wrong > 0.004) || (loud < 0.03) || (loud > 0.32)) printf("%s %s, size %s, %d Hz: loud %.3f, wrong %.5f, largest %.2f\n",module,more,size,hz,loud,wrong,largest(p.left));
    CHECK((wrong < 0.004) && (loud > 0.03) && (loud < 0.32) && (largest(p.left) < 1.2f));
  }

  // red and blue: each side has its own ground, so they aren't the same without wide

  for (const char* color : { "0", "4" }) {
    Player p("node x picture_land 0 0\nfile x image coast.png\nset x.wide 0\nset x.color " + std::string(color) + "\n" + wires);
    p.play(48000);
    float most = 0.0f;
    for (int i=0; i<48000; i++) most = fmaxf(most,fabsf(p.left[i] - p.right[i]));
    CHECK((most < 0.02f) == (*color == '0'));
  }

  // played as tones: the lower half has light, red to the left, and blue to the right. 10 s from one end to the other

  auto tones = [&](const std::string& ASettings, float APlace, double* ALeft, double* ARight, double* AHigh) {
    Player p("node x picture_tones 0 0\nfile x image \"" + file + "\"\nset x.freq 100\nset x.octaves 3\nset x.tune 6\nset x.seconds 100\nset x.bright 1\nnode n number 0 0\nset n.value " + SMIE_FloatToText(APlace) + "\nwire n.out x.move\n" + ASettings + wires);
    p.play(48000);
    *ALeft = partial(p.left,100.0) + partial(p.left,200.0);
    *ARight = partial(p.right,100.0) + partial(p.right,200.0);
    *AHigh = partial(p.left,800.0) + partial(p.right,800.0);
    CHECK((largest(p.left) < 1.0f) && (largest(p.right) < 1.0f));
  };
  double l = 0.0, r = 0.0, high = 0.0;
  tones("",0.05f,&l,&r,&high);
  if (getenv("SHOW")) printf("red: %.3f left, %.3f right, %.4f high\n",l,r,high);
  CHECK((l > 0.1) && (r < 0.001) && (high < 0.001));
  tones("",0.62f,&l,&r,&high);
  if (getenv("SHOW")) printf("blue: %.3f left, %.3f right, %.4f high\n",l,r,high);
  CHECK((r > 0.1) && (l < 0.001) && (high < 0.001));
  tones("",0.95f,&l,&r,&high);
  CHECK((l > 0.1) && isNear(l,r,0.001));
  tones("set x.wide 0\n",0.05f,&l,&r,&high);
  CHECK((l > 0.05) && isNear(l,r,0.001));
  tones("set x.turn 0.5\n",0.05f,&l,&r,&high);                      // upside down
  CHECK((l < 0.001) && (high > 0.02));
  tones("set x.dark 1\n",0.95f,&l,&r,&high);                        // what is black
  CHECK((l < 0.001) && (high > 0.02));

  // the scales

  for (int tune=0; tune<7; tune++) {
    Player p("node x picture_tones 0 0\nset x.tune " + std::to_string(tune) + "\nset x.octaves 3\nset x.clean 0\n" + wires);
    p.play(24000);
    CHECK(loudness(p.left) > 0.01);
  }

  // as a filter: black is silent, blue only lets the deep part through in the right side

  const std::string split = "node t to_spectrum 0 0\nnode f from_spectrum 0 0\nnode g from_spectrum 0 0\nwire in.left t.in\nwire t.out x.left\nwire t.out x.right\nwire x.left_out f.in\nwire x.right_out g.in\nwire f.out out.left\nwire g.out out.right\n";
  auto both = [](int i) { return sine(200.0,0.3)(i) + sine(6000.0,0.3)(i); };
  auto filter = [&](const std::string& ASettings) {
    Player p("node n number 0 0\nset n.value 0.62\nnode x picture_filter 0 0\nfile x image \"" + file + "\"\nset x.seconds 100\nwire n.out x.move\n" + ASettings + split);
    p.play(48000,both);
    p.play(48000,both);
    l = partial(p.left,200.0) / 0.3;
    r = partial(p.right,200.0) / 0.3;
    high = (partial(p.left,6000.0) + partial(p.right,6000.0)) / 0.6;
    if (getenv("SHOW")) printf("filter: %.4f left, %.4f right, %.4f high\n",l,r,high);
  };
  filter("");
  CHECK((r > 0.6) && (l < 0.01) && (high < 0.01));
  filter("set x.depth 0\n");
  CHECK((r > 0.98) && (l > 0.98) && (high > 0.98));
  filter("set x.dark 1\n");
  CHECK((r < 0.05) && (l > 0.9) && (high > 0.9));
  std::error_code ec;
  std::filesystem::remove(file,ec);
  std::filesystem::remove(folder,ec);

  // the dots: each shape, no clicks, and about as loud with few and many

  for (int shape=0; shape<6; shape++) for (const char* count : { "1", "24", "64" }) {
    Player p("node x turning_dots 0 0\nset x.blip 0\nset x.shape " + std::to_string(shape) + "\nset x.count " + count + "\n" + wires);
    p.play(48000);
    const double loud = sqrt((pow(loudness(p.left),2.0) + pow(loudness(p.right),2.0)) * 0.5);
    if (getenv("SHOW") || (loud < 0.02) || (loud > 0.3)) printf("shape %d with %s: %.3f, largest %.2f\n",shape,count,loud,largest(p.left));
    CHECK((loud > 0.02) && (loud < 0.3) && (largest(p.left) < 1.2f) && (largestStep(p.left) < 0.6f));
  }
  Player dot("node x turning_dots 0 0\nset x.count 1\nset x.shape 2\nset x.blip 1\nset x.speed 1\nset x.tune 0\nset x.tilt 0\nset x.wide 0\n" + wires);        // one that goes around: a blip each second
  dot.play(48000);
  dot.play(96000);
  int blips = 0, on = 0;
  for (int i=0; i<96; i++) {
    const double loud = loudness(Sound(dot.left.begin() + i * 1000,dot.left.begin() + (i + 1) * 1000));
    if (!on && (loud > 0.05)) blips++;
    on = (loud > 0.05) ? 1 : (loud < 0.01) ? 0 : on;
  }
  if (getenv("SHOW")) printf("blips: %d\n",blips);
  CHECK((blips == 2) || (blips == 3));
}

//----------

static void testWavelets() {
  auto noise = [](int i) { unsigned n = (unsigned)i * 2654435761u; n = (n ^ (n >> 15)) * 2246822519u; n = (n ^ (n >> 13)) * 3266489917u; return ((float)((n ^ (n >> 16)) >> 8) / 8388608.0f - 1.0f) * 0.3f; };
  auto play = [](const std::string& AText, std::function<float(int)> AInput, int ACount=48000) {
    Player p("node x " + AText + "\nwire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p.play(ACount,AInput);
    return p.left;
  };
  auto differs = [&](const Sound& ASound, int ALate) { float most = 0.0f; for (int i=ALate; i<(int)ASound.size(); i++) most = std::max(most,(float)fabs(ASound[i] - noise(i - ALate))); return most; };

  // nothing is changed: the same sound, exactly as late as the module says, for all four

  for (const char* late : { "0.01", "0.025", "0.045", "0.09" }) {
    const int samples = (int)((float)atof(late) * 48000.0f);
    CHECK(differs(play(std::string("octaves 0 0\nlatency x ") + late,noise),samples) < 0.00001f);
    CHECK(differs(play(std::string("wavelet_crush 0 0\nset x.crush 0\nset x.lose 0\nset x.again 0\nlatency x ") + late,noise),samples) < 0.00001f);
    CHECK(differs(play(std::string("wavelet_crush 0 0\nset x.mix 0\nlatency x ") + late,noise),samples) < 0.00001f);
  }

  // one octave off takes away a tone in it, and leaves the ones far from it

  for (int hz : { 265, 4240 }) {
    const double off = loudness(play("octaves 0 0\nset x.low -60",sine(hz,0.5)),24000);
    if (getenv("SHOW")) printf("octave off, %d Hz: %.4f\n",hz,off);
    CHECK((hz == 265) ? (off < 0.35355 * 0.4) : isNear(off,0.35355,0.004));
  }
  CHECK(isNear(loudness(play("octaves 0 0\nset x.low 6",sine(265.0,0.1)),24000),0.0707 * 1.95,0.0707 * 0.15));
  CHECK(loudness(play("octaves 0 0\nset x.clean -30",[&](int i) { return noise(i) * 0.03f; }),24000) < 0.0004);
  { Sound sound = play("octaves 0 0\nset x.clean -40",sine(200.0,0.5)); CHECK(largestStep(Sound(sound.begin() + 24000,sound.end())) < 0.02f); }

  // hits and tones: a click goes one way, a tone the other, and together they are the same as before

  Player p("node x split_hits 0 0\nnode both add 0 0\nwire in.left x.left\nwire x.left_hits out.left\nwire x.left_rest out.right\n");
  auto click = [](int i) { const int at = i % 24000; return (at < 200) ? (float)(0.5 * exp(-at / 30.0) * sin(at * 0.9)) : 0.0f; };
  auto tone = [](int i) { return (float)(0.1 * sin(i * 0.05)); };
  p.play(96000,[&](int i) { return click(i) + tone(i); });
  Sound hits = p.left, rest = p.right;
  double wrong = 0.0, tone_in_hits = 0.0, all_tone = 0.0, click_in_hits = 0.0, all_click = 0.0;
  for (int i=48000; i<96000; i++) {
    const int from = i - 1200;
    wrong = fmax(wrong,fabs(hits[i] + rest[i] - click(from) - tone(from)));
    if ((from % 24000 < 200)) { click_in_hits += hits[i] * click(from); all_click += click(from) * click(from); }
    if ((from % 24000 > 12000)) { tone_in_hits += hits[i] * hits[i]; all_tone += tone(from) * tone(from); }
  }
  if (getenv("SHOW")) printf("hits: wrong %.7f, tone %.4f, click %.4f\n",wrong,tone_in_hits / all_tone,click_in_hits / all_click);
  CHECK(wrong < 0.00001);
  CHECK(tone_in_hits < all_tone * 0.01);
  CHECK(click_in_hits > all_click * 0.8);

  // the broken one is never loud, also when everything is turned up, and up is higher

  for (const char* text : { "set x.crush 1", "set x.crush 0.5", "set x.lose 1", "set x.again 1", "set x.piece 500\nset x.again 1", "set x.move 4\nset x.crush 0", "set x.move -4\nset x.crush 0", "set x.lose 0.5\nset x.again 0.5\nset x.piece 10" }) {
    Sound sound = play(std::string("wavelet_crush 0 0\n") + text,noise,96000);
    if (getenv("SHOW")) printf("%s: loud %.4f, most %.4f\n",text,loudness(sound,24000),largest(sound));
    CHECK((largest(sound) < 1.6f) && std::isfinite(loudness(sound)));
  }
  CHECK(loudness(play("wavelet_crush 0 0\nset x.lose 1",noise),24000) < 0.00001);
}

//----------

static void testLoudness() {
  auto through = [](const std::string& AText, std::function<float(int)> AInput) {
    Player p("node x " + AText + "\nwire in.left x.left\nwire x.left_out out.left\nwire x.right_out out.right\n");
    p.play(48000,AInput);
    return p.left;
  };
  auto bursts = [](int i) { return (float)((((i / 6000) & 1) ? 1.0 : 0.1) * sin(i * 0.13)); };
  Sound limited = through("limiter 0 0\nset x.gain 12\nset x.limit -6",bursts);
  CHECK((largest(limited) <= 0.5013f) && (largest(limited) > 0.45f));
  CHECK(largestStep(Sound(limited.begin() + 6200,limited.begin() + 12000)) < 0.07f);    // 0.13 * 0.5 is the sine itself
  CHECK(isNear(loudness(through("limiter 0 0",sine(1000.0,0.5))),0.35355,0.001));
  CHECK(largest(through("gate 0 0\nset x.threshold -20",sine(1000.0,0.05))) < 0.0001f);

  // a click comes out as late as the module says. two after each other, and one beside them. a loop isn't counted forever

  Player late("node a limiter 0 0\nnode b limiter 0 0\nnode c gain 0 0\nnode loop delay1 0 0\nnode m mix 0 0\nset c.gain 0.1\nwire in.left m.a\nwire loop.out m.b\nset m.b 0\nwire m.out a.left\n"
    "wire a.left_out b.left\nwire b.left_out out.left\nwire b.right_out c.in\nwire c.out loop.in\nwire in.right out.right\n");
  late.play(1000,[](int i) { return (i == 100) ? 0.5f : 0.0f; });
  int most = 0;
  for (int i=0; i<1000; i++) if (late.left[i] > late.left[most]) most = i;
  CHECK((late.graph.getLatency(library) == 0.004f) && (most == 100 + (int)(0.004f * 48000.0f)));
  Player soon("node c gain 0 0\nwire in.left c.in\nwire c.out out.left\n");
  CHECK(soon.graph.getLatency(library) == 0.0f);
  CHECK(isNear(loudness(through("gate 0 0\nset x.threshold -20",sine(1000.0,0.5)),24000),0.35355,0.001));
}

//----------------------------------------------------------------------

// a knob that jumps while a low sine plays. a click would be a large step

static void testClicks() {
  struct Case { const char* module; const char* in; const char* out; const char* pin; float from; float to; };
  const Case cases[] = {
    { "gain", "in", "out", "gain", 0, 1 }, { "volume", "left", "left_out", "level", -60, 0 }, { "pan", "in", "left", "place", 1, -1 },
    { "blend", "a", "out", "blend", 0, 1 }, { "ladder", "in", "out", "cutoff", 100, 10000 }, { "ladder", "in", "out", "drive", 0.25f, 4 },
    { "filter", "in", "low", "cutoff", 100, 10000 }, { "reverb", "left", "left_out", "mix", 0, 1 }, { "reverb", "left", "left_out", "size", 0.1f, 1 },
    { "chorus", "left", "left_out", "mix", 0, 1 }, { "chorus", "left", "left_out", "depth", 0, 1 }, { "compressor", "left", "left_out", "gain", 0, 6 },
    { "drive", "in", "out", "drive", 1, 5 }, { "eq", "in", "out", "low", -12, 6 }, { "eq", "in", "out", "mid_freq", 100, 8000 },
    { "notch", "in", "out", "freq", 200, 10000 }, { "allpass", "in", "out", "freq", 200, 10000 }, { "width", "left", "left_out", "width", 0, 3 },
    { "limiter", "left", "left_out", "gain", 0, 6 }, { "equalizer", "left", "left_out", "low", -12, 6 }, { "equalizer", "left", "left_out", "low_cut", 20, 2000 },
    { "equalizer", "left", "left_out", "body_freq", 100, 8000 }, { "echoes", "left", "left_out", "loud", 0, 1 }, { "echoes", "left", "left_out", "sides", 0, 1 }, { "shaper", "left", "left_out", "mix", 0, 1 }, { "shaper", "left", "left_out", "top", 0.2f, 0.4f }, { "phaser", "in", "out", "mix", 0, 1 }, { "fold", "in", "out", "amount", 1, 2 },
    { "tuned_delay", "in", "out", "damping", 0, 1 }, { "bands", "in", "low", "split1", 40, 4000 }, { "bands", "in", "middle", "split2", 100, 10000 }, { "vowel", "in", "out", "mix", 0, 1 }, { "select", "a", "out", "which", 1, 4 }
  };
  for (const Case& c : cases) {
    Player p(std::string("node x ") + c.module + " 0 0\nset x." + c.pin + " " + SMIE_FloatToText(c.from) + "\nwire in.left x." + c.in + "\nwire x." + c.out + " out.left\n");
    p.play(48000,sine(50.0));
    float most = 0.0f;
    for (int i=0; i<20; i++) {
      p.set(std::string("x.") + c.pin,(i & 1) ? c.from : c.to);
      p.play(4800,sine(50.0));                      // 50 Hz: all of these begin where the last one ended
      if (i > 0) most = fmaxf(most,largestStep(p.left));
    }
    if (most > 0.03f) printf("%s.%s: a step of %.3f\n",c.module,c.pin,most);
    CHECK(most < 0.03f);
  }
}

//----------------------------------------------------------------------

// each module alone, with everything connected

static std::string alone(const SMIE_Module& AModule, const std::string& AFrom) {
  std::string text = "node x " + AModule.name + " 0 0\n";
  bool makes_spectrum = false;
  for (const SMIE_Pin& pin : AModule.outputs) if (pin.type == SMIE_PIN_SPECTRUM) makes_spectrum = true;
  if (AModule.hasSpectrum()) {
    text += "node t to_spectrum 0 0\nwire " + AFrom + " t.in\n";
    if (makes_spectrum) text += "node f from_spectrum 0 0\nwire f.out out.left\n";
    for (const SMIE_Pin& pin : AModule.inputs) if (pin.type == SMIE_PIN_SPECTRUM) text += "wire t.out x." + pin.name + "\n";
  }
  for (const SMIE_Pin& pin : AModule.inputs) if (pin.type == SMIE_PIN_SIGNAL) text += "wire " + AFrom + " x." + pin.name + "\n";
  if (AModule.hasType(SMIE_PIN_PICTURE)) {
    text += "node flow picture_plasma 0 0\nnode look picture_at 0 0\n";
    for (const SMIE_Pin& pin : AModule.inputs) if (pin.type == SMIE_PIN_PICTURE) text += "wire flow.out x." + pin.name + "\n";
    if (AModule.outputs[0].type == SMIE_PIN_PICTURE) return text + "wire x." + AModule.outputs[0].name + " look.in\nwire look.light out.left\nwire look.red out.right\n";
  }
  SMIE_PinType wavelets = SMIE_PIN_OWN;                       // a type from a unit
  const bool has_wavelets = SMIE_FindPinType("wavelets",&wavelets) && AModule.hasType(wavelets);
  if (has_wavelets) {
    text += "node tw to_wavelets 0 0\nwire " + AFrom + " tw.in\n";
    for (const SMIE_Pin& pin : AModule.inputs) if (pin.type == wavelets) text += "wire tw.out x." + pin.name + "\n";
  }
  SMIE_PinType partials = SMIE_PIN_OWN;
  const bool has_partials = SMIE_FindPinType("partials",&partials) && AModule.hasType(partials);
  if (has_partials) {
    text += "node tp partials 0 0\nset tp.drift 20\n";
    for (const SMIE_Pin& pin : AModule.inputs) if (pin.type == partials) text += "wire tp.out x." + pin.name + "\n";
  }
  if (AModule.hasType(SMIE_PIN_VALUES)) {
    text += "node row bars 0 0\n";
    for (const SMIE_Pin& pin : AModule.inputs) if (pin.type == SMIE_PIN_VALUES) text += "wire row.row x." + pin.name + "\n";
  }
  for (size_t i=0; (i < AModule.outputs.size()) && (i < 2); i++) {
    const std::string from = "wire x." + AModule.outputs[i].name + " ", side = (i || makes_spectrum) ? "right" : "left", at = "at_" + side;
    const int type = AModule.outputs[i].type;
    if (type == SMIE_PIN_VALUES) text += "node " + at + " values_at 0 0\nset " + at + ".x 0.3\n" + from + at + ".in\nwire " + at + ".out out." + side + "\n";
    else if (has_wavelets && (type == wavelets)) text += "node fw from_wavelets 0 0\n" + from + "fw.in\nwire fw.out out." + side + "\n";
    else if (has_partials && (type == partials)) text += "node fp partials_sound 0 0\n" + from + "fp.in\nwire fp.left out.left\nwire fp.right out.right\n";
    else if (type == SMIE_PIN_SPECTRUM) text += (i == 0) ? from + "f.in\n" : "node g from_spectrum 0 0\n" + from + "g.in\nwire g.out out.right\n";
    else text += from + "out." + side + "\n";
  }
  return text;
}

static bool isAlone(const SMIE_Module& AModule) {
  return (AModule.voices == SMIE_VOICES_NONE) && (AModule.name != "audio_in") && (AModule.name != "side_in") && (AModule.name != "extra_out") && (AModule.name != "audio_out");
}

//----------

// noise, and values that are often at the ends. nothing may become infinite, or stay loud afterwards

// the same waves made of small parts

static void testParts() {
  const std::string phasor = "node p phasor 0 0\nset p.freq 2637\n";
  Player whole("node osc saw 0 0\nset osc.freq 2637\nwire osc.out out.left\n");
  Player parts(phasor + "node sh shape_saw 0 0\nnode b polyblep 0 0\nwire p.phase sh.phase\nwire sh.out b.in\nwire p.phase b.phase\nwire p.step b.step\nwire b.out out.left\nwire sh.out out.right\n");
  whole.play(48000);
  parts.play(48000);
  float most = 0.0f;
  for (size_t i=0; i<whole.left.size(); i++) most = fmaxf(most,fabsf(whole.left[i] - parts.left[i]));
  CHECK(most < 0.0001f);
  CHECK(largestStep(parts.right) > 1.8f);

  // a pulse: up at 0, and down at 0.25, so the phase of the second jump is moved by 0.75

  Player pulse("node osc pulse 0 0\nset osc.freq 2637\nset osc.width 0.25\nwire osc.out out.left\n");
  Player small(phasor + "node sh shape_pulse 0 0\nset sh.width 0.25\nnode up polyblep 0 0\nset up.jump 2\nnode down polyblep 0 0\nnode m phase_shift 0 0\nset m.shift 0.75\n"
    "wire p.phase sh.phase\nwire sh.out up.in\nwire p.phase up.phase\nwire p.step up.step\nwire up.out down.in\nwire p.phase m.phase\nwire m.out down.phase\nwire p.step down.step\nwire down.out out.left\n");
  pulse.play(48000);
  small.play(48000);
  most = 0.0f;
  for (size_t i=0; i<pulse.left.size(); i++) most = fmaxf(most,fabsf(pulse.left[i] + 0.5f - 1.0f - small.left[i]));
  CHECK(isNear(most,0.0,0.01));

  // sync: the second one follows the first exactly, also between the samples. and a gate starts it over

  Player sync("node a phasor 0 0\nset a.freq 441.3\nnode b phasor 0 0\nset b.freq 1200\nwire a.wrap b.sync\nwire a.phase out.left\nwire b.phase out.right\n");
  sync.play(48000);
  most = 0.0f;
  for (size_t i=0; i<sync.left.size(); i++) {
    float wanted = sync.left[i] * 1200.0f / 441.3f;
    float error = fabsf(wanted - floorf(wanted) - sync.right[i]);
    most = fmaxf(most,fminf(error,1.0f - error));
  }
  CHECK(isNear(most,0.0,0.001));
  Player gate(phasor + "wire in.left p.sync\nwire p.phase out.left\n");
  gate.play(1000,[](int i) { return (i >= 500) ? 1.0f : 0.0f; });
  CHECK((gate.left[500] == 0.0f) && (gate.left[501] > 0.05f) && (gate.left[502] > 0.1f));

  // sync, with waves that jump as they like. what isn't an overtone of the first phasor is aliasing

  auto measure = [](const std::string& AShape, const char* AAfter, int ATimes) {
    std::string inside = " 0 0 box\n";
    std::string text = "node box container 0 0\npin box out signal o\noversample box " + std::to_string(ATimes) + "\nnode a phasor" + inside + "set a.freq 1319\nnode b phasor" + inside +
      "set b.freq 3121\nwire a.wrap b.sync\nnode sh " + AShape + inside + "wire b.phase sh.phase\n";
    if (!strcmp(AAfter,"smooth")) text += "node m smooth_jumps" + inside + "wire sh.out m.in\nwire b.wrap m.wrap\nwire m.out box.o\n";
    else if (!strcmp(AAfter,"blep")) text += "node m polyblep" + inside + "wire sh.out m.in\nwire b.phase m.phase\nwire b.step m.step\nwire m.out box.o\n";
    else text += "wire sh.out box.o\n";
    if (ATimes == 1) text.replace(text.find("oversample box 1\n"),17,"");
    Player p(text + "wire box.o out.left\n");
    p.play(4800);
    p.play(48000);
    double worst = 0.0;
    for (int k=8; k<150; k++) {
      double f = fmod(1319.0 * k,48000.0);
      if (f > 24000.0) f = 48000.0 - f;
      if ((f < 8000.0) && (fabs(remainder(f,1319.0)) > 5.0)) worst = fmax(worst,partial(p.left,f));
    }
    return dB(worst / partial(p.left,1319.0));
  };
  for (const char* shape : { "shape_saw", "shape_sine", "shape_triangle" }) {
    double plain = measure(shape,"",1), smooth = measure(shape,"smooth",1);
    printf("sync %-15s aliasing below 8 kHz: %.0f dB, polyblep %.0f, smooth_jumps %.0f, oversampled 4 times %.0f, both %.0f\n",shape,plain,measure(shape,"blep",1),smooth,measure(shape,"",4),measure(shape,"smooth",4));
    CHECK(smooth < plain - ((std::string(shape) == "shape_triangle") ? 0.5 : 15.0));                 // a triangle has corners of its own
  }

  // without sync it is the same as polyblep, two samples later

  Player same(phasor + "node sh shape_saw 0 0\nnode b polyblep 0 0\nnode m smooth_jumps 0 0\nwire p.phase sh.phase\nwire sh.out b.in\nwire p.phase b.phase\nwire p.step b.step\nwire b.out out.left\n"
    "wire sh.out m.in\nwire p.wrap m.wrap\nwire m.out out.right\n");
  same.play(48000);
  most = 0.0f;
  for (size_t i=10; i<same.left.size(); i++) most = fmaxf(most,fabsf(same.right[i] - same.left[i - 2]));
  CHECK(isNear(most,0.0,0.002));

  // a triangle with soft corners

  auto corners = [&](bool AIsSoft) {
    std::string text = phasor + "node sh shape_triangle 0 0\nnode m1 phase_shift 0 0\nset m1.shift 0.75\nnode m2 phase_shift 0 0\nset m2.shift 0.25\nnode b1 polyblamp 0 0\nnode b2 polyblamp 0 0\nset b2.bend 8\n"
      "wire p.phase sh.phase\nwire p.phase m1.phase\nwire p.phase m2.phase\nwire m1.out b1.phase\nwire m2.out b2.phase\nwire p.step b1.step\nwire p.step b2.step\nwire sh.out b1.in\nwire b1.out b2.in\n";
    Player p(text + (AIsSoft ? "wire b2.out out.left\n" : "wire sh.out out.left\n"));
    p.play(4800);
    p.play(48000);
    double worst = 0.0;
    for (int k=9; k<60; k++) {
      double f = fmod(2637.0 * k,48000.0);
      if (f > 24000.0) f = 48000.0 - f;
      if (f < 8000.0) worst = fmax(worst,partial(p.left,f));
    }
    return dB(worst / partial(p.left,2637.0));
  };
  double hard = corners(false), soft = corners(true);
  printf("triangle from parts, aliasing below 8 kHz at 2637 Hz: %.0f dB, with polyblamp %.0f\n",hard,soft);
  CHECK(soft < hard - 15.0);

  // a wave from a file: the same as wavetable_file, and nothing breaks when the phase is bent

  Player file("node a wavetable_file 0 0\nset a.freq 440\nfile a waves \"growl.wav\"\nset a.position 0.5\nnode b shape_file 0 0\nfile b waves \"growl.wav\"\nset b.position 0.5\n" + phasor +
    "set p.freq 440\nwire p.phase b.phase\nwire a.out out.left\nwire b.out out.right\n");
  file.play(48000);
  most = 0.0f;
  for (size_t i=3; i<file.left.size(); i++) most = fmaxf(most,fabsf(file.left[i] - file.right[i]));
  CHECK((largest(file.left) > 0.1f) && isNear(most,0.0,0.002));

  // the ones that change the phase. in the middle setting they change nothing, and they never go outside 0 to 1

  for (const char* text : { "phase_curve.amount 0", "phase_pinch.amount 0", "phase_bend.middle 0.5", "phase_mirror.times 1", "phase_formant.speed 1", "phase_sine.amount 0", "phase_sync.times 1" }) {
    std::string item = text;
    std::string name = item.substr(0,item.find('.')), pin = item.substr(name.size() + 1);
    pin = pin.substr(0,pin.find(' '));
    Player p(phasor + "set p.freq 441.3\nnode x " + name + " 0 0\nset x" + item.substr(name.size()) + "\nwire p.phase x.phase\nwire p.phase out.left\nwire x.out out.right\n");
    p.play(4800);
    float off = 0.0f;
    for (size_t i=0; i<p.left.size(); i++) off = fmaxf(off,fabsf(p.left[i] - p.right[i]));
    CHECK(isNear(off,0.0,0.0001));
    for (float amount : { -1.0f, 0.03f, 0.7f, 1.0f, 3.7f }) {
      p.set("x." + pin,amount);
      p.play(4800);
      p.play(4800);
      bool inside = true;
      float low = 1.0f, high = 0.0f;
      for (float x : p.right) { inside &= (x >= 0.0f) && (x <= 1.0f); low = fminf(low,x); high = fmaxf(high,x); }
      CHECK(inside && ((amount < 1.0f) || (high - low > 0.4f)));
    }
  }

  // phase_sync and smooth_jumps sound the same as two phasors and smooth_jumps, but for where in the wave they start

  auto sum = [](const std::string& AText) {
    Player p(AText);
    p.play(4800);
    p.play(48000);
    std::vector<double> result;
    for (int k=1; k<15; k++) result.push_back(partial(p.left,1319.0 * k));
    return result;
  };
  const std::string end = "node sh shape_saw 0 0\nnode m smooth_jumps 0 0\nwire sh.out m.in\nwire m.out out.left\nnode a phasor 0 0\nset a.freq 1319\n";
  std::vector<double> two = sum(end + "node b phasor 0 0\nset b.freq 3297.5\nwire a.wrap b.sync\nwire b.phase sh.phase\nwire b.wrap m.wrap\n");
  std::vector<double> one = sum(end + "node b phase_sync 0 0\nset b.times 2.5\nwire a.phase b.phase\nwire a.step b.step\nwire a.wrap b.wrap\nwire b.out sh.phase\nwire b.wrap_out m.wrap\n");
  double difference = 0.0;
  for (size_t i=0; i<one.size(); i++) difference = fmax(difference,fabs(one[i] - two[i]));
  CHECK(isNear(difference,0.0,0.002));

  // backwards

  Player back("node p phasor 0 0\nset p.freq 100\nnode n number 0 0\nset n.value -200\nwire n.out p.fm\nwire p.phase out.left\nwire p.wrap out.right\n");
  back.play(48000);
  int wraps = 0;
  for (float x : back.right) if (x > 0.0f) wraps++;
  CHECK((abs(wraps - 100) <= 1) && (largest(back.right) <= 1.0f) && (largest(back.left) <= 1.0f) && isNear(average(back.left),0.5,0.01));

  // a sine that isn't bent is a sine, and one that is has overtones

  Player bent(phasor + "set p.freq 440\nnode d phase_bend 0 0\nset d.middle 0.5\nnode sh shape_sine 0 0\nwire p.phase d.phase\nwire d.out sh.phase\nwire sh.out out.left\n");
  bent.play(48000);
  CHECK(dB(partial(bent.left,880.0) / partial(bent.left,440.0)) < -80.0);
  bent.set("d.middle",0.1f);
  bent.play(4800);
  bent.play(48000);
  CHECK(dB(partial(bent.left,880.0) / partial(bent.left,440.0)) > -20.0);

  // three waves for each one, and slope and integrate take each other away

  Player three(phasor + "set p.freq 440\nnode t phase_times 0 0\nset t.times 3\nnode sh shape_triangle 0 0\nwire p.phase t.phase\nwire t.out sh.phase\nnode d slope 0 0\nnode i integrate 0 0\nset i.keep 1\n"
    "wire sh.out out.left\nwire sh.out d.in\nwire d.out i.in\nwire i.out out.right\n");
  three.play(48000);
  CHECK((partial(three.left,1320.0) > 0.7) && (partial(three.left,440.0) < 0.001) && (largest(three.left) <= 1.0f));
  float first = three.right[0] - three.left[0];
  most = 0.0f;
  for (size_t i=0; i<three.left.size(); i++) most = fmaxf(most,fabsf(three.right[i] - three.left[i] - first));
  CHECK(isNear(most,0.0,0.01));

  // 6 dB per octave

  Player filter("node f one_pole 0 0\nset f.cutoff 500\nwire in.left f.in\nwire f.low out.left\nwire f.high out.right\n");
  filter.play(48000,[](int i) { return sinf(6.2831853f * 4000.0f * i / 48000.0f); });
  CHECK(isNear(dB(partial(filter.left,4000.0)),-18.0,1.0) && isNear(dB(partial(filter.right,4000.0)),0.0,1.0));

  Player math("node a number 0 0\nset a.value 0.25\nnode b number 0 0\nset b.value -0.5\nnode sh subtract 0 0\nnode d divide 0 0\nnode l minimum 0 0\nnode h maximum 0 0\nnode t add 0 0\nnode u add 0 0\n"
    "wire a.out sh.a\nwire b.out sh.b\nwire a.out d.a\nwire b.out d.b\nwire a.out l.a\nwire b.out l.b\nwire a.out h.a\nwire b.out h.b\nwire sh.out t.a\nwire d.out t.b\nwire l.out u.a\nwire h.out u.b\nwire t.out out.left\nwire u.out out.right\n");
  math.play(1000);
  CHECK((math.left[900] == 0.25f) && (math.right[900] == -0.25f));
}

//----------

// a singer with everything that goes wrong: creaks, where every second pulse is weaker and moved, breath and consonants

struct Singer {
  double rate, base, phase = 0, a[3][2] = {{0}}; int pulse = 0; unsigned r = 1;
  bool yodel = false;
  double truth = 0;
  int creak = 0;
  double rnd() { r = r * 1664525u + 1013904223u; return (r >> 8) / 8388608.0 - 1.0; }
  float next(int i) {
    double t = i / rate; int note = (int)(t / 0.45); double in = t / 0.45 - note;
    static const int tune[16] = { 0,2,4,5,7,5,4,2, 0,4,7,9,7,4,2,0 };
    double semis = tune[note & 15] + (yodel && ((note & 3) == 3) ? 12 : 0), hz = base * pow(2.0,(semis + 0.4 * sin(t * 36.0) + 0.05 * rnd()) / 12.0);
    truth = hz;
    bool cons = (note % 3 == 0) && (in < 0.18), gap = (note % 8 == 7) && (in > 0.7);
    creak = ((note % 4 == 1) && (in < 0.25)) || ((note % 5 == 2) && (in > 0.8)) || ((note % 7 == 3) && (in > 0.4) && (in < 0.62));
    double f = hz, x = 0;
    phase += f / rate * (creak ? ((pulse & 1) ? 1.12 : 0.9) : 1.0);
    if (phase >= 1.0) { phase -= 1.0; pulse++; x = (creak && (pulse & 1)) ? 0.45 : 1.0; }
    if (cons || gap) x = 0;
    x += rnd() * (cons ? 0.10 : gap ? 0.0005 : 0.012);
    int vowel = (note * 5) % 4; static const double fm[4][3] = { { 850,1200,2900 }, { 400,2100,2900 }, { 300,900,2800 }, { 550,1800,2600 } };
    double y = x, out = 0;
    for (int k=0; k<3; k++) { double q = exp(-3.14159 * (90 + 40 * k) / rate); y = x * (1 - q) + 2 * q * cos(6.2831853 * fm[vowel][k] / rate) * a[k][0] - q * q * a[k][1]; a[k][1] = a[k][0]; a[k][0] = y; out += y * (k ? 0.5 : 1.0); }
    return (float)(out * 1.0);
  }
};

static void testSinger() {
  auto semis = [](double A, double B) { return fabs(12.0 * log2(fmax(A,10.0) / fmax(B,10.0))); };
  const std::string run = "wire in.left x.in\nnode g gain 0 0\nset g.gain 0.001\nwire x.freq g.in\nwire g.out out.left\n";
  for (double base : { 110.0, 262.0, 392.0 }) for (int steady : { 80, 0 }) {
    Singer singer;
    singer.rate = 48000.0;
    singer.base = base;
    singer.yodel = (steady == 0);
    std::vector<double> truth;
    Player p("node x pitch 0 0\nset x.steady " + std::to_string(steady) + "\n" + run);
    p.play(48000 * 15,[&](int i) { float now = singer.next(i); truth.push_back(singer.truth); return now; });
    int jumps = 0, wrong = 0, late = 0, leaps = 0;
    for (int i=48000; i<48000*15; i++) {
      if (semis(p.left[i] * 1000.0,p.left[i - 1] * 1000.0) > 9.0) jumps++;
      if (semis(p.left[i] * 1000.0,truth[i]) > 9.0) wrong++;
      if (semis(truth[i],truth[i - 1]) > 9.0) {
        int k = i;
        while ((k < 48000 * 15) && (k < i + 20000) && (semis(p.left[k] * 1000.0,truth[i]) > 1.5)) k++;
        late += k - i;
        leaps++;
      }
    }
    if (steady) CHECK((jumps <= 6) && (wrong < 48000 * 14 * 0.06));      // it was 50 to 80 jumps
    else CHECK((leaps > 10) && (late / leaps < 48000 * 0.2));             // yodeling
  }

  // the second overtone gets much louder than the tone, and back

  for (double f : { 300.0, 440.0 }) {
    Player p("node x pitch 0 0\n" + run);
    p.play(48000 * 3,[=](int i) {
      double t = i / 48000.0, w = 6.2831853 * f * t, m = 0.5 - 0.5 * cos(t * 6.2831853);
      return (float)((1.0 - 0.88 * m) * 0.3 * sin(w) + 0.5 * (0.3 + 0.7 * m) * sin(2.0 * w + 1.0) + (1.0 - 0.9 * m) * 0.1 * sin(3.0 * w) + 0.1 * m * sin(4.0 * w));
    });
    int wrong = 0;
    for (int i=24000; i<48000*3; i++) if (fabs(p.left[i] * 1000.0 / f - 1.0) > 0.02) wrong++;
    CHECK(wrong == 0);
  }
}

//----------

// pictures on wires

// values on wires

static void testValues() {
  const std::string bars = "node b bars 0 0\nvalues b bar 0.2 1 0 0.5\nvalues b made 1\nset b.steps 4\nset b.free 0\n";

  auto near = [](float A, float B) { if (fabsf(A - B) < 0.002f) return true; printf("  %f, and not %f\n",A,B); return false; };

  // one number out of them: a line, steps, and around

  Player at(bars + "node p number 0 0\nset p.value 0\nnode v values_at 0 0\nwire b.row v.in\nwire p.out v.move_x\nwire v.out out.left\nwire v.second out.right\n");
  auto get = [&](Player* APlayer, float APlace, float AWay) { APlayer->set("p.value",APlace); APlayer->set("v.way",AWay); APlayer->play(4800); return APlayer->left.back(); };
  CHECK(near(get(&at,0,0),0.2f) && near(get(&at,1.0f / 6.0f,0),0.6f) && near(get(&at,1,0),0.5f) && near(get(&at,7,0),0.5f) && near(at.right.back(),0));
  CHECK(near(get(&at,0.24f,1),0.2f) && near(get(&at,0.26f,1),1.0f) && near(get(&at,1,1),0.5f));
  CHECK(near(get(&at,0.125f,2),0.6f) && near(get(&at,1.25f,2),1.0f) && near(get(&at,-0.125f,2),0.35f));

  // nothing connected, everywhere

  for (const char* name : { "values_at", "values_glide", "values_turn", "values_mix", "values_show", "spectrum_values", "picture_values", "values_picture" }) {
    Player alone("node v " + std::string(name) + " 0 0\n");
    alone.play(4800);
    CHECK(largest(alone.left) == 0.0f);
  }

  // turned, mirrored, bent and larger

  auto play = [&](const std::string& AText, const std::string& AFrom) {
    std::vector<float> result;
    for (int i=0; i<4; i++) {
      Player player(bars + AText + "node v values_at 0 0\nset v.way 1\nset v.x " + std::to_string(0.125f + 0.25f * (float)i) + "\nwire " + AFrom + " v.in\nwire v.out out.left\n");
      player.play(48000);
      result.push_back(player.left.back());
    }
    return result;
  };
  auto same = [&](const std::vector<float>& A, const std::vector<float>& B) { for (size_t i=0; i<4; i++) if (fabsf(A[i] - B[i]) > 0.002f) { printf("  %f %f %f %f\n",A[0],A[1],A[2],A[3]); return false; } return true; };
  CHECK(same(play("","b.row"),{ 0.2f, 1.0f, 0.0f, 0.5f }));
  CHECK(same(play("node t values_turn 0 0\nset t.turn 0.25\nwire b.row t.in\n","t.out"),{ 0.5f, 0.2f, 1.0f, 0.0f }));
  CHECK(same(play("node t values_turn 0 0\nset t.mirror 1\nset t.gain 2\nset t.add 0.5\nwire b.row t.in\n","t.out"),{ 1.5f, 0.5f, 2.5f, 0.9f }));
  CHECK(same(play("node t values_turn 0 0\nset t.bend 0.5\nwire b.row t.in\n","t.out"),{ sqrtf(0.2f), 1.0f, 0.0f, sqrtf(0.5f) }));
  CHECK(same(play("node g values_glide 0 0\nwire b.row g.in\n","g.out"),{ 0.2f, 1.0f, 0.0f, 0.5f }));

  // two together. the other has twice as many, so it is the middle of two and two

  const std::string two = "node c bars 0 0\nvalues c bar 0 1 1 1 0 0 0.2 0.4\nvalues c made 1\nset c.steps 8\nnode m values_mix 0 0\nwire b.row m.a\nwire c.row m.b\n";
  CHECK(same(play(two,"m.out"),{ 0.35f, 1.0f, 0.0f, 0.4f }));
  CHECK(same(play(two + "set m.how 1\nset m.mix 1\n","m.out"),{ 0.7f, 2.0f, 0.0f, 0.8f }));
  CHECK(same(play(two + "set m.how 2\nset m.mix 1\n","m.out"),{ 0.1f, 1.0f, 0.0f, 0.15f }));
  CHECK(same(play(two + "set m.how 3\nset m.mix 1\n","m.out"),{ 0.5f, 1.0f, 0.0f, 0.5f }));

  // a path, and the ordinary dot goes along the same one

  Player path("node x xy_pad 0 0\nset x.play 1\nset x.clock 1\nset x.seconds 1\nset x.glide 0\nnode p phasor 0 0\nset p.freq 1\nnode v values_at 0 0\nset v.way 2\nwire x.path v.in\nwire p.phase v.move_x\n"
    "wire v.out out.left\nwire x.x_out out.right\n");
  path.play(96000);
  float most = 0.0f;
  for (size_t i=48000; i<96000; i++) most = std::max(most,fabsf(path.left[i] - path.right[i]));
  CHECK((most < 0.03f) && (largest(path.left) > 0.5f));

  // landscapes along a path: another sound, the same pitch, and as loud. all three go along it in the same way

  for (const char* module : { "terrain", "plasma_land", "picture_land" }) for (const char* look : { "", "node p picture_plasma 0 0\nset p.speed 0\nwire p.out t.look\n" }) {
    if (*look && strcmp(module,"picture_land")) continue;
    const std::string land = "node t " + std::string(module) + " 0 0\n" + (strcmp(module,"plasma_land") ? "" : "set t.speed 0\n") + (strcmp(module,"picture_land") || *look ? "" : "file t image coast.png\n") + look + "set t.freq 200\nwire t.left_out out.left\n";
    Player round(land), drawn("node x xy_pad 0 0\nwire x.path t.path\n" + land);
    round.play(48000); round.play(48000);
    drawn.play(48000); drawn.play(48000);
    float other = 0.0f;
    for (size_t i=0; i<48000; i++) other = std::max(other,fabsf(round.left[i] - drawn.left[i]));
    if (getenv("SHOW")) printf("%s%s: round %.3f, along the path %.3f, %.4f at 200 Hz, %.5f at 250, other %.3f\n",module,*look ? " with a picture on a wire" : "",loudness(round.left),loudness(drawn.left),partial(drawn.left,200),partial(drawn.left,250),other);
    CHECK((loudness(drawn.left) > 0.5 * loudness(round.left)) && (loudness(drawn.left) < 2.0 * loudness(round.left)));
    CHECK((partial(drawn.left,200) > 0.02) && (partial(drawn.left,250) < 0.002) && (other > 0.05f));
  }

  // the overtones of a saw, and of nothing

  const std::string voice = "node ts to_spectrum 0 0\nnode v spectrum_values 0 0\nset v.places 1\nset v.freq 220\nset v.tilt 0\nnode o overtones 0 0\nset o.freq 220\nwire ts.out v.in\nwire v.out o.loud\nwire o.out out.left\n";
  Player follows("node a saw 0 0\nset a.freq 220\nwire a.out ts.in\n" + voice), silent(voice), square("node a pulse 0 0\nset a.freq 220\nwire a.out ts.in\n" + voice);
  follows.play(48000); follows.play(48000);
  silent.play(48000);
  square.play(48000); square.play(48000);
  CHECK(largest(silent.left) < 1e-4f);
  CHECK((partial(follows.left,220) > 0.05) && (partial(follows.left,440) > 0.35 * partial(follows.left,220)) && (partial(follows.left,440) < 0.7 * partial(follows.left,220)));
  CHECK(partial(square.left,440) < 0.05 * partial(square.left,220));

  // a picture and back: the same landscape

  Player land1("node p picture_plasma 0 0\nset p.speed 0\nnode v picture_values 0 0\nset v.rows 64\nset v.size 64\nwire p.out v.in\nnode q values_picture 0 0\nset q.strong 0\nwire v.out q.in\n"
    "node a picture_at 0 0\nset a.x 0.3\nset a.y 0.7\nwire p.out a.in\nnode b picture_at 0 0\nset b.x 0.3\nset b.y 0.7\nwire q.out b.in\nwire a.light out.left\nwire b.light out.right\n");
  land1.play(24000);
  CHECK((fabsf(land1.left.back() - land1.right.back()) < 0.05f) && (land1.left.back() > 0.02f));

  // nothing clicks when the bars change

  Player still(bars + "node v values_at 0 0\nset v.x 0.375\nset v.way 1\nwire b.row v.in\nwire v.out out.left\n");
  still.play(4800);
  still.set("b.steps",3);
  still.play(4800);
  CHECK(near(still.left.back(),1.0f));
}

//----------

static void testMoving() {
  auto step = [](const std::vector<float>& ASound, int AFrom) { float most = 0.0f; for (size_t i=AFrom; i<ASound.size(); i++) most = fmaxf(most,fabsf(ASound[i] - ASound[i - 1])); return most; };
  auto range = [](const std::vector<float>& ASound, int AFrom) { float most = -9.0f, least = 9.0f; for (size_t i=AFrom; i<ASound.size(); i++) { most = fmaxf(most,ASound[i]); least = fminf(least,ASound[i]); } return most - least; };
  const std::string plasma = "node flow picture_plasma 0 0\nset flow.speed 1\n", at = "node look picture_at 0 0\nwire look.light out.left\nwire look.red out.right\n";

  // it glides, also through a long chain, and is the same each time

  const std::string chain = plasma + "node echo picture_echo 0 0\nnode soft picture_blur 0 0\nnode color picture_color 0 0\nset color.contrast 1.5\nnode mix picture_mix 0 0\n"
    "wire flow.out echo.in\nwire echo.out soft.in\nwire soft.out color.in\nwire color.out mix.a\nwire flow.out mix.b\nwire mix.out look.in\n" + at;
  for (float rate : { 8000.0f, 48000.0f, 192000.0f }) {
    Player a(chain,rate), b(chain,rate);
    a.play((int)rate * 2);
    b.play((int)rate * 2);
    CHECK(a.left == b.left);
    CHECK((range(a.left,(int)rate) > 0.03f) && (step(a.left,1) < 20.0f / rate) && (step(a.right,1) < 20.0f / rate));
    CHECK(a.engine.getNumBroken() == 0);
  }

  // the picture is where it should be. a picture file that stands still

  Player still("node file picture_file 0 0\nnode soft picture_blur 0 0\nset soft.soft 0\nnode watch picture_follow 0 0\nwire file.out soft.in\nwire soft.out look.in\nwire soft.out watch.in\n" + at);
  Player seen("node file picture_file 0 0\nnode watch picture_follow 0 0\nset watch.smooth 0\nwire file.out watch.in\nwire watch.light out.left\nwire watch.moves out.right\n");
  still.play(48000);
  CHECK(range(still.left,24000) == 0.0f);
  still.set("look.x",0.3f);
  still.play(4800);
  const float here = still.left[4799];
  still.set("file.x",0.25f);
  still.set("look.x",0.55f);
  still.play(48000);
  CHECK(isNear(still.left[47999],here,1e-3));
  seen.play(24000);
  CHECK((seen.left[23999] > 0.1f) && (seen.left[23999] < 0.9f) && (seen.right[23999] < 1e-4f));
  seen.set("file.slide_x",1.0f);
  seen.play(24000);
  CHECK(seen.right[23999] > 0.02f);

  // nothing connected is black, and sines in x and y make a sound

  Player black("node soft picture_blur 0 0\nwire soft.out look.in\n" + at);
  black.play(9600);
  CHECK((largest(black.left) == 0.0f) && (largest(black.right) == 0.0f));
  Player empty(at);
  empty.play(4800);
  CHECK(largest(empty.left) == 0.0f);

  // the sound draws, and it fades away

  Player pen("node pen picture_draw 0 0\nset pen.kind 2\nset pen.fade 0.05\nnode watch picture_follow 0 0\nset watch.smooth 0\nwire in.left pen.left\nwire pen.out watch.in\nwire watch.light out.left\n");
  pen.play(24000,[](int i) { return 0.5f * sinf(0.03f * (float)i); });
  CHECK(pen.left[23999] > 0.005f);

  // the tunnel: black in the middle, light at the edges, and it moves

  Player tunnel("node fly picture_tunnel 0 0\nset fly.speed 0\nset fly.spin 0\nnode watch picture_follow 0 0\nset watch.smooth 0\nwire fly.out look.in\nwire fly.out watch.in\nwire watch.moves out.right\nnode look picture_at 0 0\nwire look.light out.left\n");
  tunnel.play(48000);
  CHECK((tunnel.left[47999] < 0.03f) && (tunnel.right[47999] < 1e-4f));
  tunnel.set("fly.speed",0.5f);
  tunnel.set("look.x",0.05f);
  tunnel.play(48000);
  CHECK((largest(tunnel.left) > 0.3f) && (tunnel.right[47999] > 0.01f) && (step(tunnel.left,1) < 0.001f));

  // the voxel landscape: the sky is at the top, the skyline is a wave with the right pitch, and it glides while it flies

  Player voxel("node p phasor 0 0\nset p.freq 100\nnode land picture_voxel 0 0\nset land.speed 0\nset land.steer 0\nset land.sky 0\nwire p.phase land.phase\nwire land.skyline out.left\nnode look picture_at 0 0\nset look.y 0.05\nwire land.out look.in\nwire look.light out.right\n");
  voxel.play(96000);
  CHECK((loudness(voxel.left) > 0.1) && (largest(voxel.left) < 1.2f) && (fabs(average(voxel.left)) < 0.02) && (voxel.right[95999] < 0.01f));
  float most_wrong = 0.0f;
  for (int i=48000; i<90000; i++) most_wrong = fmaxf(most_wrong,fabsf(voxel.left[i] - voxel.left[i + 480]));
  CHECK(most_wrong < 0.01f);
  voxel.set("look.y",0.95f);
  voxel.play(48000);
  CHECK(voxel.right[47999] > 0.02f);
  Player skyline("node land picture_voxel 0 0\nset land.speed 0.5\nset land.high 1\nwire land.skyline out.left\nwire land.ground out.right\n");
  skyline.play(96000);
  CHECK((step(skyline.left,1) < 0.01f) && (range(skyline.left,48000) > 0.02f) && (step(skyline.right,1) < 0.001f));

  // the metaballs: a clean wave with the right pitch, that glides while they float, touches now and then, and a mirror of the picture that comes in

  const std::string blobs = "node p phasor 0 0\nset p.freq 440\nnode m picture_metaballs 0 0\nwire p.phase m.phase\nwire m.ring out.left\nwire m.ring_side out.right\n";
  Player metaballs(blobs);
  metaballs.play(96000);
  CHECK((loudness(metaballs.left) > 0.1) && (loudness(metaballs.right) > 0.1) && (largest(metaballs.left) < 1.6f) && (fabs(average(metaballs.left)) < 0.02));
  metaballs.set("m.speed",0);
  metaballs.set("m.size",1);
  metaballs.set("p.freq",2637);
  metaballs.play(24000);
  metaballs.play(48000);
  for (int k=10; k<40; k++) {
    double f = fmod(2637.0 * k,48000.0);
    if (f > 24000.0) f = 48000.0 - f;
    CHECK(partial(metaballs.left,f) < 0.002 * partial(metaballs.left,2637.0));
  }
  Player melting("node m picture_metaballs 0 0\nset m.speed 0.3\nwire m.touch out.left\nwire m.apart out.right\n");
  melting.play(48000 * 10);
  int touches = 0;
  for (size_t i=1; i<melting.left.size(); i++) if (melting.left[i] > melting.left[i - 1]) touches++;
  CHECK((touches > 3) && (touches < 100) && (largest(melting.right) <= 1.0f) && (range(melting.right,0) > 0.05f));
  Player ball("node m picture_metaballs 0 0\nset m.balls 1\nset m.spread 0\nset m.behind 0\nnode a picture_at 0 0\nset a.x 0.5\nset a.y 0.5\nnode b picture_at 0 0\nset b.x 0.1\nset b.y 0.1\n"
              "wire m.out a.in\nwire m.out b.in\nwire a.light out.left\nwire b.light out.right\n");
  for (float cubes : { 6.0f, 15.0f, 24.0f }) {                // one ball in the middle, whatever the grid is
    ball.set("m.cubes",cubes);
    ball.play(24000);
    CHECK((ball.left[23999] > 0.1f) && (fabsf(ball.right[23999]) < 0.001f));
  }

  // the ones that play a picture

  for (const char* name : { "picture_land", "picture_tones" }) {
    const std::string node = std::string("node x ") + name + " 0 0\nwire x.left_out out.left\nwire x.right_out out.right\n";
    Player with(plasma + node + "wire flow.out x.look\n"), without(node);
    with.play(96000);
    without.play(96000);
    CHECK(with.left != without.left);
    CHECK((with.engine.getNumBroken() == 0) && (largest(with.left) < 1.6f) && (loudness(with.left,48000) + loudness(with.right,48000) > 0.01));
    if (name[8] == 'l') CHECK(step(with.left,1) < 0.25f);
  }
}

static void testWaveletWires() {
  auto noise = [](int i) { unsigned n = (unsigned)i * 2654435761u; n = (n ^ (n >> 15)) * 2246822519u; n = (n ^ (n >> 13)) * 3266489917u; return ((float)((n ^ (n >> 16)) >> 8) / 8388608.0f - 1.0f) * 0.3f; };
  const std::string begin = "node t to_wavelets 0 0\nwire in.left t.in\nnode f from_wavelets 0 0\nwire f.out out.left\n";
  auto wrong = [&](const Sound& ASound, int ALate) { float most = 0.0f; for (int i=ALate; i<(int)ASound.size(); i++) most = std::max(most,(float)fabs(ASound[i] - noise(i - ALate))); return most; };

  // nothing is changed: the same sound, as late as it says, also through modules that do nothing

  for (float rate : { 8000.0f, 44100.0f, 48000.0f, 192000.0f }) for (const char* late : { "0.01", "0.025", "0.045", "0.09" }) {
    Player p(begin + "wire t.out f.in\nlatency t " + late + "\n",rate);
    p.play((int)rate / 2,noise);
    CHECK(wrong(p.left,(int)((float)atof(late) * rate)) < 0.00001f);
  }
  const std::string idle = "node l wavelets_loud 0 0\nnode m wavelets_move 0 0\nset m.again 0\nnode x wavelets_mix 0 0\nwire t.out l.in\nwire l.out m.in\nwire m.out x.a\nwire x.out f.in\n";
  Player same(begin + idle);
  same.play(48000,noise);
  CHECK(wrong(same.left,1200) < 0.00001f);

  // an octave is turned off by a bar, and moved up by one

  const std::string bars = "node b bars 0 0\nset b.free 0\nset b.steps 9\nvalues b made 1\nvalues b bar 1 1 0 1 1 1 1 1 1\n";
  auto play = [&](const std::string& AText, float AHz) { Player p(begin + bars + AText); p.play(48000,sine(AHz,0.5)); return loudness(p.left,24000); };
  const std::string loud = "latency t 0.045\nnode l wavelets_loud 0 0\nwire t.out l.in\nwire b.row l.loud\nwire l.out f.in\n";
  if (getenv("SHOW")) printf("bars: %.4f %.4f\n",play(loud,265),play(loud,4240));
  CHECK((play(loud,265) < 0.35355 * 0.4) && isNear(play(loud,4240),0.35355,0.004));
  Player up(begin + "node m wavelets_move 0 0\nset m.move 1\nset m.again 0\nwire t.out m.in\nwire m.out f.in\n");
  up.play(48000,sine(1000,0.5));
  if (getenv("SHOW")) printf("up: %.4f at 1000, %.4f at 2000\n",partial(up.left,1000),partial(up.left,2000));
  CHECK((loudness(up.left,24000) > 0.05) && (partial(up.left,1000) < 0.1));

  // two sounds: all of a, all of b, and the strongest of both. another latency on one of them: only a is heard

  const std::string two = begin + "node u to_wavelets 0 0\nnode o sine 0 0\nset o.freq 3000\nwire o.out u.in\nnode x wavelets_mix 0 0\nwire t.out x.a\nwire u.out x.b\nwire x.out f.in\n";
  for (int how=0; how<3; how++) for (int mix=0; mix<2; mix++) {
    Player p(two + "set x.how " + std::to_string(how) + "\nset x.mix " + std::to_string(mix) + "\n");
    p.play(48000,sine(300,0.5));
    CHECK((partial(p.left,300) > 0.4) == (mix == 0));
    CHECK((partial(p.left,3000) > 0.4) == (mix == 1));
  }
  Player strong(two);
  strong.play(48000,sine(300,0.5));
  CHECK((partial(strong.left,300) > 0.3) && (partial(strong.left,3000) > 0.6));
  Player other(two + "latency u 0.045\n");
  other.play(48000,sine(300,0.5));
  CHECK(isNear(partial(other.left,300),0.5,0.01) && (partial(other.left,3000) < 0.01));

  // what is heard in each octave, for a tone in the third

  Player ear("node t to_wavelets 0 0\nwire in.left t.in\nnode v wavelets_values 0 0\nset v.tilt 0\nwire t.out v.in\nnode g values_at 0 0\nset g.way 1\nset g.x 0.277\nnode h values_at 0 0\nset h.way 1\nset h.x 0.72\nwire v.out g.in\nwire v.out h.in\nwire g.out out.left\nwire h.out out.right\n");
  ear.play(48000,sine(265,0.25));
  if (getenv("SHOW")) printf("heard: %.4f %.4f\n",ear.left.back(),ear.right.back());
  CHECK((ear.left.back() > 0.5f) && (ear.right.back() < 0.1f));
}

static void testPartials() {
  const std::string begin = "node p partials 0 0\nnode so partials_sound 0 0\nset so.wide 0\nwire so.left out.left\nwire so.right out.right\n";
  auto play = [&](const std::string& AText, int ASamples=48000, float ARate=48000.0f) { Player p(begin + AText,ARate); p.play(ASamples / 4); p.play(ASamples); return p.left; };

  // an ordinary tone: the overtones are where they should be, and as loud. and the same at other sample rates

  const std::string plain = "wire p.out so.in\nset p.freq 220\n";
  for (float rate : { 22050.0f, 44100.0f, 48000.0f, 96000.0f, 192000.0f }) {
    Sound tone = play(plain,(int)rate,rate);
    const double first = partial(tone,220,rate);
    CHECK((first > 0.38) && (first < 0.42));
    CHECK(isNear(partial(tone,440,rate) / first,0.5,0.002) && isNear(partial(tone,2200,rate) / first,0.1,0.001));
    CHECK(partial(tone,330,rate) < 0.0001);                    // nothing between them: no steps where one list goes over in the next
  }

  // one sine, close to the highest there can be, is only that. as loud in both sides, and in the right place

  Sound one = play("wire p.out so.in\nset p.count 1\nset p.freq 9871.3\n");
  CHECK(isNear(partial(one,9871.3),0.5,0.001) && isNear(loudness(one),0.35355,0.0005));
  Sound high = play("wire p.out so.in\nset p.freq 2637\nset p.count 512\nset p.tilt 0\n");
  double worst = 0.0;
  for (int k=10; k<60; k++) { double f = fmod(2637.0 * k,48000.0); if (f > 24000.0) f = 48000.0 - f; if (f < 20000.0) worst = fmax(worst,partial(high,f)); }
  CHECK(dB(worst / partial(high,2637)) < -90.0);

  // all kinds: as loud, and the first is the tone itself (the bell has one below)

  for (int kind=0; kind<15; kind++) {
    Sound sound = play("wire p.out so.in\nset p.spacing 1\nset p.kind " + std::to_string(kind) + "\n");
    CHECK((loudness(sound) > 0.28) && (loudness(sound) < 0.42) && (largest(sound) < 2.5f));
    CHECK(partial(sound,(kind == 5) ? 55.0 : 110.0) > 0.03);
  }

  // the modules, when they are set to do nothing, change nothing

  auto through = [&](const std::string& AModule, const std::string& ASets="") { return "node x partials_" + AModule + " 0 0\nwire p.out x.in\nwire x.out so.in\nset p.freq 220\n" + ASets; };
  const Sound tone = play(plain);
  for (std::string text : { through("filter","set x.freq 20\nset x.type 1\nset x.slope 96\nset p.freq 220\n"), through("wave","set x.depth 0\n"), through("ring","set x.floor 1\n"), through("steps","set x.depth 0\n"),
      through("drops","set x.floor 1\nset x.often 0.1\nset x.fall 0.01\nset x.even 0\nset x.reach 0.02\nset x.low 0\n"), through("blur","set x.amount 0\n"), through("cloud","set x.voices 1\n"), through("move"), through("follow","set x.amount 0\n"), through("loud") }) {
    Sound same = play(text);
    float most = 0.0f;
    for (size_t i=0; i<tone.size(); i++) most = std::max(most,(float)fabs(tone[i] - same[i]));
    if (most > 0.002f) printf("not the same (%.4f): %s",most,text.c_str());
    CHECK(most < 0.002f);
  }

  // filters: 24 dB one octave out, half of the power at freq, and what they shouldn't touch

  auto change = [&](const std::string& AText, double AHz) { return dB(partial(play(through("filter",AText)),AHz) / partial(tone,AHz)); };
  CHECK(isNear(change("set x.freq 880\n",1760),-24.0,0.3) && isNear(change("set x.freq 880\n",880),-3.0,0.1) && (change("set x.freq 880\n",220) > -0.1));
  CHECK(isNear(change("set x.freq 880\nset x.type 1\n",440),-24.0,0.3) && isNear(change("set x.freq 880\nset x.type 2\n",880),0.0,0.3) && (change("set x.freq 880\nset x.type 3\nset x.slope 96\n",880) < -20.0));
  CHECK(isNear(change("set x.freq 261.6256\nset x.follow 1\nset x.peak 12\n",220),9.0,0.3));

  // moved, stretched and added

  Sound moved = play(through("move","set x.semitones 12\n"));
  CHECK((partial(moved,220) < 0.0001) && isNear(partial(moved,440),partial(tone,220),0.001));
  Sound hertz = play(through("move","set x.hz 50\n"));
  CHECK(isNear(partial(hertz,270),partial(tone,220),0.001) && isNear(partial(hertz,490),partial(tone,440),0.001));
  const std::string two = "node x partials_move 0 0\nset x.semitones 7\nnode a partials_add 0 0\nset a.level 0.5\nwire p.out x.in\nwire p.out a.a\nwire x.out a.b\nwire a.out so.in\nset p.freq 220\n";
  Sound both = play(two), full = play(two + "set p.count 512\nset p.freq 30\n");
  CHECK(isNear(partial(both,220),partial(tone,220),0.001) && isNear(partial(both,329.63),0.5 * partial(tone,220),0.001));
  CHECK(partial(full,30) > 0.3);
  Sound cloud = play(through("cloud","set x.voices 9\nset p.count 512\n"));
  CHECK((loudness(cloud) > 0.2) && (loudness(cloud) < 0.5));

  // the loudness stays about the same with a blur, however fast it is, and it is noise when it is fast

  for (const char* speed : { "0.5", "5", "50", "300" }) {
    Sound blur = play(through("blur",std::string("set x.amount 1\nset x.speed ") + speed + "\n"),192000);
    CHECK((loudness(blur) > 0.2) && (loudness(blur) < 0.55));
  }
  CHECK(partial(play(through("blur","set x.amount 1\nset x.speed 300\n"),96000),220) < 0.15);

  // plucked by the gate: it rings as long as it says, the high ones shorter, and then it is silent

  Player pluck(begin + "node r partials_ring 0 0\nset r.ring 1\nset p.freq 220\nwire p.out r.in\nwire in.left r.gate\nwire r.out so.in\n");
  pluck.play(4800);
  CHECK(largest(pluck.left) == 0.0f);
  pluck.play(96000,[](int i) { return (i < 90000) ? 1.0f : 0.0f; });
  const Sound first(pluck.left.begin() + 2400,pluck.left.begin() + 7200), later(pluck.left.begin() + 21600,pluck.left.begin() + 26400);       // 0.4 s between them
  CHECK(isNear(dB(partial(later,220) / partial(first,220)),-24.0,0.5));
  CHECK(dB(partial(later,3520) / partial(first,3520)) < -70.0);
  CHECK(largest(Sound(pluck.left.end() - 100,pluck.left.end())) < 0.0002f);

  // steps: one at a time, in time. at 120 beats per minute a step of a quarter is 0.125 s

  Sound steps = play("node x partials_steps 0 0\nset x.many 4\nset x.length 1\nset x.soft 0\nset p.freq 480\nwire p.out x.in\nwire x.out so.in\n",48000);
  int seen = 0;
  for (int i=0; i<7; i++) {
    const Sound part(steps.begin() + i * 6000 + 1000,steps.begin() + i * 6000 + 5800);
    int heard = 0;
    for (int n=1; n<=4; n++) if (partial(part,480 * n) > 0.05) { heard++; seen |= 1 << n; }
    CHECK(heard == 1);
  }
  CHECK(seen == 30);

  // drops: something is heard, and in between it is silent

  Player rain(begin + "node x partials_drops 0 0\nset x.often 4\nset x.fall 0.05\nwire p.out x.in\nwire x.out so.in\n");
  int quiet = 0, loud = 0;
  for (int i=0; i<200; i++) { rain.play(2400); const float x = largest(rain.left); quiet += x < 0.001f; loud += x > 0.05f; }
  CHECK((quiet > 50) && (loud > 15));

  // follows another sound: only the overtones that are close to it are heard, and as loud as it is

  Player follow(begin + "node t to_spectrum 0 0\nnode x partials_follow 0 0\nset p.freq 110\nset p.tilt 0\nwire in.left t.in\nwire t.out x.sound\nwire p.out x.in\nwire x.out so.in\n");
  follow.play(96000,sine(880,0.4));
  const Sound end(follow.left.begin() + 48000,follow.left.end());
  if (getenv("SHOW")) printf("follow: %.4f at 880, %.4f at 440, %.4f at 990\n",partial(end,880),partial(end,440),partial(end,990));
  CHECK((partial(end,880) > 0.3) && (partial(end,880) < 0.42) && (partial(end,440) < 0.004));
  follow.play(96000);
  CHECK(largest(Sound(follow.left.end() - 1000,follow.left.end())) < 0.0001f);

  // drawn: the bars that are down are silent

  Player drawn(begin + "node b bars 0 0\nset b.free 0\nset b.steps 2\nvalues b made 1\nvalues b bar 0 0.5\nnode x partials_loud 0 0\nset x.by 1\nset p.count 33\nset p.freq 220\nwire b.row x.loud\nwire p.out x.in\nwire x.out so.in\n");
  drawn.play(4800);
  drawn.play(48000);
  CHECK((partial(drawn.left,220) < 0.0001) && isNear(partial(drawn.left,220 * 33),partial(play(plain + "set p.count 33\n"),220 * 33),0.0005));

  // nothing clicks when a knob jumps, and nothing is left when the wire is cut off by a container that is turned off

  Player jump(begin + "node x partials_filter 0 0\nset p.freq 50\nset p.tilt 24\nwire p.out x.in\nwire x.out so.in\n");
  float most = 0.0f;
  for (int i=0; i<20; i++) { jump.set("x.freq",(i & 1) ? 30.0f : 5000.0f); jump.play(4800); most = fmaxf(most,largestStep(jump.left)); }
  CHECK(most < 0.02f);
}

// knobs that are moved from where they are (an output with moves), and the matrix that does it

static void testModMatrix() {
  const std::string one = "node a number 0 0\nset a.value 0.5\nnode m mod_matrix 0 0\nvalues m amount 0.25 0.5\nnode g gain 0 0\nset g.in 1\nwire a.out m.in1\nwire g.out out.left\n";
  const std::string moved = one + "wire m.out1 g.gain\n";
  auto now = [](Player* APlayer) { APlayer->play(9600); return APlayer->left[9599]; };

  // the knob is at 0.5 of 2, and is moved 0.5 * 0.25 of the way. it can still be turned, and doesn't go outside

  Player p(moved);
  CHECK(isNear(now(&p),0.75,0.001));
  p.set("g.gain",1.0f);
  CHECK(isNear(now(&p),1.25,0.001));
  p.set("g.gain",1.9f);
  CHECK(isNear(now(&p),2.0,0.001));
  p.set("m.amount.0",-1.0f);
  CHECK(isNear(now(&p),0.9,0.001));
  p.set("m.much",0.5f);
  CHECK(isNear(now(&p),1.4,0.001));
  p.set("m.amount.0",0.0f);
  p.play(4800);
  p.play(4800);
  CHECK(largestStep(p.left) < 0.01f);
  CHECK(isNear(now(&p),1.9,0.0005));                 // where the knob is

  // all the way for a param with the scale log is the same ratio everywhere

  Player log("node a number 0 0\nset a.value 0.5\nnode m mod_matrix 0 0\nvalues m amount 1\nnode t transpose 0 0\nset t.freq 1\nnode z scale 0 0\nset z.from_low 0\nset z.from_high 20000\nset z.to_low 0\nset z.to_high 1\nwire a.out m.in1\nwire m.out1 t.freq\nwire t.out z.in\nwire z.out out.left\n");
  CHECK(isNear(now(&log) * 20000.0f,sqrt(20000.0),0.5));

  // to a signal it is what comes in, as fast as sound, with the scale and the offset

  Player fast("node m mod_matrix 0 0\nvalues m amount 0 0.5 0 0 0 0 0 0 0 -1\nvalues m scale 1 3\nvalues m offset 0 0.1\nnode b number 0 0\nset b.value 0.2\nwire in.left m.in1\nwire b.out m.in2\nwire m.out2 out.left\n");
  fast.play(9600,sine(5000.0,0.4));
  float wrong = 0.0f;
  for (int i=4800; i<9600; i++) wrong = fmaxf(wrong,fabsf(fast.left[i] - (1.5f * sine(5000.0,0.4)(i) + 0.1f - 0.6f)));
  CHECK(wrong < 1e-4f);

  // a knob on the plugin can be moved, and one that a wire decides can't be a knob. also through loose pins and containers

  auto problem = [](const std::string& AText) {
    SMIE_Graph graph;
    std::string error = graph.parse("g","smie-graph 25\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + AText);
    if (!error.empty()) return error;
    SMIE_Strings errors = graph.check(library);
    return errors.empty() ? std::string() : errors[0];
  };
  const std::string knob = "knob g.gain \"Gain\"\n";
  CHECK(problem(moved + knob) == "");
  CHECK(problem(one + "wire a.out g.gain\n" + knob).find("something is connected to it") != std::string::npos);
  const std::string pinned = one + "node t thru 0 0\nwire m.out1 t.in\nwire t.out g.gain\n";
  CHECK(problem(pinned + knob) == "");
  Player thru(pinned);
  CHECK(isNear(now(&thru),0.75,0.001));
  SMIE_Graph graph;
  CHECK(graph.parse("g","smie-graph 25\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + pinned + knob) == "");
  CHECK(graph.connect(library,{ "a", "out", "t", "in" }).find("remove the knob first") != std::string::npos);        // then it would decide
  CHECK(graph.isMover(library,{ "t", "out", "g", "gain" }) && graph.connect(library,{ "m", "out2", "t", "in" }).empty());
  graph.disconnect({ "m", "out2", "t", "in" });
  CHECK(graph.check(library).empty());                // nothing comes in to the loose pin

  // a container with a param: the value there is what is moved, for all that use it. and one where the matrix is inside another

  const std::string inside = "node a number 0 0\nset a.value 0.5\nnode box container 0 0\npin box in param p = 0.5 min 0 max 1\npin box out signal o\nset box.p 0.25\nnode g gain 0 0 box\nset g.in 1\nset g.gain 1.7\nwire box.p g.gain\nwire g.out box.o\nwire box.o out.left\n"
    "node other container 0 0\npin other in signal i\npin other out signal o\nnode m mod_matrix 0 0 other\nvalues m amount 0.5\nwire a.out other.i\nwire other.i m.in1\nwire m.out1 other.o\nwire other.o box.p\n";
  CHECK(problem(inside + "knob box.p \"P\"\n") == "");
  Player box(inside);
  CHECK(isNear(now(&box),0.5,0.001));
  box.set("box.p",0.5f);
  CHECK(isNear(now(&box),0.75,0.001));

  // putting it in a container and taking it out again, and a pin that is taken away: the sound is the same, and the knob is there

  SMIE_Graph packed;
  CHECK(packed.parse("g","smie-graph 25\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + moved + knob) == "");
  auto isSame = [&](const char* AWhat, float AValue) {
    SMIE_Strings errors = packed.check(library);
    for (const std::string& text : errors) printf("%s: %s\n",AWhat,text.c_str());
    Player player("");
    player.knobs[0] = 0.25f;
    SMIE_Program* program = new SMIE_Program();
    SMIE_Strings wrong = program->compile(packed,library,&player.values,48000.0f);
    for (const std::string& line : wrong) printf("%s: %s\n",AWhat,line.c_str());
    if (!errors.empty() || !wrong.empty()) { delete program; return false; }
    player.engine.play(program);
    player.play(9600);
    return isNear(player.left[9599],AValue,0.001);
  };
  CHECK(isSame("before",0.75f));
  SMIE_Containers::pack(&packed,library,{ "g" },"c");
  CHECK(isSame("in a container",0.75f));
  CHECK(SMIE_Containers::unpack(&packed,library,"c").empty() && isSame("out again",0.75f) && (packed.knobs.size() == 1) && (packed.knobs[0].node == "g"));
  SMIE_Graph whole;
  CHECK(whole.parse("g","smie-graph 25\nnode in audio_in 0 0\nnode out audio_out 0 0\n" + inside + "knob box.p \"P\"\n") == "");
  packed = whole;
  CHECK(SMIE_Containers::unpack(&packed,library,"box").empty() && isSame("the one with a param",1.0f) && (packed.knobs.size() == 1) && (packed.knobs[0].node == "g"));

  // in a container with copies: they share the knob, and each is moved in its own way. what comes out of them can move something too, and the number of them can be moved

  Player copies("node box container 0 0\npin box out signal o\ncopies box 4\nnode c copy 0 0 box\nnode m mod_matrix 0 0 box\nvalues m amount 0.1\nnode g gain 0 0 box\nset g.in 1\nwire c.number m.in1\nwire m.out1 g.gain\nwire g.out box.o\nwire box.o out.left\n");
  CHECK(isNear(now(&copies),1.6,0.001));              // 0.5, 0.7, 0.9 and 1.1, divided by 2
  copies.set("g.gain",0.7f);
  CHECK(isNear(now(&copies),2.0,0.001));
  const std::string many = "node a number 0 0\nset a.value 0.5\nnode box container 0 0\npin box in signal i\npin box out signal o\ncopies box 4\nnode m mod_matrix 0 0 box\nvalues m amount 0.1\nnode g gain 0 0\nset g.in 1\nwire a.out box.i\nwire box.i m.in1\nwire m.out1 box.o\nwire box.o g.gain\nwire g.out out.left\n";
  CHECK(problem(many + knob) == "");
  Player out(many);
  CHECK(isNear(now(&out),0.7,0.001));
  const std::string number = "node a number 0 0\nset a.value 1\nnode m mod_matrix 0 0\nvalues m amount 1\nnode box container 0 0\npin box out signal o\ncopies box 4\nset box.copies 1\nnode g gain 0 0 box\nset g.in 1\nset g.gain 0.25\nwire a.out m.in1\nwire m.out1 box.copies\nwire g.out box.o\nwire box.o out.left\n";
  CHECK(problem(number + "knob box.copies \"Copies\"\n") == "");
  Player some(number);
  CHECK(isNear(now(&some),0.5,0.001));
  some.set("m.amount.0",0.0f);
  CHECK(isNear(now(&some),0.25,0.001));

  // and when copies are made of a tone that something moves, its knob goes with it

  SMIE_Graph tones;
  CHECK(tones.parse("g","smie-graph 26\nnode out audio_out 0 0\nnode a number 0 0\nnode m mod_matrix 0 0\nnode box container 0 0\npin box in signal i\npin box out signal o\nnode w sine 0 0 box\nset w.freq 300\nwire a.out m.in1\nwire m.out1 box.i\nwire box.i w.freq\nwire w.out box.o\nwire box.o out.left\nknob w.freq \"Freq\"\n") == "");
  CHECK(tones.check(library).empty() && SMIE_Copies::change(&tones,library,"box",4).empty() && tones.check(library).empty());
  const int tune = tones.findNode("copy_tune1");
  CHECK((tune >= 0) && (tones.knobs.size() == 1) && (tones.knobs[0].node == "copy_tune1") && tones.findInputWire("copy_tune1","freq") && !tones.findDecider(library,"copy_tune1","freq"));
  CHECK((tune >= 0) && (SMIE_Graph::getValue(tones.nodes[tune],library.find("copy_tune")->inputs[0]) == 300.0f) && (tones.findInputWire("w","freq")->from_node == "copy_tune1"));

  // in notes, each has its own. the harder one is moved further

  Player voice("node n notes 0 0\nnode m mod_matrix 0 0\nvalues m amount 0.5\nnode w sine 0 0\nnode g gain 0 0\nset g.gain 0\nnode e envelope 0 0\nset e.sustain 1\nnode a multiply 0 0\nwire n.freq w.freq\nwire n.velocity m.in1\nwire m.out1 g.gain\nwire w.out g.in\nwire n.gate e.gate\nwire g.out a.a\nwire e.out a.b\nwire a.out out.left\n");
  for (int i=0; i<2; i++) {
    SMIE_NoteEvent on;
    on.type = SMIE_NoteEvent::ON;
    on.value = i ? 0.25f : 1.0f;
    on.key = i ? 81 : 69;
    voice.engine.note(on);
  }
  voice.play(4800);
  voice.play(24000);
  CHECK(isNear(partial(voice.left,440.0),1.0,0.02) && isNear(partial(voice.left,880.0),0.25,0.01));

  // the mouse: a square up is more, a double-click is 0. the scale goes 1, 2, 5, 10. only what is connected is shown

  Player drawn(moved);
  Hand hand(&drawn,"m",260,220);
  hand.drag(150,120,150,110);
  CHECK(isNear(drawn.values["m.amount.0"]->load(),0.33,0.001));
  hand.drag(150,120,150,-500);
  CHECK(drawn.values["m.amount.0"]->load() == 1.0f);
  hand.twice(150,120);
  CHECK(drawn.values["m.amount.0"]->load() == 0.0f);
  hand.drag(150,196,150,166);
  CHECK(isNear(drawn.values["m.scale.0"]->load(),10.0,0.001) && (drawn.values["m.amount.0"]->load() == 0.0f));
  hand.drag(150,210,150,200);
  CHECK(isNear(drawn.values["m.offset.0"]->load(),1.0,0.01));
  hand.twice(150,196);
  hand.twice(150,210);
  CHECK((drawn.values["m.scale.0"]->load() == 1.0f) && (drawn.values["m.offset.0"]->load() == 0.0f));
  CHECK(drawn.values["m.amount.1"]->load() == 0.5f);

  // a picture that turns a knob turns it from where it is, and not from where it was moved

  Player filter("node a number 0 0\nset a.value 1\nnode m mod_matrix 0 0\nvalues m amount 0.3\nnode f ladder 0 0\nset f.cutoff 200\nwire a.out m.in1\nwire m.out1 f.cutoff\nwire in.left f.in\nwire f.out out.left\n");
  filter.play(9600,sine(100.0));
  Hand other(&filter,"f",240,100);
  other.press(120,50);
  CHECK(isNear(filter.values["f.cutoff"]->load(),200.0,1.0));
}

//----------

static void testAll() {
  srand(3);
  for (const auto& item : library.getModules()) {
    const SMIE_Module& module = item.second;
    if (!isAlone(module)) continue;
    for (float rate : { 8000.0f, 48000.0f, 192000.0f }) {
      Player p(alone(module,"in.left"),rate);
      for (int i=0; i<60; i++) {
        for (const SMIE_Pin& pin : module.inputs) {
          if (pin.type != SMIE_PIN_PARAM) continue;
          int what = rand() % 5;
          float knob = (what == 0) ? 0.0f : (what == 1) ? 1.0f : (float)rand() / RAND_MAX;
          p.set("x." + pin.name,SMIE_KnobToValue(pin,knob));
        }
        float level = (i % 3 == 0) ? 0.0f : (i % 3 == 1) ? 1.0f : 3.0f;
        p.play(1000,[=](int) { return level * ((float)rand() / RAND_MAX * 2.0f - 1.0f); });
      }
      if (p.engine.getNumBroken()) printf("%s at %.0f Hz: made infinite or invalid sound\n",module.name.c_str(),rate);
      CHECK(p.engine.getNumBroken() == 0);
    }
  }
}

//----------

static void printCost() {
  for (const auto& item : library.getModules()) {
    if (!isAlone(item.second)) continue;
    Player p("node n sine 0 0\nset n.freq 200\n" + alone(item.second,"n.out"));
    p.play(48000);
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    p.play(48000 * 10);
    printf("%-12s %.2f %%\n",item.first.c_str(),std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() * 10.0);
  }
}

//----------------------------------------------------------------------

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  CHECK(library.loadPlaces({ argv[1] },{ std::string(argv[1]) + "/../units" }).empty());
  library.sound_folders = { std::string(argv[1]) + "/../sounds" };
  library.picture_folders = { std::string(argv[1]) + "/../pictures" };
  if (argc > 2) { printCost(); return 0; }
  testWaves();
  testParts();
  testLadder();
  testReverb();
  testChorus();
  testCompressor();
  testEqualizer();
  testEchoes();
  testShaper();
  testWhistleStops();
  testTimeline();
  testTouch();
  testSide();
  testTail();
  testFast();
  testSwitch();
  testChoice();
  testOrder();
  testOrderPack();
  testCopies();
  testModMatrix();
  testKeyboard();
  testMidi();
  testWavetable();
  testFiles();
  testConvolution();
  testFft();
  testPhysical();
  testClouds();
  testRooms();
  testVoice();
  testMouth();
  testSpectrum();
  testSpectral();
  testSignalValues();
  testOutputs();
  testSmall();
  testFilters();
  testSources();
  testAnalysis();
  testSinger();
  testSong();
  testMael();
  testPieces();
  testChanceFilter();
  testTerrain();
  testWidgets();
  testMoreWidgets();
  testFilterCurves();
  testEffectOrder();
  testSurface();
  testNotTooLoud();
  testBuffers();
  testCrossover();
  testPatternArp();
  testPictures();
  testWavelets();
  testLoudness();
  testClicks();
  testMoving();
  testValues();
  testWaveletWires();
  testPartials();
  testAll();
  printf("modules: %i passed, %i failed\n",passed,failed);
  return failed ? 1 : 0;
}
