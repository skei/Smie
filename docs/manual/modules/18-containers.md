# containers

A container is a graph in a box, with pins of its own. In Reaktor it is called a macro, in Pure Data a subpatch, and in SynthEdit a container too. Make one from the modules you have selected with *Ctrl+G*, open it with a double-click, and save it as a file to use again.

These seven come with Smie. They are ordinary graph files in the folder `containers`, and a container that you save ends up beside them in the list. What you put into your graph is a *copy*, so a project never changes because a file did.

A container costs nothing. It is gone before the code is made. But it can have some things that a loose module can't: *oversampling*, an *on* that saves the work when it is off, a list to *choose* which one of the modules inside is on, many *copies* of what is inside, and blocks for which effect comes first.

## expression
@setup notes.freq > expression.freq; expression.out > saw.freq; notes.gate > envelope.gate; saw.out > vca:multiply.a; envelope.out > vca.b; vca.out > expression.left; expression.left_out > gain.in; gain.out > audio_out.left
@set gain.gain=0.3
@knobs no
Play it with feeling. The mod wheel gives vibrato, and on keyboards where each finger can move, press harder for louder and brighter, and slide for brighter or darker.

Put `freq` between the notes and everything that has a pitch, and `left` and `right` last in the voice. That is all, and the instrument answers like people expect an instrument to do. It is in 22 of the examples.

`wheel`, `pressure` and `moved` come out too, for whatever else should follow.
@more mpe vibrato

## two_saws
@setup notes.freq > two_saws.freq; !voice two_saws.out
@knobs no
A fat oscillator: two saws, one of them a little out of tune. Open it to see how a container is made. It is the smallest one that is any use.

## stereo_ladder
@setup !fx stereo_ladder
@knobs no
@set stereo_ladder.cutoff=1200 stereo_ladder.resonance=0.6
The warm filter, for left and right at once, with the same knobs. Most modules with one input can be made stereo like this: two of them in a container, and the pins of the container connected to both.

## clean_drive
@setup !fx clean_drive
@knobs no
@set clean_drive.drive=5
`drive` for left and right, without the harsh tones it makes when the sound is bright. Everything in here runs 4 times as fast. Open it, look in the inspector under *Oversampling*, and then do the same with your own.
@more oversampling

## choice
@knobs no
An empty container that chooses one of the modules you put in it. Open it, and put in two or more that do the same job in different ways: oscillators, filters, or kinds of distortion. They are connected by themselves, and the list has their names. Only the one that is chosen runs.

## order
@knobs no
An empty container for effects that can come in any order. Open it, and put in two or more. They are connected by themselves, and each of them gets a block. Drag the blocks to choose which one comes first, also while it plays.

See [[In any order]].
@more signalchain

## unison
@setup notes.freq > unison.freq; notes.gate > envelope.gate; unison.left > ladder.in; ladder.out > multiply.a; envelope.out > multiply.b; multiply.out > gain.in; gain.out > audio_out.left
@knobs no
@set ladder.cutoff=2500 gain.gain=0.3
Seven saws at once, a little out of tune, from left to right. `copies` is how many of them, `cents` how far out of tune, and `width` how wide. `saws` sounds almost the same and costs less, but this one can be opened: put a `pulse`, a `string` or a `wavetable` where the saw is, and there are seven of that.

See [[Many of the same]].
