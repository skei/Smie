# draws how loud partials are: connect bars, curve_points or other values to loud. halfway up is as it was, the top is louder, and the bottom is silent

module partials_loud
group partials
icon m 3 12 21 12 m 5 20 5 8 m 10 20 10 14 m 15 20 15 5 m 20 20 20 16
uses gfx
main amount
in partials in
in values loud like bars
in param amount = 1 min 0 max 2                                # how much of it. 0 is nothing
in param by = 0 min 0 max 1 show ear/partials                  # ear is from 20 Hz at the left to 20000 at the right. partials is from the first to the last
in param top = 12 min 0 max 36 unit dB                         # how much louder the top is
out partials out
size 220 90
state:
    partials_own made;
    partials_look look;
    float row[128];
    int seen, has;
sample:
    if (values_is_new(loud,&s.seen)) { s.has = loud != 0; values_list(loud,0,s.row,128); }
    if (in) {
      partials_copy(&s.made,in);
      if (s.has && (amount > 0.0f)) for (int i=0; i<in->count; i++) {
        float at = (by > 0.5f) ? ((in->count > 1) ? (float)i / (float)(in->count - 1) : 0.0f) : partials_log2(in->hz[i] * 0.05f) / 9.9657843f;
        at = partials_limit(at) * 127.0f;
        const int j = (at < 126.0f) ? (int)at : 126;
        const float y = partials_limit(s.row[j] + (s.row[j + 1] - s.row[j]) * (at - (float)j));
        const float dB = (y > 0.5f) ? (y - 0.5f) * 2.0f * top : (y - 0.5f) * 80.0f;
        s.made.level[i] *= partials_db(dB * amount) * ((y < 0.05f) ? partials_limit(y * 20.0f + 1.0f - amount) : 1.0f);
      }
      out = partials_send(&s.made,&s.look);
    }
gfx:
    partials_show(gfx,&s.look,0,0,gfx_w,gfx_h);
