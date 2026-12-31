// filter_look: the curve of a filter, with a dot to drag. sideways is the cutoff, and up is the resonance. for filter, ladder, multi_filter, and
// your own. write "uses filter_look" in a module, and make a list of how loud the filter is at each place:
//
//   gfx:     float db[FILTER_LOOK];
//            for (int i=0; i<FILTER_LOOK; i++) db[i] = filter_look_two(filter_look_freq(i),cutoff,k,0,0,1,sr);
//            filter_look_main(gfx,db,x,y,w,h);                                filled, and a line. or filter_look_curve, and then your own color and gfx_stroke()
//            filter_look_dot(gfx,cutoff,resonance,x,y,w,h);                   resonance is 0 to 1
//   mouse:   filter_look_mouse(mouse,&cutoff,&resonance,1000.0f,0.3f,x,y,w,h);          1000 and 0.3 are the usual values
//
//   how loud a filter is, in dB:
//     filter_look_two(hz,cutoff,k,in,band,low,sr)          a state variable filter, 12 dB per octave. k is the resonance the other way around: 2 is
//                                                          nothing, and near 0 it rings. in, band and low are how much there is of each in what goes out
//     filter_look_four(hz,cutoff,feedback,sr)              four after each other, with some of the end sent back, as in ladder
//
//   the picture goes from -42 to 24 dB. the sound itself can be behind it, with the unit analyzer
//
// uses: gfx analyzer drag widgets

#define FILTER_LOOK      121           // so many places, from 20 Hz to 20000 Hz
#define FILTER_LOOK_LOW  -42.0f
#define FILTER_LOOK_HIGH 24.0f

static inline float filter_look_freq(int i) { return 20.0f * powf(1000.0f,(float)i / (float)(FILTER_LOOK - 1)); }

static inline float filter_look_tan(float hz, float sr) { return tanf(3.14159265f * fminf(hz,0.48f * sr) / sr); }

static inline float filter_look_two(float hz, float cutoff, float k, float in, float band, float low, float sr) {
  const float w = filter_look_tan(hz,sr) / filter_look_tan(cutoff,sr), one = 1.0f - w * w, narrow = k * w;
  const float up_real = in * one + low, up_side = in * narrow + band * w;
  return 10.0f * log10f((up_real * up_real + up_side * up_side) / (one * one + narrow * narrow + 1e-9f) + 1e-9f);
}

static inline float filter_look_four(float hz, float cutoff, float feedback, float sr) {
  const float w = filter_look_tan(hz,sr) / filter_look_tan(cutoff,sr);
  const float real = (1.0f - w * w) * (1.0f - w * w) - 4.0f * w * w + feedback, side = 4.0f * w * (1.0f - w * w);        /* (1 + jw)^4 + feedback */
  return -10.0f * log10f(real * real + side * side + 1e-9f);
}

static inline float filter_look_y(float db, float y, float h) { return y + h * (1.0f - gfx_part(db,FILTER_LOOK_LOW,FILTER_LOOK_HIGH)); }

// has something moved the cutoff, so it is worth a line of its own

static inline int filter_look_moves(float now, float cutoff) { return (now > 1.0f) && (fabsf(log2f(now / cutoff)) > 0.03f); }

static inline void filter_look_curve(const gfx_canvas* gfx, const float* db, float x, float y, float w, float h) {
  gfx_begin();
  for (int i=0; i<FILTER_LOOK; i++) gfx_to(x + w * (float)i / (float)(FILTER_LOOK - 1),filter_look_y(db[i],y,h));
}

// the main one, with color below it

static inline void filter_look_main(const gfx_canvas* gfx, const float* db, float x, float y, float w, float h) {
  filter_look_curve(gfx,db,x,y,w,h);
  gfx_to(x + w,y + h);
  gfx_to(x,y + h);
  gfx_theme(gfx_accent,0.18f);
  gfx_fill();
  filter_look_curve(gfx,db,x,y,w,h);
  gfx_theme(gfx_accent,1.0f);
  gfx_width(2.0f);
  gfx_stroke();
}

static inline void filter_look_dot(const gfx_canvas* gfx, float cutoff, float resonance, float x, float y, float w, float h) {
  const int is_hot = drag_hot(gfx,1);
  const float px = gfx_limit(analyzer_x(cutoff,x,w),x + 6.0f,x + w - 6.0f), py = y + 8.0f + (h - 16.0f) * (1.0f - gfx_limit(resonance,0.0f,1.0f));
  if (is_hot) {
    char text[48];
    gfx_theme(gfx_bright,0.25f);
    gfx_width(1);
    gfx_line(px,y,px,y + h);
    if (cutoff < 1000.0f) snprintf(text,sizeof(text),"%.0f Hz, %.2f",cutoff,resonance);
    else snprintf(text,sizeof(text),"%.2f kHz, %.2f",cutoff * 0.001f,resonance);
    widget_text(gfx,px - gfx_text_width(11.0f,text) * 0.5f,(py > y + 26.0f) ? py - 16.0f : py + 22.0f,x + w,text);
  }
  widget_handle(gfx,px,py,is_hot);
}

static inline int filter_look_mouse(gfx_mouse* mouse, float* cutoff, float* resonance, float usual_cutoff, float usual_resonance, float x, float y, float w, float h) {
  float place = analyzer_x(*cutoff,0.0f,1.0f);
  int changed;
  (void)x;
  (void)y;
  drag_begin(mouse,1);
  changed = drag_value(mouse,1,&place,analyzer_x(usual_cutoff,0.0f,1.0f),mouse->move_x / w);
  if (changed) *cutoff = analyzer_freq(place,0.0f,1.0f);
  return changed | drag_other(mouse,1,resonance,usual_resonance,-mouse->move_y / (h - 16.0f));
}
