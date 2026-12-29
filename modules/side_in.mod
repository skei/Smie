# another sound coming into the plugin, called sidechain in the DAW. connect it to a compressor or a gate that should listen to it

module side_in
group in and out
out signal left
out signal right
sample:
      left = main_side_left;
      right = main_side_right;
