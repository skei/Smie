# takes the tones and the noise in a sound apart: what sings comes out of tones, and what hisses, breathes and hits out of rest.
# the two together are exactly what came in. best with the longest latency in to_spectrum

module spectrum_tones
group spectrum
uses spectral
in spectrum in
in param strict = 0.5 min 0 max 1                              # how clear a tone has to be. higher leaves more in rest
in param slow = 0.1 min 0.02 max 1 unit s scale log            # how long it has to last
out spectrum tones
out spectrum rest
state:
    fft_spectrum tone, other;
    float mean[fft_most / 2 + 1];                              // of the last ones. noise jumps up and down, and a tone stays
    float sum[fft_most / 2 + 2];
    float much[fft_most / 2 + 1];
sample:
    if (in) {
      const int half = in->size / 2;
      const float keep = expf(-(float)(in->size / 4) / (slow * sr));
      for (int i=0; i<=half; i++) {
        s.mean[i] = s.mean[i] * keep + (in->re[i] * in->re[i] + in->im[i] * in->im[i]) * (1.0f - keep) + 1e-20f;
        s.sum[i + 1] = s.sum[i] + s.mean[i];
      }
      const float limit = 1.8f * powf(3.0f,strict * 1.3f);     // so much stronger than what is around it
      for (int i=0; i<=half; i++) {
        const int from = (i > 10) ? i - 10 : 0, until = (i + 10 < half) ? i + 11 : half + 1;
        const float around = (s.sum[until] - s.sum[from]) / (float)(until - from);
        const float x = (s.mean[i] / (around + 1e-20f) - limit) / limit;
        s.much[i] = (x > 0.0f) ? ((x < 1.0f) ? x : 1.0f) : 0.0f;
      }
      s.tone.size = s.other.size = in->size;
      for (int i=0; i<=half; i++) {                            // the sides of a tone belong to it
        float most = s.much[i];
        for (int j=-2; j<=2; j++) if ((i + j >= 0) && (i + j <= half) && (s.much[i + j] > most)) most = s.much[i + j];
        s.tone.re[i] = in->re[i] * most;
        s.tone.im[i] = in->im[i] * most;
        s.other.re[i] = in->re[i] - s.tone.re[i];
        s.other.im[i] = in->im[i] - s.tone.im[i];
      }
      tones = &s.tone;
      rest = &s.other;
    }
