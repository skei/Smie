# plays partials: up to 512 sines, that glide to where the list says. put it last, after the modules that change them. together is a sharper beginning,
# as when something is hit, and spread is softer

module partials_sound
group partials
icon b 2 12 5 2 9 2 12 12 b 12 12 15 22 19 22 22 12 m 2 20 2 17 m 6 20 6 18
in partials in
in param wide = 0.5 min 0 max 1                                # how far to the sides they are. the lowest one stays in the middle
in param level = 0 min -40 max 20 unit dB smooth 0.01
in param start = 0 min 0 max 1 show spread/together            # where in their waves they are when a note begins
out signal left
out signal right
state:
    partials_bank bank;
    int started;
sample:
    if (!s.started) { s.started = 1; partials_start(&s.bank,start > 0.5f); }
    partials_play(&s.bank,in,wide,sr,&left,&right);
    const float loud = partials_db(level);
    left *= loud;
    right *= loud;
