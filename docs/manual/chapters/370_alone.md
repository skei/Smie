# Smie without a DAW

{^standalone}{^JACK}{^PipeWire}`build/smie` is a program of its own. It plays through JACK, or through PipeWire, which can do the same. Nearly all desktops have PipeWire now, and then there is nothing to set up.

    build/smie                          goes on where you were
    build/smie --config smie_synth      a synth, and a piano to play it with

It is the best place for writing modules: if one of them crashes, it is only Smie that goes down, and not an evening's work in the DAW.

## The menu Sound

{^menu Sound}
- **Sound out** and **Sound in** have your sound cards, and other programs. The outputs are connected to the first sound card at the start. The inputs are not connected to anything, because a microphone and a speaker could begin to howl.
- **MIDI in**: all keyboards are connected from the start, also those that come later. **MIDI out** is where `note_out` goes.
- **Play** (Space) and **Tempo**. There is no DAW to follow, so Smie has a small transport of its own, in the toolbar. The wheel changes the tempo too.
- **Follow JACK**: play and stop together with the other programs in JACK, and use their tempo.
- **Knobs on the keyboard**: which 8 knobs they turn, and learning a new keyboard. See [[Knobs on your keyboard]].

What you choose is remembered, and connected again the next time, also if the sound card comes later.

## With other programs

{^qpwgraph}{^connections}Smie has these ports in JACK: `in_left`, `in_right`, `side_left`, `side_right`, `out_left`, `out_right` and more outputs if the graph uses them, `midi_in` (one for each keyboard) and `midi_out`. Connect them with a program like qpwgraph, Helvum, Carla or QjackCtl.

`build/smie --ports` shows what there is on your machine.

If a session manager does this for you, tell Smie to leave it alone: `build/smie --no-connect`.

## Several at the same time

{^session}{^--session}

    build/smie --name Bass --config smie_synth --session bass.session
    build/smie --name Drums --config smie_synth --session drums.session

`--name` is what each is called in JACK. `--session` is the file where it remembers what is open, so they don't get mixed. It is saved every ten seconds, when Smie is closed, and when it gets one of these signals from a script or a session manager:

| signal | what Smie does |
|---|---|
| `SIGUSR1` | saves |
| `SIGTERM`, `SIGINT` | saves, and stops |

So a small shell script can be your whole studio.

## How fast

The size of the blocks is decided by JACK or PipeWire. In PipeWire you can ask for a smaller one: `PIPEWIRE_LATENCY=128/48000 build/smie`. Smie itself always works with pieces of 64 samples or less inside, so the sound is the same whatever the size.

# Only for playing

{^players}![A list, and the front of the one you choose](windows/player_synth.png)

**Smie Player** (effects) and **Smie Player Synth** (instruments) have a list to the left, and the front of the one you choose. Nothing can be broken here.

- *Previous* and *Next* go through the list, and so do Page Up and Page Down. On keyboards with buttons for it, those do it too.
- *Presets* are the ones in each graph.
- It shows your own graphs first, and then the examples. Make a folder in `graphs/` for each concert.
- Turn the knobs as you like, and *Save as* makes a new graph of it. The old one stays as it was.
- On a keyboard with knobs, they turn the 8 that have a small number beside them, and buttons go to the next 8.

**On a stage.** A few pieces of advice from those who have been there: open each graph once before the concert, so you know it works. Export the ones you depend on. And use a small computer with nothing else on it.
