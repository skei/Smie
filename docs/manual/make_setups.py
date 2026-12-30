# writes setups/<module>.graph from the @setup lines in modules/*.md, and checks them with smie-cli

import os, subprocess, sys
from smie_files import *
from smie_notes import load_notes
from smie_setups import Setup, finish

modules, containers = load_modules(), load_containers()
groups, notes = load_notes()
only = sys.argv[1:]
bad = 0
os.makedirs(os.path.join(HERE, "setups"), exist_ok=True)
for name, note in notes.items():
    if not note.setup or (only and name not in only): continue
    path = os.path.join(HERE, "setups", name + ".graph")
    try:
        text = finish(Setup(name, note.setup, modules, containers).text("from the manual: " + name.replace("_", " ")))
    except Exception as e: print(name, "-", e); bad += 1; continue
    old = open(path).read() if os.path.exists(path) else ""
    if old == text: continue
    open(path, "w").write(text)
    r = subprocess.run([os.path.join(HOME, "build", "smie-cli"), "check", path], capture_output=True, text=True, cwd=HOME)
    if r.returncode: print(name, "-", r.stdout.strip(), r.stderr.strip()); bad += 1; os.remove(path)
# the larger ones, for the chapter with things to build
from smie_notes import load_recipes
for name, note in load_recipes().items():
    path = os.path.join(HERE, "recipes", name + ".graph")
    if only and name not in only: continue
    text = finish(Setup(name, note.setup, modules, containers).text("from the manual: " + name.replace("_", " ")))
    if os.path.exists(path) and open(path).read() == text: continue
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w").write(text)
    r = subprocess.run([os.path.join(HOME, "build", "smie-cli"), "check", path], capture_output=True, text=True, cwd=HOME)
    if r.returncode: print(name, "-", r.stdout.strip(), r.stderr.strip()); bad += 1; os.remove(path)
have = {n for n, v in notes.items() if v.setup}
print(len(have), "setups,", bad, "bad. without a note:", *[n for n in list(modules) + list(containers) if n not in notes])
