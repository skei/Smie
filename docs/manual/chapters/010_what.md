@part About Smie
@intro What it is, what it isn't, and how to have a sound in five minutes.

# What Smie is

{^smie!what it is}Smie is a program where you connect small boxes with wires, and get a synth, an effect, or something nobody has a name for. It runs inside your DAW as a plugin, and by itself. When you like what you have made, you press a button, and it is a plugin of its own that you can use, share or sell.

The boxes are called *modules*. Each of them is a small text file with a few lines of C in it, and you can open every one, read it, change it, and hear the difference while you type.

![](ways)

It is made for Linux, and it is free, with an MIT license. *Smie* is Norwegian. It is the place where a blacksmith works, and it is also what is done there: to forge something.

## Three ways to use it

**As a modular synth.** You are a musician, and never want to see a line of code. That is fine. There are {modules} modules, {examples} finished examples, knobs to turn and pictures to drag in. The parts of this book called *Playing* and *The modules* are for you.

**As a plugin factory.** You want a compressor that looks like *this*, or a synth with only the four knobs you use. Make the graph, draw the front, press *Export CLAP* or *Export VST3*. What comes out needs nothing from Smie, and there are no royalties, no logo and no strings.

**As a workshop for code.** You want to try an idea for a filter, without first building a plugin project, a window, a parameter system and a test host. Here it is ten lines and Ctrl+S, and you hear it. Afterwards you can take the C code with you to another project.

Most people will move between these. A musician who has changed one number in a module has already begun.

## What it is good at

- **Going from idea to sound quickly.** A new graph plays within about a tenth of a second after each change, and the notes that are ringing go on ringing.
- **Being fast when it plays.** A graph isn't a chain of boxes that call each other. All of it becomes *one* C function, and gcc makes machine code of it, the same way as for any other program. A wire is a variable. So you can use a module just for adding two numbers, without thinking about what it costs.
- **Feedback.** Loops can be as short as one sample. That is what many instruments and filters are made of.
- **Notes with a life of their own.** Each note has its own copy of the modules, up to 64 of them, and with MPE each finger can bend, press and slide.
- **Nothing hidden.** Graphs, modules, containers, themes, configs and presets are text files. You can read them, compare them, put them in git, send them in a mail, or make them with a script.
- **Bringing the result with you.** A CLAP, a VST3, or readable C code without any other dependencies.

## What it isn't

{^smie!what it isn't}
- **It isn't a DAW.** There is no song, no tracks and no recording. It lives in one.
- **It isn't a sampler with a big library.** It plays sound files, and makes new things of them, but it doesn't come with thousands.
- **It isn't a picture of a rack with cables.** Smie doesn't try to look like hardware. If that is what you want, VCV Rack does it very well.
- **It isn't for Windows or Mac.** Not now. The plugins it makes are for Linux too.
- **It isn't a safe box for strange code.** A module is a real program, and can do whatever a program can do. Use modules from people you trust.
- **It isn't finished.** This is version 0.1. It works, and it is used, but it is young. The chapter [[The limits, and why they are there]] is honest about it.

## The words

You will meet these all the time. There is a longer list in [[Words]].

| word | what it is |
|---|---|
| **module** | a small box that does one thing: a filter, an oscillator, a knob. A file that ends with `.mod` |
| **graph** | modules and the wires between them. A file that ends with `.graph`. One graph is one plugin |
| **pin** | where a wire can be connected. Inputs are on top, outputs at the bottom |
| **signal** | sound, or something else that moves fast. A new value for each sample. Orange |
| **param** | a value, like the cutoff of a filter. It can be turned, or a wire can decide it. Blue |
| **knob** | a param that can be seen from outside of the plugin, so the DAW can automate it |
| **container** | a box with a graph in it, and pins of its own |
| **front** | the window that others see, when they use the plugin you have made |
| **voice** | one note that is playing, with its own copy of the modules |
| **unit** | a file with C functions that several modules share |
| **config** | a file that says what the program is called, which panels it has, and where they are |
| **extension** | a part of the program itself, like the text editor. You can write your own |
