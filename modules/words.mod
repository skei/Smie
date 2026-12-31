# says words. there are eight of them, and you can write your own: click on the sounds in the lower part of the picture, and they are put together
# in the upper part. each time the gate opens, the next word is said. a double-click on one of the sounds in the word takes it away, and the
# numbers choose which word you see. freq is the pitch, so it can sing too. after Tor-Helge Skei's syn_reatalker (2009), that once said "hello reaper"

module words
group sources
uses speech gfx
main freq word chain speed size
values word1 16 = 0 min 0 max 63
values word2 16 = 0 min 0 max 63
values word3 16 = 0 min 0 max 63
values word4 16 = 0 min 0 max 63
values word5 16 = 0 min 0 max 63
values word6 16 = 0 min 0 max 63
values word7 16 = 0 min 0 max 63
values word8 16 = 0 min 0 max 63
values mine 8 = 0 min 0 max 1                               # 0: the word that was there from the beginning
values shown 1 = 0 min 0 max 7
values listen 2 = 0 min 0 max 63                            # a sound that was clicked, and a number that changes each time
in param freq = 110 min 20 max 2000 unit Hz scale log
in signal gate
in param word = 1 min 1 max 8 face number show whole        # the first one
in param chain = 8 min 1 max 8 face number show whole       # how many there are, before it begins again
in param speed = 1 min 0.25 max 4 scale log
in param size = 1 min 0.5 max 2 scale log                   # the head: 1.2 is a woman, 1.35 a child, and 0.7 a giant
in param melody = 0.3 min 0 max 1                           # begins high and ends low, as when we talk. 0 is a robot
in param breath = 0.05 min 0 max 1                          # 1 is a whisper
in param hold = 0 min 0 max 1 show off/on                   # stays on the last vowel until the gate closes, for singing
out signal out
out signal talks                                            # open while a word is said
size 330 190
icon m 3 5 21 5 21 16 11 16 7 20 7 16 3 16 3 5
include:
    enum { words_across = 10, words_rows = 4 };
    static int words_get(const float* list, int is_mine, int which, int* to) {
      static const char* const usual[8] = { "h a l ah uu", "r ee p er", "s m ee a", "s i ng", "w i th", "m ee ee", "w u n m o r", "t ah i m" };
      float own[16];
      int count = 0;
      if (!is_mine) {
        const int all = speech_write(own,16,usual[which]);
        for (; count<all; count++) to[count] = (int)own[count];
        return count;
      }
      /* 0 is the end, so a pause is the number after the last sound */
      while ((count < 16) && (list[count] > 0.5f)) { to[count] = (int)(list[count] + 0.5f); if (to[count] >= speech_count) to[count] = 0; count++; }
      return count;
    }
state:
    speech_voice voice;
    int list[16];
    int count, at, left, open, turn, now, started, holds;
    float length, place, clicked, part;
block:
    if (!s.started) { s.at = 16; s.now = -1; s.clicked = listen[1]; s.started = 1; }
sample:
    const float* const words[8] = { word1, word2, word3, word4, word5, word6, word7, word8 };
    const int is_open = (gate > 0.5f);
    if (is_open && !s.open) {
      const int which = ((int)(word - 0.5f) + s.turn % (int)(chain + 0.5f)) & 7;
      s.turn = (s.turn + 1) % (int)(chain + 0.5f);
      s.count = words_get(words[which],mine[which] > 0.5f,which,s.list);
      s.now = which;
      s.at = -1;
      s.left = 0;
      s.place = s.length = 0.0f;
      for (int i=0; i<s.count; i++) s.length += speech_time(s.list[i]);
    }
    s.open = is_open;
    if (listen[1] != s.clicked) {                            // somebody clicked on one in the picture
      s.clicked = listen[1];
      s.list[0] = (int)listen[0];
      s.count = 1;
      if ((s.list[0] > 0) && (speech_sounds[s.list[0]].kind == speech_stop)) { s.list[1] = speech_find("a"); s.count = 2; }
      s.at = -1;
      s.left = 0;
      s.place = 0.0f;
      s.length = 0.3f;
    }
    s.holds = (hold > 0.5f) && is_open && (s.at >= 0) && (s.at < s.count) && (speech_sounds[s.list[s.at]].kind == speech_vowel);
    if (s.holds) for (int i=s.at+1; i<s.count; i++) if (speech_sounds[s.list[i]].kind == speech_vowel) s.holds = 0;
    if ((s.at < s.count) && (--s.left <= 0) && !s.holds) {
      s.at++;
      const int which = (s.at < s.count) ? s.list[s.at] : 0;
      speech_say(&s.voice,which,(s.at + 1 < s.count) ? s.list[s.at + 1] : 0);
      float ms = speech_sounds[which].ms;
      if ((s.at == s.count - 1) && (speech_sounds[which].kind != speech_stop)) ms *= 1.4f;      // the last one is longer
      s.left = (int)(ms * 0.001f * sr / speed);
    }
    if (s.at < s.count) s.place += speed / sr;
    const float along = (s.length > 0.0f) ? fminf(s.place / s.length,1.0f) : 0.0f;
    out = speech_next(&s.voice,freq * exp2f(melody * (0.35f - 0.75f * along)),size,breath,sr);
    talks = (s.at < s.count) ? 1.0f : 0.0f;
gfx:
    const float* const words[8] = { word1, word2, word3, word4, word5, word6, word7, word8 };
    const int now = (int)(shown[0] + 0.5f) & 7;
    int list[16];
    const int count = words_get(words[now],mine[now] > 0.5f,now,list);
    const float row = gfx_h / 7.0f, text = fminf(row * 0.55f,gfx_w / 26.0f);
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    for (int i=0; i<8; i++) {                                // which word
      const float x = ((float)i + 0.5f) * gfx_w / 8.0f;
      char number[12];
      snprintf(number,sizeof(number),"%d",i + 1);
      if (i == now) { gfx_theme(gfx_dim,0.25f); gfx_box(x - gfx_w * 0.055f,row * 0.1f,gfx_w * 0.11f,row * 0.8f,3); }
      const int is_said = (i == s.now) && (s.at < s.count);
      gfx_theme(is_said ? gfx_second : (i == now) ? gfx_accent : gfx_dim,1.0f);
      gfx_text(x,row * 0.5f + text * 0.35f,text,0,number);
    }
    const float wide = gfx_w / (float)((count > 8) ? count : 8);
    if (count == 0) { gfx_theme(gfx_dim,0.8f); gfx_text(gfx_w * 0.5f,row * 1.73f + text * 0.35f,text,0,"click on the sounds below"); }
    for (int i=0; i<count; i++) {
      const int is_said = (now == s.now) && (i == s.at) && (s.at < s.count);
      const float x = gfx_w * 0.5f + ((float)i - 0.5f * (float)count) * wide;
      gfx_theme(is_said ? gfx_second : gfx_accent,is_said ? 0.9f : 0.25f);
      gfx_box(x + 1.0f,row * 1.05f,wide - 2.0f,row * 1.35f,4);
      gfx_theme(gfx_bright,1.0f);
      gfx_text(x + wide * 0.5f,row * 1.73f + text * 0.45f,fminf(text * 1.3f,wide * 0.5f),0,list[i] ? speech_sounds[list[i]].name : "-");
    }
    const int over = (mouse_over && (mouse_y >= row * 3.0f)) ? (int)((mouse_y - row * 3.0f) / row) * words_across + (int)(mouse_x * (float)words_across / gfx_w) : -1;
    if ((over >= 0) && (over < speech_count)) {              // a word where it is
      char as[40];
      snprintf(as,sizeof(as),"as in %s",speech_sounds[(over < speech_count - 1) ? over + 1 : 0].as);
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,row * 2.83f,text * 0.8f,0,(over < speech_count - 1) ? as : "a pause");
    }
    for (int i=0; i<words_across*words_rows; i++) {
      if (i > speech_count) break;
      const float x = (float)(i % words_across) * gfx_w / (float)words_across, y = row * (3.0f + (float)(i / words_across)), w = gfx_w / (float)words_across;
      const int which = (i < speech_count - 1) ? i + 1 : 0;       // the last ones are a pause, and take the last one away
      gfx_theme(gfx_dim,(i == over) ? 0.35f : 0.15f);
      gfx_box(x + 1.0f,y + 1.0f,w - 2.0f,row - 2.0f,3);
      gfx_theme((which && (speech_sounds[which].kind == speech_vowel)) ? gfx_accent : gfx_bright,0.9f);
      gfx_text(x + w * 0.5f,y + row * 0.5f + text * 0.35f,text,0,(i == speech_count) ? "<" : which ? speech_sounds[which].name : "-");
    }
mouse:
    float* const words[8] = { word1, word2, word3, word4, word5, word6, word7, word8 };
    const int now = (int)(shown[0] + 0.5f) & 7;
    const float row = gfx_h / 7.0f;
    int list[16], count = words_get(words[now],mine[now] > 0.5f,now,list), changed = 0;
    if (mouse_begin && (mouse_y < row)) shown[0] = (float)((int)fminf(fmaxf(mouse_x * 8.0f / gfx_w,0.0f),7.0f));
    else if (mouse_begin && (mouse_y >= row * 3.0f)) {
      const int i = (int)((mouse_y - row * 3.0f) / row) * words_across + (int)fminf(fmaxf(mouse_x * (float)words_across / gfx_w,0.0f),(float)(words_across - 1));
      if (i == speech_count) { if (count > 0) count--; changed = 1; }
      else if (i < speech_count) {
        const int which = (i < speech_count - 1) ? i + 1 : 0;
        if (count < 16) { list[count++] = which; changed = 1; }
        listen[0] = (float)which;
        listen[1] = (float)(((int)(listen[1] + 0.5f) + 1) & 63);
      }
    }
    else if (mouse_twice && (mouse_y < row * 3.0f) && (count > 0)) {
      const float wide = gfx_w / (float)((count > 8) ? count : 8);
      const int i = (int)floorf((mouse_x - gfx_w * 0.5f) / wide + 0.5f * (float)count);
      if ((i >= 0) && (i < count)) { for (int k=i; k<count-1; k++) list[k] = list[k + 1]; count--; changed = 1; }
    }
    if (changed) {
      for (int i=0; i<16; i++) words[now][i] = (i >= count) ? 0.0f : list[i] ? (float)list[i] : (float)speech_count;
      mine[now] = 1.0f;
    }
