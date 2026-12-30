# Settings

{^settings.cfg}`settings.cfg` is for all the programs that Smie can be. The one that comes with Smie, `configs/settings.cfg`, only has comments in it: every line is what Smie does already. Copy it to `~/.config/smie/settings.cfg`, take away the `#` in front of what you want to change, and start Smie again.

    mkdir -p ~/.config/smie
    cp configs/settings.cfg ~/.config/smie/

Yours is not touched when you get a new version of Smie.

## [folders]

{^[folders]}Where your own files are saved. The files that come with Smie are always read too.

| word | if you leave it out | what it is for |
|---|---|---|
| `modules` | `modules` in the Smie folder | modules and units you make or change |
| `containers` | `containers` | containers you save with *Save for other graphs* |
| `graphs` | `graphs` | your graphs |
| `themes` | `themes` | colors |
| `sounds` | `sounds` | sound files, for the lists where you choose one |
| `pictures` | `pictures` | pictures for the front, and for modules that draw them |
| `export` | `export` | the source code of exported plugins |
| `clap` | `~/.clap` | where *Export CLAP* puts the plugin |
| `vst3` | `~/.vst3` | where *Export VST3* puts it |

`~` is your home folder. A path that begins with neither `/` nor `~` is inside of the Smie folder.

If a file with the same name is in both places, yours is used. That is how you change a module that came with Smie without losing the original.

## [export]

{^[export]}

| word | if you leave it out | what it is for |
|---|---|---|
| `optimize` | `-O2` | words for gcc when a plugin is exported |
| `vendor` | nothing | your name, filled in when you make a new graph |
| `url` | nothing | your web page, the same way |

{^optimize}{^-O3}{^-march=native}{^-ffast-math}About `optimize`:

- `-O3` makes some plugins faster, and all of them larger.
- `-march=native` uses everything the processor in *your* machine can do. On an older one, the plugin will stop the whole DAW. Only for your own use.
- `-ffast-math` lets gcc calculate as if numbers were never broken. It can be quite a bit faster, but it may sound a little different, and modules can no longer find out that something went wrong. Try it, and listen.

While you play and edit, Smie always uses `-O1`, because it is quick to compile.

## [libraries]

{^[libraries]}For modules that use libraries in unusual places, see [[Libraries]].

| word | what it is for |
|---|---|
| `folder` | a folder with `include/` and `lib/` in it, or only the files. There can be several lines |

## [look]

{^[look]}

| word | if you leave it out | what it is for |
|---|---|---|
| `theme` | `dark` | the colors: `dark`, `light`, `warm`, `track`, or one of your own. What you choose with *Colors* in the menu View is used instead |

## [sound]

{^[sound]}Only when Smie is a program of its own. In a DAW, the DAW decides all of this. More about it in [[Smie without a DAW]].

| word | if you leave it out | what it is for |
|---|---|---|
| `out` | `auto` | where the sound goes. `auto` is the first sound card, `none` is nothing, and everything else is a part of the name of a port or a sound card, like `Scarlett`. Several with `,` between. If it isn't there now, it is connected when it comes |
| `in` | `none` | where sound comes from. Nothing to begin with, because a microphone and speakers can howl |
| `side_in` | `none` | the same for the sidechain input |
| `midi_in` | `auto` | which keyboards. `auto` is all of them, also the ones you plug in later |
| `midi_out` | `none` | what the notes from the graph are sent to |
| `name` | nothing | what Smie is called in JACK. Without it, it is the name of the program |
| `tempo` | `120` | beats per minute, 10 to 999 |
| `transport` | `own` | `jack`: play and stop together with the other programs in JACK, and use their tempo |
| `mpe` | `auto` | keyboards where each finger has its own bend, pressure and slide. `auto` finds it out when you play, `on` is from the start, and `off` says that channels are only channels |

## The whole file

!file configs/settings.cfg

# Knobs on your keyboard

{^midi controllers!knobs}{^keyboards.cfg}Most midi keyboards have knobs. In a DAW, the DAW connects them to the plugin. When Smie is a program of its own, it does it itself: the eight knobs on the keyboard turn eight of the plugin's knobs, and a small number beside a knob in the window shows which one. Buttons go to the next eight.

## Learn

{^learn, midi}The easy way: *Sound*, *Knobs on the keyboard*, *Learn the knobs*. Turn them one after the other, from the left. Smie finds out what they send, and also if they are the kind that goes around forever, and writes it in `~/.config/smie/keyboards.cfg`.

## Keyboards Smie knows already

!keyboards

If yours is in the list, there is nothing to do. The numbers are what the keyboards send when they come from the factory. If somebody has changed yours, learn it.

## keyboards.cfg

There is one part for each keyboard. The name is a part of what the keyboard is called; `build/smie --ports` shows it.

| word | what it is |
|---|---|
| `knobs` | the controller numbers, in order. With 16 or 24 of them, the keyboard turns two or three pages at the same time |
| `turn` | what a knob sends: `normal` (where it is, 0 to 127), `relative` (1 2 3 to the right, and 127 126 125 to the left), `relative-64` (65 66 67, and 63 62 61) or `relative-sign` (1 2 3, and 65 66 67) |
| `next_page`, `previous_page` | the buttons for the next eight knobs. `control` or `note`, the number, and maybe the channel, 1 to 16 |
| `next_patch`, `previous_patch` | the next graph in the player, and the next preset in Smie |
| `play` | play and stop |
| `daw_on`, `daw_off` | for a keyboard with a port of its own for DAWs: what to send to it when Smie starts and stops, in hex. Smie leaves it alone if another program uses that port |
| `lights` | for buttons with light in them: the first number of the messages, in hex. They are lit when there is more than one page or patch. It needs `daw_on` |
| `screen` | for a screen like the one on Launchkey MK4: what the messages begin with, in hex. It shows the names and values while you turn. It needs `daw_on`. Take the line away if you don't want it |

A Launchkey (MK3 and MK4) only sends its knobs when a DAW asks for them, so Smie does that, through its DAW port, and puts it back when you quit. In that state the pads are drums on channel 10.

Two keyboards of the same kind don't disturb each other: each has a port of its own in JACK, `midi_in`, `midi_in2` and so on.

# Themes

{^themes}The colors are in `themes/`. *Colors* in the menu View changes them for Smie, and *Colors* in the inspector (click the background of the graph) for the front of your plugin. A box on the front can have colors of its own too, and an exported plugin has them inside.

![The same front with different themes](themes.png)

To make your own: copy `dark.cfg` to a new name, change it, and save. The window changes at once. What you leave out is as in `dark`.

Colors are red, green and blue, from `00` to `ff`. {^track color}A color can also be `track`, and then it is the color of the track in the DAW, if the DAW tells it. The theme `track` has that on the knobs.

!file themes/dark.cfg
