# the parts of the manual that are made from the source: "!modules sources" in a chapter calls part_modules(book,"sources")

import glob, hashlib, html, os, re, subprocess
from smie_files import *

def esc(text): return html.escape(str(text), quote=False)

def code(text, kind="", caption=""):
    from make_manual import code_block
    return code_block(text, kind, caption)

def small_picture(path, build, wide=0.0):
    """fewer colors, and not more points than paper can show, so the pdf isn't larger than it must be. wide: how wide it is on the page, in mm"""
    from PIL import Image, ImageChops, ImageStat
    folder = os.path.join(build, "pictures")
    os.makedirs(folder, exist_ok=True)
    name = os.path.join(folder, "%s_%s.png" % (os.path.splitext(os.path.basename(path))[0], hashlib.md5((path + str(os.path.getmtime(path)) + str(wide)).encode()).hexdigest()[:8]))
    if not os.path.exists(name):
        im = Image.open(path).convert("RGB")
        if max(im.size) > 2300: im.thumbnail((2300, 2300), Image.LANCZOS)
        most = int(wide / 25.4 * 240.0)                # points for each inch
        if most and im.size[0] > most * 1.1: im = im.resize((most, int(im.size[1] * most / im.size[0])), Image.LANCZOS)
        few = im.quantize(96, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)       # small, and wires keep their colors
        if max(ImageStat.Stat(ImageChops.difference(im, few.convert("RGB"))).mean) > 2.0: few = im.quantize(224, dither=Image.Dither.NONE)     # like a photo
        few.save(name, optimize=True) if path.endswith(".png") else im.save(name)
    return "file://" + name

def comment_top(text):
    """the comment at the top of a .h or .c file, without the signs"""
    m = re.match(r"\s*/\*(.*?)\*/", text, re.S)
    if m:
        lines = m.group(1).split("\n")
        lines[0] = lines[0].lstrip()
        rest = [l for l in lines[1:] if l.strip()]
        cut = min([len(l) - len(l.lstrip()) for l in rest] or [0])
        return "\n".join([lines[0]] + [l[cut:] for l in lines[1:]]).strip("\n")
    lines = []
    for line in text.split("\n"):
        if line.startswith("//"): lines.append(line[3:] if line.startswith("// ") else line[2:])
        elif lines: break
        elif line.strip(): break
    return "\n".join(lines)

def about_graph(text):
    lines = []
    for line in text.split("\n"):
        if line.startswith("#"): lines.append(line[1:].strip())
        elif line.startswith("smie-graph") or not line.strip(): continue
        else: break
    return " ".join(lines)

def capital(text): return text[:1].upper() + text[1:] if text else text

def names_as_code(book, text):
    """in the short texts from the files the names of modules stand without any marks"""
    return esc(text)

# ---------------------------------------------------------------- modules

def number(text):
    if text is None: return ""
    return text

def range_text(pin):
    if pin.kind != "param": return ""
    if pin.show and "/" in pin.show: return pin.show.replace("/", ", ").replace("_", " ")
    low, high = pin.low or "0", pin.high or "1"
    text = "%s to %s" % (low, high)
    if pin.show == "whole": text += ", whole numbers"
    if pin.scale == "log": text += ", log"
    return text

def start_text(pin):
    start = pin.start
    if start is None: return "0" if pin.kind != "spectrum" else ""
    if pin.show and "/" in pin.show:
        names = pin.show.split("/")
        try: return names[int(float(start) - float(pin.low or 0))].replace("_", " ")
        except Exception: pass
    return start + (" " + pin.unit if pin.unit else "")

def pin_table(book, m):
    if not m.inputs and not m.outputs: return ""
    rows = []
    for title, pins in (("in", m.inputs), ("out", m.outputs)):
        for pin in pins:
            kind = '<span class="pin %s">%s</span>' % (pin.kind, pin.kind)
            rows.append("<tr><td>%s</td><td><code>%s</code></td><td>%s</td><td>%s</td><td>%s</td><td>%s</td></tr>" % (
                title, pin.name, kind, esc(start_text(pin)) if title == "in" else "", esc(range_text(pin)), esc(capital(pin.about))))
    return '<table class="pins"><thead><tr><th></th><th>name</th><th>kind</th><th>starts at</th><th>range</th><th>what it is</th></tr></thead><tbody>%s</tbody></table>' % "".join(rows)

def facts(book, m):
    """what else the file says: late, a tail, units, sound files ..."""
    out = []
    w = m.words
    if "voices" in w:
        out.append({"start": "Everything after it runs once for each note", "mix": "Adds the notes together: what comes after it is there once", "last": "Shows the note that was played last"}[w["voices"][0]])
    if "latency" in w: out.append("Late: " + " ".join(w["latency"]).replace(" or ", " s, or ") + " s. The DAW makes up for it")
    if "uses" in w: out.append("Units: " + ", ".join('<a href="#unit-%s"><code>%s</code></a>' % (u, u) for u in w["uses"]))
    if "file" in w: out.append("Plays a sound file")
    if "picture" in w: out.append("Shows a picture file")
    if m.has_picture: out.append("Has a picture" + (" you can use with the mouse" if "mouse" in m.sections else ""))
    if "values" in w: out.append("Remembers what you draw in it, in the graph and in the DAW project")
    if "early" in m.sections: out.append("Can be used in a loop")
    if "takes" in w: out.append("Takes over midi: " + ", ".join(x for x in w["takes"][:1]))
    out.append("File: <code>%s</code>" % m.path)
    return '<div class="facts">%s</div>' % " &middot; ".join(out)

_examples = None
def examples():
    global _examples
    if _examples is None:
        _examples = {}
        for path in sorted(p for k in ("instruments", "effects", "other") for p in glob.glob(os.path.join(HOME, "examples", k, "*.graph"))):
            _examples[os.path.relpath(path, os.path.join(HOME, "examples"))[:-6]] = open(path, encoding="utf-8").read()
    return _examples

def used_in(name):
    result = []
    for where, text in examples().items():
        if re.search(r"^node\s+\S+\s+%s\s" % re.escape(name), text, re.M) or re.search(r"^node\s+%s\d*\s+container\b" % re.escape(name), text, re.M): result.append(where)
    return result

def picture_of(path, book, caption=""):
    from PIL import Image
    w, h = Image.open(path).size
    # 2 pixels in the picture are one in smie. small things are shown at one size, and only large ones are made smaller
    size = min(78.0, w * 0.075, 118.0 * w / h)
    wide = w * 0.075 > 96
    if wide: size = min(174.0, w * 0.075, 120.0 * w / h)
    return size, wide, '<figure class="%s" style="width:%.0fmm"><img src="%s" style="width:%.0fmm">%s</figure>' % ("setup wide" if wide else "setup side", size, small_picture(path, book_build(), size), size,
        "<figcaption>%s</figcaption>" % caption if caption else "")

def beside(body, picture, wide, high):
    """text to the left of a picture. what there isn't room for comes below. (a float would go out of the page)"""
    texts = [m.group(0) for m in re.finditer(r"<(p|ul|ol|table|div|blockquote|h3|h4|figure)\b.*?</\1>\s*", body, re.S)]
    if "".join(texts).replace("\n", "") != body.replace("\n", ""): texts = [body]
    room = high / 4.9; per_line = (174 - 7 - wide) / 1.72
    left, used = [], 0.0
    while texts:
        plain = re.sub(r"<[^>]+>", "", texts[0])
        lines = sum(1.5 + len(x) / per_line for x in (plain.strip().split("\n") if "<li" in texts[0] or "<tr" in texts[0] else [plain]))
        if left and used + lines > room + 3: break
        used += lines; left.append(texts.pop(0))
    if left and re.match(r"<(h\d|p><b|p><strong)", left[-1]) and texts and len(re.sub(r"<[^>]+>", "", left[-1])) < 30: texts.insert(0, left.pop())     # not a title alone
    return '<table class="beside"><tr><td class="words">%s</td><td style="width:%.0fmm">%s</td></tr></table>%s' % ("".join(left), wide + 3, picture, "".join(texts))

def book_build(): return os.path.join(HERE, "build")

def module_entry(book, m):
    note = book.notes.get(m.name)
    out = ['<article class="module"><h2 id="module-%s">%s%s</h2>' % (m.name, m.name, book.mark(m.name))]
    def words(x): return re.findall(r"\w+", re.sub(r"[`*]", "", x).lower())[:5]
    if not note or words(note.text) != words(m.about): out.append('<p class="about">%s</p>' % esc(capital(m.about)))        # not the same thing twice
    path = os.path.join(HERE, "pictures", "modules", m.name + ".png")
    picture = ""
    if os.path.exists(path): size, wide, picture = picture_of(path, book)
    body = book.module_links(book.markdown(note.text.strip())) if note else ""
    if picture and not wide:
        from PIL import Image
        w, h = Image.open(path).size
        out.append(beside(body, picture, size, size * h / w))
    else: out.append('<div class="body">%s</div>' % body)
    if picture and wide: out.append(picture)
    out.append('<div class="clear"></div>')
    out.append(pin_table(book, m))
    out.append(facts(book, m))
    where = used_in(m.name)
    if where:
        show = where[:9]
        out.append('<p class="also"><b>In the examples:</b> %s%s</p>' % (", ".join('<a href="#example-%s">%s</a>' % (os.path.basename(w), os.path.basename(w)) for w in show), " and %i more" % (len(where) - 9) if len(where) > 9 else ""))
    if note and note.more:
        links = []
        for key in note.more:
            if key not in book.links: from_make_manual_problem("no link " + key); continue
            book.used_links.add(key)
            links.append('<a class="web" href="%s">%s</a>' % (esc(book.links[key][1]).replace('"', "&quot;"), esc(book.links[key][0])))
        out.append('<p class="also"><b>Read more:</b> %s</p>' % ", ".join(links))
    lines = m.text.strip().count("\n") + 1
    if m.group != "containers" and lines <= 26:
        out.append(code(m.text.strip(), "mod", "all of %s" % m.path))
    out.append("</article>")
    return "".join(out)

def from_make_manual_problem(text):
    import __main__
    __main__.problem(text)

def part_modules(book, group):
    """all the modules in a group, with the words about the group first"""
    names = [n for n, m in book.everything.items() if m.group == group]
    order = list(book.notes)
    names.sort(key=lambda n: order.index(n) if n in order else 999)
    out = [book.module_links(book.markdown(book.groups.get(group, "")))]
    out.append('<table class="plain overview"><tbody>%s</tbody></table>' % "".join('<tr><td><a href="#module-%s"><code>%s</code></a></td><td>%s</td></tr>' % (n, n, esc(book.everything[n].about)) for n in names))
    out += [module_entry(book, book.everything[n]) for n in names]
    return "".join(out)

def part_module_table(book, what):
    out = []
    groups = GROUP_ORDER + sorted({m.group for m in book.everything.values()} - set(GROUP_ORDER))
    for group in groups:
        names = sorted(n for n, m in book.everything.items() if m.group == group)
        if names: out.append('<p class="grouplist"><b>%s</b> %s</p>' % (group, " ".join('<a class="mod" href="#module-%s"><code>%s</code></a>' % (n, n) for n in names)))
    return "".join(out)

# ---------------------------------------------------------------- examples

def knob_table(book, text):
    """the knobs of an example: what each one turns"""
    nodes = {m.group(1): m.group(2) for m in re.finditer(r"^node\s+(\S+)\s+(\w+)", text, re.M)}
    rows = []
    for m in re.finditer(r'^knob\s+(\S+)\.(\w+)\s+(?:"([^"]*)"|(\S+))', text, re.M):
        kind = nodes.get(m.group(1), "")
        link = '<a class="mod" href="#module-%s"><code>%s</code></a>' % (kind, kind) if kind in book.everything else ("a container" if kind == "container" else esc(kind))
        rows.append("<tr><td><b>%s</b></td><td><code>%s</code> on %s%s</td></tr>" % (esc(m.group(3) or m.group(4)), m.group(2), link, "" if m.group(1) == kind else ", called <code>%s</code>" % esc(m.group(1))))
    if not rows: return ""
    half = (len(rows) + 1) // 2
    table = lambda r: '<table class="plain knobs"><tbody>%s</tbody></table>' % "".join(r)
    presets = re.findall(r'^preset\s+"([^"]*)"', text, re.M)
    out = '<div class="keep"><p class="also"><b>The knobs</b></p><table class="two"><tr><td>%s</td><td>%s</td></tr></table></div>' % (table(rows[:half]), table(rows[half:]) if rows[half:] else "")
    if presets: out += '<p class="also"><b>Presets:</b> %s</p>' % ", ".join(esc(p) for p in presets)
    return out

def part_examples(book, folder):
    out = []
    for where, text in examples().items():
        if not where.startswith(folder + "/"): continue
        name = os.path.basename(where)
        title = re.search(r'^plugin name\s+"([^"]*)"', text, re.M)
        out.append('<article class="example"><h2 id="example-%s">%s%s</h2>' % (name, name, book.mark("%s!example" % name)))
        out.append('<p class="about">%s</p>' % esc(capital(about_graph(text))))
        extra = os.path.join(HERE, "chapters", "examples", name + ".md")
        from PIL import Image
        paths = [os.path.join(HERE, "pictures", "examples", "%s_%s.png" % (name, kind)) for kind in ("front", "graph")]
        for path in paths:
            if not os.path.exists(path): from_make_manual_problem("no picture: " + path)
        paths = [p for p in paths if os.path.exists(p)]
        sizes = [Image.open(p).size for p in paths]
        titles = ["The front", "The graph"]
        together = len(paths) == 2 and sizes[1][0] / sizes[1][1] < 0.8 and sizes[0][0] / sizes[0][1] < 2.2
        if together:                                         # a high graph is beside the front, as high as there is room for
            graph = min(66.0, sizes[1][0] * 0.075, 150.0 * sizes[1][0] / sizes[1][1])
            front = min(174.0 - 6 - graph, sizes[0][0] * 0.085)
            widths = [front, graph]
            out.append('<table class="beside"><tr>')
        else: widths = [min(174.0, w * k, high * w / h) for (w, h), k, high in zip(sizes, (0.085, 0.07), (88.0, 88.0))]
        for path, wide, caption in zip(paths, widths, titles):
            figure = '<figure class="setup example %s"><img src="%s" style="width:%.0fmm"><figcaption>%s</figcaption></figure>' % (caption[4:], small_picture(path, book_build(), wide), wide, caption)
            out.append("<td>%s</td>" % figure if together else figure)
        if together: out.append("</tr></table>")
        out.append(knob_table(book, text))
        if os.path.exists(extra): out.append(book.module_links(book.markdown(open(extra, encoding="utf-8").read())))
        used = sorted({m.group(1) for m in re.finditer(r"^node\s+\S+\s+(\w+)", text, re.M)} - {"container"})
        out.append('<div class="facts">%s &middot; %i modules &middot; %i knobs &middot; File: <code>examples/%s.graph</code></div>' % (esc(title.group(1)) if title else name, len(re.findall(r"^node ", text, re.M)), len(re.findall(r"^knob ", text, re.M)), where))
        out.append('<p class="also"><b>Made of:</b> %s</p></article>' % " ".join('<a class="mod" href="#module-%s"><code>%s</code></a>' % (n, n) if n in book.everything else "<code>%s</code>" % n for n in used))
    return "".join(out)

def part_graph_picture(book, words, body=""):
    """!graph_picture name caption: a graph from recipes/, drawn by smie"""
    name, _, caption = words.partition(" ")
    path = os.path.join(HERE, "pictures", "recipes", name + ".png")
    if not os.path.exists(path): from_make_manual_problem("no picture of the recipe " + name); return ""
    from PIL import Image
    w, h = Image.open(path).size
    side = w / h < 0.85
    size = min(78.0, w * 0.075, 108.0 * w / h) if side else min(174.0, w * 0.075, 150.0 * w / h)
    figure = '<figure class="setup %s"><img src="%s" style="width:%.0fmm"><figcaption>%s</figcaption></figure>' % ("side" if side else "wide", small_picture(path, book_build(), size), size, caption or name + ".graph")
    return beside(body, figure, size, size * h / w + 5) if side else figure + body

# ---------------------------------------------------------------- files and docs

def part_file(book, words):
    """!file configs/smie.cfg: all of a file, as it is"""
    name, _, caption = words.partition(" ")
    kind = {".cfg": "cfg", ".mod": "mod", ".graph": "graph", ".c": "c", ".h": "c"}.get(os.path.splitext(name)[1], "sh")
    name, _, lines = words.partition("|")                  # !file licenses.txt | 24: only the first lines
    if lines: name = name.strip(); caption = ""
    text = read(name).rstrip()
    return code("\n".join(text.split("\n")[:int(lines)]).rstrip() if lines else text, kind, caption or name)

def part_top(book, name):
    """!top src/x.h: only the comment at the top"""
    return code(comment_top(re.sub(r"^#.*\n|^//-+\n", "", read(name), flags=re.M).lstrip()), "sh", name)

def part_include(book, words):
    """!include docs/modules.md | Libraries | 1: a section of one of the other documents, with all that is below it. the number moves the headings"""
    name, title, shift, only = [x.strip() for x in (words + "|||").split("|")[:4]]      # only: not what has headings of its own
    lines = read(name).split("\n")
    out, level = [], 0
    inside_code = False
    for line in lines:
        if line.startswith("```"): inside_code = not inside_code
        m = None if inside_code else re.match(r"^(#+) (.*)$", line)
        if level and m and (only or len(m.group(1)) <= level): break
        if not level and m and re.sub(r" \(built\)$", "", m.group(2)) == title:
            level = len(m.group(1)); continue
        if level: out.append(line)
    if not level: from_make_manual_problem("%s has no section called %s" % (name, title))
    text = re.sub(r"(\|\n)\n(?=\|[^\n]*\n(?!\|[-:| ]+\|\n))", r"\1", "\n".join(out))      # an empty line in the middle of a table
    return book.module_links(book.markdown(text, int(shift or 0)))

# ---------------------------------------------------------------- lists

def action_list():
    where, result = {}, {}
    text = "\n".join(open(p, encoding="utf-8").read() for p in sorted(glob.glob(os.path.join(HOME, "src", "extensions", "*.h")) + glob.glob(os.path.join(HOME, "src", "app", "*.h"))))
    for m in re.finditer(r'(?:actions\.add|fallback)\(\{ "([a-z_.]+)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)"', text):
        if not m.group(1).endswith("."): result.setdefault(m.group(1), [m.group(2), m.group(3), m.group(4)])
    helps = dict(re.findall(r'\{ "([a-z_.0-9]+)",\s*"([^"]*)" \}', read("src", "core", "smie_action_help.h")))
    return result, helps

def part_actions(book, _):
    actions, helps = action_list()
    extra = {"F5": "file.export_clap", "F6": "file.export_vst3"}
    out = []
    for menu in ("File", "Patch", "Edit", "View", "Module", "Container", "Text", "Sound", ""):
        rows = ""
        for name, (title, m, key) in sorted(actions.items()):
            if m != menu: continue
            keys = [key] if key else []
            if name == "edit.redo": keys.append("Ctrl+Shift+Z")
            keys += [k for k, a in extra.items() if a == name]
            rows += "<tr><td>%s</td><td>%s<code>%s</code></td><td>%s</td><td>%s</td></tr>" % (esc(title), book.mark(name), name, "<br>".join("<kbd>%s</kbd>" % k for k in keys), esc(capital(helps.get(name, ""))))
        if rows: out.append('<h3>%s</h3><table class="plain actions"><thead><tr><th>in the menu</th><th>name</th><th>keys</th><th>what it does</th></tr></thead><tbody>%s</tbody></table>' % (("The menu " + menu) if menu else "Not in a menu", rows))
    return "".join(out)

def part_units(book, _):
    out = []
    for path in sorted(glob.glob(os.path.join(HOME, "units", "*.h"))):
        name = os.path.basename(path)[:-2]
        text = open(path, encoding="utf-8").read()
        users = [n for n, m in book.modules.items() if name in m.words.get("uses", [])]
        out.append('<h2 id="unit-%s">%s%s</h2>' % (name, name, book.mark(name + "!unit")))
        extra = os.path.join(HERE, "units", name + ".md")
        out.append(knob_table(book, text))
        if os.path.exists(extra): out.append(book.module_links(book.markdown(open(extra, encoding="utf-8").read())))
        else: from_make_manual_problem("no text about the unit %s: write docs/manual/units/%s.md" % (name, name))
        out.append(code(comment_top(text), "sh", "from the top of units/%s.h" % name))
        if users: out.append('<p class="also"><b>Used by:</b> %s</p>' % " ".join('<a class="mod" href="#module-%s"><code>%s</code></a>' % (u, u) for u in users))
    return "".join(out)

def part_links(book, _):
    rows = sorted({v: k for k, v in book.links.items()}.items(), key=lambda x: x[0][0].lower())
    rows = [(k, v) for v, k in rows]
    return '<div class="links">%s</div>' % "".join('<p><a class="web" href="%s">%s</a><br><span class="address">%s</span></p>' % (a.replace('"', "&quot;"), esc(t), esc(a)) for k, (t, a) in rows)

def part_command(book, words):
    """!command build/smie --help: what a program says"""
    try: text = subprocess.run(words.split(), cwd=HOME, capture_output=True, text=True, timeout=20).stdout
    except Exception: text = ""
    if not text: from_make_manual_problem("no answer from " + words)
    return code(text, "sh", words)

def part_api(book, _):
    return code(read("src", "api", "smie_api.h").strip(), "c", "src/api/smie_api.h")

def part_reserved(book, _):
    """the names that can't be used, from the code that says no"""
    text = read("src", "graph", "smie_text.h")
    text = text[text.index("reserved[] = {"):]
    names = re.findall(r'"(\w+)"', text[:text.index("};")])
    return '<p class="reserved">%s</p>' % " ".join("<code>%s</code>" % n for n in names)

def part_source_map(book, folder):
    """!source_map src/graph: all files in a folder, with the first sentence from the comment in each"""
    rows = ""
    for path in sorted(glob.glob(os.path.join(HOME, folder, "*.h")) + glob.glob(os.path.join(HOME, folder, "*.cpp"))):
        text = open(path, encoding="utf-8").read()
        m = re.search(r"/\*(.*?)\*/", text[:3000], re.S)
        about = " ".join((m.group(1) if m else "").replace("-----", "").split()).strip("- ")
        name = os.path.basename(path)
        if name == "vst3_c_api.h": about = "from Steinberg (MIT). VST3 in plain C"
        about = re.split(r"(?<=[a-z)])[.:;](?= )", about)[0].strip()
        if len(about) > 190: about = about[:190].rsplit(" ", 1)[0] + " ..."
        rows += "<tr><td><code>%s</code></td><td class='number'>%d</td><td>%s</td></tr>" % (name, text.count("\n"), esc(about))
    return '<table class="plain sources"><thead><tr><th>%s/</th><th>lines</th><th></th></tr></thead><tbody>%s</tbody></table>' % (folder, rows)

def part_folder_tree(book, _):
    return ""

# ---------------------------------------------------------------- before the chapters

def counts(book, text):
    """{modules} and the others, so the numbers are always right"""
    units = glob.glob(os.path.join(HOME, "units", "*.h"))
    return text.replace("{modules}", str(len(book.modules))).replace("{containers}", str(len(book.containers))).replace("{examples}", str(len(examples()))).replace("{units}", str(len(units))).replace("{version}", version())

def part_keyboards(book, _):
    names = re.findall(r"^\[([^\]]+)\]", read("configs", "keyboards.cfg"), re.M)
    return "<p>%s.</p>" % ", ".join("<b>%s</b>" % esc(n) for n in names)

def part_recipes(book, _):
    from smie_notes import load_recipes
    out = []
    for name, note in load_recipes().items():
        title = capital(name.replace("_", " "))
        out.append('<article class="example"><h2 id="recipe-%s">%s%s</h2>' % (name, title, book.mark(title + "!recipe")))
        out.append(part_graph_picture(book, name, book.module_links(book.markdown(note.text))) + "</article>")
    return "".join(out)

def version():
    return re.search(r'"(\d+\.\d+\.\d+)"', read("src", "core", "smie_version.h")).group(1)

def cover(book):
    picture = os.path.join(HERE, "pictures", "windows", "cover.png")
    img = '<img src="%s">' % small_picture(picture, book_build()) if os.path.exists(picture) else ""
    return '<section class="cover"><div class="title">Smie</div><div class="tag">A modular synth for musicians,<br>and a workshop for coders</div>%s<div class="what">The manual</div><div class="version">for version %s</div></section>' % (img, version())

def about_pages(book):
    text = open(os.path.join(HERE, "chapters", "about_this_book.txt"), encoding="utf-8").read()
    text = counts(book, text)
    return '<section class="aboutbook">%s</section>' % book.markdown(text)

# ---------------------------------------------------------------- is anything missing?

def check(book, body):
    for name, m in book.everything.items():
        if name not in book.notes: yield "the module %s has no text: write about it in docs/manual/modules/" % name
        elif not os.path.exists(os.path.join(HERE, "pictures", "modules", name + ".png")): yield "no picture of %s: bash docs/manual/tools/all_pictures.sh %s" % (name, name)
    for name in book.notes:
        if name not in book.everything: yield "there is a text about %s, but the module is gone" % name
    if 'id="config-words"' in body:
        plain = html.unescape(re.sub(r"<[^>]+>", " ", body))
        words = set()
        for path in glob.glob(os.path.join(HOME, "src", "**", "*.*"), recursive=True):
            words |= set(re.findall(r'[cC]onfig\w*(?:\.|->)get\w*\("(?:app|sound|look|export|folders|libraries)",\s*"(\w+)"', open(path, encoding="utf-8", errors="replace").read()))
        for w in sorted(words):
            if not re.search(r"\b%s\b" % w, plain): yield "the config word %s isn't explained" % w
        actions, helps = action_list()
        for a in actions:
            if a not in helps and not a.startswith("knobs."): yield "the action %s has no help in src/core/smie_action_help.h" % a
        for path in sorted(glob.glob(os.path.join(HOME, "extensions", "*"))):
            if os.path.basename(path) not in plain: yield "the extension %s isn't in the manual" % os.path.basename(path)
