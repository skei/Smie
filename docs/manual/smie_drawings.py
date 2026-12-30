# the drawings in the manual, as svg. "![caption](name)" in a text puts one there.

import math

O, B, G, D, M, L, P = "#d9730d", "#2474c4", "#4c8f2f", "#23262d", "#6b7280", "#b4bac4", "#f3f4f6"

def svg(w, h, inside, wide=170):
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %g %g" style="width:%gmm;height:%gmm" font-family="Inter" font-size="11">' % (w, h, wide, wide * h / w)
            + '<defs><marker id="a" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M0,0L10,5L0,10z" fill="%s"/></marker></defs>' % M + inside + "</svg>")

def box(x, y, w, h, text, sub="", color=L, fill="#fff", stack=0, bold=True):
    out = ""
    for i in range(stack, 0, -1): out += '<rect x="%g" y="%g" width="%g" height="%g" rx="4" fill="#fff" stroke="%s"/>' % (x + i * 4, y + i * 4, w, h, L)
    out += '<rect x="%g" y="%g" width="%g" height="%g" rx="4" fill="%s" stroke="%s" stroke-width="1.3"/>' % (x, y, w, h, fill, color)
    lines = text.split("\n")
    subs = sub.split("\n") if sub else []
    total = len(lines) * 14 + len(subs) * 12
    ty = y + h / 2 - total / 2 + 11
    for l in lines: out += '<text x="%g" y="%g" text-anchor="middle" font-weight="%s" fill="%s">%s</text>' % (x + w / 2, ty, "600" if bold else "400", D, esc(l)); ty += 14
    for l in subs: out += '<text x="%g" y="%g" text-anchor="middle" font-size="9.2" fill="%s">%s</text>' % (x + w / 2, ty - 1, M, esc(l)); ty += 12
    return out

def esc(t): return t.replace("&", "&amp;").replace("<", "&lt;")
def text(x, y, t, size=9.5, color=M, anchor="middle", weight="400"):
    return "".join('<text x="%g" y="%g" text-anchor="%s" font-size="%g" fill="%s" font-weight="%s">%s</text>' % (x, y + i * size * 1.3, anchor, size, color, weight, esc(l)) for i, l in enumerate(t.split("\n")))
def arrow(x1, y1, x2, y2, color=M, dash=""):
    return '<path d="M%g,%gL%g,%g" stroke="%s" stroke-width="1.4" fill="none" marker-end="url(#a)"%s/>' % (x1, y1, x2, y2, color, ' stroke-dasharray="%s"' % dash if dash else "")
def wire(x1, y1, x2, y2, color=O, dash=""):
    m = (x2 - x1) * 0.5
    return '<path d="M%g,%gC%g,%g %g,%g %g,%g" stroke="%s" stroke-width="1.6" fill="none"%s/>' % (x1, y1, x1 + m, y1, x2 - m, y2, x2, y2, color, ' stroke-dasharray="%s"' % dash if dash else "")
def line(points, color=O, width=1.6, fill="none"):
    return '<path d="M%s" stroke="%s" stroke-width="%g" fill="%s"/>' % ("L".join("%.1f,%.1f" % p for p in points), color, width, fill)
def group(x, y, w, h, title, color=L):
    return '<rect x="%g" y="%g" width="%g" height="%g" rx="7" fill="%s" stroke="%s" stroke-dasharray="4 3"/>' % (x, y, w, h, P, color) + text(x + 10, y + 15, title, 9.5, M, "start", "600")

def voices():
    s = group(8, 8, 402, 118, "once for each note")
    s += box(24, 46, 76, 40, "notes", "freq, gate", B, stack=2) + box(130, 28, 76, 34, "saw", stack=2) + box(130, 80, 76, 34, "envelope", stack=2)
    s += box(236, 46, 70, 40, "vca", stack=2) + box(328, 46, 66, 40, "gain", stack=2) + box(434, 46, 82, 40, "voices", "adds them", O) + box(546, 46, 72, 40, "reverb") + box(646, 46, 80, 40, "audio_out")
    s += wire(100, 58, 130, 45, B, "4 3") + wire(100, 74, 130, 97, B, "4 3") + wire(206, 45, 236, 58) + wire(206, 97, 236, 74) + wire(306, 66, 328, 66) + wire(394, 66, 434, 66) + wire(516, 66, 546, 66) + wire(618, 66, 646, 66)
    s += text(580, 112, "once, for all of them together")
    return svg(740, 134, s)

def phase():
    s = ""
    def plot(x, title, f, color=O):
        out = '<rect x="%g" y="18" width="150" height="74" fill="%s" stroke="%s"/>' % (x, P, L)
        pts = [(x + i / 200 * 150, 87 - 64 * f(i / 100 % 1)) for i in range(200)]
        return out + line(pts, color) + text(x + 75, 108, title)
    s += plot(6, "phasor: 0 to 1, again and again", lambda t: t, B)
    s += plot(196, "phase_bend: quick first, then slow", lambda t: t / 0.25 * 0.5 if t < 0.25 else 0.5 + (t - 0.25) / 0.75 * 0.5, B)
    s += plot(386, "shape_sine of the straight one", lambda t: 0.5 + 0.48 * math.sin(6.2832 * t))
    s += plot(576, "shape_sine of the bent one", lambda t: 0.5 + 0.48 * math.sin(6.2832 * (t / 0.25 * 0.5 if t < 0.25 else 0.5 + (t - 0.25) / 0.75 * 0.5)))
    return svg(732, 116, s)

def spectrum():
    s = box(8, 30, 82, 40, "audio_in") + box(120, 30, 104, 40, "to_spectrum", "sound to a list", G) + box(256, 30, 104, 40, "spectrum_band", "changes the list", G) + box(392, 30, 104, 40, "spectrum_smear", "changes it more", G) + box(528, 30, 104, 40, "from_spectrum", "list to a sound", G) + box(662, 30, 72, 40, "audio_out")
    s += wire(90, 50, 120, 50) + wire(224, 50, 256, 50, G) + wire(360, 50, 392, 50, G) + wire(496, 50, 528, 50, G) + wire(632, 50, 662, 50)
    s += text(376, 94, "the green wires carry a list of how much there is of each frequency. however many modules there are between the two ends, it is late only once") 
    return svg(742, 102, s)

def modulation():
    s = ""
    def plot(x, title, f):
        out = '<rect x="%g" y="8" width="164" height="70" fill="%s" stroke="%s"/>' % (x, P, L) + line([(x, 43), (x + 164, 43)], L, 0.7)
        return out + line([(x + i / 240 * 164, 43 - 31 * f(i / 240)) for i in range(241)], B) + text(x + 82, 93, title)
    def adsr(t): return t / 0.08 * 2 - 1 if t < 0.08 else (1 - (t - 0.08) / 0.22 * 0.9) if t < 0.3 else 0.1 if t < 0.65 else max(-1, 0.1 - (t - 0.65) / 0.25 * 1.1)
    st = [0.2, -0.6, 0.8, 0.1, -0.9, 0.5, 0.9, -0.2]
    s += plot(6, "lfo: around and around", lambda t: math.sin(t * 18.85)) + plot(196, "envelope: once for each key", adsr)
    s += plot(386, "random: a new number now and then", lambda t: st[min(7, int(t * 8))]) + plot(576, "contour: a curve that you draw", lambda t: math.sin(t * 5) * math.exp(-t) * 1.1 - 0.3 * t)
    return svg(746, 100, s)

def controls():
    s = box(8, 30, 90, 44, "knob", "0 to 1", B) + box(150, 30, 96, 44, "scale", "200 to 8000", B) + box(320, 8, 100, 38, "filter", "cutoff") + box(320, 62, 100, 38, "drive", "drive") + box(490, 30, 210, 44, "one knob in the DAW", "turns both of them")
    s += wire(98, 52, 150, 52, B, "4 3") + wire(246, 52, 320, 27, B, "4 3") + '<path d="M98,58C140,96 230,92 320,82" stroke="%s" stroke-width="1.6" fill="none" stroke-dasharray="4 3"/>' % B
    return svg(710, 108, s, 150)

def ways():
    s = box(20, 14, 200, 56, "A modular synth", "in your DAW, or by itself.\nConnect, turn, play", O) + box(260, 14, 200, 56, "A plugin factory", "press Export, and the graph is\na CLAP or VST3 of its own", G) + box(500, 14, 200, 56, "A workshop for code", "write modules in C, and hear\nthem while you type", B)
    s += text(360, 94, "the same graph, the same files, the same program. go as deep as you like, and stop where you like", 10.5)
    return svg(720, 104, s)

def pipeline():
    s = box(8, 60, 92, 48, "the graph", "modules and wires", D) + box(8, 130, 92, 44, "modules", ".mod files in C", B)
    s += arrow(100, 84, 138, 84) + arrow(100, 150, 150, 112) + box(140, 60, 108, 48, "one C file", "everything in one place", O)
    s += arrow(248, 74, 300, 36) + arrow(248, 94, 300, 134)
    s += box(302, 10, 116, 48, "gcc -O1", "about 0.1 s", L, P) + arrow(418, 34, 456, 34) + box(458, 10, 250, 48, "patch.so, swapped in while it plays", "each time you change something", O)
    s += box(302, 112, 116, 48, "gcc and g++ -O2", "some seconds", L, P) + arrow(418, 136, 456, 136) + box(458, 112, 250, 48, "name.clap and name.vst3", "a plugin of its own, which needs nothing from Smie", G)
    s += text(360, 78, "while you play and edit", 9.5, M) + text(360, 180, "when you press Export", 9.5, M)
    return svg(716, 190, s)

def kinds():
    s = ""
    rows = [("Effect", "Smie, Smie Player", ["main sound in", "sidechain in", "notes in"], ["8 stereo outputs", "notes out"], O),
            ("Instrument", "Smie Synth, Smie Player Synth", ["sidechain in", "notes in"], ["8 stereo outputs", "notes out"], G),
            ("Note effect", "Smie Notes", ["notes in"], ["notes out"], B)]
    for i, (name, sub, ins, outs, c) in enumerate(rows):
        x = 10 + i * 242
        s += box(x + 62, 20, 108, 96, name, sub.replace(", ", ",\n"), c)
        for k, t in enumerate(ins):
            y = 68 + (k - (len(ins) - 1) / 2) * 28
            s += arrow(x + 18, y, x + 61, y, B if "note" in t else O) + text(x + 38, y - 5, t.replace(" sound", "").replace("sidechain", "side"), 8)
        for k, t in enumerate(outs):
            y = 68 + (k - (len(outs) - 1) / 2) * 28
            s += arrow(x + 170, y, x + 214, y, B if "note" in t else O) + text(x + 192, y - 5, t.replace(" stereo outputs", " x stereo"), 8)
    return svg(736, 128, s)

def daw_state():
    s = group(10, 8, 330, 150, "saved in the DAW project") + group(370, 8, 330, 150, "not in the project")
    s += box(30, 36, 136, 48, "the whole graph", "modules by name, wires, values", O) + box(182, 36, 136, 48, "all the knobs", "and the presets", O) + box(30, 98, 136, 46, "what you drew", "steps, blocks and curves", O) + box(182, 98, 136, 46, "where sounds are", "only the path to the file", B)
    s += box(390, 36, 136, 48, "the sound files", "keep them, or put them in sounds/", L) + box(542, 36, 136, 48, "your own modules", "the .mod and .h files", L) + box(390, 98, 136, 46, "pictures", "for the front", L) + box(542, 98, 136, 46, "Smie itself", "so keep the folder", L)
    return svg(710, 166, s)

def configs():
    s = box(10, 18, 150, 46, "configs/smie_synth.cfg", "comes with Smie", L) + box(10, 84, 150, 46, "~/.config/smie/\nsmie_synth.cfg", "", O)
    s += arrow(160, 41, 214, 60, L) + arrow(160, 107, 214, 86, O) + box(216, 50, 132, 48, "one of them", "yours, if there is one", D)
    s += box(10, 152, 150, 40, "configs/settings.cfg", "", L) + box(10, 204, 150, 40, "~/.config/smie/\nsettings.cfg", "", O) + arrow(160, 172, 214, 190, L) + arrow(160, 224, 214, 206, O) + box(216, 174, 132, 48, "both of them", "line by line, yours last", D)
    s += arrow(348, 74, 408, 112) + arrow(348, 198, 408, 152) + box(410, 108, 118, 48, "the program", "what it looks like when\nit starts first time", D)
    s += box(570, 40, 146, 48, "~/.local/state/smie/", "what you moved and chose", B) + arrow(570, 74, 520, 106, B) + box(570, 172, 146, 48, "--out, --tempo ..", "on the command line", B) + arrow(570, 190, 520, 158, B)
    return svg(724, 254, s)

def blocks():
    s = text(10, 16, "one block from the DAW, 256 samples", 9.5, M, "start", "600")
    for i in range(4): s += '<rect x="%g" y="24" width="168" height="30" fill="%s" stroke="%s"/>' % (10 + i * 172, "#fff", L) + text(94 + i * 172, 43, "64 samples")
    s += line([(10, 100), (182, 100), (182, 84), (354, 84), (354, 76), (526, 76), (526, 92), (698, 92)], B)
    pts = [(10 + i * 2, 134 - 12 * math.sin(i / 344 * 6.28 * 3)) for i in range(345)]
    s += line(pts, O) + text(10, 70, "a param: a new value for each piece", 9, B, "start") + text(10, 160, "a signal: a new value for each sample", 9, O, "start")
    return svg(708, 168, s)

def architecture():
    s = box(10, 8, 226, 40, "build/smie", "a program, through JACK or PipeWire", O) + box(244, 8, 226, 40, "smie.clap and smie.vst3", "in the DAW", O) + box(478, 8, 226, 40, "build/smie-cli", "the command line", O)
    s += box(10, 58, 460, 40, "src/app and src/extensions", "windows, panels, menus, actions", B) + box(478, 58, 226, 40, "src/export and templates", "makes plugins", G)
    s += box(10, 108, 226, 40, "src/front", "draws and turns the front of a plugin", B) + box(244, 108, 226, 40, "src/live", "compiles, loads, plays and swaps", D) + box(478, 108, 226, 40, "src/vst3", "a VST3 around a CLAP", G)
    s += box(10, 158, 226, 40, "src/core", "configs, layout, text, themes", D) + box(244, 158, 460, 40, "src/graph", "modules, graphs, containers, and the C code that is made of them", D)
    s += box(10, 208, 226, 40, "SA_Toolkit2", "windows, drawing, plugin formats", L, P) + box(244, 208, 226, 40, "gcc", "run as a program of its own", L, P) + box(478, 208, 226, 40, "modules/, examples/, themes/ ..", "text files, all of them", L, P)
    return svg(714, 256, s)

def swap():
    s = text(10, 22, "the old one", 9.5, M, "start") + text(10, 62, "the new one", 9.5, M, "start") + text(10, 102, "what you hear", 9.5, M, "start")
    s += line([(100, 12), (360, 12), (420, 28), (440, 28)], L, 1.4) + line([(100, 68), (360, 68), (420, 52), (700, 52)], B, 1.4)
    s += line([(100 + i, 98 - 9 * math.sin(i / 9) * (1 if i < 260 else 1)) for i in range(600)], O)
    s += '<rect x="360" y="4" width="60" height="112" fill="%s" fill-opacity="0.12"/>' % O + text(390, 128, "10 ms, from one to the other")
    s += text(230, 52, "gcc works. nobody waits for it") + text(560, 74, "the notes, the echoes and the phases go on: their memory is copied")
    return svg(710, 138, s)

def front_page():
    s = box(8, 36, 84, 44, "graph", "K, wires") + arrow(92, 58, 124, 58) + box(126, 36, 96, 44, "knob", "in the inspector", B) + arrow(222, 58, 254, 58) + box(256, 36, 96, 44, "Front", "Edit", O) + arrow(352, 58, 384, 58) + box(386, 36, 96, 44, "Presets", "Save as new", O) + arrow(482, 58, 514, 58) + box(516, 36, 90, 44, "Export", "", G) + arrow(606, 58, 636, 58) + box(638, 36, 78, 44, "your DAW", "")
    return svg(724, 92, s)

def distribution():
    s = group(10, 8, 220, 130, "you give away") + group(250, 8, 220, 130, "you keep") + group(490, 8, 220, 130, "they need")
    s += box(30, 34, 180, 40, "name.clap or name.vst3", "sounds and pictures are inside", G) + box(30, 84, 180, 40, "licenses.txt, and a README", "", G)
    s += box(270, 34, 180, 40, "the .graph file", "and your own modules", O) + box(270, 84, 180, 40, "the id", "never change it", O)
    s += box(510, 34, 180, 40, "64-bit Linux, X11, OpenGL", "with a glibc as new as yours", L) + box(510, 84, 180, 40, "a DAW with CLAP or VST3", "not Smie, and not gcc", L)
    return svg(720, 146, s)

DRAWINGS = {f.__name__: f for f in (voices, phase, spectrum, modulation, controls, ways, pipeline, kinds, daw_state, configs, blocks, architecture, swap, front_page, distribution)}
