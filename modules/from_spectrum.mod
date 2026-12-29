# puts the frequencies together again. it is as late as to_spectrum says, however many modules there are between

module from_spectrum
group spectrum
tail 0.2
in spectrum in
out signal out
state:
    fft_sound sound;
init:
    fft_start(&s.sound,0.05f,sr);
sample:
    out = fft_take(&s.sound);
    s.sound.pos++;
    if (in && (in->size != s.sound.size)) {                    // another latency is chosen in to_spectrum
      float seconds = fft_find_late(in->size,sr);
      if (seconds > 0.0f) fft_start(&s.sound,seconds,sr);
    }
    if (in && (in->size == s.sound.size)) {
      for (int i=0; i<=in->size/2; i++) {
        s.sound.re[i] = in->re[i];
        s.sound.im[i] = in->im[i];
      }
      fft_finish(&s.sound);
    }
