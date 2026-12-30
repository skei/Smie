# All modules

Made by `build/smie-cli module-list`, from the files in `modules/` and `containers/`. Change those, and not this file.
How to use them is in [guide.md](guide.md), and how to make your own in [modules.md](modules.md).

A **param** is in bold: the value it has to begin with, and the lowest and highest one. The others are signals, and a *spectrum* is in italics.
In Smie, the line at the bottom says more about a pin when the mouse is over it.

## in and out

| module | what it does | in | out |
|---|---|---|---|
| `audio_in` | audio coming into the plugin |  | left, right |
| `audio_out` | audio going out of the plugin. connect only left for mono. several of these are added together | left, right |  |
| `extra_out` | more outputs from the plugin, so the DAW can treat them separately, like one for each drum. number 2 to 8 is which one. audio_out is number 1 | left, right, **number** 2 (2 to 8) |  |
| `side_in` | another sound coming into the plugin, called sidechain in the DAW. connect it to a compressor or a gate that should listen to it |  | left, right |

## midi

| module | what it does | in | out |
|---|---|---|---|
| `arp` | plays the keys that are down one by one, a new one each time the clock goes up. connect clock from the module clock, and freq, gate and velocity to note_out, or to something that makes sound. up to 16 keys | clock, **order** up (up/down/up-down/played/random), **octaves** 1 (1 to 4), **hold** off (off/on) | freq, gate, **velocity** |
| `control` | a wheel or a knob on the keyboard, a midi controller. 1 is the modulation wheel. it works in effects too | **number** 1 (0 to 127), **start** 0 (0 to 1) | **out** |
| `control_out` | moves a midi controller on something else. 1 is the modulation wheel. it is sent once at the start, and then only when it changes | **value** 0 (0 to 1), **number** 1 (0 to 127), **channel** 1 (1 to 16) |  |
| `key_range` | opens only for the keys from low to high. one key for each drum, or two sounds on one keyboard. connect gate from notes. 60 is the c in the middle, and drums usually begin at 36 | **gate** 0 (0 to 1), **low** 36 (0 to 127), **high** 36 (0 to 127) | **out** |
| `key_up` | how fast the key was let go, for keyboards that can tell. connect gate to the gate from notes | **gate** 0 (0 to 1) | **speed** |
| `last_note` | the key that was hit last, for effects that should follow the keyboard. there is only one, and not one for each note, as from notes. when it is let go, it goes back to a key that is still down | **again** on (off/on) | **freq**, **gate**, **velocity** |
| `note_out` | plays a note on something else, like another instrument in the DAW. one note at a time, but after notes it is one for each of them. it begins when the gate opens, and ends when it closes | gate, freq, semitones, **key** 60 (0 to 127), **transpose** 0 (-48 to 48), **velocity** 0.8 (0 to 1), **channel** 1 (1 to 16), **follow** off (off/on), **exact** off (off/on), **pressure** 0 (0 to 1), **timbre** 0 (0 to 1) |  |
| `notes` | the notes that are played. everything after this module runs once for each note, until a voices module, or audio_out, adds them together | **glide** 0 s (0 to 1) | **freq**, **gate**, **velocity**, **pressure**, **timbre** |
| `touch` | what the finger does while the key is down, for keyboards that can tell: press harder for louder and brighter, and slide up or down for brighter or darker. put it last in the voice. on all other keyboards the sound goes through as it is | left, right, **press** 6 dB (0 to 24), **slide** 12 dB (0 to 24), more | left_out, right_out, pressure, moved |
| `transpose` | a frequency, up or down. use one for each oscillator to detune them | **freq** 440 Hz (1 to 20000), **semitones** 0 (-48 to 48), **cents** 0 (-100 to 100) | **out** |
| `voices` | adds all the voices together. put effects like delay after this one, so they run once, and go on when the notes have ended | left, right | left_out, right_out |

## sources

| module | what it does | in | out |
|---|---|---|---|
| `fm` | two sines, where one bends the other. small whole numbers in ratio sound like strings and organs, others like bells | **freq** 110 Hz (20 to 10000), **ratio** 2 (0.25 to 16), **amount** 1.5 (0 to 10), mod, **feedback** 0 (0 to 1) | out |
| `harmonics` | a sine with overtones. bright says how loud they are, from a pure sine to something like a saw. never any aliasing | **freq** 110 Hz (20 to 10000), **bright** 0.7 (0 to 0.98), mod, **step** 1 (1 to 8) | out |
| `modal` | something that is hit, like a bar, a bell or a plate: eight tones that ring. opens with the gate, or put your own sound in. shape goes from a string (0) to a bar (1) to a bell (2) | gate, in, **freq** 220 Hz (20 to 5000), **shape** 1 (0 to 2), **ring** 2 s (0.05 to 30), **bright** 0.5 (0 to 1), **hit** 1 (0 to 1) | out |
| `morph` | one wave that can be anything between saw (0), square (1), triangle (2) and sine (3). from sa_mael in SA_Toolkit2 | **freq** 110 Hz (20 to 10000), **shape** 0 (0 to 3), **width** 0.5 (0.02 to 0.98), fm, pm | out |
| `noise` | white noise |  | out |
| `padsynth` | large, soft pads. each overtone isn't one tone but a little cloud of them, wide or narrow, so it sounds like many players. after the idea in padsynth, by Paul Nasca, but calculated all the time, so everything can be changed while it plays | gate, **freq** 220 Hz (10 to 10000), **width** 40 ct (1 to 1200), **grow** 1 (0 to 2), **bright** 0.5 (0 to 1), **even** 1 (0 to 1), **bell** 0 (0 to 1), **wide** 1 (0 to 1) | left, right |
| `paulstretch` | plays a sound file very, very slowly, until it is only a cloud with the same color. after the idea in paulstretch, by Paul Nasca. stretch is how many times longer it is. window is how long each piece is: short keeps the rhythm, long makes it soft | gate, move, **stretch** 20 (1 to 10000), **window** 0.3 s (0.02 to 0.7), **freq** 261.626 Hz (1 to 20000), **root** 60 (0 to 127), **start** 0 (0 to 1), **loop** on (off/on), **wide** 0.5 (0 to 1) | left, right |
| `pink_noise` | softer noise, with as much in every octave. like rain or wind |  | out |
| `pulse` | a square wave, or narrower. width changes the tone, and pwm can move it, from an lfo with a small depth | **freq** 110 Hz (20 to 10000), **width** 0.5 (0.05 to 0.95), fm, pwm | out |
| `sampler` | plays a sound file from the start each time gate opens. root is the key where it sounds as in the file | gate, **freq** 261.626 Hz (1 to 20000), **root** 60 (0 to 127), **start** 0 (0 to 1), **loop** off (off/on), **loop_start** 0.5 (0 to 1), **whole** off (off/on) | left, right |
| `saw` | saw wave, with polyblep to reduce aliasing | **freq** 110 Hz (20 to 10000), fm | out |
| `saws` | seven saws, a little out of tune with each other. big and wide, for pads and leads | **freq** 110 Hz (20 to 10000), **detune** 0.25 (0 to 1), **width** 0.8 (0 to 1), fm | left, right |
| `scrub` | plays a sound file from any place in it, 0 to 1, while the place is moved: drag in the picture, or connect an lfo, an xy_pad or a phasor to place. as a cloud it keeps its pitch, also when it stands still. as a tape the pitch is how fast you move, like a record under your hand | gate, **place** 0.2 (0 to 1), move, **freq** 261.626 Hz (1 to 20000), **root** 60 (0 to 127), **kind** cloud (cloud/tape), **size** 90 ms (10 to 500), **spray** 0.01 (0 to 0.5), **slow** 40 ms (1 to 1000) | left, right |
| `sine` | the softest wave. fm moves the frequency | **freq** 220 Hz (20 to 10000), fm | out |
| `string` | a string. each time the gate opens it is plucked, or put your own sound in. ring is how long it is heard | gate, in, **freq** 110 Hz (20 to 5000), **ring** 3 s (0.05 to 30), **bright** 0.6 (0 to 1), **pluck** 1 (0 to 1) | out |
| `terrain` | a landscape, and a point that runs around in it, once for each wave. how high the ground is there, is the sound. drag the loop in the picture to another place, and drag its edge, or use the wheel, to make it larger: small and flat is soft, large and steep is bright. land is 0 hills, 1 rings in water, 2 mountains, 3 cliffs, and between them is a mix | **freq** 110 Hz (20 to 10000), **x** 0.4 (0 to 1), **y** 0.5 (0 to 1), **size** 0.35 (0.01 to 1), **narrow** 0 (0 to 1), **turn** 0 (0 to 1), **loops** 1 (1 to 5), **land** 0 (0 to 3), **wide** 0.3 (0 to 1), fm, move_x, move_y, grow | left_out, right_out |
| `triangle` | a soft wave, a little brighter than sine. good an octave below the others | **freq** 110 Hz (20 to 10000), fm | out |
| `wavetable` | eight waves in a row, and position moves smoothly through them. set chooses the row: 0 from soft to sharp, 1 a wave that is started again and again, 2 vowels, 3 fm | **freq** 110 Hz (20 to 10000), **set** 0 (0 to 3), **position** 0 (0 to 1), fm, move | out |
| `wavetable_file` | a wavetable from a sound file, where each wave is 2048 samples, as most synths use. a shorter file is one wave. other sounds work too: they are cut in pieces of that length. at most 64 waves, spread evenly, if there are more | **freq** 110 Hz (20 to 10000), **position** 0 (0 to 1), fm, move | out |

## physical

| module | what it does | in | out |
|---|---|---|---|
| `bottle` | a bottle that you blow across. breath is how hard, 0 to 1: use an envelope. a little is mostly air, and then it begins to sing. after the Synthesis ToolKit | breath, in, **freq** 220 Hz (20 to 4000), **noise** 0.3 (0 to 1), **glass** 0.7 (0 to 1) | out |
| `bow` | the hair of a bow, on a string: it holds the string, until it slips. speed is from an envelope, 0 to 1. string is how fast the string moves there, from the pipes on both sides, and out goes to both of them. after the Synthesis ToolKit | speed, string, **pressure** 0.75 (0 to 1), **rough** 0.1 (0 to 1) | out |
| `bowed_bar` | a bar, a wine glass or a singing bowl, with a bow or a wet finger. speed is from an envelope, 0 to 1. it needs a little time to begin. without a bow it can be hit with the gate. kind: 0 a bar of metal, 1 the bar of a marimba, 2 a glass, 3 a bowl. after the Synthesis ToolKit | speed, gate, in, **freq** 440 Hz (20 to 5000), **kind** 2 (0 to 3), **pressure** 0.5 (0 to 1), **ring** 4 s (0.05 to 40), **bright** 0.4 (0 to 1), **hit** 0.7 (0 to 1) | out |
| `bowed_string` | a string with a bow, like a violin or a cello. bow is how fast the bow moves, 0 to 1: use an envelope. a slow attack starts softly. after the Synthesis ToolKit | bow, in, **freq** 220 Hz (20 to 4000), **pressure** 0.75 (0 to 1), **place** 0.13 (0.02 to 0.5), **bright** 8000 Hz (500 to 15000), **body** 0.6 (0 to 1) | out |
| `brass` | a trumpet or a trombone. breath is how hard you blow, 0 to 1: use an envelope. lips makes the lips tighter or looser than the tone, and then it jumps to another one. after the Synthesis ToolKit | breath, in, **freq** 220 Hz (30 to 2000), **lips** 0 st (-24 to 24), **slide** 0 st (-12 to 12), **loose** 1 (0.1 to 4) | out |
| `clarinet` | a pipe with a reed. breath is how hard you blow, 0 to 1: use an envelope. below about 0.5 there is no tone. after the Synthesis ToolKit | breath, in, **freq** 220 Hz (20 to 4000), **stiff** 0.5 (0 to 1), **noise** 0.2 (0 to 1), **bright** 9000 Hz (500 to 20000) | out |
| `cymbal` | a thin plate of metal with 24 tones that don't fit together. hit it with the gate, or put a sound in. in a loop with bow it screams: from here to string in bow, and from bow to in | gate, in, **freq** 300 Hz (40 to 3000), **spread** 0.5 (0 to 1), **ring** 5 s (0.05 to 40), **bright** 0.6 (0 to 1), **hit** 1 (0 to 1) | out |
| `flute` | a flute. breath is how hard you blow, 0 to 1: use an envelope. with another jet it jumps to other tones, like when you blow too hard. after the Synthesis ToolKit | breath, in, **freq** 440 Hz (20 to 4000), **jet** 0.32 (0.05 to 0.6), **noise** 0.15 (0 to 1), **bright** 3000 Hz (500 to 15000) | out |
| `jet` | the air from the mouth, that goes in and out of the hole in a flute. it bends the sound like x*x*x - x, and is also good for destroying things. after the Synthesis ToolKit | in, **push** 1 (0 to 4) | out |
| `lips` | the lips on a trumpet. they swing at their own frequency, and open for the air. breath is from an envelope, 0 to 1, back is what comes back from the pipe, and out goes into the pipe. after the Synthesis ToolKit | breath, back, **freq** 220 Hz (20 to 5000), **loose** 1 (0.1 to 4) | out |
| `pipe` | a pipe, or a string: what goes in comes out at the other end, a little later. put it in a loop with reed, jet, lips or bow, and it is an instrument. part is how much of a period it is: 0.5 for a pipe with a reed | in, **freq** 220 Hz (20 to 10000), **part** 1 (0.02 to 2), **bounce** 0.95 (-1 to 1), **bright** 6000 Hz (200 to 20000) | out |
| `reed` | the reed of a clarinet, a thin piece of wood that lets air into the pipe. the pressure in the pipe moves it. breath is from an envelope, 0 to 1, back is what comes back from the pipe, and out goes into the pipe. after the Synthesis ToolKit | breath, back, **stiff** 0.5 (0 to 1), **open** 0.7 (0 to 1) | out |
| `saxophone` | a pipe with a reed somewhere along it. breath is how hard you blow, 0 to 1: use an envelope. in the middle it is hollow. nearer an end it jumps to higher tones. move it while it plays. after the Synthesis ToolKit | breath, in, **freq** 220 Hz (20 to 4000), **place** 0.42 (0.1 to 0.9), **stiff** 0.3 (0 to 1), **noise** 0.2 (0 to 1), **bright** 3500 Hz (500 to 20000) | out |
| `shaker` | things that rattle: small objects that hit each other by chance, inside something that rings. each time the gate opens it is shaken once, and what comes in to move shakes it all the time, like a sound or an lfo. after the Synthesis ToolKit | gate, move, **kind** maraca (maraca/cabasa/sekere/tambourine/sleighbells/bamboo/sandpaper/can/sticks/crunch/stones/gravel/mug/coins/guiro/wrench/water/angklung), **force** 0.7 (0 to 1), **many** 1 (0.05 to 20), **ring** 1 (0.1 to 50), **tune** 0 st (-36 to 36) | out |
| `skin` | a skin, like on a drum: a net of 784 points that pull at each other. hit it with the gate, or put a sound in. click in the picture to hit it there, and drag to choose where. in a loop with bow it is something else: from here to string in bow, and from bow to in. after the mesh in the Synthesis ToolKit | gate, in, **freq** 110 Hz (20 to 600), **x** 0.35 (0 to 1), **y** 0.4 (0 to 1), **shape** 1 (1 to 6), **ring** 1.5 s (0.05 to 20), **bright** 0.5 (0 to 1), **hard** 0.6 (0 to 1), **bend** 0.2 (0 to 1), **hit** 1 (0 to 1) | out |
| `string_pair` | two strings side by side, a little out of tune with each other, like a mandolin. each time the gate opens they are plucked. or put a sound in. place is where: near the end it is thin, and moving it sounds too. with buzz the string gets shorter when it swings one way, like on a sitar | gate, in, **freq** 220 Hz (20 to 4000), **apart** 5 (0 to 100), **place** 0.15 (0.01 to 0.5), **hard** 0.7 (0 to 1), **ring** 4 s (0.05 to 40), **bright** 7000 Hz (500 to 20000), **buzz** 0 (0 to 1), **pluck** 1 (0 to 1) | left, right |
| `vocal_cords` | what makes the sound in a throat. alone it only buzzes: it is made for vocal_tract, but a filter is fine too. breath is how hard it is, 0 to 1: use an envelope | breath, **freq** 140 Hz (20 to 4000), **tense** 0.5 (0 to 1), **air** 0.15 (0 to 1), **vibrato** 0.2 (0 to 1), **human** 0.3 (0 to 1) | out, hiss |
| `vocal_tract` | a throat, a mouth and a nose, as a row of short pipes. drag in the picture: the tongue, the lips to the right, and the nose at the top. connect vocal_cords to in, or anything else, and it talks. vowel_shape makes a, e, i, o and u | in, air, **tongue** 0.4 (0 to 1), **height** 0.3 (0 to 1), **lips** 0.7 (0 to 1), **nose** 0 (0 to 1), **size** 1 (0.3 to 3), **noise** 0.3 (0 to 1) | out |
| `vowel_shape` | where the tongue and the lips are, for vocal_tract: 0 a, 1 e, 2 i, 3 o, 4 u, and what is between them | **vowel** 0 (0 to 4), **move** 0 (-4 to 4), **clear** 1 (0 to 1) | **tongue**, **height**, **lips** |
| `whistle` | a whistle with a pea in it, like the ones judges have. breath is how hard you blow, 0 to 1: use an envelope. with little air the pea lies still. after the Synthesis ToolKit | breath, **freq** 2400 Hz (50 to 10000), **pea** 0.5 (0 to 1), **weight** 0.5 (0 to 1), **noise** 0.25 (0 to 1), **bend** 0.25 (0 to 1) | out, place |

## phase

| module | what it does | in | out |
|---|---|---|---|
| `phase_bend` | phase distortion: the first half of the wave goes faster, and the last half slower. a sine after this is brighter the further the middle is from 0.5. put an envelope into mod, and it is like a filter that opens | phase, **middle** 0.25 (0.01 to 0.99), mod | out |
| `phase_curve` | bends the phase softly: fast first and slow last, or the other way around when amount is below 0. a sine becomes more like a saw | phase, **amount** 0.5 (-1 to 1), mod | out |
| `phase_formant` | plays the wave faster, and waits for the rest of the time. the note is the same, but the tone moves, as when a mouth changes shape. best with waves that begin and end at 0, like shape_sine and shape_window | phase, **speed** 3 (1 to 32), mod | out |
| `phase_mirror` | goes up through the wave, and then back again. more times gives more turns, and it never jumps, so any number sounds good | phase, **times** 2 (1 to 16), mod | out |
| `phase_pinch` | makes the middle of the wave fast and the ends slow, or the other way around when amount is below 0. a sine gets a sharp step in the middle | phase, **amount** 0.5 (-1 to 1), mod | out |
| `phase_reverse` | the wave backwards | phase | out |
| `phase_shift` | moves the phase, and keeps it from 0 to 1. sound into mod is phase modulation, as in most fm synths | phase, **shift** 0 (-1 to 1), mod | out |
| `phase_sine` | adds a sine to the phase. it is fm inside the wave, that always stays in tune. an envelope fits into mod | phase, **amount** 0.2 (0 to 2), **times** 1 (1 to 16), mod | out |
| `phase_sync` | as phase_times, but any number: the wave is cut off where the phase starts over, as in hard sync, with only one phasor. put smooth_jumps after the wave, with wrap_out to wrap | phase, step, wrap, **times** 2.5 (1 to 32), mod | out, wrap_out |
| `phase_times` | several waves for each one that comes in. whole numbers are overtones that never drift. step goes on to polyblep | phase, step, **times** 2 (1 to 32) | out, step_out |
| `phasor` | where we are in the wave: goes from 0 to 1, and starts over. connect phase to one of the shapes, and step to polyblep. to sync it, connect wrap from another phasor to sync, or a gate | **freq** 110 Hz (0.01 to 20000), fm, sync | phase, step, wrap |
| `shape_file` | waves from a sound file, played by a phase, so phase_bend, phase_shift and sync work with them. the same files as in wavetable_file: each wave is 2048 samples, and a shorter file is one wave | phase, **position** 0 (0 to 1), move | out |
| `shape_pulse` | 1 in the first part of the wave, and -1 in the rest. it goes up at 0 and down at width, so it needs two polyblep | phase, **width** 0.5 (0.01 to 0.99), pwm | out |
| `shape_saw` | a line from -1 to 1. it jumps at 0, so put polyblep after it | phase | out |
| `shape_sine` | a sine from a phase. phase_bend or phase_shift before it makes overtones | phase | out |
| `shape_triangle` | up to 1, down to -1, and back to 0. it never jumps, so it needs no polyblep | phase | out |
| `shape_window` | up from 0 to 1 and down again, as soft as it can be. multiply it with a wave, and nothing is heard where the phase starts over | phase | out |

## building blocks

| module | what it does | in | out |
|---|---|---|---|
| `integrate` | adds all the samples together, the opposite of slope. keep is how much is left in the next sample: with a little less than 1, it always finds its way back to 0 | in, **keep** 0.999 (0 to 1) | out |
| `one_pole` | the simplest filter there is, 6 dB per octave. low and high are the same as in, when they are added together | in, **cutoff** 1000 Hz (1 to 20000) | low, high |
| `polyblamp` | less aliasing in a wave with a corner where the phase starts over. use one for each corner: move the phase with phase_shift, so the corner is at 0. for shape_triangle: shift 0.75 and bend -8, and then shift 0.25 and bend 8 | in, phase, step, **bend** -8 (-16 to 16) | out |
| `polyblep` | less aliasing in a wave that jumps where the phase starts over. use one for each jump: move the phase with phase_shift, so the jump is at 0 | in, phase, step, **jump** -2 (-2 to 2) | out |
| `slope` | how much the signal has changed since the last sample | in | out |
| `smooth_jumps` | less aliasing in a wave that jumps, also with sync, when no jump is like the last one. it measures how far the wave jumps, when wrap says that it does. it is two samples late, because it has to see what comes after the jump | in, wrap | out |

## filters

| module | what it does | in | out |
|---|---|---|---|
| `allpass` | moves the parts of the sound a little in time, but doesn't change how loud they are. mix it with the sound to hear it, or put several after each other | in, **freq** 500 Hz (20 to 18000), mod | out |
| `band_levels` | the sound in 1 to 8 parts, from low to high, with a volume for each. drag a line to the side, and drag anywhere between two lines to make that part louder or quieter. a double-click in an empty place makes a new line, and on a line it takes it away. M is mute, and S is solo | left, right, **amount** 1 (0 to 2) | left_out, right_out |
| `band_split` | the sound in up to 4 parts, from low to high, each with an output of its own, to do something different with each. drag the lines in the picture, and drag up and down between them for the volume. a double-click makes a new line, or takes one away. added together again, they are as loud as before | left, right | left_1, right_1, left_2, right_2, left_3, right_3, left_4, right_4 |
| `bands` | splits the sound in low, middle and high, to do something different with each. added together again, they are as loud as before (linkwitz-riley, 24 dB per octave) | in, **split1** 250 Hz (30 to 5000), **split2** 2500 Hz (100 to 16000) | low, middle, high |
| `comb` | a very short echo, so short that it is heard as a tone. feedback below 0 sounds hollow, an octave lower | in, **freq** 220 Hz (20 to 5000), **feedback** 0.8 (-0.99 to 0.99), **damping** 0.2 (0 to 0.95) | out |
| `dc_blocker` | takes away a sound that isn't centered around 0, which can make clicks and steal volume. use it after drive, fold and loops | in | out |
| `eq` | bass, middle and treble: makes parts of the sound louder or softer | in, **low** 0 dB (-18 to 18), **low_freq** 150 Hz (30 to 1000), **mid** 0 dB (-18 to 18), **mid_freq** 1000 Hz (100 to 8000), **mid_width** 1.5 (0.2 to 6), **high** 0 dB (-18 to 18), **high_freq** 5000 Hz (1000 to 16000) | out |
| `equalizer` | an equalizer to drag in: each dot is a part of the sound. sideways is where, and up is louder. turn the wheel over one of the three in the middle, or drag it with ctrl, to make it wider or narrower. the two at the sides take away what is outside of them. behind the curve is the sound as it comes out. a double-click takes a dot back | left, right, **low_cut** 20 Hz (20 to 2000), **low** 0 dB (-18 to 18), **low_freq** 90 Hz (20 to 2000), **body** 0 dB (-18 to 18), **body_freq** 300 Hz (20 to 20000), **body_width** 1.5 (0.1 to 5), **middle** 0 dB (-18 to 18), **middle_freq** 1000 Hz (20 to 20000), **middle_width** 1.5 (0.1 to 5), **bright** 0 dB (-18 to 18), **bright_freq** 3500 Hz (20 to 20000), **bright_width** 1.5 (0.1 to 5), **high** 0 dB (-18 to 18), **high_freq** 9000 Hz (500 to 20000), **high_cut** 20000 Hz (500 to 20000) | left_out, right_out |
| `filter` | takes away the high, or the low, part of the sound. a state variable filter, 12 dB per octave (topology-preserving, stays stable up to nyquist) | in, **cutoff** 1000 Hz (20 to 18000), **resonance** 0.3 (0 to 0.98), mod | low, band, high |
| `ladder` | a warm lowpass filter, 24 dB per octave, like in old synths. it whistles by itself when resonance is near 1 | in, **cutoff** 1000 Hz (20 to 18000), **resonance** 0.3 (0 to 1), **drive** 1 (0.25 to 8), mod | out |
| `multi_filter` | one filter that can be seven kinds: choose it from the list. it glides from one kind to another, so changing it doesn't click | left, right, **kind** low (low/steep-low/band/high/steep-high/notch/peak), **cutoff** 1000 Hz (20 to 18000), **resonance** 0.3 (0 to 0.98), mod | left_out, right_out |
| `notch` | takes away one frequency, for example hum at 50 Hz | in, **freq** 1000 Hz (20 to 18000), **width** 0.5 (0.02 to 4), mod | out |
| `octaves` | nine octaves of the sound, with the highest at the top, and a line in each to drag: to the right is louder. all the way to the left is off. a double-click takes one back. made with wavelets, so the high octaves are precise in time, and hits stay hits. clean takes away what is softest, in all of them | left, right, **sub** 0 dB (-60 to 12), **bass** 0 dB (-60 to 12), **low** 0 dB (-60 to 12), **body** 0 dB (-60 to 12), **middle** 0 dB (-60 to 12), **upper** 0 dB (-60 to 12), **bright** 0 dB (-60 to 12), **sharp** 0 dB (-60 to 12), **air** 0 dB (-60 to 12), **clean** -100 dB (-100 to -10) | left_out, right_out |
| `resonator` | rings when something hits it, like a bell or a drum. put a trigger or noise into several of them, with different tones | in, **freq** 440 Hz (20 to 12000), **ring** 1 s (0.01 to 20) | out |
| `tuned_delay` | a very short delay that whistles at a frequency. send a short noise into it, and it is a string or a pipe. from sa_mael in SA_Toolkit2. can be used in a loop, so two of them can feed each other | in, **freq** 220 Hz (20 to 10000), **ring** 0.7 (0 to 1), **damping** 0.3 (0 to 1), **push** 0 (0 to 1), **drum** 0 (0 to 1) | out |
| `vowel` | makes any sound say something: 0 a, 1 e, 2 i, 3 o, 4 u, and what is between them. best with a saw or a pulse coming in | in, **vowel** 0 (0 to 4), mod, **size** 1 (0.5 to 2), **mix** 1 (0 to 1) | out |

## effects

| module | what it does | in | out |
|---|---|---|---|
| `band_compressor` | a compressor for each part of the sound, from low to high. drag the lines to the side. between them, drag up and down for how loud it can be before it is turned down: the dim box is how loud that part is now, and what hangs from the top is how much is taken away. the wheel makes a part louder or quieter. a double-click makes a new line, or takes one away. low parts are slower than high ones, so nothing has to be set up first | left, right, **down** 0.6 (0 to 1), **up** 0 (0 to 1), **time** 1 (0.1 to 10), **automatic** on (off/on), **output** 0 dB (-24 to 24), **mix** 1 (0 to 1) | left_out, right_out |
| `buffer` | remembers the last beats of the sound, and plays any part of them. hold the mouse on a slice in the picture and it is repeated, and drag for a longer piece. or open the gate, and it plays from from to until. with chance it jumps to other slices by itself. all of it is in time with the song. when nothing is held, the sound goes through as it is. made after sa_botage in SA_Toolkit2 | left, right, gate, **from** 0 (0 to 1), **until** 0.125 (0 to 1), **beats** 4 (1 to 16), **slices** 2 (1 to 8), **speed** 1 (0.25 to 4), **reverse** off (off/on), **chance** 0 (0 to 1), **backwards** 0.2 (0 to 1), **hold** off (off/on) | left_out, right_out, active |
| `chorus` | makes the sound wide and moving, as if there were several of it | left, right, **rate** 0.4 Hz (0.02 to 8), **depth** 0.4 (0 to 1), **mix** 0.5 (0 to 1) | left_out, right_out |
| `compressor` | turns down what is loud, so the rest can be louder. drag in the picture: the line is the threshold, the sound itself is how loud it comes out, and the dots on the curve are the ratio and the knee. a double-click takes one of them back | left, right, listen_left, listen_right, **threshold** -20 dB (-60 to 0), **ratio** 4 (1 to 20), **attack** 0.005 s (0.0001 to 0.2), **release** 0.15 s (0.01 to 2), **gain** 0 dB (0 to 30), **knee** 6 dB (0 to 30) | left_out, right_out |
| `convolution` | makes it sound as in a real room, or through a real speaker. the file is a recording of a very short sound there, often called an impulse response. up to five seconds, or half of that at 96000 Hz. it is never late. put it after voices, so there is only one | left, right, **mix** 0.3 (0 to 1) | left_out, right_out |
| `convolution_live` | one sound goes through another that is played now: drums through a voice, a voice through a chord. what they have in common is heard. the room is the last seconds of what comes in to room, and new sound takes the place of the oldest. 0.03 s behind | left, right, room_left, room_right, **length** 0.5 s (0.02 to 4), **hold** off (off/on), **fade** 0.3 (0 to 1), **mix** 1 (0 to 1) | left_out, right_out |
| `convolution_move` | like convolution, but the room can change all the time: larger, smaller, backwards, or on the way to another room. any sound can be the room. with a long file, turn start, and it goes through it. what comes out is 0.03 s behind | left, right, **size** 1 (0.1 to 10), **start** 0 (0 to 1), **length** 2 s (0.01 to 4), **fade** 0.3 (0 to 1), **to_other** 0 (0 to 1), **backwards** off (off/on), **mix** 0.4 (0 to 1) | left_out, right_out |
| `crush` | makes the sound rough and digital, with fewer steps up and down (bits), and in time (rate) | in, **bits** 8 (1 to 16), **rate** 12000 Hz (200 to 48000) | out |
| `delay` | up to 1 second (less at sample rates above 65 kHz). can be used in a loop: the output does not depend on the input of the same sample | in, **time** 0.25 s (0.001 to 1) | out |
| `delay1` | one sample of delay. put this in a loop to allow it | in | out |
| `denoise` | makes what is softer than the threshold even softer, for each frequency by itself. for hiss and hum, or turned up high, to leave only the strongest tones | in, **threshold** -60 dB (-100 to 0), **reduce** 24 dB (0 to 60), **release** 100 ms (10 to 1000) | out |
| `drive` | makes the sound warmer or dirtier, by pressing it together | in, **drive** 2 (1 to 50) | out |
| `echoes` | echoes to drag in, in time with the song. sideways is the time of all of them, and how high one is dragged is how loud it is: the first one, or the ones after it. they land on the sixteenths, unless you hold shift. up is left, and down is right. drag the line at the top down to take away the high tones, a little more for each echo | left, right, **beats** 0.75 (0.0625 to 4), **loud** 0.5 (0 to 1), **again** 0.5 (0 to 1), **tone** 6000 Hz (200 to 20000), **sides** 1 (0 to 1), **dry** 1 (0 to 1) | left_out, right_out |
| `fold` | folds the tops of the wave down again, for metallic and bright sounds. best with a sine or a triangle | in, **amount** 2 (1 to 20), mod, **offset** 0 (-1 to 1) | out |
| `freeze` | holds the sound it hears when freeze is turned on, for as long as you like. drift makes it less like a machine | in, **freeze** off (off/on), **drift** 0.2 (0 to 1) | out |
| `gate` | lets the sound through only when it is loud enough. takes away noise in the pauses. drag in the picture: the line is the threshold, and the shape beside it is how it opens and closes. a double-click takes one of them back | left, right, listen_left, listen_right, **threshold** -40 dB (-80 to 0), **attack** 1 ms (0.05 to 50), **hold** 50 ms (0 to 500), **release** 100 ms (5 to 2000), **closed** -80 dB (-80 to 0) | left_out, right_out |
| `grains` | makes a cloud of small pieces of the sound you just played. turn up spray, and it is spread out in time. freeze holds it. put it after voices, so there is only one | left, right, **time** 0.1 s (0 to 1), **size** 80 ms (10 to 300), **density** 4 (1 to 8), **pitch** 0 st (-24 to 24), **spray** 0.1 s (0 to 1), **width** 0.7 (0 to 1), **freeze** off (off/on), **mix** 0.5 (0 to 1) | left_out, right_out |
| `limiter` | never louder than the limit, and it doesn't distort. last in the chain. everything is 2 ms late. drag in the picture: the line is the limit, and the sound itself is how loud it goes in. a double-click takes one of them back | left, right, **gain** 0 dB (0 to 30), **limit** -0.3 dB (-20 to 0), **release** 80 ms (5 to 1000) | left_out, right_out |
| `phaser` | moves holes through the sound, slowly up and down | in, **rate** 0.3 Hz (0.01 to 10), **low** 300 Hz (50 to 2000), **high** 3000 Hz (500 to 12000), **feedback** 0.4 (-0.95 to 0.95), **mix** 0.5 (0 to 1) | out |
| `pitch_shift` | higher or lower, without changing how long it lasts. best with one voice or instrument at a time | in, **shift** 0 st (-24 to 24), **fine** 0 ct (-100 to 100) | out |
| `reverb` | a room, from small to very large. put it after voices, so there is only one | left, right, **size** 0.6 (0.1 to 1), **time** 2.5 s (0.1 to 30), **damping** 0.4 (0 to 1), **mix** 0.3 (0 to 1) | left_out, right_out |
| `room` | a room with walls that can move, and so can the sound in it. each echo is as late as the way it goes, so when a wall comes closer, the echo from it gets higher, like a car on its way to you. wire an lfo to move, x or y. put it after voices, so there is only one | left, right, move, **width** 7 m (1 to 40), **depth** 11 m (1 to 40), **height** 4 m (1 to 40), **x** 0.3 (0 to 1), **y** 0.75 (0 to 1), **bounce** 0.92 (0 to 0.99), **damping** 0.3 (0 to 1), **slow** 0.1 s (0.005 to 5), **mix** 1 (0 to 1) | left_out, right_out |
| `shaper` | makes the sound dirtier by bending it, and you bend the curve: the two corners are how loud it can be, up and down, and sideways how much it is pushed into them. the dot on the curve makes the corner round or sharp. different corners up and down sound warmer. a double-click takes one of them back. in a container with oversampling it is cleaner | left, right, **drive** 12 dB (0 to 36), **hard** 0.35 (0 to 1), **top** 0.8 (0.05 to 1), **bottom** 0.8 (0.05 to 1), **mix** 1 (0 to 1) | left_out, right_out |
| `split_hits` | splits a sound in two: the hits, like drums and fingers on strings, and the rest, like tones and rooms. added together again, they are the sound as it was. made with wavelets, and listens for what is suddenly louder than it just was, in each octave | left, right, **sense** 0.5 (0 to 1), **length** 60 ms (5 to 500) | left_hits, right_hits, left_rest, right_rest |
| `stretch` | stretches what comes in, while it plays, until it is a cloud. it gets later and later, so when it is memory seconds behind, it goes to what is played now and begins again. it uses a lot of memory: put it after voices. see also paulstretch, for a file | left, right, **stretch** 8 (1 to 1000), **window** 0.2 s (0.02 to 0.7), **memory** 2 s (0.1 to 10), **hold** off (off/on), **wide** 0.5 (0 to 1), **mix** 1 (0 to 1) | left_out, right_out |
| `tape` | like an old tape recorder: it wobbles, gets darker, and is pressed together when it is loud. a little makes things warm, and a lot sounds like something you found in the attic | left, right, **wow** 0.3 (0 to 1), **flutter** 0.2 (0 to 1), **drive** 1.5 (1 to 10), **wear** 0.3 (0 to 1), **hiss** 0 (0 to 1) | left_out, right_out |
| `time_curve` | draw where in the last beats the sound is played from. to the right is the time in the song, and the top is now. further down is longer ago, and the bottom is as long ago as the whole picture is wide. so a line that goes down slowly is slow motion, one that goes up is fast, a jump down plays something again, and one that goes down steeply is backwards. click for a new point, drag it, and a double-click takes it away. the line between two points can be bent, like a tape that stops. the points are on sixteenths, unless you hold shift. there are eight patterns: drag a number to another to copy it | left, right, **beats** 4 (1 to 16), **pattern** 1 (1 to 8), **mix** 1 (0 to 1), **free** on (off/on) | left_out, right_out, back |
| `timeline` | messes up loops, in time with the song: draw blocks in the lanes, and the effect is on inside of them. drag in an empty place for a new one, its right end to make it longer, and the middle to move it. up and down is how much, and the wheel too. a double-click takes it away. click on a name to turn off the lane. with lanes you can do the same with effects of your own. there are eight patterns: click on a number, or drag it to another number to copy it. automate pattern, or let chain play some after each other. a click on random fills all lanes that are on, and a drag there says how much. the die beside a name does it for one lane. with keys, each lane has a key | left, right, **steps** 32 (4 to 64), **beats** 0.25 (0.0625 to 1), **echo_beats** 0.75 (0.125 to 2), **again** 0.5 (0 to 0.95), **room** 2.5 s (0.2 to 20), **peak** 0.5 (0 to 1), **free** on (off/on), **pattern** 1 (1 to 8), **chain** 1 (1 to 8), **keys** off (off/add/only), **first_key** 36 (0 to 127), **key_amount** 0 (0 to 127) | left_out, right_out |
| `vocoder` | makes the tone talk: it gets the shape of the speech, but keeps its own pitch. use a tone with many overtones, like saws, and anything that moves as speech. low detail is softer, high is easier to understand | tone, speech, **detail** 0.7 (0 to 1), **gain** 0 dB (-24 to 24) | out |
| `voice_shape` | makes a tone talk or sing, without being late: the tone gets the shape of the mouth in the speech, and keeps its own pitch. like vocoder, but it hears what a throat does, and makes a hiss for the s and t. turn on hold, and the mouth stays as it is. the best tones have many overtones, like saws | tone, speech, **detail** 0.6 (0 to 1), **size** 0 st (-12 to 12), **hiss** 0.5 (0 to 1), **hold** off (off/on), **gain** 0 dB (-24 to 24) | out |
| `voice_size` | makes the head of a singer smaller or larger, and the pitch stays: a child, a giant, or something between. whisper takes away the voice, and leaves the breath and the words. nothing is late, so you can hear yourself. after pitch_shift, it puts the mouth back | in, **size** 0 st (-12 to 12), **whisper** 0 (0 to 1), **detail** 0.6 (0 to 1) | out |
| `wavelet_crush` | breaks the sound like a file with something wrong in it. it is split into octaves with wavelets, and then each octave can be made of fewer steps, fall out, or play the last piece again, by chance. move sends the octaves up or down to where others should be | left, right, **crush** 0.4 (0 to 1), **lose** 0.15 (0 to 1), **again** 0.15 (0 to 1), **piece** 90 ms (10 to 500), **move** 0 (-4 to 4), **mix** 1 (0 to 1) | left_out, right_out |

## spectrum

| module | what it does | in | out |
|---|---|---|---|
| `from_spectrum` | puts the frequencies together again. it is as late as to_spectrum says, however many modules there are between | *in* | out |
| `spectrum_band` | only what is between low and high is left. much steeper than an ordinary filter | *in*, **low** 200 Hz (20 to 20000), **high** 4000 Hz (20 to 20000), **inside** off (off/on) | *out* |
| `spectrum_morph` | from one sound to another, through what they have in common. in the middle, a frequency has to be in both to be loud | *a*, *b*, **morph** 0.5 (0 to 1) | *out* |
| `spectrum_shift` | moves all frequencies just as many Hz. the overtones don't fit any more, so it sounds like metal and bells. use pitch_shift to change the note | *in*, **shift** 100 Hz (-2000 to 2000) | *out* |
| `spectrum_smear` | each frequency dies away slowly, and by itself. like a room without walls: no echoes, only the tones | *in*, **time** 2 s (0.05 to 20), **mix** 0.5 (0 to 1) | *out* |
| `to_spectrum` | splits a sound into frequencies, for the modules in this group. from_spectrum makes sound of it again. a longer latency gives finer frequencies, and a shorter one follows fast changes better | in | *out* |

## mixing

| module | what it does | in | out |
|---|---|---|---|
| `blend` | from one sound to another: 0 is only a, and 1 is only b. for dry and wet, or two waves | a, b, **blend** 0.5 (0 to 1) | out |
| `gain` | how loud. moves to a new value in about 10 ms, so it doesn't click | in, **gain** 0.5 (0 to 2) | out |
| `mix` | adds up to four signals together | a, b, c, d | out |
| `pan` | one sound, somewhere between left (-1) and right (1) | in, **place** 0 (-1 to 1), mod | left, right |
| `select` | one of four signals, or a mix of two that are beside each other. 1.5 is halfway between a and b... use a slider or steps to choose | a, b, c, d, **which** 1 (1 to 4) | out |
| `volume` | how loud, in dB, for both sides at once. all the way down is silence | left, right, **level** 0 dB (-60 to 12) | left_out, right_out |
| `width` | makes the sound wider, or narrower. 0 is the same in both ears, 1 is as it was | left, right, **width** 1 (0 to 3) | left_out, right_out |

## modulation

| module | what it does | in | out |
|---|---|---|---|
| `amount` | how much something should change something else, like an envelope and the cutoff of a filter. (use gain for the volume) | in, **amount** 1000 (-10000 to 10000) | out |
| `contour` | an envelope like in old synths: it begins fast and slows down on the way up too, so it feels quicker than the ordinary one. with loop on, it starts again and again while the key is down. the note goes on until it is finished | gate, **attack** 0.01 s (0.001 to 10), **decay** 0.3 s (0.001 to 10), **sustain** 0.4 (0 to 1), **release** 0.3 s (0.001 to 10), **loop** off (off/on) | out |
| `envelope` | goes up when the gate opens, down to the sustain level, and to 0 when the gate closes. the note goes on until it is finished | gate, **attack** 0.005 s (0.001 to 10), **decay** 0.3 s (0.001 to 10), **sustain** 0.5 (0 to 1), **release** 0.3 s (0.001 to 10) | out |
| `hold` | keeps the value that comes in, until the clock goes up again. noise into it gives random steps | in, clock | out |
| `lfo` | slow waves, for modulation. shape: 0 sine, 1 triangle, 2 saw, 3 square. between them is a mix | **rate** 1 Hz (0.01 to 20), **depth** 1 (0 to 5000), **shape** 0 (0 to 3) | out |
| `random` | a new random value now and then. smooth = 0 jumps, 1 glides all the way to the next. in voices, every note begins the same | **rate** 4 Hz (0.02 to 50), **smooth** 0 (0 to 1), **depth** 1 (0 to 5000) | out |
| `steps` | eight values, one after the other. a new one each time the clock goes up. lfo with shape 3 can be the clock | clock, reset, **length** 8 (1 to 8), **step1** 0 (-1 to 1), **step2** 0 (-1 to 1), **step3** 0 (-1 to 1), **step4** 0 (-1 to 1), **step5** 0 (-1 to 1), **step6** 0 (-1 to 1), **step7** 0 (-1 to 1), **step8** 0 (-1 to 1), **depth** 1 (0 to 5000) | out, exact |
| `trigger` | one short click each time the gate opens. for things that ring, like resonator | gate, **length** 1 ms (0.05 to 50), **level** 1 (0 to 1) | out |

## tempo

| module | what it does | in | out |
|---|---|---|---|
| `beat_lfo` | slow waves in time with the song. shape: 0 sine, 1 triangle, 2 saw, 3 square. between them is a mix | **beats** 4 (0.0625 to 64), **depth** 1 (0 to 5000), **shape** 0 (0 to 3), **offset** 0 (0 to 1) | out |
| `beat_time` | how long some beats take, in seconds. connect it to the time of a delay. 0.75 is a dotted eighth | **beats** 0.75 (0.03125 to 16) | **time**, **tempo** |
| `chance_filter` | now and then a filter, and another one each time: it takes away the high or the low, keeps a narrow band, or folds the sound until it is rough. it moves up or down until the step is over. the picture shows what comes: another pattern gives other steps. wire cut from a stutter to on, and it is only heard in the steps that are cut up. made after sa_botage in SA_Toolkit2 | left, right, on, **chance** 0.5 (0 to 1), **step** 1 (0.25 to 4), **cutoff** 900 Hz (60 to 8000), **move** 4 (0 to 8), **resonance** 0.6 (0 to 0.95), **low** 1 (0 to 1), **high** 1 (0 to 1), **band** 1 (0 to 1), **fold** 0.5 (0 to 1), **pattern** 1 (1 to 100) | left_out, right_out |
| `clock` | opens a gate in time with the song, for steps, envelopes and triggers. it goes on when the song has stopped | **beats** 0.25 (0.03125 to 16), **length** 0.5 (0.05 to 0.95), **swing** 0 (0 to 0.6) | gate, phase, start |
| `drum_grid` | eight rows with sixteen steps to click in, for drums. each row has its own gate. drag to fill in more at a time. it is in time with the song, and the lowest row is gate1 | **steps** 16 (1 to 16), **beats** 0.25 (0.03125 to 4), **swing** 0 (0 to 0.6), **length** 0.5 (0.05 to 0.95), **free** on (off/on) | gate1, gate2, gate3, gate4, gate5, gate6, gate7, gate8 |
| `lanes` | lanes with blocks that you draw, in time with the song, to turn anything on and off: the mix of an effect, a pitch, a filter. a gate is open inside of a block, as much as the block is high, and a ramp goes from 0 to 1 through it. drag in an empty place for a new one, its right end to make it longer, and the middle to move it. a double-click takes it away. the first lane is at the top. there are eight patterns: click on a number, or drag it to another number to copy it. automate pattern, or let chain play some after each other. a click on random fills all lanes that are on, and a drag there says how much. the die beside a name does it for one lane. with keys, each lane has a key. and it can follow place instead of the song: then one knob goes through all of the blocks, and turns many things at once | **steps** 32 (4 to 64), **beats** 0.25 (0.0625 to 1), **free** on (off/on), **pattern** 1 (1 to 8), **chain** 1 (1 to 8), **tracks** 8 (1 to 8), **follow** song (song/place), **place** 0 (0 to 1), **gates** height (height/open), **ramps** up (up/down/height/stays), **keys** off (off/add/only), **first_key** 36 (0 to 127), **key_amount** 0 (0 to 127) | gate1, gate2, gate3, gate4, gate5, gate6, gate7, gate8, ramp1, ramp2, ramp3, ramp4, ramp5, ramp6, ramp7, ramp8 |
| `sequencer` | a step sequencer to draw in, in time with the song. drag in the large part for the notes, and click below it for on and off. double-click on a note for the lowest. it is also an example of a module with a mouse: and lists of values | **root** 48 (0 to 96), **steps** 16 (1 to 16), **beats** 0.25 (0.03125 to 4), **length** 0.5 (0.05 to 1), **free** on (off/on) | freq, gate, pitch, phase |
| `stutter` | repeats small pieces of the sound now and then, in time with the song. drums love it. each step has a chance to be cut up, and another pattern gives other places. made after sa_botage in SA_Toolkit2 | left, right, **chance** 0.3 (0 to 1), **step** 1 (0.25 to 4), **repeats** 8 (2 to 32), **reverse** 0.2 (0 to 1), **speed** 0.2 (0 to 1), **pattern** 1 (1 to 100), **now** off (off/on) | left_out, right_out, cut |

## analysis

| module | what it does | in | out |
|---|---|---|---|
| `beat` | finds the beat in music that comes in, and how fast it is. it needs some seconds, and goes on by itself in the pauses. for a sound that isn't in time with the song. if it is, use clock | in, **slowest** 75 (40 to 120), **split** 1 (1 to 8), **move** 0 (-0.5 to 0.5) | gate, phase, bpm, time, sure |
| `follower` | how loud the sound is, as a wave for modulation. turn a filter with a drum | in, **attack** 5 ms (0.1 to 200), **release** 100 ms (1 to 2000), **amount** 1 (0 to 5000) | out |
| `hits` | opens a gate each time something begins in the sound, like a drum or a string. so a drum loop can play something else. low and high choose what it listens to: 20 to 150 Hz is the kick, and above 6000 Hz the hihat. about 15 ms late | in, **sensitive** 0.5 (0 to 1), **low** 20 Hz (20 to 20000), **high** 20000 Hz (20 to 20000), **length** 30 ms (5 to 1000), **pause** 80 ms (20 to 1000) | gate, level |
| `pitch` | finds the tone of a sound with one note at a time. it stays on the last one when it gets silent. a leap must last a little before it is believed, because voices are full of short moments that look like another octave. for yodeling, turn steady down | in, **lowest** 60 Hz (30 to 500), **highest** 1000 Hz (200 to 4000), **steady** 80 ms (0 to 500) | freq, sure |
| `rms` | how loud the sound is on average, close to how we hear it. the output is as loud as a square wave that sounds the same | in, **time** 100 ms (5 to 2000) | out |

## math

| module | what it does | in | out |
|---|---|---|---|
| `absolute` | without the minus: -0.5 and 0.5 are both 0.5 | in | out |
| `add` | two signals added together. (mix adds four) | a, b | out |
| `bend` | bends something that goes from 0 to 1, or turns it around so it goes from 1 to 0. drag up and down in the picture: from slow at the start (exponential) to fast at the start (logarithmic). a double-click makes it straight | in, **bend** 0 (-1 to 1), **way** up (up/down) | out |
| `compare` | 1 when a is larger than b, else 0. makes a gate of anything | a, b | out |
| `curve` | bends something that goes from 0 to 1. above 1 it begins slowly, below 1 it begins fast | in, **curve** 2 (0.1 to 10) | out |
| `curve_points` | a curve that you draw: what comes in is how far to the right, from 0 to 1, and the height of the curve there comes out. click in an empty place for a new point, and drag it. drag the line between two points up and down to bend it. a double-click takes a point away, or makes a line straight. after an lfo or a phasor it is a new shape, after an envelope or a knob it changes how it feels, and between a sound and its own level it is a compressor | in, **low** 0 (-20000 to 20000), **high** 1 (-20000 to 20000), **line** bent (bent/soft) | out |
| `divide` | a divided by b. 0 when b is 0 | a, b | out |
| `limit` | never less than low, never more than high | in, **low** 0 (-20000 to 20000), **high** 1 (-20000 to 20000) | out |
| `maximum` | the highest of the two | a, b | out |
| `minimum` | the lowest of the two | a, b | out |
| `multiply` | one signal times another, like a sound and an envelope | a, b | out |
| `round` | to the nearest step. 1 gives whole numbers | in, **step** 1 (0.001 to 1000) | out |
| `scale` | from one range to another, like pressure from 0 to 1, to detune from 0.1 to 0.3. the range can also be turned around: high can be less than low | in, **from_low** 0 (-20000 to 20000), **from_high** 1 (-20000 to 20000), **to_low** 0 (-20000 to 20000), **to_high** 1 (-20000 to 20000) | out |
| `smooth` | makes steps and fast changes slower, like the values from a midi controller | in, **time** 20 ms (1 to 5000) | out |
| `subtract` | a minus b | a, b | out |

## controls

| module | what it does | in | out |
|---|---|---|---|
| `button` | 1 while it is held down, then 0. connect it to a gate | **down** off (off/on) | **out** |
| `dial` | a knob that draws itself. copy it, and draw your own: "face gfx" makes the picture something that can be turned | **value** 0.5 (0 to 1) | **out** |
| `knob` | a knob in the graph. connect it to params in other modules, as many as you want | **value** 0.5 (0 to 1), **low** 0 (-20000 to 20000), **high** 1 (-20000 to 20000) | **out** |
| `meter` | shows how loud something is, from -60 dB to 0 dB. it is red when it is too loud | in | out |
| `number` | a number. click on it to type another one | **value** 0 (-20000 to 20000) | **out** |
| `onoff` | 1 when it is on, 0 when it is off | **on** off (off/on) | **out** |
| `range` | a slider with two ends, to choose from where to where: which frequencies, how far something moves, or which steps. drag an end, or the middle to move both. a double-click makes it as wide as it can be. low and high are the two numbers, and out is a place between them: connect something that goes from 0 to 1 to in, like an xy_pad or an lfo | in, **from** 0.25 (0 to 1), **to** 0.75 (0 to 1), **lowest** 20 (-20000 to 20000), **highest** 20000 (-20000 to 20000), **kind** frequency (straight/frequency/whole) | out, **low**, **high**, **middle** |
| `slider` | the same as knob, but looks like a slider | **value** 0.5 (0 to 1), **low** 0 (-20000 to 20000), **high** 1 (-20000 to 20000) | **out** |
| `xy_pad` | a pad to drag in, like on a touch screen: x is to the right, and y is up. the gate is open while you hold it, or connect a wire to x and y to move the dot with something else. choose path, and it moves by itself along the points that you put there, in time with the song or in seconds: click in an empty place for a new point, drag them, and a double-click takes one away | **x** 0.5 (0 to 1), **y** 0.5 (0 to 1), **play** hand (hand/path), **let_go** stays (stays/middle), **clock** song (song/seconds), **beats** 8 (0.25 to 64), **seconds** 4 s (0.05 to 60), **way** around (around/back), **pace** even (even/points), **round** 1 (0 to 1), **glide** 10 ms (0 to 2000), **free** on (off/on) | x_out, y_out, gate |

## look

| module | what it does | in | out |
|---|---|---|---|
| `chart` | a value that moves: draws where it has been. for envelopes, lfos, and everything else that changes. after notes each note has its own, so it begins again with every key. history.mod goes on | in, **low** 0 (-20000 to 20000), **high** 1 (-20000 to 20000), **time** 4 s (0.5 to 60) | out |
| `gallery` | everything in the unit gfx, to look at and copy from. click for the next page | **page** 1 (1 to 6) |  |
| `history` | a value that moves, all the time. like chart, but it goes on when a new note comes, and shows the note that was played last | in, **low** 0 (-20000 to 20000), **high** 1 (-20000 to 20000), **time** 4 s (0.5 to 60) |  |
| `needle` | a meter with a needle, as on old mixers. it is as slow as they were, so it shows how loud something sounds, and not the peaks. the lamp is for those | in, **zero** -14 dB (-30 to 0) | out |
| `picture` | shows a picture from a file. it can be turned, made larger or smaller, and see-through, by wires or knobs. with frames, it is a film: a file with all of the frames below each other, or beside each other | **turn** 0 (-1 to 1), **size** 1 (0 to 4), **alpha** 1 (0 to 1), **film** 0 (0 to 1), **count** 1 (1 to 256) |  |
| `plasma` | colors that move with the sound. each pixel is calculated by the module itself, see gfx_pixels | in, **size** 1 (0.2 to 5), **speed** 1 (0 to 5), **color** 0 (0 to 1) | out |
| `round_wave` | the last bars of the sound, around a circle, in time with the song. the hand shows where we are, and the beats are lines from the middle. what is marked gets another color: wire cut from a stutter to mark. made after sa_botage in SA_Toolkit2 | left, right, mark, **beats** 4 (1 to 16), **zoom** 1 (0.1 to 20) |  |
| `scope` | shows the wave. it waits until the wave goes up through 0, so it stands still | in, **time** 20 ms (1 to 200), **zoom** 1 (0.1 to 20) | out |
| `show_value` | shows a number: what a wire has right now, and the lowest and highest in the last seconds. for finding out what happens | in, **time** 2 s (0.2 to 20) | out |
| `spectrum` | shows which frequencies there are, from 20 Hz to 20000 Hz. the top is 0 dB, and the bottom -90 dB | in | out |
| `waterfall` | which frequencies there are, as a landscape. the newest is in front, and it moves away. drag it to look from another side | in, **turn** 0.08 (-0.5 to 0.5), **tip** 0.35 (0 to 1), **color** 0.55 (0 to 1) | out |

## containers

| module | what it does | in | out |
|---|---|---|---|
| `clean_drive` | drive for left and right, without the harsh tones it makes when the sound is bright. everything in here runs 4 times as fast | left, right, **drive** 2 (1 to 50) | left_out, right_out |
| `expression` | play it with feeling: the mod wheel gives vibrato. on keyboards where each finger can move (mpe, like push 3), press harder for louder and brighter, and slide for brighter or darker. put freq between the notes and everything that has a pitch, and left and right last in the voice | **freq** 440 Hz (1 to 20000), left, right, **vibrato** 40 (0 to 100), **rate** 5.5 Hz (0.1 to 12), **press** 6 dB (0 to 24), **slide** 12 dB (0 to 24) | **out**, **wheel**, left_out, right_out, pressure, moved |
| `stereo_ladder` | the warm filter, for left and right at once, with the same knobs | left, right, **cutoff** 1000 Hz (20 to 18000), **resonance** 0.3 (0 to 1), **drive** 1 (0.25 to 8), mod | left_out, right_out |
| `two_saws` | a fat oscillator: two saws, one of them a little out of tune | **freq** 110 Hz (20 to 10000), **detune** 8 (-100 to 100), fm | out |
