# splits a sound into octaves of small waves, for the modules called wavelets_ and something. from_wavelets makes sound of it again. to_spectrum does the
# same with frequencies, but here the high octaves are quick, so a hit stays a hit

module to_wavelets
group spectrum
latency 0.025 or 0.01 0.045 0.09                           # 0.01 is square, like old computers. a longer one is rounder, and separates the octaves better
in signal in
out wavelets out
state:
    wavelets_sound sound;
    wavelets_piece made;
init:
    wavelets_start(&s.sound,latency,sr);
sample:
    float unused;
    if (wavelets_next(&s.sound,in,&unused)) out = wavelets_give(&s.made,&s.sound);
