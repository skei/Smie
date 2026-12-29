#ifndef smie_daw_mode_included
#define smie_daw_mode_included
//----------------------------------------------------------------------

/*
  some keyboards have a port of their own for daws, and send the knobs and the buttons there when a daw has asked for it.
  smie does the same: daw_on in keyboards.cfg is sent when the keyboard is there, and daw_off when smie stops.
  if another program has that port already, like bitwig, the keyboard is left alone
*/

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include "core/smie_knob_screen.h"
#include "standalone/smie_jack.h"

//----------------------------------------------------------------------

/*
  who else uses the daw port of a keyboard? the name of the program, or empty.
  alsa tells it in two places. a program can have the port for itself:
    /proc/asound/card1/midi0:      Output 1 ... Owner PID : 1234
  or be connected to it:
    /proc/asound/seq/clients:      Client 24 : "Launchkey Mini MK4 37" ... Port 1 : ... Connecting To: 130:0, 131:0
  pipewire and jack are there too, because that is how smie gets it. AProc is only for the test
*/

class SMIE_DawPortOwner {

public:

  static std::string find(const std::string& AKeyboard, const std::string& AProc="/proc") {
    std::string owner = findRaw(AKeyboard,AProc);
    return owner.empty() ? findConnected(AKeyboard,AProc) : owner;
  }

private:

  static std::string toLower(std::string AText) {
    for (char& c : AText) c = (char)tolower((unsigned char)c);
    return AText;
  }

  static bool contains(const std::string& AText, const std::string& APart) { return toLower(AText).find(toLower(APart)) != std::string::npos; }

  // the ones that only pass it on

  static bool isSoundServer(const std::string& AProgram) {
    for (const char* name : { "pipewire", "wireplumber", "a2j", "jack", "midi through", "midi-through", "system" }) if (contains(AProgram,name)) return true;
    return AProgram.empty();
  }

  static std::string findRaw(const std::string& AKeyboard, const std::string& AProc) {
    std::error_code ec;
    for (const auto& card : std::filesystem::directory_iterator(AProc + "/asound",ec)) {
      if (card.path().filename().string().compare(0,4,"card") != 0) continue;
      std::error_code ec2;
      for (const auto& entry : std::filesystem::directory_iterator(card.path(),ec2)) {
        if (entry.path().filename().string().compare(0,4,"midi") != 0) continue;
        std::ifstream file(entry.path());
        std::string line;
        if (!std::getline(file,line) || !contains(line,AKeyboard)) continue;
        bool is_daw = false;
        while (std::getline(file,line)) {
          if ((line.compare(0,6,"Output") == 0) || (line.compare(0,5,"Input") == 0)) is_daw = (atoi(line.c_str() + line.find(' ')) == 1);
          size_t colon = line.find(':');
          if (!is_daw || (line.find("Owner PID") == std::string::npos) || (colon == std::string::npos)) continue;
          std::string program;
          std::ifstream comm(AProc + "/" + std::to_string(atoi(line.c_str() + colon + 1)) + "/comm");
          if (std::getline(comm,program) && !isSoundServer(program)) return program;
        }
      }
    }
    return "";
  }

  static std::string findConnected(const std::string& AKeyboard, const std::string& AProc) {
    std::ifstream file(AProc + "/asound/seq/clients");
    std::map<int,std::string> clients;
    std::vector<int> others;
    std::string line;
    bool is_keyboard = false, is_daw = false;
    while (std::getline(file,line)) {
      int number = 0;
      size_t quote = line.find('"');
      std::string name = (quote == std::string::npos) ? "" : line.substr(quote + 1,line.find('"',quote + 1) - quote - 1);
      if (sscanf(line.c_str(),"Client %i :",&number) == 1) {
        clients[number] = name;
        is_keyboard = contains(name,AKeyboard);
        is_daw = false;
      }
      else if (sscanf(line.c_str()," Port %i :",&number) == 1) is_daw = is_keyboard && (SMIE_Keyboards::isDawPort({ name }) || (number == 1));
      else if (is_daw && (line.find("Connect") != std::string::npos) && (line.find(':') != std::string::npos)) {
        std::stringstream list(line.substr(line.find(':') + 1));
        std::string item;
        while (std::getline(list,item,',')) others.push_back(atoi(item.c_str()));
      }
    }
    for (int other : others) if (!isSoundServer(clients[other])) return clients[other];
    return "";
  }

};

//----------------------------------------------------------------------

class SMIE_DawMode {

private:

  typedef std::chrono::steady_clock Clock;

  struct Device {
    std::string       name      = "";       // in keyboards.cfg
    std::string       port      = "";       // what jack calls the one we send to
    SMIE_MidiMessages on        = {};
    SMIE_MidiMessages off       = {};
    SMIE_KnobScreen::Message screen = {};   // what the messages to its screen begin with, if there is one
    SMIE_KnobScreen   shown     = {};
    int               lights    = 0;        // the first byte for the ones in its buttons, or 0
    std::vector<int>  buttons   = {};
    std::vector<SMIE_KnobScreen::Message> waiting = {};     // for the screen and the lights
    int               control   = -1;       // our port. -1 = somebody else has the keyboard
    int               num_sent  = 0;
    Clock::time_point found     = {};
  };

  SMIE_Jack*          MJack     = nullptr;
  SMIE_ScreenText*    MScreen   = nullptr;
  SMIE_ScreenText::Text MText   = {};       // from it
  uint32_t            MRevision = 0;
  std::vector<Device> MDevices  = {};

public:

  SMIE_DawMode(SMIE_Jack* AJack, SMIE_ScreenText* AScreen) : MJack(AJack), MScreen(AScreen) {}

  //----------

  // when something has been connected or unplugged. returns something to say, or nothing

  std::string update(const SMIE_Keyboards& AKeyboards) {
    std::string text;
    auto all_out = MJack->listMidiPorts(false), all_in = MJack->listMidiPorts(true);
    for (size_t i=MDevices.size(); i-- > 0; ) {
      bool is_there = false;
      for (const SMIE_Strings& port : all_out) if (port[0] == MDevices[i].port) is_there = true;
      if (!is_there) MDevices.erase(MDevices.begin() + i);                          // unplugged. it has forgotten everything when it comes back
    }
    for (const SMIE_Strings& connected : MJack->getKeyboards()) {
      const SMIE_KeyboardSet* set = connected.empty() ? nullptr : AKeyboards.find(connected);
      if (!set || set->daw_on.empty()) continue;
      bool is_known = false;
      for (const Device& device : MDevices) if (device.name == set->name) is_known = true;
      const std::string to = findPort(AKeyboards,all_out,set), from = findPort(AKeyboards,all_in,set);
      if (is_known || to.empty() || from.empty()) continue;
      Device device;
      device.name = set->name;
      device.port = to;
      device.on = set->daw_on;
      device.off = set->daw_off;
      device.screen = set->screen;
      device.lights = set->lights;
      for (const SMIE_KeyboardButton& button : set->buttons) device.buttons.push_back(button.number);
      device.found = Clock::now();
      const std::string owner = SMIE_DawPortOwner::find(set->name);
      if (!owner.empty()) text = "the knobs on " + set->name + " are used by " + owner + ", so smie leaves them alone";
      else {
        for (int i=0; i<SMIE_JACK_CONTROLS; i++) {
          bool is_used = false;
          for (const Device& other : MDevices) if (other.control == i) is_used = true;
          if (is_used) continue;
          if (MJack->connectControl(i,to)) device.control = i;
          break;
        }
        MJack->listenTo(from);                                                      // if only the port with the keys was chosen
      }
      MDevices.push_back(device);
    }
    return text;
  }

  //----------

  // often. a new connection isn't ready at once in pipewire, so it waits a little, and says it twice

  void tick() {
    MScreen->get(&MRevision,&MText);
    for (Device& device : MDevices) {
      if ((device.control >= 0) && (device.num_sent > 0) && (!device.screen.empty() || device.lights)) updateScreen(&device);
      if ((device.control < 0) || (device.num_sent >= 2)) continue;
      if (Clock::now() - device.found < std::chrono::milliseconds(device.num_sent ? 1500 : 300)) continue;
      MJack->sendControl(device.control,device.on);
      device.num_sent++;
      device.shown.forget();                                                        // it can have been lost, too
      device.waiting.clear();
    }
  }

  // smie stops, and the keyboard is as it was. unless a daw has been started since

  void stop() {
    bool has_sent = false;
    for (const Device& device : MDevices) {
      if ((device.control < 0) || (device.num_sent == 0) || !SMIE_DawPortOwner::find(device.name).empty()) continue;
      if (!device.screen.empty()) {
        const SMIE_KnobScreen::Message clear = SMIE_KnobScreen::clear(device.screen);
        MJack->sendControl(device.control,clear.data(),clear.size());
      }
      MJack->sendControl(device.control,device.off);
      has_sent = true;
    }
    if (!has_sent) return;
    for (int i=0; (i<20) && !MJack->hasSentControls(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    std::this_thread::sleep_for(std::chrono::milliseconds(60));                     // it goes on through other programs
  }

private:

  // the last ones wait for the ones before, so a knob that is turned fast only sends what is new when there is room

  void updateScreen(Device* ADevice) {
    if (ADevice->waiting.empty()) {
      if (!ADevice->screen.empty()) ADevice->waiting = ADevice->shown.update(ADevice->screen,MText);
      if (ADevice->lights) for (const auto& message : ADevice->shown.updateLights(ADevice->lights,ADevice->buttons,MText.lights)) ADevice->waiting.push_back(message);
    }
    size_t num_sent = 0;
    for (const SMIE_KnobScreen::Message& message : ADevice->waiting) {
      if (!MJack->sendControl(ADevice->control,message.data(),message.size())) break;
      num_sent++;
    }
    ADevice->waiting.erase(ADevice->waiting.begin(),ADevice->waiting.begin() + num_sent);
  }

  static std::string findPort(const SMIE_Keyboards& AKeyboards, const std::vector<SMIE_Strings>& APorts, const SMIE_KeyboardSet* ASet) {
    for (const SMIE_Strings& port : APorts) if ((AKeyboards.find(port) == ASet) && SMIE_Keyboards::isDawPort(port)) return port[0];
    return "";
  }

};

//----------------------------------------------------------------------
#endif
