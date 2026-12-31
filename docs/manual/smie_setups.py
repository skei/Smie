# makes the small example graphs of the manual, from one line in the notes about each module:
#
#   @setup audio_in.left > filter.in; filter.low > audio_out.left
#   @set filter.cutoff=500 filter.resonance=0.7
#   @show lfo                                       show the knobs of this one too
#
# a.b > c.d is a wire. "name:module" when a name isn't the name of the module. and some that are used all the time:
#
#   !voice saw.out          an envelope for each note, not too loud, and out. two outputs: !voice saws.left saws.right
#   !fx chorus              left and right in, through it, and out
#   !fx1 drive              the same with one side: in and out. or !fx1 filter.in filter.low
#   !out x.out              not too loud, and out

import re
from smie_files import read

TEXT_W = 6.3

def pin_width(names): return sum(len(n) * TEXT_W + 12 for n in names)

class Setup:
    def __init__(self, name, lines, modules, containers):
        self.name, self.modules, self.containers = name, modules, containers
        self.nodes, self.wires, self.sets, self.show, self.files, self.values = {}, [], {}, set(), [], []
        self.hide, self.moves, self.no_knobs, self.note, self.kind = set(), {}, False, None, ""
        for word, text in lines: self.add(word, text)

    def node(self, text):
        name, _, module = text.partition(":")
        if name not in self.nodes:
            module = module or name
            if module not in self.modules and module not in self.containers:
                raise Exception(f"{self.name}: no module called {module}")
            self.nodes[name] = module
        return name

    def pin(self, text):
        node, _, pin = text.strip().rpartition(".")
        return self.node(node), pin

    def wire(self, a, b): self.wires.append(self.pin(a) + self.pin(b))

    def add(self, word, text):
        if word == "setup":
            for part in text.split(";"):
                part = part.strip()
                if not part: continue
                if part.startswith("!"): self.macro(part[1:].split())
                elif ">" in part: self.wire(*part.split(">"))
                else: self.node(part)
        elif word == "set":
            for part in text.split():
                name, value = part.split("=")
                node, pin = name.rsplit(".", 1)
                self.sets.setdefault(self.node(node), []).append((pin, value))
                if node != "level": self.show.add(node)
        elif word == "show": self.show |= set(text.split())
        elif word == "hide": self.hide |= set(text.split())
        elif word == "file": self.files.append(text.split(None, 2))
        elif word == "values": self.values.append(text)
        elif word == "like":                             # the same values as in one of the examples: @like timeline examples/effects/timeline.graph
            node, path = text.split()
            for line in read(path).split("\n"):
                w = line.split()
                if w[:1] == ["values"] and re.search(r"^node " + w[1] + " " + self.nodes[node] + r"\b", read(path), re.M): self.values.append(" ".join([node] + w[2:]))
        elif word == "blocks":                           # @blocks lanes 1:0:4:0.8 = the first lane, from step 0, 4 steps long, 0.8 high
            node, *blocks = text.split()
            count = int(re.search(r"^values block (\d+)", self.modules[self.nodes[node]].text, re.M).group(1))
            values = ["0"] * count
            for b in blocks:
                lane, step, long, high = b.split(":")
                at = (int(lane) - 1) * 64 + int(step)
                for i in range(int(long)): values[at + i] = high if i == 0 else "0.02"
            self.values.append(node + " block " + " ".join(values))
        elif word == "knobs": self.no_knobs = (text.strip() == "no")
        elif word == "kind": self.kind = text.strip()
        elif word == "play": self.note = text.split()
        else: raise Exception(f"{self.name}: unknown word @{word}")

    def level(self, sources, size):
        for i, (source, side) in enumerate(zip(sources, ("left", "right"))):
            name = "level" if i == 0 else "level2"
            self.wire(source, f"{name}:gain.in")
            self.sets[name] = [("gain", size)]
            self.wire(f"{name}.out", f"audio_out.{side}")

    def macro(self, w):
        if w[0] == "voice":
            self.wire("notes.gate", "envelope.gate")
            for i, source in enumerate(w[1:3]):
                name = ["vca", "vca2"][i]
                self.wire(source, f"{name}:multiply.a")
                self.wire("envelope.out", f"{name}.b")
            self.level([f"{n}.out" for n in ["vca", "vca2"][:len(w) - 1]], "0.3")
        elif w[0] == "out": self.level(w[1:3], "0.3")
        elif w[0] == "fx":
            a, b = w[1], w[2] if len(w) > 2 else w[1].split(":")[0]
            for side in ("left", "right"): self.wire(f"audio_in.{side}", f"{a}.{side}")
            for side in ("left", "right"): self.wire(f"{b}.{side}_out", f"audio_out.{side}")
        elif w[0] == "fx1":
            a = w[1] if "." in w[1] else w[1] + ".in"
            b = w[2] if len(w) > 2 else a.split(":")[0].split(".")[0] + ".out"
            self.wire("audio_in.left", a)
            self.wire(b, "audio_out.left")
        else: raise Exception(f"{self.name}: unknown !{w[0]}")

    # ---- what it looks like

    def about(self, node): return self.modules.get(self.nodes[node]) or self.containers[self.nodes[node]]

    def shows_knobs(self, node):
        if node in self.hide: return False
        return self.nodes[node] == self.name or node in self.show

    # an envelope is in half of the setups, so its picture is only in its own

    def shows_picture(self, node):
        m = self.about(node)
        is_new = "new" in m.words.get("size", [])
        return m.has_picture and node not in self.hide and (not is_new or self.nodes[node] == self.name)

    def box(self, node):
        m = self.about(node)
        w = max(80, len(node) * 7.4 + 20, pin_width(p.name for p in m.inputs), pin_width(p.name for p in m.outputs))
        h = 20 + (16 if m.inputs else 0) + (16 if m.outputs else 0)
        if self.shows_knobs(node):
            params = [p for p in m.inputs if p.kind == "param"]
            if params: w = max(w, 58 * len(params)); h += 52
        if self.shows_picture(node):
            size = m.size or [160, 80]
            w = max(w, size[0] + 16); h += size[1] + 6
        if "meter" in m.words: h += 14
        return w, h

    def layout(self):
        names = list(self.nodes)
        depth = {n: 0 for n in names}
        forward = []                                     # without the wires that go back in a loop
        def reaches(a, b, seen):
            if a == b: return True
            seen.add(a)
            return any(reaches(t, b, seen) for f, t in forward if f == a and t not in seen)
        for a, _, b, _ in self.wires:
            if a != b and (a, b) not in forward and not reaches(b, a, set()): forward.append((a, b))
        for _ in names:
            for a, b in forward: depth[b] = max(depth[b], depth[a] + 1)
        for _ in names:                                  # sources come close to where they are used
            for n in names:
                to = [depth[b] for a, b in forward if a == n]
                if to and not any(b == n for a, b in forward): depth[n] = max(depth[n], min(to) - 1)
        layers = {}
        for n in names: layers.setdefault(depth[n], []).append(n)
        place, y = {}, 0
        for d in sorted(layers):
            row = layers[d]
            def wish(n):
                xs = []
                for a, pa, b, pb in self.wires:
                    if b == n and a in place: xs.append(place[a][0] + self.pin_x(a, pa, False) - self.pin_x(n, pb, True))
                return sum(xs) / len(xs) if xs else None
            wishes = {n: wish(n) for n in row}
            row.sort(key=lambda n: (wishes[n] is None, wishes[n] if wishes[n] is not None else 0))
            x = None
            for n in row:
                w, h = self.box(n)
                want = wishes[n] if wishes[n] is not None else (0 if x is None else x)
                left = want if x is None else max(want, x)
                place[n] = (round(left / 10) * 10, y)
                x = place[n][0] + w + 36
            y += max(self.box(n)[1] for n in row) + 46
            y = round(y / 10) * 10
        for n, (dx, dy) in self.moves.items(): place[n] = (place[n][0] + dx, place[n][1] + dy)
        return place

    def pin_x(self, node, pin, is_input):
        m = self.about(node)
        x = 0
        for p in (m.inputs if is_input else m.outputs):
            w = len(p.name) * TEXT_W + 12
            if p.name == pin: return x + w / 2
            x += w
        raise Exception(f"{self.name}: {node} has no {'input' if is_input else 'output'} called {pin}")

    def text(self, about):
        place = self.layout()
        is_effect = ("audio_in" in self.nodes.values()) or (self.kind == "notes")
        words = {self.nodes[n] for n in self.nodes}
        title = self.name.replace("_", " ")
        t = "smie-graph 17\n\n# " + about + "\n\n"
        t += f'plugin name        "Setup {title}"\nplugin id          "audio.skei.smie.setup.{self.name}"\nplugin vendor      "skei.audio"\n'
        t += f'plugin version     "1.0.0"\nplugin description "From the manual: {title}"\nplugin type        {"effect" if is_effect else "generator"}\n\n'
        for n, module in self.nodes.items():
            x, y = place[n]
            inside = self.containers.get(module)
            if inside: t += self.container(n, inside, x, y); continue
            t += f"node {n} {module} {x:g} {y:g}\n"
            m = self.about(n)
            picture = self.shows_picture(n)
            if picture and "new" in m.words.get("size", []): t += f"show {n} knobs\nshow {n} picture\n"
            elif self.shows_knobs(n) and picture: t += f"show {n}\n"
            elif self.shows_knobs(n): t += f"show {n} knobs\n"
            elif picture: t += f"show {n} picture\n"
            for node, name, path in self.files:
                if node == n: t += f'file {n} {name} "{path}"\n'
            for v in self.values:
                if v.split()[0] == n: t += f"values {v}\n"
            for pin, value in self.sets.get(n, []): t += f"set {n}.{pin} {value}\n"
        t += "\n"
        for a, pa, b, pb in self.wires:
            self.pin_x(a, pa, False); self.pin_x(b, pb, True)
            t += f"wire {a}.{pa} {b}.{pb}\n"
        if not self.no_knobs:
            t += "\n"
            wired = {(b, pb) for a, pa, b, pb in self.wires}
            for n in [n for n in self.nodes if self.nodes[n] == self.name][:1]:
                params = [p for p in self.about(n).inputs if p.kind == "param" and (n, p.name) not in wired]
                for p in params[:16]: t += f'knob {n}.{p.name} "{p.name.replace("_"," ").capitalize()}"\n'
        return t

    def container(self, n, c, x, y):                     # a copy of what is in the file, with its place
        t, first, inside = "", c.name, set(re.findall(r"^node\s+(\S+)", c.text, re.M))
        def rename(name): return n if name == first else f"{n}_{name}" if name in inside else name
        wires = ""
        for line in c.text.split("\n"):
            w = line.split()
            if not w or w[0] not in ("node", "pin", "show", "set", "wire", "oversample", "switch", "values", "file", "latency"): continue
            if w[0] == "node":
                if w[1] == first: w[3], w[4] = f"{x:g}", f"{y:g}"
                w[1] = rename(w[1])
                if len(w) > 5: w[5] = rename(w[5])
            elif w[0] in ("set", "wire"):
                for i in range(1, 2 if w[0] == "set" else 3):
                    a, b = w[i].split("."); w[i] = rename(a) + "." + b
            else: w[1] = rename(w[1])
            if w[0] == "show" and w[1] == n and not self.shows_knobs(n): continue
            if w[0] == "wire": wires += " ".join(w) + "\n"
            else: t += " ".join(w) + "\n"
        for pin, value in self.sets.get(n, []): t += f"set {n}.{pin} {value}\n"
        self.extra = wires
        return t + "@@" + wires + "@@"

def finish(text):                                        # the wires inside containers must come after all the nodes
    parts = text.split("@@")
    return "".join(parts[0::2]).replace("\nwire ", "\n" + "".join(parts[1::2]) + "wire ", 1) if len(parts) > 1 else text
