#ifndef smie_notes_included
#define smie_notes_included
//----------------------------------------------------------------------

/*
  the c code that plays notes. it is the same for all graphs, and is only written when
  a graph has a "voices start" module. PATCH is replaced by the name of the plugin

  a voice is one playing note. it ends when the key is up, and no module in it has said
  voice_busy = 1. voices that have to end while they are heard, fade out in 5 ms

  the host can have a number for each note. then a key that is hit again, while the last note is
  still heard, isn't mixed up with it
*/

//----------------------------------------------------------------------
// .h
//----------------------------------------------------------------------

static const char* const SMIE_NOTES_HEADER = R"(/* notes. channel is 0 to 15, key is 0 to 127 (60 = middle c), velocity is 0 to 1.
   id is your own number for the note, or -1 if you don't need it. channel and key can be -1, for all of them, but not in note_on */

enum { PATCH_BEND, PATCH_PRESSURE, PATCH_TIMBRE };

void PATCH_note_on(PATCH* self, int id, int channel, int key, float velocity);
void PATCH_note_off(PATCH* self, int id, int channel, int key);
void PATCH_note_release(PATCH* self, int id, int channel, int key, float velocity);  /* the same, when you know how fast the key was let go. 0 to 1 */
void PATCH_note_change(PATCH* self, int id, int channel, int key, int what, float value);  /* only this note. bend: semitones, the others: 0 to 1 */
void PATCH_note_knob(PATCH* self, int id, int channel, int key, int index, float amount);  /* turns a knob for this note, if it is per_note. 1 = the whole way up, -1 = down */
int  PATCH_note_ended(PATCH* self, int* id, int* channel, int* key);  /* returns 1 for each note that isn't heard any more, and then 0 */
void PATCH_midi(PATCH* self, int status, int data1, int data2);  /* notes, pitch bend, pressure, pedal, timbre (cc 74), and all other controllers */

)";

//----------------------------------------------------------------------
// the structs
//----------------------------------------------------------------------

static const char* const SMIE_NOTES_VOICE = R"(typedef struct {
  int id;
  int channel;
  int key;
  int from;                 /* the channel that changes it: its own, or 16, which is nothing, when the finger is gone */
  int zone;                 /* and the channel for all fingers, with mpe. or 16 */
  float bend;
  float pressure;
  float timbre;
  float knobs[note_knobs];  /* how far each knob is turned, -1 to 1 */
} PATCH_note;

typedef struct {
  struct {
    int is_active;          /* 0 = this one is free */
    int is_ending;          /* fading out */
    int is_busy;            /* a module needs more time */
    int gate;               /* the key, or the pedal, is down */
    int pedal;              /* only the pedal is down */
    unsigned int number;    /* the oldest note has the lowest */
    float level;            /* for the fade */
    float pitch;            /* like key, but on its way there when it glides */
    float velocity;
    float release;          /* how fast the key was let go. 0 while it is down */
    PATCH_note note;
  } note_data;
)";

static const char* const SMIE_NOTES_STRUCT = R"(  struct {
    int pedal;
    float bend;
    float pressure;
    float timbre;
  } note_channels[17];      /* the last one is always 0 */
  struct {                  /* mpe: keyboards where each finger has its own channel */
    int low;                /* how many channels above the first one */
    int high;               /* and below the last one */
    int chosen[16];         /* what the next controller 6 is for, and 1 more. 0 = nothing */
    float range[16];        /* how far the bend goes, in semitones. 0 = 2 */
  } note_zones;
  struct {
    unsigned int counter;
    int has_pitch;
    float pitch;            /* where the last note was. the next one can glide from there */
    int num_held;           /* the keys that are down, the last one last */
    PATCH_note held[16];
  } note_state;
  struct {
    int count;
    struct { int id; int channel; int key; } list[voice_list_size + 16];
  } note_ends;
  PATCH_voice voice_list[voice_list_size];
)";

//----------------------------------------------------------------------
// the functions
//----------------------------------------------------------------------

static const char* const SMIE_NOTES_SOURCE = R"(/* notes */

/* is it the one that is meant? */

static int PATCH_is_note(const PATCH_note* note, int id, int channel, int key) {
  if ((id >= 0) && (note->id >= 0)) return note->id == id;
  return ((channel < 0) || (note->channel == channel)) && ((key < 0) || (note->key == key));
}

/* mpe. each finger has its own channel, and one channel, the first or the last, is for all of them */

static int PATCH_get_zone(const PATCH* self, int channel) {
  if ((channel > 0) && (channel <= self->note_zones.low)) return 0;
  if ((channel < 15) && (channel >= 15 - self->note_zones.high)) return 15;
  return 16;
}

static void PATCH_set_range(PATCH* self, int channel, float range) {
  const float before = (self->note_zones.range[channel] > 0.0f) ? self->note_zones.range[channel] : 2.0f;
  if (range <= 0.0f) range = 0.0001f;
  self->note_channels[channel].bend *= range / before;
  self->note_zones.range[channel] = range;
}

/* controllers 101 and 100 choose something, and 6 is the value: 0 is the range of the bend, and 6 is how many channels there are for fingers */

static void PATCH_choose(PATCH* self, int channel, int controller, int value) {
  const int zone = PATCH_get_zone(self,channel);
  int i, chosen = (self->note_zones.chosen[channel] > 0) ? self->note_zones.chosen[channel] - 1 : 16383;
  if (controller == 101) chosen = (chosen & 127) | (value << 7);
  if (controller == 100) chosen = (chosen & ~127) | value;
  if ((controller == 98) || (controller == 99)) chosen = 16383;       /* something else, that we don't know */
  self->note_zones.chosen[channel] = chosen + 1;
  if (controller != 6) return;
  if (chosen == 0) {
    for (i=0; i<16; i++) if ((i == channel) || ((zone != 16) && (PATCH_get_zone(self,i) == zone))) PATCH_set_range(self,i,(float)value);
  }
  if ((chosen == 6) && ((channel == 0) || (channel == 15))) {
    if (value > 15) value = 15;
    if (channel == 0) { self->note_zones.low = value; if (self->note_zones.high > 14 - value) self->note_zones.high = (value > 14) ? 0 : 14 - value; }
    else { self->note_zones.high = value; if (self->note_zones.low > 14 - value) self->note_zones.low = (value > 14) ? 0 : 14 - value; }
    for (i=0; i<16; i++) PATCH_set_range(self,i,(PATCH_get_zone(self,i) == 16) ? 2.0f : 48.0f);
  }
}

/* tells the host, if nothing is left of the note. with one note at a time, it can come back as long as the key is down */

static void PATCH_end_note(PATCH* self, PATCH_note note) {
  int i;
  for (i=0; i<voice_list_size; i++) {
    PATCH_voice* v = &self->voice_list[i];
    if (v->note_data.is_active && PATCH_is_note(&v->note_data.note,note.id,note.channel,note.key)) return;
  }
  if (voice_mode != 0) for (i=0; i<self->note_state.num_held; i++) {
    if (PATCH_is_note(&self->note_state.held[i],note.id,note.channel,note.key)) return;
  }
  if (self->note_ends.count == voice_list_size + 16) return;    /* nobody is asking */
  i = self->note_ends.count++;
  self->note_ends.list[i].id = note.id;
  self->note_ends.list[i].channel = note.channel;
  self->note_ends.list[i].key = note.key;
}

int PATCH_note_ended(PATCH* self, int* id, int* channel, int* key) {
  int i;
  if (self->note_ends.count == 0) return 0;
  *id = self->note_ends.list[0].id;
  *channel = self->note_ends.list[0].channel;
  *key = self->note_ends.list[0].key;
  self->note_ends.count--;
  for (i=0; i<self->note_ends.count; i++) self->note_ends.list[i] = self->note_ends.list[i + 1];
  return 1;
}

/* the keys that are down */

static void PATCH_forget_key(PATCH* self, int id, int channel, int key) {
  int i = 0;
  while (i < self->note_state.num_held) {
    PATCH_note note = self->note_state.held[i];
    if (!PATCH_is_note(&note,id,channel,key)) { i++; continue; }
    self->note_state.num_held--;
    memmove(&self->note_state.held[i],&self->note_state.held[i + 1],(self->note_state.num_held - i) * sizeof(PATCH_note));
    if (voice_mode != 0) PATCH_end_note(self,note);
  }
}

static void PATCH_remember_key(PATCH* self, const PATCH_note* note) {
  PATCH_forget_key(self,-1,note->channel,note->key);
  if (self->note_state.num_held == 16) {
    PATCH_note oldest = self->note_state.held[0];
    self->note_state.num_held = 15;
    memmove(&self->note_state.held[0],&self->note_state.held[1],15 * sizeof(PATCH_note));
    if (voice_mode != 0) PATCH_end_note(self,oldest);
  }
  self->note_state.held[self->note_state.num_held++] = *note;
}

/* the same voice goes on, with another note */

static void PATCH_move_voice(PATCH* self, PATCH_voice* voice, PATCH_note note) {
  PATCH_note before = voice->note_data.note;
  voice->note_data.note = note;
  voice->note_data.pedal = 0;
  PATCH_end_note(self,before);
}

void PATCH_note_on(PATCH* self, int id, int channel, int key, float velocity) {
  PATCH_voice* voice = 0;
  PATCH_voice* oldest = 0;
  PATCH_note note, before;
  int count = 0;
  int i;
  memset(&note,0,sizeof(note));
  note.id = id;
  note.channel = channel & 15;
  note.key = key;
  note.from = note.channel;
  note.zone = PATCH_get_zone(self,note.channel);
  PATCH_remember_key(self,&note);
  PATCH_last_on(self,id,channel & 15,key,velocity);  /*last*/
  for (i=0; i<voice_list_size; i++) {
    PATCH_voice* v = &self->voice_list[i];
    if (!v->note_data.is_active) { voice = v; continue; }
    if (v->note_data.is_ending) continue;
    if ((voice_mode == 2) && v->note_data.gate) { PATCH_move_voice(self,v,note); return; }
    if ((v->note_data.note.channel == note.channel) && (v->note_data.note.key == key)) v->note_data.gate = 0;
    count++;
    /* the first to go is one where the key is up, and then the oldest */
    if (!oldest || (v->note_data.gate < oldest->note_data.gate) ||
      ((v->note_data.gate == oldest->note_data.gate) && ((int)(v->note_data.number - oldest->note_data.number) < 0))) oldest = v;
  }
  if (count >= voice_count) oldest->note_data.is_ending = 1;
  if (!voice) {
    /* all are in use. take the one that has faded the most */
    for (i=0; i<voice_list_size; i++) {
      PATCH_voice* v = &self->voice_list[i];
      if (v->note_data.is_ending && (!voice || (v->note_data.level < voice->note_data.level))) voice = v;
    }
    before = voice->note_data.note;
    voice->note_data.is_active = 0;
    PATCH_end_note(self,before);
  }
  PATCH_clear_voice(self,voice);
  voice->note_data.is_active = 1;
  voice->note_data.note = note;
  voice->note_data.gate = 1;
  voice->note_data.number = self->note_state.counter++;
  voice->note_data.pitch = (self->note_state.has_pitch && (voice_mode != 2)) ? self->note_state.pitch : (float)key;
  voice->note_data.level = 1.0f;
  voice->note_data.velocity = velocity;
}

void PATCH_note_release(PATCH* self, int id, int channel, int key, float velocity) {
  int i;
  PATCH_forget_key(self,id,channel,key);
  PATCH_last_off(self,id,channel,key);  /*last*/
  for (i=0; i<voice_list_size; i++) {
    PATCH_voice* v = &self->voice_list[i];
    if (!v->note_data.is_active || !v->note_data.gate || v->note_data.is_ending) continue;
    if (!PATCH_is_note(&v->note_data.note,id,channel,key)) continue;
    if ((voice_mode != 0) && (self->note_state.num_held > 0)) {
      /* back to the key that is still down */
      PATCH_move_voice(self,v,self->note_state.held[self->note_state.num_held - 1]);
      return;
    }
    v->note_data.release = velocity;
    if (v->note_data.note.zone != 16) {              /* the channel is free for another finger now, and this note stays as it is */
      const PATCH_note* n = &v->note_data.note;
      const float bend = self->note_channels[n->from].bend, pressure = self->note_channels[n->from].pressure, timbre = self->note_channels[n->from].timbre;
      v->note_data.note.bend += bend;
      v->note_data.note.pressure += pressure;
      v->note_data.note.timbre += timbre;
      v->note_data.note.from = 16;
    }
    if (self->note_channels[v->note_data.note.channel].pedal || self->note_channels[v->note_data.note.zone].pedal) v->note_data.pedal = 1;
    else v->note_data.gate = 0;
  }
}

void PATCH_note_off(PATCH* self, int id, int channel, int key) {
  PATCH_note_release(self,id,channel,key,0.5f);
}

/* the keys that are down remember it too, because their note can come back */

static void PATCH_change_note(PATCH_note* note, int what, float value) {
  if (what == PATCH_BEND)     note->bend = value;
  if (what == PATCH_PRESSURE) note->pressure = value;
  if (what == PATCH_TIMBRE)   note->timbre = value;
}

void PATCH_note_change(PATCH* self, int id, int channel, int key, int what, float value) {
  int i;
  for (i=0; i<voice_list_size; i++) {
    PATCH_voice* v = &self->voice_list[i];
    if (!v->note_data.is_active || v->note_data.is_ending) continue;
    if (PATCH_is_note(&v->note_data.note,id,channel,key)) PATCH_change_note(&v->note_data.note,what,value);
  }
  for (i=0; i<self->note_state.num_held; i++) {
    if (PATCH_is_note(&self->note_state.held[i],id,channel,key)) PATCH_change_note(&self->note_state.held[i],what,value);
  }
}

void PATCH_note_knob(PATCH* self, int id, int channel, int key, int index, float amount) {
  int i;
  if ((index < 0) || (index >= note_knobs)) return;
  for (i=0; i<voice_list_size; i++) {
    PATCH_voice* v = &self->voice_list[i];
    if (v->note_data.is_active && PATCH_is_note(&v->note_data.note,id,channel,key)) v->note_data.note.knobs[index] = amount;
  }
  for (i=0; i<self->note_state.num_held; i++) {
    if (PATCH_is_note(&self->note_state.held[i],id,channel,key)) self->note_state.held[i].knobs[index] = amount;
  }
}

static void PATCH_pedal(PATCH* self, int channel, int down) {
  int i;
  if (PATCH_get_zone(self,channel) != 16) return;       /* the pedal is for all fingers */
  self->note_channels[channel].pedal = down;
  if (down) return;
  for (i=0; i<voice_list_size; i++) {
    PATCH_voice* v = &self->voice_list[i];
    if (((v->note_data.note.channel == channel) || (v->note_data.note.zone == channel)) && v->note_data.pedal) v->note_data.gate = v->note_data.pedal = 0;
  }
}

void PATCH_midi(PATCH* self, int status, int data1, int data2) {
  int channel = status & 15;
  float value = (float)data2 / 127.0f;
  int i;
  PATCH_pass(self,status,data1,data2);  /*pass*/
  switch (status & 0xf0) {
    case 0x80: PATCH_note_release(self,-1,channel,data1,value); break;
    case 0x90:
      if (data2 > 0) PATCH_note_on(self,-1,channel,data1,value);
      else PATCH_note_off(self,-1,channel,data1);
      break;
    case 0xa0: PATCH_note_change(self,-1,channel,data1,PATCH_PRESSURE,value); break;
    case 0xd0: self->note_channels[channel].pressure = (float)data1 / 127.0f; break;
    case 0xe0: self->note_channels[channel].bend = (float)(data2 * 128 + data1 - 8192) / 8192.0f * ((self->note_zones.range[channel] > 0.0f) ? self->note_zones.range[channel] : 2.0f);
      if ((self->last_note_state.num_held == 0) || (PATCH_get_zone(self,channel) == 16) || (self->last_note_state.held[self->last_note_state.num_held - 1].channel == channel)) self->last_note_state.bend = self->note_channels[channel].bend;  /*last*/
      break;
    case 0xb0:
      if (data1 == 120) PATCH_last_off(self,-1,channel,-1);  /*last*/
      self->note_controls[data1 & 127] = value;
      if ((data1 == 6) || ((data1 >= 98) && (data1 <= 101))) PATCH_choose(self,channel,data1,data2);
      if (data1 == 64) PATCH_pedal(self,channel,data2 >= 64);
      if (data1 == 74) self->note_channels[channel].timbre = value;
      if (data1 == 123) PATCH_note_off(self,-1,channel,-1);
      if (data1 == 120) PATCH_forget_key(self,-1,channel,-1);
      if (data1 == 120) for (i=0; i<voice_list_size; i++) {
        if (self->voice_list[i].note_data.note.channel == channel) self->voice_list[i].note_data.is_ending = 1;
      }
      break;
  }
}

)";

//----------

// some knobs can only be at a few places

static const char* const SMIE_KNOB_SNAP = R"(static float PATCH_snap(float value, const PATCH_knob* knob) {
  float step;
  if (knob->steps == 0) return value;
  step = (knob->max_value - knob->min_value) / (float)knob->steps;
  return knob->min_value + floorf((value - knob->min_value) / step + 0.5f) * step;
}

)";

//----------

// a knob, turned for one note

static const char* const SMIE_NOTES_TURN = R"(static float PATCH_turn(float value, const PATCH_knob* knob, float amount) {
  if (amount == 0.0f) return value;
  if (knob->is_log) value *= powf(knob->max_value / knob->min_value,amount);
  else value += amount * (knob->max_value - knob->min_value);
  if (value < knob->min_value) return knob->min_value;
  if (value > knob->max_value) return knob->max_value;
  return PATCH_snap(value,knob);
}

)";

//----------

// at the end of process

static const char* const SMIE_NOTES_END = R"(
  for (i=0; i<num_playing; i++) {
    if (playing[i]->note_data.number == self->note_state.counter - 1) {
      self->note_state.pitch = playing[i]->note_data.pitch;
      self->note_state.has_pitch = 1;
    }
    if (!playing[i]->note_data.gate && !playing[i]->note_data.is_busy) playing[i]->note_data.is_ending = 1;
    if (playing[i]->note_data.level <= 0.0f) {
      playing[i]->note_data.is_active = 0;
      for (frame=0; frame<(int)(sizeof(playing[i]->sent_notes) / sizeof(int)); frame++) PATCH_end_sent(self,&playing[i]->sent_notes[frame],frames);  /*send*/
      PATCH_end_note(self,playing[i]->note_data.note);
    }
  }
)";

//----------------------------------------------------------------------
#endif
