# Seventy-five things to try

{^ideas}For the evenings when the graph is empty, and so is the head. Pick one with your eyes closed. None of them is explained, on purpose. The modules are, in [[All the modules]].

**With one sound**

1. Send a `noise` through three `resonator` modules, and play their pitch.
2. Put a `delay` of 5 ms in a loop with 0.98 feedback. Now hit it with something short.
3. Turn the sample rate of a vocal down to 4000 with `crush`, and then put a large `reverb` on it.
4. Use a sound file of rain in `convolution`, as if it were a room.
5. Let a `follower` on the bass open the filter on the pad.
6. `freeze` the last word of a sentence, and play a melody over it.
7. Take only the middle octave with `octaves`, and pan it.
8. Play a drum loop into `vocoder`, as the voice.
9. Send a sound through `pitch_shift` up an octave, into a `reverb`, and back into `pitch_shift`.
10. Ring modulate a voice with a sine at 30 Hz. Then at 300.
11. Let the loudness of a sound choose its own delay time.
12. Put a `drive` *between* two filters that both are nearly howling.
13. Run a piano through `tape` with too much wow.
14. Slow a second of anything down with `paulstretch` until it is a minute. Sing over it.
15. Subtract the filtered sound from the dry one, and use what is left.

**With notes**

16. Let the velocity choose the *wave*, and not the loudness.
17. Two oscillators, one a fifth above, but only when the mod wheel is up.
18. Let each new note choose a new place for the pan, by chance.
19. `arp`, with a chord that you hold with the pedal.
20. Give the release its own filter: dark while it is held, bright when you let go.
21. Tune the voices a little apart, by which voice it is.
22. An envelope with no sustain on the pitch, 5 ms long. Then 50. Then 500.
23. Let high notes have short envelopes, and low ones long.
24. A `random` and a `compare` on the gate, so that some of the notes stay away.
25. Hold one key, and let the bend change the filter instead of the pitch.
26. Make a synth with only one voice, and `legato`. Play like it is 1974.
27. Let `pressure` bring in a second oscillator, an octave down.

**With time**

28. Two delays: one of 3/16, and one of 5/16.
29. Three `lfo` modules, at 0.10, 0.11 and 0.13 Hz. Wait.
30. Let a `sequencer` with 7 steps turn the cutoff, and one with 16 play the notes.
31. A gate from `lanes` on a long chord.
32. `stutter`, only on the last beat of each fourth bar.
33. Let a hit in the drums start an envelope that *lowers* everything else.
34. Swing only the hihats.
35. Play your whole mix backwards for half a beat.
36. Slow an `lfo` down with another `lfo`.
37. Divide the beat by 3 on the left, and by 4 on the right.

**With numbers**

38. Multiply two `lfo` modules, and use the result for the volume.
39. `round` an `lfo` to whole semitones, and play a synth with it.
40. `hold` on a slow sine, with a clock that is a little too slow.
41. `fold` a sine until it is no longer a sine.
42. Use the phase from one oscillator to read a wave from another.
43. Draw a curve in `curve_points`, and put it between a knob and everything.
44. Let a knob turn four things, two of them the wrong way.
45. Feed the output of a filter to its own cutoff.
46. Add a very small `random` to everything that should sound old.

**With your hands**

47. An `xy_pad` with the filter on one side, and the delay on the other. Record the movement.
48. Put `now` from `stutter` on a pad on your keyboard.
49. Use a front with *one* knob. What should it do?
50. Make a plugin for one song, and never use it again.
51. Make a plugin that looks like a sweet, and sounds like a storm.

**With code**

52. Open `saw`, make a variant, and put `* s.phase` somewhere.
53. Swap `+` and `-` in a filter. Turn the volume down first.
54. Write a module that only does something on Tuesdays (`time.h`, in `init:`).
55. An oscillator that counts in prime numbers.
56. Read a sound file from the end, and jump each time the kick hits.
57. Make a wave of the letters in your name.
58. Take a paper from [[References and more to read]], and make the first formula in it.
59. Let 200 lines of Python write a graph with 300 modules.
60. Take a module you don't understand. Take away a line. Listen. Put it back. Now you do.

**With pictures, values and partials**

61. Connect `picture_plasma` to `picture_land`, and play it slowly.
62. Put a photo of somebody you like in `picture_file`, and listen to it with `picture_tones`.
63. Send a picture through `picture_echo`, and let the kick drum decide how much.
64. Let `picture_follow` watch the picture, and turn the cutoff.
65. Draw a path in `xy_pad`, and run it around in `terrain`.
66. Take the overtones from a voice with `spectrum_values`, and play them on `overtones`.
67. Glide between two drawings with `values_mix`, over four minutes.
68. Turn a row of `bars` with `values_turn`, one step for each beat.
69. Send noise through `partials_follow`, and hold a large chord.
70. Put `partials_drops` before `partials_ring`, and play only one note.
71. Swap `partials_wave` and `partials_blur`. Is it the same?
72. Split a drum loop with `to_wavelets`, make only the quick pieces louder, and put it together again.
73. Paint a door in the spectrum with `spectrum_paint`, and send a whole song through it.
74. Write your name with `words`.
75. Put a graph on the front that makes no sound at all, only pictures.
