#!/usr/bin/env python3
# makes the manual: chapters/*.md + modules/*.md + what is in the source -> build/manual.html -> smie-manual.pdf
#
#   pip install weasyprint markdown pillow
#   python3 docs/manual/make_manual.py              the pdf
#   python3 docs/manual/make_manual.py --check      only says what is missing: modules without a text, config words nobody has explained ..
#   python3 docs/manual/make_manual.py --only 20    only chapters where the file name begins with 20, for a quick look
#
# README.md in this folder tells how it is put together.

import glob, html, os, re, sys, subprocess
import markdown
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from smie_files import *
from smie_notes import load_notes
from smie_drawings import DRAWINGS
import smie_parts

BUILD = os.path.join(HERE, "build")
PDF = os.path.join(HOME, "docs", "smie-manual.pdf")
problems = []
def problem(text):
    if text not in problems: problems.append(text)

def slug(text):
    text = re.sub(r"<[^>]*>", "", text)
    text = re.sub(r"[^a-z0-9_ -]", "", html.unescape(text).lower().replace(" (built)", "")).strip()
    return re.sub(r"\s+", "-", text)

# ---------------------------------------------------------------- code with colors

C_WORDS = r"\b(float|double|int|unsigned|char|void|const|static|inline|if|else|for|while|do|return|break|continue|switch|case|default|struct|typedef|sizeof|enum|size_t|long|short|include|define)\b"
MOD_WORDS = r"^(module|group|version|voices|meter|uses|link|package|file|picture|latency|takes|main|key_names|tail|values|size|in|out)\b"
MOD_SECTIONS = r"^(include|state|tables|prepare|close|init|block|early|sample|gfx|mouse):"
GRAPH_WORDS = r"^(\s*)(smie-graph|plugin|node|pin|switch|oversample|latency|values|show|file|set|wire|knob|preset|front)\b"

def color(text, kind=""):
    out = []
    in_code = False
    if not kind:
        if re.search(MOD_SECTIONS, text, re.M) or re.search(r"^module ", text, re.M): kind = "mod"
        elif re.search(r"^\[\w[^\]]*\]\s*(#.*)?$", text, re.M): kind = "cfg"
        elif re.search(r"^\s*(node|wire|knob|set|front) ", text, re.M): kind = "graph"
        elif re.search(r"[;{}]\s*(//.*)?$", text, re.M): kind = "c"
        else: kind = "sh"
    for line in text.split("\n"):
        code, comment = line, ""
        section = kind == "mod" and re.match(MOD_SECTIONS, line)
        if section: in_code = True
        if kind == "c" or (kind == "mod" and in_code):
            m = re.search(r"//.*$|/\*.*$", line)
            if m and line[:m.start()].count('"') % 2 == 0: code, comment = line[:m.start()], line[m.start():]
        else:
            m = re.search(r"(^|\s)#.*$", line)
            if m and line[:m.start()].count('"') % 2 == 0: code, comment = line[:m.start()], line[m.start():]
        code = html.escape(code, quote=False)
        if section: code = '<b class="ks">' + code + "</b>"
        elif kind == "c" or (kind == "mod" and in_code):
            code = re.sub(r'("[^"]*")', r'<i class="kt">\1</i>', code)
            code = re.sub(C_WORDS + r'(?![^<]*</i>)', r'<b class="kw">\1</b>', code)
        elif kind == "mod": code = re.sub(MOD_WORDS, r'<b class="kw">\1</b>', code)
        elif kind == "graph": code = re.sub(GRAPH_WORDS, r'\1<b class="kw">\2</b>', code)
        elif kind == "cfg":
            code = re.sub(r"^(\s*)(\[[^\]]*\])", r'\1<b class="ks">\2</b>', code)
            code = re.sub(r"^(\s*)([\w ]+?)(\s*=)", r'\1<b class="kw">\2</b>\3', code)
        out.append(code + ('<i class="kc">' + html.escape(comment, quote=False) + "</i>" if comment else ""))
    return "\n".join(out)

def code_block(text, kind="", caption=""):
    text = text.strip("\n")
    lines = text.count("\n") + 1
    longest = max(len(l) for l in text.split("\n"))
    size = " small" if longest > 84 else ""
    size = " tiny" if longest > 100 else size
    cls = "code" + size + (" keep" if lines <= 16 else "")
    cap = '<div class="codecap">%s</div>' % html.escape(caption) if caption else ""
    return '<div class="codebox%s">%s<pre class="%s">%s</pre></div>' % (" keep" if lines <= 16 else "", cap, cls, color(text, kind))

# ---------------------------------------------------------------- the book

class Book:
    def __init__(self):
        self.modules = load_modules()
        self.containers = load_containers()
        self.groups, self.notes = load_notes()
        self.links = {}
        for line in open(os.path.join(HERE, "links.txt"), encoding="utf-8"):
            if line.startswith("#") or "|" not in line: continue
            key, title, address = [x.strip() for x in line.split("|")]
            self.links[key] = (title, address)
        self.used_links = set()
        self.index = {}                 # word -> list of anchors
        self.anchors = 0
        self.chapter = 0
        self.part = 0
        self.toc = []                   # (level, number, title, id)
        self.ids = {}
        self.raw = []                   # html that markdown shouldn't touch
        self.everything = dict(self.modules); self.everything.update(self.containers)

    def keep(self, text):
        self.raw.append(text)
        return "\n\n@@RAW%i@@\n\n" % (len(self.raw) - 1)

    def mark(self, word):
        """a place that the index points to"""
        self.anchors += 1
        name = "x%i" % self.anchors
        self.index.setdefault(word.strip(), []).append(name)
        return '<span class="ix" id="%s"></span>' % name

    def picture(self, name, caption="", width=""):
        path = name if os.path.isabs(name) else os.path.join(HERE, "pictures", name)
        if not os.path.exists(path): path = os.path.join(HOME, "docs", name)
        if not os.path.exists(path): problem("no picture " + name); return ""
        cap = "<figcaption>%s</figcaption>" % self.inline(caption) if caption else ""
        style = ' style="width:%s"' % width if width else ""
        return '<figure class="picture"><img src="%s"%s>%s</figure>' % (smie_parts.small_picture(path, BUILD), style, cap)

    # ------------------------------------------------ markdown

    def inline(self, text):
        return re.sub(r"^<p>|</p>$", "", self.markdown(text).strip())

    def markdown(self, text, shift=0):
        # code first, so nothing in it is changed
        def fence(m): return self.keep(code_block(re.sub("^" + m.group(1), "", m.group(3), flags=re.M), m.group(2).strip()))
        text = re.sub(r"^([ ]*)```([^\n]*)\n(.*?)^[ ]*```[ ]*$", fence, text, flags=re.M | re.S)
        lines, out, block = text.split("\n"), [], []
        before = ""
        for line in lines + [""]:                      # four spaces is code too, but not in a list
            if line.startswith("    ") and (block or (before == "" and not self.in_list(out))): block.append(line[4:]); continue
            if block and line == "": block.append(""); continue
            if block:
                out.append(self.keep(code_block("\n".join(block)))); block = []
            out.append(line); before = line.strip()
        for i in range(len(out) - 1, 0, -1):            # a list can begin right after other text
            item = r"\s*([-*]|\d+\.) "
            if re.match(item, out[i]) and out[i - 1].strip() and not re.match(item, out[i - 1]) and not out[i - 1].startswith("|") and (out[i - 1][0] != " " or "@@RAW" in "".join(out[max(0, i - 4):i])): out.insert(i, "")
        text = "\n".join(out)
        text = re.sub(r"\{\^([^}]+)\}", lambda m: self.mark(m.group(1)), text)
        text = re.sub(r"\[\[([^\]|]+)(?:\|([^\]]+))?\]\]", self.reference, text)
        text = re.sub(r"^!\[([^\]]*)\]\(([^)]+)\)(\{[^}]*\})?$", self.image, text, flags=re.M)
        if shift: text = re.sub(r"^(#+) ", lambda m: "#" * (len(m.group(1)) + shift) + " ", text, flags=re.M)
        result = markdown.markdown(text, extensions=["tables", "sane_lists", "attr_list"])
        result = re.sub(r"(?:<p>)?@@RAW(\d+)@@(?:</p>)?", lambda m: self.raw[int(m.group(1))], result)
        result = re.sub(r"<table>", '<table class="plain">', result)
        result = re.sub(r'<ol start="(\d+)">', lambda m: '<ol style="counter-reset: list-item %d">' % (int(m.group(1)) - 1), result)
        result = re.sub(r"<thead>\s*<tr>\s*(<th[^>]*></th>\s*)+</tr>\s*</thead>", "", result)
        return result

    def in_list(self, out):
        for line in reversed(out[-12:]):
            if re.match(r"\s*([-*]|\d+\.) ", line): return True
            if line and not line.startswith(" "): return False
        return False

    def reference(self, m):
        name, text = m.group(1).strip(), m.group(2)
        return '<a class="ref" href="#%s">%s</a>' % (slug(name), text or name)

    def image(self, m):
        caption, name = m.group(1), m.group(2)
        width = (m.group(3) or "").strip("{}")
        if name in DRAWINGS:
            cap = "<figcaption>%s</figcaption>" % self.inline(caption) if caption else ""
            return self.keep('<figure class="drawing">%s%s</figure>' % (DRAWINGS[name](), cap))
        return self.keep(self.picture(name, caption, width))

    def module_links(self, text):
        """`saw` in a text becomes a link to the module"""
        def one(m):
            name = m.group(1)
            return '<a class="mod" href="#module-%s"><code>%s</code></a>' % (name, name) if name in self.everything else m.group(0)
        return re.sub(r"<code>([a-z0-9_]+)</code>(?![^<]*</a>)", one, text)

    # ------------------------------------------------ headings

    def headings(self, text, link_modules=True):
        def one(m):
            level, attributes, title = int(m.group(1)), m.group(2), m.group(3)
            title = title.replace(" (built)", "")
            known = re.search(r'id="([^"]+)"', attributes)
            name = known.group(1) if known else slug(title)
            if name in self.ids:
                self.ids[name] += 1
                if not known: name = "%s-%i" % (name, self.ids[name])
            self.ids.setdefault(name, 1)
            number = ""
            if level == 1: self.chapter += 1; self.section = 0; number = str(self.chapter)
            if level == 2: self.section += 1; number = "%i.%i" % (self.chapter, self.section)
            if level <= 3: self.toc.append((level, number, title, name))
            show = '<span class="number">%s</span>' % number if number else ""
            if level == 1: show = '<span class="chapnum">Chapter %s</span>' % number
            head = html.escape(re.sub(r"<[^>]+>", "", title).replace("&amp;", "&"), quote=True)
            return '<h%i id="%s"%s data-head="%s">%s%s</h%i>' % (level, name, ' class="chapter"' if level == 1 else "", ("%s   %s" % (number, head)).strip(), show, title, level)
        return re.sub(r"<h([1-6])([^>]*)>(.*?)</h\1>", one, text, flags=re.S)

    # ------------------------------------------------ chapters

    def chapter_file(self, path):
        text = smie_parts.counts(book=self, text=open(path, encoding="utf-8").read())
        name = os.path.basename(path)
        result = []
        link = True
        block = []
        def flush():
            if block:
                part = self.markdown("\n".join(block))
                result.append(self.module_links(part) if link else part); block.clear()
        for line in text.split("\n"):
            m = re.match(r"^!(\w+)\s*(.*)$", line)
            if m and not line.startswith("![") and hasattr(smie_parts, "part_" + m.group(1)):
                flush()
                result.append(getattr(smie_parts, "part_" + m.group(1))(self, m.group(2).strip()))
            elif line.startswith("@part "):
                flush(); self.part += 1
                title, _, picture = line[6:].partition("|")
                result.append("@@PART%i@@" % self.part)
                self.toc.append((0, "Part %i" % self.part, title.strip(), "part%i" % self.part))
                self.parts = getattr(self, "parts", {}); self.parts[self.part] = [title.strip(), "", picture.strip()]
            elif line.startswith("@intro "):
                self.parts[self.part][1] += self.markdown(line[7:])
            elif line == "@nolinks": flush(); link = False
            elif line == "@links": flush(); link = True
            elif line.startswith("!") and not line.startswith("!["): problem("%s: unknown %s" % (name, line))
            else: block.append(line)
        flush()
        return self.headings("\n".join(result))

    def make_parts(self, text):
        for number, (title, intro, picture) in getattr(self, "parts", {}).items():
            inside, on = [], False
            for level, n, t, i in self.toc:
                if level == 0: on = i == "part%i" % number
                elif on and level == 1: inside.append('<li><a href="#%s"><span>%s</span> %s</a></li>' % (i, n, t))
            img = '<img src="%s">' % smie_parts.small_picture(os.path.join(HERE, "pictures", picture), BUILD) if picture and os.path.exists(os.path.join(HERE, "pictures", picture)) else ""
            text = text.replace("@@PART%i@@" % number, '<section class="part" id="part%i"><div class="partnum">Part %i</div><div class="parttitle">%s</div><div class="partintro">%s</div><ul>%s</ul>%s</section>' % (
                number, number, title, intro, "".join(inside), img))
        return text

    def make_toc(self, deep=2):
        out = []
        for level, number, title, name in self.toc:
            if level > deep: continue
            out.append('<div class="t%i"><a href="#%s"><span class="n">%s</span><span class="w">%s</span></a></div>' % (level, name, number, re.sub(r"<[^>]+>", "", title)))
        return "".join(out)

    def make_index(self):
        out, letter = [], ""
        words = {}
        for word, places in self.index.items():
            main, _, sub = word.partition("!")
            entry = words.setdefault(main, [[], {}])
            if sub: entry[1].setdefault(sub, []).extend(places)
            else: entry[0].extend(places)
        def pages(places): return "".join('<a class="p" href="#%s"></a>' % p for p in places)
        for word in sorted(words, key=lambda w: (w[0].isalpha(), w.lower().lstrip("[-."))):
            first = word[0].upper() if word[0].isalpha() else "Signs"
            if first != letter: letter = first; out.append('<div class="letter">%s</div>' % letter)
            show = "<code>%s</code>" % html.escape(word) if re.search(r"[_.\[=]", word) or word in self.everything else html.escape(word)
            out.append('<div class="i1">%s%s</div>' % (show, pages(words[word][0])))
            for sub in sorted(words[word][1]): out.append('<div class="i2">%s%s</div>' % (html.escape(sub), pages(words[word][1][sub])))
        return "".join(out)

def fix_links(text):
    ids = set(re.findall(r'id="([^"]+)"', text))
    def one(m):
        attributes, address, inside = m.group(1), m.group(2), m.group(3)
        if re.match(r"https?:", address): return m.group(0)
        target = address.split("#")[-1] if "#" in address else ""
        for t in (target, re.sub(r"-built$", "", target)):
            if t and t in ids: return '<a%s href="#%s">%s</a>' % (attributes.replace(' class="ref"', "") if not 'class="ref"' in attributes else attributes, t, inside)
        if target: problem("a link to %s goes nowhere (%s)" % (address, re.sub("<[^>]+>", "", inside)[:40]))
        return inside
    return re.sub(r'<a((?: class="[^"]*")?) href="([^"]*)"[^>]*>(.*?)</a>', one, text, flags=re.S)

def smaller(path):
    """pictures with few colors take a third of the room with a list of the colors. without pikepdf the book is the same, only larger"""
    try: import pikepdf, zlib
    except ImportError: return
    from PIL import Image
    with pikepdf.open(path) as pdf:
        for o in pdf.objects:
            if not isinstance(o, pikepdf.Stream) or o.get("/Subtype") != "/Image" or o.get("/ColorSpace") != "/DeviceRGB" or "/SMask" in o: continue
            im = pikepdf.PdfImage(o).as_pil_image().convert("RGB")
            colors = im.getcolors(256)
            if not colors: continue
            few = im.quantize(len(colors), dither=Image.Dither.NONE)
            if few.convert("RGB").tobytes() != im.tobytes(): continue        # never another picture
            w, h = few.size
            data = few.tobytes()
            rows = b"".join(b"\0" + data[i * w:(i + 1) * w] for i in range(h))
            palette = bytes(few.getpalette()[:len(colors) * 3])
            o.write(zlib.compress(rows, 9), filter=pikepdf.Name.FlateDecode, decode_parms=pikepdf.Dictionary(Predictor=15, Colors=1, BitsPerComponent=8, Columns=w))
            o.ColorSpace = pikepdf.Array([pikepdf.Name.Indexed, pikepdf.Name.DeviceRGB, len(colors) - 1, pikepdf.String(palette)])
        pdf.save(path + ".new", object_stream_mode=pikepdf.ObjectStreamMode.generate, compress_streams=True)
    os.replace(path + ".new", path)

def write_pages(doc, path):
    """where each module is, so smie can open the book there"""
    with open(path, "w", encoding="utf-8") as f:
        for number, page in enumerate(doc.pages, 1):
            for name in page.anchors:
                if name.startswith("module-"): f.write("%s %i\n" % (name[7:], number))

def main():
    os.makedirs(BUILD, exist_ok=True)
    book = Book()
    only = sys.argv[sys.argv.index("--only") + 1].split(",") if "--only" in sys.argv else None
    files = sorted(glob.glob(os.path.join(HERE, "chapters", "*.md")))
    if only: files = [f for f in files if any(os.path.basename(f).startswith(o) for o in only)]
    text = "\n".join(book.chapter_file(f) for f in files)
    text = book.make_parts(text)
    toc_deep = book.make_toc(2)
    toc_short = book.make_toc(1)
    front = smie_parts.cover(book) + smie_parts.about_pages(book)
    body = front
    body += '<section class="toc short"><h1 class="plain">The parts of this book</h1><div class="columns">%s</div></section>' % toc_short
    body += '<section class="toc"><h1 class="plain">Contents</h1>%s</section>' % toc_deep
    body += '<main>%s</main>' % text
    body += '<section class="index" id="index"><h1 class="plain">Index</h1><div class="cols">%s</div></section>' % book.make_index()
    body = fix_links(body)
    for p in smie_parts.check(book, body): problem(p)
    if not only or "--check" in sys.argv:
        for p in problems: print("  *", p)
    if "--check" in sys.argv: sys.exit(1 if problems else 0)
    page = '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Smie: the manual</title><meta name="author" content="Smie"><meta name="description" content="A modular synth for musicians, and a workshop for coders"><meta name="keywords" content="Smie, modular synth, CLAP, VST3, Linux, C, audio plugins"><link rel="stylesheet" href="%s"></head><body>%s</body></html>' % (
        "file://" + os.path.join(HERE, "manual.css"), body)
    path = os.path.join(BUILD, "manual%s.html" % ("_" + only[0] if only else ""))
    open(path, "w", encoding="utf-8").write(page)
    out = os.path.join(BUILD, "part_%s.pdf" % only[0]) if only else PDF
    import weasyprint, time, logging
    logging.getLogger("weasyprint").setLevel(logging.ERROR)
    t = time.time()
    doc = weasyprint.HTML(filename=path).render()
    doc.write_pdf(out)
    smaller(out)
    write_pages(doc, os.path.splitext(out)[0] + ".pages")
    print("%s: %i pages, %.1f MB, %.0f seconds" % (os.path.relpath(out, HOME), len(doc.pages), os.path.getsize(out) / 1e6, time.time() - t))

if __name__ == "__main__": main()
