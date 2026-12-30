# Compared with other programs

{^other modulars}{^compared with others}This isn't about which one is the best. Smie is made by people who like all of these, and most of them have been around for far longer. It is about what is *different*, and why, so you can choose the right tool, and so you know what to expect when you come from one of them.

![The same things, in different places](ways)

## The short version

| | Smie | the others |
|---|---|---|
| **what runs** | machine code, made for exactly your graph | most: ready-made parts that call each other |
| **a module is** | a text file in C that you can change while it plays | in most: a closed box, or a program you build separately |
| **the shortest loop** | one sample, always | one block in Pure Data and SynthEdit, one sample in Reaktor Core, Max gen~ and VCV |
| **the result** | CLAP, VST3 and C code, and nobody needs Smie | depends: some need the program, or can't export |
| **notes** | draw one voice, and everything after `notes` is copied | similar in Reaktor and SynthEdit, by hand in Pure Data |
| **files** | text | text in Pure Data and Faust, closed files in most others |
| **system** | Linux | most: Windows and Mac |
| **price** | free, MIT | from free to hundreds of euros |
| **how much there is** | {modules} modules, and it is new | thousands of patches, books, courses and forums |

## Reaktor

{^Reaktor}The large one, and a model for all of us. It has thousands of instruments in its library, and with *Core* you can go all the way down to the samples.

- **The same idea:** graphs in graphs, a panel you design, and polyphony that is there without thinking about it.
- **Different:** Reaktor has two levels, *Primary* and *Core*, with different rules. In Smie there is one. If you need to go below it, that is C, and not another kind of wires. Many things that are twenty Core modules are three lines of code.
- **Different:** Reaktor needs Reaktor, or its player with some limits. A plugin from Smie is a file you can give to anyone.
- **What you will miss:** the library. The snapshots and their morphing. Tables with a proper editor. Windows and Mac.

## Pure Data, Max and plugdata

{^Pure Data}{^Max}Pure Data is free, runs on everything from a Raspberry Pi to a museum, and is the common language of a whole world of artists.

- **The big difference is messages.** In Pure Data, things *happen*: a number is sent, a bang goes off, and the order of what happens is a part of the program. In Smie, nothing is sent. Every wire always has a value. So there is no hot and cold inlet, and no `trigger` to get the order right. But things like "read a file when I click, and then send a list to the web" are easy in Pure Data and don't belong in Smie.
- **Loops.** In Pure Data, a signal loop is one block late (64 samples), unless you make a subpatch with block size 1. In Smie it is one sample, and that is why the physical models can be built from parts.
- **Voices.** `clone` and `poly` do it in Pure Data. In Smie it is automatic.
- **Speed.** Pure Data calls one object after the other, and each has a buffer. Smie makes one function, where gcc can see all of it.
- **As a plugin:** plugdata is a very nice Pure Data in a plugin. With Heavy (hvcc) some patches can become C code, which is quite like what Smie does, with a smaller set of objects.

## SynthEdit and FlowStone

{^SynthEdit}{^FlowStone}These are the closest relatives: draw a graph, and export a plugin. A large part of all the free plugins from the years after 2000 were made this way.

- **The same idea:** the graph is a plugin factory.
- **Different:** modules there are made in C++ with an SDK, in another program, and loaded as files. In Smie you press Enter on a module, and the code is there.
- **Different:** a plugin made with SynthEdit has the engine and the modules inside, or beside it. One from Smie is only the machine code of its own graph. So it is smaller, and there is nothing in it that all others have too.
- **What you will miss:** skins that others have made, and Windows.

## Bitwig's Grid

{^Bitwig!Grid}Beautiful, quick to work in, and always there when you are in Bitwig. Smie has learned much from it: the group *phase* is an answer to its phase modules, and the wish for things to work without setting up anything comes from there.

- **Different:** the Grid lives only in Bitwig, and you can't make a module, or see how one is made. If something is missing, you wait.
- **Different:** everything in the Grid runs at four times the sample rate, always. In Smie you choose where, with a container.
- **What you will miss:** the way it looks and moves, and that every device in the DAW can be modulated from it. With Smie *in* Bitwig you have both.

## VCV Rack, Cardinal and Bespoke

{^VCV Rack}VCV is a rack with cables, and thousands of modules from hundreds of makers, many of them copies of real hardware. If you want to learn hardware, or play with 40 modules from people you admire, use it. Cardinal is the same as a free plugin.

- **Different:** each cable in VCV always has a delay of one sample. That makes loops very easy, and it means that a sound through ten modules is ten samples late compared to one through two. In Smie, the only delays are those you put there.
- **Different:** VCV modules are programs that somebody has built. In Smie they are text.
- **Different:** VCV patches don't become plugins.

## Faust, Cmajor, SuperCollider and Csound

{^Faust}{^Cmajor}{^SuperCollider}{^Csound}Here you write instead of drawing.

- **Faust** is a small language only for sound, made by people who know mathematics. A line of it can do what 50 lines of C do, and it can be exported to nearly everything. It is more elegant, and harder to begin with. For many musicians `x = x + 1` is easier than `+~_`.
- **Cmajor** is similar in spirit, looks more like C, and has graphs that are written as text.
- **SuperCollider** and **Csound** are for composing with code, live or not. Another world, and a rich one.
- **Different in Smie:** you do both. Draw the large lines, and write the details. The language is plain C, which has been the same for forty years, has every book and every answer already written, and which every chip in the world can run. No new language to learn, and nothing that disappears when a company changes its mind.

## JUCE, DPF and iPlug

{^JUCE}These are for programmers who write whole plugins in C++. You can do anything with them, and you have to: the window, the parameters, the voices, the smoothing, the state. Smie does all of that, so you can write only the part that is new.

Use a framework when the plugin is more than sound: a large editor, a file browser, something with the network. And note that a module from Smie can go into it: `--target c` gives you C code without any dependencies.

## Why Smie is the way it is

{^why}Each of these was a choice, and could have been different.

**Why C, and not a language of its own?** Because the knowledge isn't lost when you leave. What you learn here is useful everywhere, and what is out there can be used here: thousands of examples, papers with code in them, libraries. And a small language is never finished: sooner or later it needs everything that C has.

**Why gcc, and not a small compiler inside?** It was tried. A small one is quicker to compile (some milliseconds), but the sound uses up to twice as much of the processor. With gcc it takes a tenth of a second, and then it is as fast as any program can be. A tenth of a second is short enough not to be noticed, when the old sound goes on meanwhile.

**Why no scripts, like Lua or JavaScript?** One language is enough, and everything a script would do can be done by an extension in C.

**Why text files?** Because they can be read in fifty years, compared, searched, sent in a chat, and made by programs. And because then nobody owns your work but you.

**Why only Linux?** Because it is what we use. The plugins, the window and the compiler are all there, and work. Others may come.

**Why does it look like that?** To be readable, on a laptop, on a stage, at three in the morning.
