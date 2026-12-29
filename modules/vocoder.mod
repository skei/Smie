# makes the tone talk: it gets the shape of the speech, but keeps its own pitch. use a tone with many
# overtones, like saws, and anything that moves as speech. low detail is softer, high is easier to understand

module vocoder
group effects
uses fft
latency 0.025 or 0.0125 0.05
tail 2.0f * latency
in signal tone
in signal speech
in param detail = 0.7 min 0 max 1
in param gain = 0 min -24 max 24 unit dB
out signal out
state:
    fft_sound tone;
    fft_sound speech;
    float tone_sum[fft_most / 2 + 2];
    float speech_sum[fft_most / 2 + 2];
init:
    fft_start(&s.tone,latency,sr);
    fft_start(&s.speech,latency,sr);
sample:
    float nothing;
    fft_next(&s.speech,speech,&nothing);              // only listened to
    if (fft_next(&s.tone,tone,&out)) {
      int half = s.tone.size / 2;
      for (int i=0; i<=half; i++) {
        s.tone_sum[i + 1] = s.tone_sum[i] + s.tone.re[i] * s.tone.re[i] + s.tone.im[i] * s.tone.im[i];
        s.speech_sum[i + 1] = s.speech_sum[i] + s.speech.re[i] * s.speech.re[i] + s.speech.im[i] * s.speech.im[i];
      }
      float volume = powf(10.0f,gain / 20.0f);
      float hz = sr / (float)s.tone.size;
      float around = 600.0f * powf(0.15f,detail) / hz;            // from 600 Hz to 90 Hz on each side
      for (int i=0; i<=half; i++) {
        int wide = (int)(around + 0.08f * (float)i) + 1;          // the ear is less exact higher up
        int from = (i > wide) ? i - wide : 0;
        int until = (i + wide < half) ? i + wide + 1 : half + 1;
        float a = s.speech_sum[until] - s.speech_sum[from];
        float b = s.tone_sum[until] - s.tone_sum[from];
        float most = 1e-9f * (float)s.tone.size * (float)s.tone.size;      // no tone here: don't make noise louder
        float now = volume * sqrtf(((a > 0.0f) ? a : 0.0f) / (((b > 0.0f) ? b : 0.0f) + most));
        s.tone.re[i] *= now;
        s.tone.im[i] *= now;
      }
      fft_finish(&s.tone);
    }
