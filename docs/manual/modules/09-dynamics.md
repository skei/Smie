# dynamics

So far there is only one here. The things you would look for under this name, `compressor`, `gate` and `limiter`, are among the *effects*.

## split_hits
@setup audio_in.left > split_hits.left; audio_in.right > split_hits.right; split_hits.left_hits > hits:mix.a; split_hits.left_rest > quiet:gain.in; quiet.out > hits.b; hits.out > audio_out.left; split_hits.right_hits > hits2:mix.a; split_hits.right_rest > quiet2:gain.in; quiet2.out > hits2.b; hits2.out > audio_out.right
@set quiet.gain=0.3 quiet2.gain=0.3
Splits a sound in two: the hits, like drums and fingers on strings, and the rest, like tones and rooms. Added together again, they are the sound as it was.

It listens in each octave for what is suddenly louder than it just was, and it doesn't care *how* loud. So it works the same on a soft passage and on a loud one, where a compressor or a gate would need a new threshold.

**Try this**

- The rest at 0.3, as in the picture: a loop gets dry and close. The other way around, and it is only the room.
- A `reverb` on the hits only. Or on the rest only, so the drums stay clear.
- `drive` on the rest: the drums stay clean, and the band is on fire.

`sense` is how little it takes to be a hit, and `length` about how long a hit is.

See `examples/effects/octaves`.
@more wavelets transient
