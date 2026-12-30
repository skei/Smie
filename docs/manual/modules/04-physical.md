# physical

Instruments that are calculated, and not recorded: air in a pipe, hair on a string, a skin with 784 points. Nothing here is a sample. That means that they answer to what you do, also when you do something wrong, and that you can build instruments that can't exist.

Most of them come from the Synthesis ToolKit (STK) by Perry Cook and Gary Scavone, which has taught this to a generation of students. The names of the pins are changed so they say what they do.

**How to play them.** The ones you blow or bow don't have a gate. They have a `breath`, a `speed` or a `bow`, which goes from 0 to 1, and that is *how hard, right now*. Give it an envelope, and it is played by the keys. Give it the mod wheel, pressure or a breath controller, and it is alive. Many of them make no tone below about a half, and that is not a mistake. Try to play a real clarinet.

**Two kinds.** Whole instruments, like `clarinet`, and the parts they are made of: `reed`, `bow`, `lips`, `jet` and `pipe`. With the parts you make a loop: a reed that opens and closes for the pipe, and a pipe that opens and closes the reed. Put anything else into that loop, and it is an instrument nobody has heard.

**Keep in mind.** The note must live as long as the sound does. An envelope after it, or before it, does that. And these can be moody: some knobs make them jump to another tone, or stop. It is a part of the charm.

## clarinet
@setup notes.freq > clarinet.freq; notes.gate > envelope.gate; envelope.out > scale.in; scale.out > clarinet.breath; clarinet.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.05 envelope.sustain=0.9 envelope.release=0.1 scale.to_high=0.9 gain.gain=0.5
A pipe with a reed at one end. The pipe is closed there, and that is why a clarinet has almost only every second overtone, and sounds hollow.

Below a breath of about 0.5 there is only air. Somewhere above it the reed begins to swing, and from there more breath is louder and brighter. So move the breath between 0.6 and 1 while it plays, and it is a musician.

- `stiff` is the reed: soft ones start easily, and stiff ones need more air but have a stronger tone.
- `noise` is the air you hear beside the tone. A little is enough.
@more stk clarinetphysics waveguide

## saxophone
@setup notes.freq > saxophone.freq; notes.gate > envelope.gate; envelope.out > saxophone.breath; saxophone.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.06 envelope.sustain=0.9 envelope.release=0.1 gain.gain=0.5
A pipe with a reed somewhere *along* it, instead of at the end. No real saxophone looks like that, but it does what a cone does, with less to calculate.

`place` is where the reed is. In the middle it is hollow, and nearer an end it jumps to higher tones. Move it while it plays, with a slow `lfo`: that alone is a solo.

See `examples/instruments/saxophone`, with a `bottle` an octave below.
@more stk saxophonephysics

## flute
@setup notes.freq > flute.freq; notes.gate > envelope.gate; envelope.out > flute.breath; flute.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.08 envelope.sustain=0.85 envelope.release=0.15 gain.gain=0.5
A stream of air that hits an edge, and goes in and out of the pipe. `jet` is how long the air uses from the mouth to the edge, and it is the most interesting knob: move it, and the flute jumps to other tones, as when you blow too hard.

**Try this**

- Breath from an envelope with a small `lfo` added, about 5 Hz. Flutes have their vibrato in the loudness, not in the pitch.
- More `noise`, and a `reverb` with a time of 5 s: a wooden flute in a valley.
@more stk flutephysics

## bottle
@setup notes.freq > bottle.freq; notes.gate > envelope.gate; envelope.out > bottle.breath; bottle.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.1 envelope.sustain=0.8 envelope.release=0.2
A bottle that you blow across. With a little breath it is mostly air, and then it begins to sing. `glass` is how clean the tone is: 1 is an expensive bottle, and 0 a paper bag.

It is very soft, close to a sine, so it is good under other things. In physics this is a Helmholtz resonator, the same that makes a car hum when one window is open.
@more helmholtz stk

## brass
@setup notes.freq > brass.freq; notes.gate > envelope.gate; envelope.out > brass.breath; brass.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.05 envelope.sustain=0.8 envelope.release=0.1
A trumpet or a trombone: two lips that swing, and a pipe that they swing against.

- `lips` makes the lips tighter or looser than the tone. A real player has only three valves, and gets all the other notes this way: the tone holds on, and then it jumps.
- `slide` changes the pipe without moving the lips, like the slide on a trombone. A wire from an `envelope` with a small `amount` gives the classic fall at the end.
- Hard notes should be brighter: `velocity` into how high the breath goes.
@more stk brassphysics

## bowed_string
@setup notes.freq > bowed_string.freq; notes.gate > envelope.gate; envelope.out > bowed_string.bow; bowed_string.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.3 envelope.sustain=0.7 envelope.release=0.2
A string with a bow. The hair holds the string and pulls it along, until it slips, and then catches it again, some hundred times a second. The German scientist Hermann von Helmholtz saw this in a microscope in the 1860s.

- `bow` is how fast it moves. A slow attack starts softly, and a fast one bites.
- `pressure`: little is thin and full of air, and much scratches.
- `place` is where on the string. Close to 0 is at the bridge, glassy and thin. Players call it *sul ponticello*.
- `body` is the wooden box around it.

**Try this**

- Two of them, 5 cents apart, each with its own slow `random` to `pressure`. Two players in a room.
@more stk bowedstring

## bowed_bar
@setup notes.freq > bowed_bar.freq; notes.gate > envelope.gate; envelope.out > bowed_bar.speed; bowed_bar.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.5 envelope.sustain=0.8 envelope.release=3 
A bar of metal, a wine glass or a singing bowl, with a bow or a wet finger. `kind` chooses which, also between them. It needs a little time to begin, and that is what gives away that a finger is on it.

Without a bow it can be hit, with `gate`. Do both: hit it softly, and then keep it going.

See `examples/instruments/glass`.
@more glassharmonica singingbowl stk

## string_pair
@setup notes.freq > string_pair.freq; notes.gate > string_pair.gate; notes.velocity > string_pair.hard; notes.gate > envelope.gate; string_pair.left > vca:multiply.a; string_pair.right > vca2:multiply.a; envelope.out > vca.b; envelope.out > vca2.b; vca.out > audio_out.left; vca2.out > audio_out.right
@set envelope.sustain=1 envelope.release=0.3
Two strings side by side, a little out of tune with each other, like a mandolin or a twelve-string guitar.

- `apart` is how far out of tune, in cents.
- `place` is where it is plucked. Move it while it rings, and you hear something that a guitar can't do.
- `hard` is a finger or a pick.
- `buzz` makes the string shorter when it swings one way, because it lies against something. That is a sitar. A little is a cheap banjo.

See `examples/instruments/banjo`, where it sits on a `skin`.
@more stk sitar

## skin
@setup notes.freq > skin.freq; notes.gate > skin.gate; notes.velocity > skin.hit; notes.gate > envelope.gate; skin.out > vca:multiply.a; envelope.out > vca.b; vca.out > audio_out.left
@set envelope.sustain=1 envelope.release=1.5
A drum skin: a net of 784 points that pull at each other. What you see in the picture is the skin itself, calculated. Click to hit it there, and drag to choose where the keys hit.

- `shape` 1 is square, and more is long and narrow. The longer it is, the more it sounds like a string.
- `bend` makes the tone higher while it moves a lot, which is the *doing* in a tom.
- `hard` is a hand or a stick. In the middle it is deep, and near the edge it rings.
- `in` pushes the skin with any sound. Another drum, a voice, a bow.

**Good to know**

- It is one of the heaviest modules. Put it in a graph with 4 to 8 voices, or play it with one.

See `examples/instruments/skin` and `examples/instruments/banjo`.
@more membrane mesh

## cymbal
@setup notes.freq > cymbal.freq; notes.gate > cymbal.gate; notes.velocity > cymbal.hit; notes.gate > envelope.gate; cymbal.out > vca:multiply.a; envelope.out > vca.b; vca.out > gain.in; gain.out > audio_out.left
@set envelope.sustain=1 envelope.release=4 
A thin plate of metal, with 24 tones that don't fit together. `spread` is how far it is between them: close together is a gong, and far apart a small splash.

It has an `early:` part, so it can be in a loop. Together with `bow` it screams: from `out` to `string` in the bow, and from the bow to `in`. See `examples/instruments/cymbal`, and be careful with your ears.
@more cymbal

## shaker
@setup clock.gate > shaker.gate; shaker.out > gain.in; gain.out > audio_out.left
@set clock.beats=0.25 clock.swing=0.2
Things that rattle: small objects that hit each other by chance, inside something that rings. There are eighteen kinds, from maraca and tambourine to coins in a mug, footsteps in gravel and water that drips.

Each time the gate opens it is shaken once. What comes in to `move` shakes it all the time: put an `lfo` there and it is a hand, or a drum loop and it rattles along.

- `many` is how many objects, and `ring` how long they go on, both compared to usual. One coin, or a truck full of them.
- `tune` moves the ringing. A tambourine two octaves down is a chain in a cellar.

After PhISEM, by Perry Cook, 1997.
@more phisem

## whistle
@setup notes.freq > transpose.freq; transpose.out > whistle.freq; notes.gate > envelope.gate; envelope.out > whistle.breath; whistle.out > gain.in; gain.out > audio_out.left
@set transpose.semitones=24 envelope.attack=0.03 envelope.sustain=0.9 envelope.release=0.1 gain.gain=0.3
A whistle with a pea in it, like the ones judges have. The pea flies around, and each time it passes the hole it closes it a little.

With little air the pea lies still, and it is a bird. `weight` is how fast the pea goes around, and `place`, one of the outputs, is where it is right now, so other things can follow it.

See `examples/instruments/whistle`.
@more stk

## vocal_cords
@setup notes.freq > vocal_cords.freq; notes.gate > envelope.gate; envelope.out > vocal_cords.breath; vocal_cords.out > vocal_tract.in; vocal_cords.hiss > vocal_tract.air; vocal_tract.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.08 envelope.sustain=0.8 envelope.release=0.15 vocal_cords.tense=0.5
What makes the sound in a throat. Alone it only buzzes. It is made for `vocal_tract`, but any filter will do.

- `tense` goes from soft and dark to loud and bright. It is what a singer changes when they go from a lullaby to a shout.
- `air` is whisper. At 1 there is nothing else.
- `human` makes it a little out of tune, all the time. Turn it to 0 once, and you hear at once why it is there.
- `hiss` is only the air, and goes to `air` in `vocal_tract`.
@more vocalfold lfmodel

## vocal_tract
@setup notes.freq > vocal_cords.freq; notes.gate > envelope.gate; envelope.out > vocal_cords.breath; vocal_cords.out > vocal_tract.in; vocal_cords.hiss > vocal_tract.air; vowel_shape.tongue > vocal_tract.tongue; vowel_shape.height > vocal_tract.height; vowel_shape.lips > vocal_tract.lips; lfo.out > vowel_shape.move; vocal_tract.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.08 envelope.sustain=0.8 envelope.release=0.15 lfo.rate=0.3 lfo.depth=2 vowel_shape.vowel=2
@knobs no
A throat, a mouth and a nose, as a row of short pipes. Drag in the picture: the tongue, the lips to the right, and the nose at the top.

Put `vocal_cords` into it, and it sings. Put a saw into it, a guitar or a whole song, and that sings.

- `tongue` and `height` are where the tongue is highest, and how close to the roof of the mouth. `lips` 0 is closed, as in *m*. Close them and open them, and it says *ma*.
- `nose` opens the way up there. With closed lips it hums.
- `size` 1 is a grown man, 17.5 cm. Children are smaller, and giants are larger.
- `noise` is the hiss where it is narrow: with the tongue almost closing the mouth, it says *s* and *sh*.

The idea of a mouth that you drag in is from *Pink Trombone* by Neil Thapen, a web page that everybody should have open for five minutes. See `examples/instruments/mouth` and `examples/instruments/singer`.
@more pinktrombone vocaltract formant

## vowel_shape
@setup lfo.out > vowel_shape.move; notes.freq > vocal_cords.freq; notes.gate > envelope.gate; envelope.out > vocal_cords.breath; vocal_cords.out > vocal_tract.in; vowel_shape.tongue > vocal_tract.tongue; vowel_shape.height > vocal_tract.height; vowel_shape.lips > vocal_tract.lips; vocal_tract.out > gain.in; gain.out > audio_out.left
@set lfo.rate=0.5 lfo.depth=1 vowel_shape.vowel=1
@hide vocal_tract
Where the tongue and the lips are for the vowels, for `vocal_tract`: 0 a, 1 e, 2 i, 3 o, 4 u, and what is between them. So one number says what is sung.

`move` is added to it. A slow `random` makes it mumble, `steps` make it say the same nonsense again and again, and the mod wheel lets you speak with your hand. `clear` is how much it takes the trouble: at 0 all the vowels are the same tired *uh*.
@more vowels

## pipe
@setup notes.freq > pipe.freq; notes.gate > envelope.gate; envelope.out > scale.in; scale.out > reed.breath; pipe.out > reed.back; reed.out > pipe.in; pipe.out > gain.in; gain.out > audio_out.left
@set pipe.part=0.5 pipe.bounce=-0.95 envelope.attack=0.05 envelope.sustain=0.9 envelope.release=0.1 scale.to_high=0.9
A pipe, or a string: what goes in comes out at the other end, a little later. That is all it is, and it is what makes everything in this group. It is made for loops, so it needs no `delay1`.

- `part` is how much of a period the way through is. A flute is 1, and a pipe that is closed at one end, with a reed, is 0.5.
- `bounce` is how much is left when it comes out. Below 0 it is turned upside down, as in an open end.
- `bright` is what gets lost on the way.

**Try this**

- Put a second `pipe` in the same loop, tuned a little differently: `examples/instruments/reeds`.
- Put `drive`, `ring modulation` with a `multiply`, or a short `reverb` in the loop. Turn the last volume down first.
@more waveguide pasp

## reed
@setup notes.freq > pipe.freq; notes.gate > envelope.gate; envelope.out > scale.in; scale.out > reed.breath; pipe.out > reed.back; reed.out > pipe.in; pipe.out > gain.in; gain.out > audio_out.left
@set reed.stiff=0.5 pipe.part=0.5 pipe.bounce=-0.95 envelope.attack=0.05 envelope.sustain=0.9 envelope.release=0.1 scale.to_high=0.9
A thin piece of wood that lets air into the pipe. The pressure in the pipe moves it: `back` is what comes back from there, and `out` goes in again. `stiff` and `open` are the choice of reed, and clarinet players have whole boxes of them and complain about each one.

Alone it is only a strange shape. In the loop it is alive.
@more clarinetphysics pasp

## jet
@setup notes.freq > sine.freq; sine.out > jet.in; notes.gate > env2:envelope.gate; env2.out > scale.in; scale.out > jet.push; !voice jet.out
@set scale.to_high=3 env2.decay=0.8 env2.sustain=0.3
The air from the mouth, that goes in and out of the hole in a flute. It bends the sound like x*x*x - x. In a loop with a `pipe` it is a flute, and in the picture it is something quite different: a distortion, because a formula doesn't know what it was made for.

`push` is how hard. Up to about 1 it is soft, and above that it folds over.
@more flutephysics waveshaper

## lips
@setup notes.freq > lips.freq; notes.freq > pipe.freq; notes.gate > envelope.gate; envelope.out > lips.breath; pipe.out > lips.back; lips.out > pipe.in; pipe.out > gain.in; gain.out > audio_out.left
@set envelope.attack=0.05 envelope.sustain=0.8 envelope.release=0.1 pipe.bounce=0.85
The lips on a trumpet. They swing at a frequency of their own, and open for the air. In the loop they fight with the pipe about which tone it should be, and the pipe usually wins. Tune the lips away from the pipe with a `transpose`, and you hear the fight.
@more brassphysics

## bow
@setup notes.freq > pipe.freq; notes.gate > envelope.gate; envelope.out > bow.speed; pipe.out > bow.string; bow.out > pipe.in; pipe.out > gain.in; gain.out > audio_out.left
@set pipe.bounce=0.98 pipe.bright=5000 envelope.attack=0.2 envelope.sustain=0.7 envelope.release=0.2 gain.gain=1
The hair of a bow. It looks at how fast the string moves (`string`), and pulls it along until it slips. What it bows on is up to you: a `pipe` is a string, and a `cymbal` or a `skin` is something else. See `examples/instruments/cymbal`.

- `pressure` as on `bowed_string`.
- `rough` helps the tone to begin.
@more bowedstring stickslip
