# opens only for the keys from low to high. one key for each drum, or two sounds on one keyboard.
# connect gate from notes. 60 is the c in the middle, and drums usually begin at 36

module key_range
group midi
key_names low high        # up to four keys get the name of the module in the DAW: kick_key is kick
in param gate
in param low = 36 min 0 max 127 show whole
in param high = 36 min 0 max 127 show whole
out param out             # the gate, or 0 for other keys
block:
    out = ((note_key > low - 0.5f) && (note_key < high + 0.5f)) ? gate : 0.0f;
