# the texts about modules (modules/*.md): "# group", some words about all of them, and "## module" with lines that begin with @

import glob, os, re
from smie_files import HERE

SETUP_WORDS = ("setup", "set", "show", "hide", "file", "values", "knobs", "like", "blocks", "play", "kind")

class Note:
    def __init__(self, name): self.name, self.setup, self.more, self.text, self.about = name, [], [], "", ""

def load_recipes(): return load_notes([os.path.join(HERE, "recipes.md")])[1]

def load_notes(paths=None):
    groups, notes = {}, {}
    for path in paths or sorted(glob.glob(os.path.join(HERE, "modules", "*.md"))):
        note, group = None, None
        for line in open(path, encoding="utf-8").read().split("\n"):
            if line.startswith("# "): group = line[2:].strip(); groups[group] = ""; note = None; continue
            if line.startswith("## "): note = notes[line[3:].strip()] = Note(line[3:].strip()); continue
            m = re.match(r"^@(\w+)\s*(.*)$", line)
            if m and note:
                if m.group(1) == "more": note.more += m.group(2).split()
                elif m.group(1) == "about": note.about = m.group(2)
                elif m.group(1) in SETUP_WORDS: note.setup.append((m.group(1), m.group(2)))
                else: raise Exception(f"{path}: unknown @{m.group(1)}")
                continue
            if note: note.text += line + "\n"
            else: groups[group] += line + "\n"
    return groups, notes
