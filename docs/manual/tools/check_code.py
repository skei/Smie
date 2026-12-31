# tries all the modules that are written in the chapters and the texts about units: puts each in a graph, makes the c code, and compiles it.
# python3 docs/manual/tools/check_code.py

import glob, os, re, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOME = os.path.dirname(os.path.dirname(HERE))
work = tempfile.mkdtemp()
texts = glob.glob(HERE + "/units/*.md") + glob.glob(HERE + "/chapters/*.md") + glob.glob(HERE + "/modules/*.md") + [HOME + "/docs/modules.md"]
bad = count = 0
for path in sorted(texts):
    blocks = list(re.finditer(r"^```[^\n]*\n(.*?)^```", open(path, encoding="utf-8").read(), re.M | re.S))
    units = [m.group(1) for m in blocks if m.group(1).startswith("// wire:")]        # a unit in the same text, with wires of its own
    for m in blocks:
        code = m.group(1)
        name = re.search(r"^module (\w+)", code, re.M)
        if not name: continue
        name = name.group(1); count += 1
        folder = os.path.join(work, name); os.makedirs(folder, exist_ok=True)
        open(folder + "/" + name + ".mod", "w").write(code)
        for i, unit in enumerate(units): open("%s/unit_%i.h" % (folder, i), "w").write(unit)
        ins = [x for x in re.findall(r"^in\s+signal (\w+)", code, re.M) if x not in ("freq", "gate")][:1]
        outs = re.findall(r"^out\s+signal (\w+)", code, re.M)[:1]
        spectrum = re.search(r"^in\s+spectrum", code, re.M)
        g = 'smie-graph 17\nplugin name "Try"\nplugin id "x.try"\nplugin type effect\nnode in audio_in 0 0\nnode a %s 0 90\nshow a\nnode out audio_out 0 200\n' % name
        if spectrum: g += "node t to_spectrum 0 50\nnode f from_spectrum 0 150\nwire in.left t.in\nwire t.out a.in\nwire a.out f.in\nwire f.out out.left\n"
        else:
            g += "".join("wire in.left a.%s\n" % i for i in ins)
            g += "".join("wire a.%s out.left\n" % o for o in outs) or "wire in.left out.left\n"
        open(folder + "/try.graph", "w").write(g)
        r = subprocess.run([HOME + "/build/smie-cli", "export", folder + "/try.graph", "--target", "c", "--out", folder + "/c", "--modules", folder], capture_output=True, text=True)
        if r.returncode == 0: r = subprocess.run("gcc -std=c99 -O1 -Wall -Wno-unused -fPIC -shared %s/c/try.c -o %s/a.so -lm -lz" % (folder, folder), shell=True, capture_output=True, text=True)
        if r.returncode or r.stderr: print("%s in %s:\n%s%s" % (name, os.path.relpath(path, HOME), r.stdout[-300:], r.stderr[:900])); bad += 1
shutil.rmtree(work)
print(count, "modules in the texts,", bad, "bad")
sys.exit(bad > 0)
