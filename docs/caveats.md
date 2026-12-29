# Good to know: the limits, and why they are there

Nothing here is a bug. These are choices, or things that cost more than they give. What to do about each one is in the last column.

## Time

| what | why | what to do |
|---|---|---|
| a sound that is split inside of a graph can come out at two different times, when only one half goes through a late module like `octaves` or `limiter` | the *whole* graph is lined up with the other tracks, because Smie tells the DAW how late it is. Inside of the graph nothing is moved, because a delay you didn't ask for would also change loops and echoes | put a `delay` on the other half. How late a module is, is in the line `latency` at the top of it, or in the inspector if you can choose it |
| a param that is moved by a signal comes up to 64 samples late, about 1 ms, and moves in steps | a param is calculated once for each small block, and not for each sample. That is what makes large graphs fast | use a module that has a signal input for it. For steps you can hear, `smooth 0.01` on the param |
| a loop needs a `delay1` or a `delay` in it | a sound can't be ready before it is calculated. The least it can wait is one sample | Smie offers to put one in when you connect the last wire. For a filter with feedback, that one sample matters for high tones: *Oversampling* on a container makes it shorter |
| `pitch` can be a moment late when you leap an octave, and can still be wrong now and then | a voice that creaks, or has a loud overtone, looks like another octave for a short time. So it waits, to see if the leap lasts | turn `steady` down for yodeling, and up for a rough voice. `lowest` and `highest` help too, when you know where the voice is |
| modules that work on frequencies or octaves are late, from 10 to 100 ms | to know how low a tone is, one has to hear some of it. Better hearing takes longer | choose the latency in the inspector. Short for playing, long for mixing |

## Sound

| what | why | what to do |
|---|---|---|
| nothing gets louder than 12 dB over the top, and if a sound goes completely wrong, it is silent for a moment and begins again | an echo that feeds itself more than it loses grows without end, and a module with a mistake can send anything. It is for your ears and your speakers. Exported plugins do it too | turn the feedback below 1. In *Knobs*, *From and to* can stop the knob before that |
| many notes at once can be louder than 0 dB | each note is as loud as when it is played alone, so a chord is louder than a note, like on a piano. The DAW has room for it on a track, but not on the way out | turn it down, or put `limiter` after `voices` |
| some instruments use a lot of the processor, like `skin`, and `string_pair` in a loop with it | they calculate how a real thing moves, 784 points on the skin, for each sample and each note | click on the background of the graph, and choose fewer voices in the inspector |

## Knobs

| what | why | what to do |
|---|---|---|
| on the front, the mouse only changes things that are knobs, also inside of the pictures | the DAW must know about everything that changes, or it can't save it, undo it or automate it | make it a knob, in the inspector |
| Smie in the DAW has 32 knobs, 8 outputs and one sidechain, always | a DAW wants to know what a plugin has before it is opened, and doesn't like it when that changes | export the graph. That plugin has exactly what is in it |
| when a plugin is given away, its *id* can't change | the id is how the DAW finds it in old songs | give it a name and an id you like first |

## Files

| what | why | what to do |
|---|---|---|
| a sound file outside of `sounds/` is remembered by where it is. If it is moved, it is gone | copying it into each song would make them very large | put your own in `sounds/`, or in a folder you never move. An exported plugin has the ones from the graph inside |
| a sound you choose in an exported plugin is also remembered by where it is | the same. If the file is gone, the plugin uses the one that is built in | keep the file, or export the graph with it |

## Trust

| what | why | what to do |
|---|---|---|
| a module can do anything that a program can do. So can an extension | they are C, and become real machine code. That is why they are fast, and why you can use any library | only use modules, graphs and extensions from people you trust, like with other programs. A graph is only a list of modules, wires and values, so it is the modules to look at |

## The machine

| what | why | what to do |
|---|---|---|
| Smie needs `gcc` where it runs, but exported plugins don't | each time you change the graph, it is compiled. A small language of its own would be slower, and one more thing to learn | `sudo apt install gcc` |
| only Linux, and windows are X11 | that is what it is made and tested on. With Wayland it goes through XWayland, which nearly all desktops have | |
| a plugin you export on a new Linux may not start on an old one | it uses the C library of the machine where it is built, and an old one doesn't have what is new | build on the oldest one you want it to work on, or see `RELEASE=1` in [../BUILD.md](../BUILD.md) |
| `build/smie` only plays through JACK or PipeWire | all Linux programs for music can use them, and they can connect programs to each other | |
