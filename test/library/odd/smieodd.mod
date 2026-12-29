module smieodd
group test
package smieodd
in signal in
out signal out
include:
    #include <smieodd.h>
tables:
    smietest* handle;
prepare:
    tables.handle = smietest_open(0.5f);
close:
    smietest_close(tables.handle);
    tables.handle = 0;
sample:
    out = tables.handle ? smietest_play(tables.handle,in) : 0.0f;
