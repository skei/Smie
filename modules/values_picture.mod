# values on a wire as a picture: a landscape seen from above, bars as stripes, or a path as a glowing line. for picture_echo, picture_land and the others
# that take pictures

module values_picture
group values
uses gfx
in values in
in param hue = 0.1 min 0 max 1                              # the color. 0 is red, 0.33 is green and 0.67 is blue
in param spread = 0.3 min -1 max 1                          # how much the color changes from the low numbers to the high
in param strong = 0.7 min 0 max 1                           # 0 is grey
in param wide = 0.06 min 0.01 max 0.5                       # of the line, for a path
out picture out
size 170 170
state:
    moving_maker maker;
sample:
    const moving_work work = moving_begin(&s.maker,sr,30.0f);
    for (int i=work.first; i<work.last; i++) {
      const float x = moving_x(i), y = moving_y(i);
      float much = 0.0f;
      if (in && (in->rows == 2)) {                          // how near the path it is
        float near = 4.0f;
        for (int j=0; j<in->size; j+=1+in->size/64) {
          const float dx = values_get(in,j) - x, dy = 1.0f - values_get(in,in->size + j) - y;
          near = fminf(near,dx * dx + dy * dy);
        }
        much = expf(-near / (wide * wide));
      }
      else if (in) much = (in->rows == 1) ? values_read(in,0,x) : values_read(in,(int)(y * (float)in->rows),x);
      float rgb[3];
      much = values_limit(much);
      moving_hue(hue + spread * (much - 0.5f),strong,much,rgb);
      moving_set(&s.maker,i,rgb[0],rgb[1],rgb[2]);
    }
    out = moving_end(&s.maker);
gfx:
    moving_draw(gfx,&s.maker,0,0,gfx_w,gfx_h);
