# reads modules, containers, configs, units and so on from the smie folder, for the manual.

import os, re, glob

HERE = os.path.dirname(os.path.abspath(__file__))
HOME = os.path.dirname(os.path.dirname(HERE))

def read(*names):
    with open(os.path.join(HOME, *names), encoding="utf-8") as f:
        return f.read()

GROUP_ORDER = ["in and out", "midi", "sources", "physical", "phase", "building blocks", "filters", "effects",
               "dynamics", "spectrum", "mixing", "modulation", "tempo", "analysis", "math", "controls", "look"]

class Pin:
    def __init__(self, side, words):
        self.side = side                    # in or out
        self.kind = words[0]                # signal, param or spectrum
        self.name = words[1]
        self.start = self.low = self.high = None
        self.unit = self.scale = self.show = ""
        self.about = ""
        i = 2
        while i < len(words):
            w = words[i]
            if w in ("=", "min", "max") and i + 1 < len(words):
                setattr(self, {"=": "start", "min": "low", "max": "high"}[w], words[i + 1]); i += 2
            elif w in ("unit", "scale", "show", "face", "smooth", "or") and i + 1 < len(words):
                if w in ("unit", "scale", "show"): setattr(self, w, words[i + 1])
                i += 2
            else: i += 1

class Module:
    pass

def split_words(line):
    """like a line in a .mod or .graph file: words, "text in quotes", and # begins a comment"""
    words, comment = [], ""
    for m in re.finditer(r'"([^"]*)"|#(.*)$|([^\s"]+)', line):
        if m.group(2) is not None: comment = m.group(2).strip(); break
        words.append(m.group(1) if m.group(1) is not None else m.group(3))
    return words, comment

SECTIONS = ("include", "state", "tables", "prepare", "close", "init", "block", "early", "sample", "gfx", "mouse")

def load_module(path):
    m = Module()
    m.path = os.path.relpath(path, HOME)
    m.text = open(path, encoding="utf-8").read()
    m.inputs, m.outputs, m.words, m.about = [], [], {}, []
    m.size = None
    m.sections = [s for s in SECTIONS if re.search("^" + s + ":", m.text, re.M)]
    head = True
    for line in m.text.split("\n"):
        if re.match(r"^(" + "|".join(SECTIONS) + "):", line): head = False
        if not head: break
        if line.startswith("#"):
            if "module" not in m.words or not m.inputs + m.outputs: m.about.append(line[1:].strip())
            continue
        words, comment = split_words(line)
        if not words: continue
        if words[0] in ("in", "out") and len(words) > 2:
            pin = Pin(words[0], words[1:]); pin.about = comment
            (m.inputs if words[0] == "in" else m.outputs).append(pin)
        else: m.words[words[0]] = words[1:]
    m.name = m.words["module"][0]
    m.group = " ".join(m.words.get("group", ["other"]))
    if "size" in m.words: m.size = [float(x) for x in m.words["size"][:2]]
    m.about = " ".join(m.about)
    m.has_picture = "gfx" in m.sections
    return m

def load_modules():
    result = {}
    for path in sorted(glob.glob(os.path.join(HOME, "modules", "**", "*.mod"), recursive=True)):
        if "/modules/own/" in path.replace(os.sep, "/"): continue
        m = load_module(path)
        result[m.name] = m
    return result

def load_container(path):
    m = Module()
    m.path = os.path.relpath(path, HOME)
    m.text = open(path, encoding="utf-8").read()
    m.name = os.path.basename(path)[:-6]
    m.group, m.words, m.sections, m.has_picture, m.size = "containers", {}, [], False, None
    m.inputs, m.outputs, m.about = [], [], []
    for line in m.text.split("\n"):
        if line.startswith("#"): m.about.append(line[1:].strip()); continue
        words, comment = split_words(line)
        if words[:2] == ["pin", m.name] or (words[:1] == ["pin"] and words[1] == first_node(m.text)):
            pin = Pin(words[2], words[3:]); pin.about = comment
            (m.inputs if words[2] == "in" else m.outputs).append(pin)
    m.about = " ".join(m.about)
    return m

def first_node(text):
    return re.search(r"^node\s+(\S+)", text, re.M).group(1)

def load_containers():
    return {os.path.basename(p)[:-6]: load_container(p) for p in sorted(glob.glob(os.path.join(HOME, "containers", "*.graph")))}
