# shows a picture from a file. it can be turned, made larger or smaller, and see-through, by wires or knobs.
# with frames, it is a film: a file with all of the frames below each other, or beside each other

module picture
group look
picture file = record.png
in param turn = 0 min -1 max 1          # 1 is once around, so a phasor makes it go round
in param size = 1 min 0 max 4
in param alpha = 1 min 0 max 1
in param film = 0 min 0 max 1           # from the first to the last
in param count = 1 min 1 max 256 show whole      # how many frames
size 120 120
gfx:
    float w = gfx_picture_w(file), h = gfx_picture_h(file);
    if (w > 0.0f) {
      if (h >= w) h /= count;
      else w /= count;
      float zoom = (gfx_w / w < gfx_h / h) ? gfx_w / w : gfx_h / h;       // as large as there is room for
      w *= zoom * size;
      h *= zoom * size;
      gfx_alpha(alpha);
      gfx_shift(gfx_w * 0.5f,gfx_h * 0.5f);
      gfx_turn((turn - floorf(turn)) * 6.2831853f);
      gfx_picture_frame(file,(int)(film * (count - 1.0f) + 0.5f),(int)count,-w * 0.5f,-h * 0.5f,w,h);
    }
    else {
      gfx_theme(gfx_dim,0.3f);
      gfx_frame(0.5f,0.5f,gfx_w - 1.0f,gfx_h - 1.0f);
      gfx_theme(gfx_dim,1.0f);
      gfx_text(gfx_w * 0.5f,gfx_h * 0.5f + 4.0f,12,0,"no picture");
    }
