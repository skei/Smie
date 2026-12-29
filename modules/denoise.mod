# makes what is softer than the threshold even softer, for each frequency by itself. for hiss and hum,
# or turned up high, to leave only the strongest tones

module denoise
group effects
uses fft
latency 0.05 or 0.025 0.1
tail 2.0f * latency
in signal in
in param threshold = -60 min -100 max 0 unit dB
in param reduce = 24 min 0 max 60 unit dB
in param release = 100 min 10 max 1000 unit ms scale log
out signal out
state:
    fft_sound sound;
    float volumes[fft_most / 2 + 1];
init:
    fft_start(&s.sound,latency,sr);
sample:
    if (fft_next(&s.sound,in,&out)) {
      float limit = powf(10.0f,threshold / 20.0f) * (float)s.sound.size / 4.0f;
      float least = powf(10.0f,-reduce / 20.0f);
      float slow = expf(-1000.0f * (float)(s.sound.size / 4) / (release * sr));
      for (int i=0; i<=s.sound.size/2; i++) {
        float size = sqrtf(s.sound.re[i] * s.sound.re[i] + s.sound.im[i] * s.sound.im[i]);
        float want = (size > limit) ? 1.0f : least;
        float* volume = &s.volumes[i];
        *volume = (want > *volume) ? want : want + (*volume - want) * slow;
        s.sound.re[i] *= *volume;
        s.sound.im[i] *= *volume;
      }
      fft_finish(&s.sound);
    }
