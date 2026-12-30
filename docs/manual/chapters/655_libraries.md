# Libraries

{^libraries}A module can use a library that is already on the machine: for a sound format, a kind of mathematics, or a talk with a machine. Think twice first: an exported plugin that needs `libsomething` won't start for people who don't have it, and the C code can't go everywhere any more. If the library is small, and its license lets you, it is often better to make a unit of it.

!include docs/modules.md | Libraries | -1
