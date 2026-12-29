# more outputs from the plugin, so the DAW can treat them separately, like one for each drum.
# number 2 to 8 is which one. audio_out is number 1

module extra_out
group in and out
in signal left
in signal right = left
in param number = 2 min 2 max 8 show whole
sample:
      const int which = (number < 2.0f) ? 0 : (number > 8.0f) ? 6 : (int)(number - 1.5f);
      more_out_left[which] += left;
      more_out_right[which] += right;
