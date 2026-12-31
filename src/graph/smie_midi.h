#ifndef smie_midi_included
#define smie_midi_included
//----------------------------------------------------------------------

/*
  the c code for midi without voices: the last key, for effects, and what a graph sends out.
  only written when the graph uses it. PATCH is replaced by the name of the plugin, as in smie_notes.h

  each module that sends notes has one place for each voice, that remembers which note it has started. so
  when the voice ends, or everything is reset, the note is always ended too. when several of them
  play the same key, it is ended with the last one
*/

#define SMIE_SEND_MOST  256     // how many notes and controllers that can go out from one process(). notes can always end

//----------------------------------------------------------------------
// in
//----------------------------------------------------------------------

// a graph that uses midi, but has no voices

static const char* const SMIE_MIDI_HEADER = R"(/* channel is 0 to 15, key is 0 to 127 (60 = middle c), velocity is 0 to 1.
   id is your own number for the note, or -1 if you don't need it. channel and key can be -1, for all of them, but not in note_on */

void PATCH_note_on(PATCH* self, int id, int channel, int key, float velocity);
void PATCH_note_off(PATCH* self, int id, int channel, int key);
void PATCH_note_release(PATCH* self, int id, int channel, int key, float velocity);  /* the same */
void PATCH_midi(PATCH* self, int status, int data1, int data2);  /* notes, pitch bend and controllers */

)";

static const char* const SMIE_MIDI_SOURCE = R"(/* the keyboard */

void PATCH_note_on(PATCH* self, int id, int channel, int key, float velocity) {
  (void)self; (void)id; (void)channel; (void)key; (void)velocity;
  PATCH_last_on(self,id,channel & 15,key,velocity);  /*last*/
}

void PATCH_note_release(PATCH* self, int id, int channel, int key, float velocity) {
  (void)self; (void)id; (void)channel; (void)key; (void)velocity;
  PATCH_last_off(self,id,channel,key);  /*last*/
}

void PATCH_note_off(PATCH* self, int id, int channel, int key) {
  PATCH_note_release(self,id,channel,key,0.5f);
}

void PATCH_midi(PATCH* self, int status, int data1, int data2) {
  int channel = status & 15;
  float value = (float)data2 / 127.0f;
  PATCH_pass(self,status,data1,data2);  /*pass*/
  switch (status & 0xf0) {
    case 0x80: PATCH_note_release(self,-1,channel,data1,value); break;
    case 0x90:
      if (data2 > 0) PATCH_note_on(self,-1,channel,data1,value);
      else PATCH_note_off(self,-1,channel,data1);
      break;
    case 0xe0: self->last_note_state.bend = (float)(data2 * 128 + data1 - 8192) / 4096.0f; break;  /*last*/
    case 0xb0:
      self->note_controls[data1 & 127] = value;
      if ((data1 == 120) || (data1 == 123)) PATCH_note_off(self,-1,channel,-1);
      break;
  }
}

)";

//----------

static const char* const SMIE_LAST_STRUCT = R"(  struct {                  /* the key that was hit last */
    int number;             /* how many there have been */
    float key;
    float velocity;
    float bend;             /* semitones */
    int num_held;           /* the keys that are down, the last one last */
    struct { int id; int channel; } held[16];
    int held_keys[16];
    float held_velocities[16];
  } last_note_state;
)";

static const char* const SMIE_LAST_SOURCE = R"(/* the key that was hit last */

static void PATCH_last_move(PATCH* self, int from, int to) {
  self->last_note_state.held[to] = self->last_note_state.held[from];
  self->last_note_state.held_keys[to] = self->last_note_state.held_keys[from];
  self->last_note_state.held_velocities[to] = self->last_note_state.held_velocities[from];
}

static void PATCH_last_off(PATCH* self, int id, int channel, int key) {
  int from, to = 0;
  for (from=0; from<self->last_note_state.num_held; from++) {
    int is_same = ((channel < 0) || (self->last_note_state.held[from].channel == channel)) && ((key < 0) || (self->last_note_state.held_keys[from] == key));
    if ((id >= 0) && (self->last_note_state.held[from].id >= 0)) is_same = (self->last_note_state.held[from].id == id);
    if (!is_same) PATCH_last_move(self,from,to++);
  }
  self->last_note_state.num_held = to;
  if (to > 0) self->last_note_state.key = (float)self->last_note_state.held_keys[to - 1];
}

static void PATCH_last_on(PATCH* self, int id, int channel, int key, float velocity) {
  int i;
  PATCH_last_off(self,-1,channel,key);
  if (self->last_note_state.num_held == 16) {
    for (i=1; i<16; i++) PATCH_last_move(self,i,i - 1);
    self->last_note_state.num_held = 15;
  }
  i = self->last_note_state.num_held++;
  self->last_note_state.held[i].id = id;
  self->last_note_state.held[i].channel = channel;
  self->last_note_state.held_keys[i] = key;
  self->last_note_state.held_velocities[i] = velocity;
  self->last_note_state.key = (float)key;
  self->last_note_state.velocity = velocity;
  self->last_note_state.number++;
}

)";

//----------------------------------------------------------------------
// out
//----------------------------------------------------------------------

static const char* const SMIE_SEND_HEADER = R"(/* the notes and controllers that go out. call it after process, until it returns 0. status, data1 and data2 are
   the three bytes of a midi message. time is in samples, from the start of process. it can be the same as frames, for notes that end there.
   a status from 256 is a change in one note that is on, which midi has no message for: 256 + channel is bend in semitones, 512 + channel is
   pressure, and 768 + channel is timbre. data1 is the key, and data2 is the value times 10000 */

int PATCH_get_sent(PATCH* self, int* time, int* status, int* data1, int* data2);

)";

static const char* const SMIE_SEND_STRUCT = R"(  struct {                  /* what goes out */
    int start;              /* where the block begins */
    int count;
    int read;
    struct { int time; int status; int data1; int data2; } list[note_send_size];
    short keys[16][128];    /* how many have started this note */
  } note_sends;
)";

static const char* const SMIE_SEND_SOURCE = R"(/* what goes out */

static void PATCH_send(PATCH* self, int time, int status, int data1, int data2, int most) {
  int i = self->note_sends.count;
  if (i >= most) return;                    /* nobody is asking */
  self->note_sends.list[i].time = self->note_sends.start + time;
  self->note_sends.list[i].status = status;
  self->note_sends.list[i].data1 = data1;
  self->note_sends.list[i].data2 = data2;
  self->note_sends.count++;
}

/* note: 0 = none, else 1 + channel * 128 + key */

static void PATCH_end_sent(PATCH* self, int* note, int time) {
  int channel = (*note - 1) >> 7;
  int key = (*note - 1) & 127;
  if (*note == 0) return;
  *note = 0;
  if (--self->note_sends.keys[channel][key] == 0) PATCH_send(self,time,0x80 + channel,key,64,note_send_size);
}

static void PATCH_send_note(PATCH* self, int* note, int time, int channel, int key, float velocity) {
  int data = (int)(velocity * 127.0f + 0.5f);
  PATCH_end_sent(self,note,time);
  if (!(velocity > 0.0f) || (key < 0) || (key > 127) || (self->note_sends.count >= note_send_most)) return;
  channel &= 15;
  if (self->note_sends.keys[channel][key]++ > 0) PATCH_send(self,time,0x80 + channel,key,64,note_send_size);
  PATCH_send(self,time,0x90 + channel,key,(data < 1) ? 1 : (data > 127) ? 127 : data,note_send_size);
  *note = 1 + channel * 128 + key;
}

int PATCH_get_sent(PATCH* self, int* time, int* status, int* data1, int* data2) {
  int i = self->note_sends.read;
  if (i >= self->note_sends.count) {
    self->note_sends.read = self->note_sends.count = 0;
    return 0;
  }
  *time = self->note_sends.list[i].time;
  *status = self->note_sends.list[i].status;
  *data1 = self->note_sends.list[i].data1;
  *data2 = self->note_sends.list[i].data2;
  self->note_sends.read++;
  return 1;
}

/* what: 1 = bend, 2 = pressure, 3 = timbre. nothing happens if the note isn't on */

static void PATCH_send_change(PATCH* self, const int* note, int time, int what, float value) {
  if (*note == 0) return;
  PATCH_send(self,time,what * 256 + ((*note - 1) >> 7),(*note - 1) & 127,(int)floorf(value * 10000.0f + 0.5f),note_send_most);
}

/* for the modules. note_send: velocity 0 ends the last one. midi_send: the three bytes of a midi message, but not for notes.
   the others change the note that note_send has started. after note_send_part(0) to (15) all of them are about that note, so a module can
   have 16 of them */

#define note_send(channel,key,velocity) PATCH_send_note(self,send_note,send_time,channel,key,velocity)
#define note_send_part(which) (send_note = send_first + ((which) & 15))
#define note_send_bend(semitones) PATCH_send_change(self,send_note,send_time,1,semitones)
#define note_send_pressure(value) PATCH_send_change(self,send_note,send_time,2,value)
#define note_send_timbre(value) PATCH_send_change(self,send_note,send_time,3,value)
#define midi_send(status,data1,data2) PATCH_send(self,send_time,(status) & 255,(data1) & 127,(data2) & 127,note_send_most)

)";

//----------------------------------------------------------------------
#endif
