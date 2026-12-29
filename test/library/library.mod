module library
group test
uses smie_library
in signal in
in param amount = 1 min 0 max 1
out signal out
tables:
    smietest* handle;
prepare:
    tables.handle = smietest_open(0.5f);
close:
    smietest_close(tables.handle);
    tables.handle = 0;
sample:
    out = smie_library_play(tables.handle,in * amount);
