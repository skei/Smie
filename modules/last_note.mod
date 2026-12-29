# the key that was hit last, for effects that should follow the keyboard. there is only one, and not one for each note, as from notes.
# when it is let go, it goes back to a key that is still down

module last_note
group midi
in param again = 1 min 0 max 1 face switch    # 1: the gate closes for a moment for each new key, so an envelope begins again
out param freq            # in Hz, with pitch bend. it stays when the key is up
out param gate            # 1 while any key is down
out param velocity        # how hard it was hit, 0 to 1
state:
    int number;
block:
    freq = 440.0f * powf(2.0f,(last_note_key + last_note_bend - 69.0f) / 12.0f);
    velocity = last_note_velocity;
    gate = last_note_gate;
    if ((again > 0.5f) && (s.number != last_note_number)) gate = 0.0f;
    s.number = last_note_number;
