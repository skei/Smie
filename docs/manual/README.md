# How the manual is made

`docs/smie-manual.pdf` is made by a program, from texts here and from Smie's own files:

    pip install weasyprint markdown pillow pikepdf
    python3 docs/manual/make_manual.py               # all of it, one or two minutes
    python3 docs/manual/make_manual.py --check       # only looks for things that are missing
    python3 docs/manual/make_manual.py --only 320,64 # some of the chapters, to build/part_320.pdf

The fonts are Inter and JetBrains Mono (`fonts-inter` and `fonts-jetbrains-mono` in Debian, Ubuntu and Mint).
`pikepdf` only makes the file smaller.

`docs/smie-manual.pages` is made at the same time: the page of each module, so Smie can open the book there. The two belong together.

## What is where

| | |
|---|---|
| `chapters/` | the text. The number in front of the name is the order. New chapters can be put between others |
| `modules/` | about each module and container, in a file for each group |
| `units/` | about each unit |
| `recipes.md` | the chapter *Things to build* |
| `links.txt` | the links to other places, used by `@more` in `modules/` |
| `examples/setups/`, `examples/recipes/` | in the Smie folder, not here: small graphs, made by `make_setups.py` from what is written in `modules/` and `recipes.md`. They can be opened in Smie |
| `pictures/` | made by the scripts in `tools/` |
| `smie_drawings.py` | the drawings |
| `manual.css` | how it looks |

These are read from Smie itself each time, so they are never old: pins with ranges and units, the code of small modules, the lists of modules, examples,
actions and shortcuts, configs, names that are reserved, the interface for extensions, the units, the source files, and parts of `docs/modules.md` and `docs/caveats.md`.

## When something is new

**A module is new:** write about it in `modules/`, in the file for its group:

    ## name
    @setup audio_in.left > name.in; name.out > audio_out.left
    @set name.cutoff=300
    @more key from links.txt
    What it is for, and what to try.

Look at the others in the file: there are short words for what most synths need, like `!voice name.out`.

Then:

    python3 docs/manual/make_setups.py                       # makes the graph, and tries it
    bash docs/manual/tools/all_pictures.sh name              # takes the picture
    python3 docs/manual/make_manual.py

**A module has changed:** the table of pins changes by itself. Read what is written about it, and take a new picture if it looks different.

**An example is new:** `bash docs/manual/tools/more_pictures.sh` takes its pictures (`ONLY="name"` for one of them). The text is the comment at the top of the graph.

**A unit is new:** write `units/name.md`, best with a small module that uses it. `python3 docs/manual/tools/check_code.py` compiles all code in the book.

**Something else is new:** `--check` tells about units, modules, words in configs and extensions that nobody has written about, links that go nowhere, and pictures that are missing.

## In the chapters

| | |
|---|---|
| `[[Heading]]`, `[[Heading|text]]` | a link to a heading anywhere in the book, with the page |
| `{^word}`, `{^word!detail}` | a place for the index |
| `` `saw` `` | becomes a link, if there is a module with that name |
| `![text](name)` | a drawing, or a picture in `pictures/` |
| `!modules effects`, `!examples other`, `!file x`, `!include docs/modules.md \| Libraries \| -1` | lists and texts from Smie. All of them are in `smie_parts.py`, `part_...` |
| `{modules}`, `{examples}`, `{units}`, `{version}` | numbers that are counted |
