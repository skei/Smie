# puts the octaves from to_wavelets together again. it is as late as to_wavelets says, however many modules there are between

module from_wavelets
group spectrum
tail 0.1
in wavelets in
out signal out
state:
    wavelets_sound sound;
sample:
    out = wavelets_play(&s.sound);
    if (in) wavelets_take(&s.sound,in);
