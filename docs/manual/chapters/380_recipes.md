# Things to build

{^recipes}{^ideas}These go from a well-known synth to things that don't have a name. Build them from an empty graph, and not from the file, at least the first ones. It is slower, and that is the point. Every one of them is also in `docs/manual/recipes/`.

What to look for is in the text: *why* it sounds as it does. Then change one thing at a time, and break it.

!recipes

## More ideas, without pictures

{^ideas!more}

- **Everything into everything.** Take any two examples, and put the graph of one in a container in the other. Ctrl+C and Ctrl+V work between them.
- **A synth of your own voice.** `sampler` with one word you have said, `loop` on, and `freq` from the keys. Then `paulstretch` with the same file.
- **Play the room.** `convolution` with something that isn't a room: a spoken word, a gong, a car door.
- **The wrong tool.** `pitch` listening to drums, and a `saw` that plays what it thinks it hears. `beat` listening to speech.
- **An lfo with a memory.** `delay1` and `random` in a loop with `add`: a value that wanders, and never jumps.
- **Two clocks.** One with `beats` 0.75 and one with 1, each with its own `string`. Then 5 and 7.
- **Upside down.** `scale` with high and low turned around, wherever an envelope is used. The filter closes when you play, and opens when you stop.
- **A tuning fork for a mix.** `resonator` on the whole track, tuned with `last_note`, very softly. The song hums along with itself.
- **Broken on purpose.** `integrate` in a loop. Or `hold` with a clock at 50 Hz. Or `phase_shift` with the sound itself as `mod`.
- **Nothing but `delay1`, `multiply` and `add`.** All filters in the world are made of these three. See how far you get, and then open `filter` with Enter.
- **Slow things.** Everything that moves in a second can also move in ten minutes. A piece can be one graph, and one note.
