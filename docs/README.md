# Smie: documentation

How to use Smie is in [../README.md](../README.md), and how to build it in [../BUILD.md](../BUILD.md).

| file | what it is | when to update it |
|---|---|---|
| [smie-manual.pdf](smie-manual.pdf) | the book: everything about Smie, with pictures of all the modules | made by a program, see [manual/README.md](manual/README.md) |
| [../CHANGES.md](../CHANGES.md) | what is new in each version | with each version |
| [guide.md](guide.md) | for people who use Smie: a first sound, a first module, a first plugin | when something in it looks or works in another way |
| [caveats.md](caveats.md) | the limits, why they are there, and what to do about them | when a limit is new, or gone |
| [module-list.md](module-list.md) | all modules: what they do, and their pins | made by `build/smie-cli module-list > docs/module-list.md`, when a module changes |
| [modules.md](modules.md) | the graph: module format, code generation, compilers, export | when a design changes |
| [jsfx.md](jsfx.md) | how to make modules of scripts from Reaper (JSFX) | when `tools/jsfx_to_mod.py` learns something new |
| [architecture.md](architecture.md) | how it fits together: core, extensions, panels, actions, configs, threads | when a design changes |

A folder `docs/internal/`, if there is one, has notes from the work on Smie: plans, decisions and a log. They aren't given away.
