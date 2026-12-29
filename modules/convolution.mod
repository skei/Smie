# makes it sound as in a real room, or through a real speaker. the file is a recording of a very short sound there, often
# called an impulse response. up to five seconds, or half of that at 96000 Hz. it is never late. put it after voices, so there is only one

module convolution
group effects
uses fft
file room
size 160 60
tail (mix > 0.0f && files.room.length > 0) ? (float)files.room.length / files.room.rate : 0.0f
in signal left
in signal right = left
in param mix = 0.3 smooth 0.02
out signal left_out
out signal right_out
include:
// a sound is a sum of samples, and each of them starts the whole room again. doing that one by one is far too slow, so the
// room is cut in pieces. the first 64 samples are done one by one, so nothing is late. then come 63 pieces with 64 samples,
// and then large ones with 2048. they are multiplied as spectrums. the large ones have 2048 samples to be ready in,
// and do a little each time, so there is never much to do at once.
// left and right go through the same fft, as re and im

enum {
  convolution_small = 64,   convolution_num_small = 63,
  convolution_large = 2048, convolution_num_large = 126,
  convolution_steps = convolution_large / convolution_small,
  convolution_most  = convolution_large * (convolution_num_large + 2)     // samples
};

typedef struct { float re[2][convolution_small + 1]; float im[2][convolution_small + 1]; } convolution_small_part;
typedef struct { float re[2][convolution_large + 1]; float im[2][convolution_large + 1]; } convolution_large_part;

// one spectrum of left + i * right becomes two, and back

static void convolution_split(const float* re, const float* im, int size, float* re0, float* im0, float* re1, float* im1) {
  for (int i=0; i<=size/2; i++) {
    int j = (size - i) & (size - 1);
    re0[i] = 0.5f * (re[i] + re[j]);
    im0[i] = 0.5f * (im[i] - im[j]);
    re1[i] = 0.5f * (im[i] + im[j]);
    im1[i] = 0.5f * (re[j] - re[i]);
  }
}

static void convolution_join(float* re, float* im, int size, const float* re0, const float* im0, const float* re1, const float* im1) {
  for (int i=0; i<=size/2; i++) {
    int j = (size - i) & (size - 1);
    re[i] = re0[i] - im1[i];
    im[i] = im0[i] + re1[i];
    re[j] = re0[i] + im1[i];
    im[j] = re1[i] - im0[i];
  }
}

static void convolution_add(float* re, float* im, const float* a_re, const float* a_im, const float* b_re, const float* b_im, int count) {
  for (int i=0; i<count; i++) {
    re[i] += a_re[i] * b_re[i] - a_im[i] * b_im[i];
    im[i] += a_re[i] * b_im[i] + a_im[i] * b_re[i];
  }
}

// one sample of the file, where pos is between the samples. scale is below 1 when the file has frequencies we can't play

enum { convolution_fine = 128, convolution_width = 16 };

static float convolution_read(const float* data, int length, double pos, double scale, const float* curve) {
  double reach = convolution_width / scale;
  int from = (int)ceil(pos - reach), to = (int)floor(pos + reach);
  double sum = 0.0;
  if (from < 0) from = 0;
  if (to > length - 1) to = length - 1;
  for (int i=from; i<=to; i++) {
    float x = (float)(fabs(pos - i) * scale * convolution_fine);
    int whole = (int)x;
    sum += data[i] * (curve[whole] + (x - (float)whole) * (curve[whole + 1] - curve[whole]));
  }
  return (float)(sum * scale);
}
tables:
    convolution_small_part small[convolution_num_small];
    convolution_large_part large[convolution_num_large];
    float first[2][convolution_small];                      // backwards
    float sound[2][convolution_most];
    float re[convolution_large * 2];
    float im[convolution_large * 2];
    int length;                                             // samples, as we play it
    int num_small;
    int num_large;
prepare:
    // the file as it would have been with our sample rate, and as loud as what comes in
    const double step = (double)files.room.rate / sr;
    const double scale = (step > 1.0) ? 1.0 / step : 1.0;
    const float* data[2] = { files.room.left, files.room.right };
    double length = ceil(files.room.length / step);
    double loud = 0.0;
    float curve[convolution_fine * convolution_width + 2];
    for (int i=0; i<convolution_fine*convolution_width+2; i++) {
      double x = 3.14159265358979 * i / convolution_fine;
      curve[i] = (i == 0) ? 1.0f : (i >= convolution_fine * convolution_width) ? 0.0f : (float)(sin(x) / x * (0.5 + 0.5 * cos(x / convolution_width)));
    }
    memset(&tables,0,sizeof(tables));
    tables.length = (length > convolution_most) ? convolution_most : (int)length;
    for (int c=0; c<2; c++) {
      double sum = 0.0;
      for (int i=0; i<tables.length; i++) {
        float x = (step == 1.0) ? data[c][i] : convolution_read(data[c],files.room.length,i * step,scale,curve);
        if ((length > convolution_most) && (i > convolution_most - 4096)) x *= (float)(convolution_most - i) / 4096.0f;
        tables.sound[c][i] = x;
        sum += (double)x * x;
      }
      if (sum > loud) loud = sum;
    }
    if (loud > 0.0) loud = 1.0 / sqrt(loud / step);         // more samples are more to add together, so step
    for (int c=0; c<2; c++) for (int i=0; i<tables.length; i++) tables.sound[c][i] *= (float)loud;

    // and in pieces. the second half of each is 0
    for (int c=0; c<2; c++) for (int i=0; i<convolution_small; i++) tables.first[c][convolution_small - 1 - i] = tables.sound[c][i];
    for (int start=convolution_small; start<tables.length; ) {
      int is_large = (start >= convolution_large * 2);
      int size = is_large ? convolution_large : convolution_small;
      memset(tables.re,0,sizeof(tables.re));
      memset(tables.im,0,sizeof(tables.im));
      for (int i=0; (i<size) && (start + i < tables.length); i++) {
        tables.re[i] = tables.sound[0][start + i];
        tables.im[i] = tables.sound[1][start + i];
      }
      fft(tables.re,tables.im,size * 2);
      if (is_large) {
        convolution_large_part* part = &tables.large[tables.num_large++];
        convolution_split(tables.re,tables.im,size * 2,part->re[0],part->im[0],part->re[1],part->im[1]);
      }
      else {
        convolution_small_part* part = &tables.small[tables.num_small++];
        convolution_split(tables.re,tables.im,size * 2,part->re[0],part->im[0],part->re[1],part->im[1]);
      }
      start += size;
    }
state:
    convolution_small_part small[convolution_num_small];    // what has come in, newest at small_pos
    convolution_large_part large[convolution_num_large];
    convolution_small_part small_sum;
    convolution_large_part large_sum;
    float in[2][convolution_large * 2];
    float first[2][convolution_small * 2];                  // twice, so the last 64 are always in a row
    float small_out[2][convolution_small];
    float large_out[2][convolution_large];                  // is heard now
    float large_next[2][convolution_large];                 // and after that
    float re[convolution_large * 2];
    float im[convolution_large * 2];
    int pos;                                                // in the large piece
    int small_pos;
    int large_pos;
    int done;                                               // large pieces that are added
sample:
      left_out = left;
      right_out = right;
      if (tables.length > 0) {
        const int size = convolution_small, large = convolution_large;
        int now = s.pos & (size - 1);
        float x[2], y[2];
        x[0] = left;
        x[1] = right;
        for (int c=0; c<2; c++) {
          s.first[c][now] = s.first[c][now + size] = x[c];
          s.in[c][large + s.pos] = x[c];
          const float* in = &s.first[c][now + 1];
          const float* room = tables.first[c];
          float sum = 0.0f;
          for (int i=0; i<size; i+=4) sum += in[i] * room[i] + in[i+1] * room[i+1] + in[i+2] * room[i+2] + in[i+3] * room[i+3];
          y[c] = sum + s.small_out[c][now] + s.large_out[c][s.pos];
        }
        left_out = left + mix * (y[0] - left);
        right_out = right + mix * (y[1] - right);
        s.pos++;

        if (((s.pos & (size - 1)) == 0) && (tables.num_small > 0)) {
          s.small_pos = (s.small_pos + 1) % convolution_num_small;
          convolution_small_part* part = &s.small[s.small_pos];
          for (int i=0; i<size*2; i++) {
            s.re[i] = s.in[0][large + s.pos - size * 2 + i];
            s.im[i] = s.in[1][large + s.pos - size * 2 + i];
          }
          fft(s.re,s.im,size * 2);
          convolution_split(s.re,s.im,size * 2,part->re[0],part->im[0],part->re[1],part->im[1]);
          memset(&s.small_sum,0,sizeof(s.small_sum));
          for (int i=0; i<tables.num_small; i++) {
            const convolution_small_part* a = &s.small[(s.small_pos - i + convolution_num_small) % convolution_num_small];
            const convolution_small_part* b = &tables.small[i];
            for (int c=0; c<2; c++) convolution_add(s.small_sum.re[c],s.small_sum.im[c],a->re[c],a->im[c],b->re[c],b->im[c],size + 1);
          }
          convolution_join(s.re,s.im,size * 2,s.small_sum.re[0],s.small_sum.im[0],s.small_sum.re[1],s.small_sum.im[1]);
          fft_back(s.re,s.im,size * 2);
          memcpy(s.small_out[0],&s.re[size],sizeof(s.small_out[0]));
          memcpy(s.small_out[1],&s.im[size],sizeof(s.small_out[1]));
        }

        if (((s.pos & (size - 1)) == 0) && (tables.num_large > 0)) {
          int step = s.pos / size;                          // 32: a new piece has come in. 1 to 30: adding. 31: back to sound
          if (step == convolution_steps) {
            s.large_pos = (s.large_pos + 1) % convolution_num_large;
            convolution_large_part* part = &s.large[s.large_pos];
            memcpy(s.large_out,s.large_next,sizeof(s.large_out));
            memcpy(s.re,s.in[0],sizeof(s.re));
            memcpy(s.im,s.in[1],sizeof(s.im));
            fft(s.re,s.im,large * 2);
            convolution_split(s.re,s.im,large * 2,part->re[0],part->im[0],part->re[1],part->im[1]);
            memset(&s.large_sum,0,sizeof(s.large_sum));
            s.done = 0;
          }
          else if (step == convolution_steps - 1) {
            convolution_join(s.re,s.im,large * 2,s.large_sum.re[0],s.large_sum.im[0],s.large_sum.re[1],s.large_sum.im[1]);
            fft_back(s.re,s.im,large * 2);
            memcpy(s.large_next[0],&s.re[large],sizeof(s.large_next[0]));
            memcpy(s.large_next[1],&s.im[large],sizeof(s.large_next[1]));
          }
          else {
            int until = (tables.num_large * step + convolution_steps - 3) / (convolution_steps - 2);
            for (; s.done<until; s.done++) {
              const convolution_large_part* a = &s.large[(s.large_pos - s.done + convolution_num_large) % convolution_num_large];
              const convolution_large_part* b = &tables.large[s.done];
              for (int c=0; c<2; c++) convolution_add(s.large_sum.re[c],s.large_sum.im[c],a->re[c],a->im[c],b->re[c],b->im[c],large + 1);
            }
          }
        }
        if (s.pos == large) {
          for (int c=0; c<2; c++) memcpy(s.in[c],&s.in[c][large],sizeof(float) * (size_t)large);
          s.pos = 0;
        }
      }
gfx:
    gfx_theme(gfx_back,1.0f);
    gfx_rect(0,0,gfx_w,gfx_h);
    const int length = files.room.length;
    if (length == 0) {
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,11,0,"no sound");
    }
    else {
      float most = 1e-9f;
      gfx_theme(gfx_accent,0.9f);
      gfx_width(1.0f);
      for (int pass=0; pass<2; pass++) for (int i=0; i<(int)gfx_w; i++) {                   // 60 dB from top to bottom
        double from = (double)i * length / gfx_w, step = (double)length / gfx_w / 32.0;
        float high = 0.0f;
        for (int j=0; j<32; j++) {
          int at = (int)(from + step * j);
          float x = fabsf(files.room.left[(at < length) ? at : length - 1]);
          if (x > high) high = x;
        }
        if (high > most) most = high;
        float part = 1.0f + log10f(high / most + 1e-9f) / 3.0f;
        if ((pass == 1) && (part > 0.0f)) gfx_line((float)i + 0.5f,gfx_h,(float)i + 0.5f,gfx_h * (1.0f - 0.95f * part));
      }
    }
