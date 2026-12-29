# splits a sound into frequencies, for the modules in this group. from_spectrum makes sound of it again.
# a longer latency gives finer frequencies, and a shorter one follows fast changes better

module to_spectrum
group spectrum
latency 0.05 or 0.0125 0.025 0.1
in signal in
out spectrum out
state:
    fft_sound sound;
    fft_spectrum made;
init:
    fft_start(&s.sound,latency,sr);
sample:
    if (fft_put(&s.sound,in)) {
      s.made.size = s.sound.size;
      for (int i=0; i<=s.made.size/2; i++) {
        s.made.re[i] = s.sound.re[i];
        s.made.im[i] = s.sound.im[i];
      }
      out = &s.made;
    }
