# cuts the sound in pieces, in time with the song, and each octave for itself: a piece can play backwards, or be the last one again, or be silent, while the
# rest goes on. click in a box for the next kind, and drag to give more of them the same. low is at the bottom. a double-click beside them begins again

module spectrum_pieces
group spectrum
uses gfx widgets spectral
main beats steps mix
values cell 128 = 0 min 0 max 3                                # 16 for each octave. 0 as it is, 1 backwards, 2 the last one again, 3 silent
values made 1 = 0 min 0 max 1                                  # 0: nobody has clicked yet, and it is as it begins
in spectrum left
in spectrum right
in param steps = 8 min 2 max 16 face number show whole
in param beats = 0.5 min 0.125 max 2 face number               # how long each piece is. 1 is a quarter note
in param mix = 1 min 0 max 1
out spectrum left_out
out spectrum right_out
size 420 170
include:
    enum { spectrum_pieces_room = 1048576 };

    // the pieces it begins with, so there is something to hear

    static int spectrum_pieces_kind(const float* cell, float made, int step, int row) {
      if (made > 0.5f) return (int)(cell[row * 16 + step] + 0.5f);
      const int at = step & 7;
      if ((at == 3) && (row >= 3)) return 1;
      if ((at == 5) && (row >= 5)) return 2;
      if ((at == 6) && (row >= 2) && (row <= 5)) return 2;
      if ((at == 7) && (row >= 1)) return 1;
      return 0;
    }
state:
    fft_spectrum made[2];
    float re[2][spectrum_pieces_room / 2], im[2][spectrum_pieces_room / 2];    // the last ones, one after the other
    int first[17];                                             // how many spectrums ago each of the last pieces began. 0 is the one that plays
    double piece;
    int size;
    int step;
    int at;
    int filled;
sample:
    const fft_spectrum* in[2] = { left, right };
    const fft_spectrum* any = left ? left : right;
    if (any) {
      const int half = any->size / 2, wide = half + 1, most = spectrum_pieces_room / 2 / wide, count = (int)(steps + 0.5f);
      if (any->size != s.size) {                               // another latency, or the first one
        s.size = any->size;
        s.filled = s.at = 0;
        for (int i=0; i<17; i++) s.first[i] = 0;
        memset(s.re,0,sizeof(s.re));
        memset(s.im,0,sizeof(s.im));
      }

      // which piece is it? the middle of the spectrum is some time ago

      const double piece = floor((song_beat - 0.5 * any->size / sr * song_tempo / 60.0) / beats + 0.001);
      if (piece != s.piece) {
        for (int i=16; i>0; i--) s.first[i] = s.first[i - 1];
        s.first[0] = 0;
      }
      s.piece = piece;
      s.step = (int)(piece - floor(piece / count) * count);
      for (int j=0; j<2; j++) {
        if (!in[j]) continue;
        memcpy(s.re[j] + s.at * wide,in[j]->re,wide * sizeof(float));
        memcpy(s.im[j] + s.at * wide,in[j]->im,wide * sizeof(float));
      }
      if (s.filled < most - 1) s.filled++;

      const float hz = sr / (float)any->size;
      int until = 0;
      for (int row=0; row<8; row++) {
        const int from = until;
        const float top = 100.0f * (float)(1 << row) / hz;     // 100 Hz, 200, 400 ..
        until = ((row == 7) || (top > (float)half)) ? half + 1 : (int)top + 1;
        const int kind = spectrum_pieces_kind(cell,made[0],s.step,row);
        int ago = 0;
        if (kind == 1) ago = s.first[0] * 2 + 1;               // from where this piece began, and back through the one before
        if (kind == 2) {
          int back = 1;                                        // several in a row: the same one again and again
          while ((back < count) && (back < 16) && (spectrum_pieces_kind(cell,made[0],(s.step - back + count) % count,row) == 2)) back++;
          ago = s.first[back] - s.first[0];
        }
        const float wet = (kind == 0) ? 0.0f : mix, turn = (kind == 1) ? -1.0f : 1.0f;      // backwards in time is the other way around
        const int is_there = (ago < s.filled) && (kind != 3), then = is_there ? (s.at - ago + most) % most * wide : 0;
        for (int j=0; j<2; j++) {
          if (!in[j]) continue;
          fft_spectrum* out = &s.made[j];
          for (int i=from; i<until; i++) {
            const float a = is_there ? s.re[j][then + i] : 0.0f, b = is_there ? s.im[j][then + i] * turn : 0.0f;
            out->re[i] = in[j]->re[i] + wet * (a - in[j]->re[i]);
            out->im[i] = in[j]->im[i] + wet * (b - in[j]->im[i]);
          }
        }
      }
      for (int i=0; i<17; i++) if (s.first[i] < most) s.first[i]++;
      s.at = (s.at + 1) % most;
      s.made[0].size = s.made[1].size = any->size;
      if (left) left_out = &s.made[0];
      if (right) right_out = &s.made[1];
    }
gfx:
    const int count = (int)(steps + 0.5f);
    const float w = (gfx_w - 32.0f) / (float)count, h = gfx_h / 8.0f;
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    for (int row=0; row<8; row++) {
      const float y = gfx_h - h * (float)(row + 1);
      char text[16];
      if (row < 5) snprintf(text,sizeof(text),"%i",row ? 50 << row : 20); else snprintf(text,sizeof(text),"%.1fk",0.05f * (float)(1 << row));
      gfx_theme(gfx_bright,0.45f);
      gfx_text(28.0f,y + h * 0.5f + 3.0f,9,1,text);
      for (int step=0; step<count; step++) {
        const float x = 32.0f + w * (float)step;
        const int kind = spectrum_pieces_kind(cell,made[0],step,row), is_now = (step == s.step);
        const float cx = x + w * 0.5f, cy = y + h * 0.5f, r = fminf(w,h) * 0.24f;
        if (kind == 1) gfx_theme(gfx_accent,is_now ? 1.0f : 0.75f);
        else if (kind == 2) gfx_theme(gfx_second,is_now ? 1.0f : 0.75f);
        else gfx_theme(gfx_dim,(kind == 3) ? 0.08f : is_now ? 0.6f : 0.28f);
        gfx_box(x + 1.0f,y + 1.0f,w - 2.0f,h - 2.0f,2);
        gfx_theme((kind == 0) ? gfx_bright : gfx_back,(kind == 0) ? 0.25f : 0.9f);
        if (kind < 3) {                                        // a triangle, that points the way it plays
          const float to = (kind == 1) ? -r : r;
          gfx_begin(); gfx_move(cx + to,cy); gfx_to(cx - to * 0.8f,cy - r); gfx_to(cx - to * 0.8f,cy + r); gfx_to(cx + to,cy); gfx_fill();
        }
        if (kind == 2) { gfx_rect(cx - r * 1.5f,cy - r,r * 0.45f,r * 2.0f); }                       // from the beginning again
      }
    }
    widget_cells_hot(gfx,count,8,32,0,gfx_w - 32.0f,gfx_h);
mouse:
    const int count = (int)(steps + 0.5f);
    if (mouse_twice && (mouse_x < 32.0f)) made[0] = 0.0f;
    else if (mouse_begin && (made[0] < 0.5f) && (mouse_x >= 32.0f)) {        // the ones it begins with can be changed too
      for (int i=0; i<128; i++) cell[i] = (float)spectrum_pieces_kind(cell,0.0f,i & 15,i >> 4);
      made[0] = 1.0f;
    }
    widget_cells_mouse(cell,count,8,16,4,mouse,32,0,gfx_w - 32.0f,gfx_h);
