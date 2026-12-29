# adds all the voices together. put effects like delay after this one,
# so they run once, and go on when the notes have ended

module voices
group midi
voices mix
in signal left
in signal right = left
out signal left_out
out signal right_out
sample:
    left_out = left;
    right_out = right;
