# the notes that are played. everything after this module runs once for each note,
# until a voices module, or audio_out, adds them together

module notes
group midi
voices start
in param glide = 0 min 0 max 1 unit s     # how long it takes to go from the last note to this one
out param freq            # in Hz, with pitch bend
out param gate            # 1 while the key is down, then 0
out param velocity        # how hard the key was hit, 0 to 1
out param pressure        # 0 to 1, for keyboards that have it
out param timbre          # 0 to 1, midi controller 74
block:
    if (glide < 0.001f) note_pitch = note_key;
    else note_pitch += (1.0f - expf(-5.0f * (float)frames / (glide * sr))) * (note_key - note_pitch);
    freq = 440.0f * powf(2.0f,(note_pitch + note_bend - 69.0f) / 12.0f);
    gate = note_gate;
    velocity = note_velocity;
    pressure = note_pressure;
    timbre = note_timbre;
