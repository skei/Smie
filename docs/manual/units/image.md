A picture as numbers, for modules that make sound of one. The module says `file image picture`, and then whoever uses it can choose a .png or .jpg. The unit makes it 256 x 256 points, for light, red, green and blue, and tells how light it is anywhere, also between the points. When there is no picture, it makes one with soft hills.

This one is a slow control signal: it walks along one line in a picture, and what comes out is how light it is there.

```
module picture_line
group modulation
uses image
file image picture
in param rate = 0.2 min 0.01 max 20 unit Hz scale log
in param line = 0.5 min 0 max 1
out signal out
tables:
    float image[image_colors][image_all];
prepare:
    image_load(files.image,tables.image);
state:
    float at;
sample:
    out = image_read(tables.image[image_light],s.at,line);
    s.at += rate / sr;
    if (s.at >= 1.0f) s.at -= 1.0f;
```
