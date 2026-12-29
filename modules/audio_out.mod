# audio going out of the plugin. connect only left for mono.
# several of these are added together

module audio_out
group in and out
in signal left
in signal right = left
sample:
      main_out_left += left;
      main_out_right += right;
