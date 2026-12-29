/*
  pretends to be a midi keyboard in jack. what is sent to it is printed, like: 9f 0c 7f.
  with "daw" after the name it has two ports in and two out, as the ones with a port for daws, and the lines go to that one.
  smie_keyboard <name> [name of the port]. each line in is one message, like: b0 15 40. or: wait 100
*/

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <unistd.h>

struct Client;
struct Port;
struct Event { uint32_t time; size_t size; uint8_t* data; };

static void* library;
static Port* port;
static Port* other;                         // the ordinary one, when port is for daws
static Port* in;
static void* (*get_buffer)(Port*, uint32_t);
static void (*clear)(void*);
static uint32_t (*get_count)(void*);
static int (*get_event)(Event*, void*, uint32_t);
static int (*write_event)(void*, uint32_t, const uint8_t*, size_t);

static uint8_t waiting[4096][3];            // a ring
static std::atomic<uint32_t> written { 0 }, sent { 0 };

template <class T> static void load(T* AFunction, const char* AName) {
  *AFunction = (T)dlsym(library,AName);
  if (!*AFunction) { fprintf(stderr,"there is no %s\n",AName); exit(1); }
}

static int process(uint32_t AFrames, void*) {
  void* buffer = get_buffer(port,AFrames);
  clear(buffer);
  for (uint32_t i=0; (sent < written) && (i < AFrames); i+=16) write_event(buffer,i,waiting[sent++ % 4096],3);
  if (other) clear(get_buffer(other,AFrames));
  void* heard = get_buffer(in,AFrames);
  for (uint32_t i=0; i<get_count(heard); i++) {
    Event event;
    if ((get_event(&event,heard,i) != 0) || (event.size == 0)) continue;
    if (event.size == 3) printf("%02x %02x %02x\n",event.data[0],event.data[1],event.data[2]);
    else if (event.data[0] == 0xf0) {                                     // f0 ... 06 15 01 'Detune' f7
      bool is_text = false;
      for (size_t j=0; j<event.size; j++) {
        bool has_text = (j >= 9) && (event.data[6] == 6) && (j + 1 < event.size);
        if (has_text != is_text) printf("'");
        is_text = has_text;
        if (has_text) printf("%c",event.data[j]);
        else printf("%s%02x%s",(j + 1 == event.size) ? " " : "",event.data[j],(j + 1 == event.size) ? "" : " ");
      }
      printf("\n");
    }
  }
  fflush(stdout);
  return 0;
}

int main(int argc, char** argv) {
  library = dlopen("libjack.so.0",RTLD_NOW);
  if (!library || (argc < 2)) return 1;
  Client* (*open_client)(const char*, int, int*, ...);
  Port* (*add_port)(Client*, const char*, const char*, unsigned long, unsigned long);
  int (*set_process)(Client*, int (*)(uint32_t, void*), void*);
  int (*activate)(Client*);
  int (*close_client)(Client*);
  load(&open_client,"jack_client_open");
  load(&add_port,"jack_port_register");
  load(&set_process,"jack_set_process_callback");
  load(&activate,"jack_activate");
  load(&close_client,"jack_client_close");
  load(&get_buffer,"jack_port_get_buffer");
  load(&clear,"jack_midi_clear_buffer");
  load(&write_event,"jack_midi_event_write");
  load(&get_event,"jack_midi_event_get");
  load(&get_count,"jack_midi_get_event_count");
  int status = 0;
  Client* client = open_client(argv[1],1,&status);
  if (!client) return 1;
  const char* type = "8 bit raw midi";
  if ((argc > 2) && (strcmp(argv[2],"daw") == 0)) {
    other = add_port(client,"(capture_0) MIDI Out",type,2 | 4,0);
    add_port(client,"(playback_0) MIDI In",type,1 | 4,0);
    port = add_port(client,"(capture_1) DAW Out",type,2 | 4,0);
    in = add_port(client,"(playback_1) DAW In",type,1 | 4,0);
  }
  else {
    port = add_port(client,(argc > 2) ? argv[2] : "MIDI 1",type,2 | 4,0);        // an output, and physical
    in = add_port(client,"to it",type,1 | 4,0);
  }
  set_process(client,process,nullptr);
  activate(client);
  char line[100];
  while (fgets(line,sizeof(line),stdin)) {
    unsigned int a, b, c;
    int time;
    if (sscanf(line,"wait %i",&time) == 1) usleep(time * 1000);
    else if (sscanf(line,"%x %x %x",&a,&b,&c) == 3) {
      uint8_t* data = waiting[written % 4096];
      data[0] = a; data[1] = b; data[2] = c;
      written++;
    }
  }
  usleep(200000);
  close_client(client);
  return 0;
}
