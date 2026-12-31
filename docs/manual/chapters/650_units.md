# Units

{^units}A unit is an ordinary C file that several modules share: `units/fft.h`. A module writes `uses fft` before its first section, and can use everything in it. There are {units}.

A unit is written in the code once, however many modules use it, and the exported code still depends on nothing.

**Make one** when you see the same function in your third module. The rules are few:

- Let the functions be `static inline`, and begin their names with the name of the unit, so they don't get in the way of others: `pipe_read`, `pipe_write`.
- It can define types, for `state:`.
- It can't use what belongs to a module, like `s`, `sr` or `song_beat`. Send it as an argument.
- To draw, let the first argument be `const gfx_canvas* gfx`, and call it with `gfx`.
- Begin with a comment that says how it is used, with the lines to write in each section.
- It can make a new kind of wire, with one line: `// wire: chord chord_list color 80c0ff`. See [[Wires of your own]].
- If it needs a library, write `// link: name` or `// package: name` in it.

**Change one:** *Edit the units it uses*, with the right button on a module. When you save, all modules that use it are tried. If you have your own folder with modules or units, your version is saved there and used instead, and the one that came with Smie is untouched.

**Where they are:** in `units/`, or in a folder there. A unit can also be beside your modules, if they belong together. If the same name is in both, the one in `units/` is used. `units/own/` is left out of git, as `modules/own/` is.

For each one there is a small module here, that uses it for something. They can be pasted into the editor as they are.

!units
