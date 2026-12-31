#!/usr/bin/env python3
"""
makes a module for Smie of a script for Reaper (jesusonic, jsfx). it is a beginning, to go on with by hand.

    python3 tools/jsfx_to_mod.py scripts/fx_blur              makes modules/fx_blur.mod
    python3 tools/jsfx_to_mod.py scripts/*                    all of them

    --out <folder>       another place than modules/
    --name <name>        what the module is called
    --group <name>       the group in the list of modules (default: from reaper)
    --memory <count>     how many numbers there is room for in the memory of the script. it is guessed if you don't say
    --size <w>x<h>       how many points there are in the picture, if the script doesn't say
    --force              replace a module that is there already

what it couldn't do is said when it is finished, and written at the top of the module. nothing in the script is run by Reaper or Smie here, only read,
and tried for a moment to see how much memory it uses. how it works: the script is read into a tree (Parser), and the tree is written as C (Writer).
"""

import math, os, re, sys, time

#---------------------------------------------------------------------- the script, as words

TOKEN = re.compile(r"""
    (?P<space>[ \t\r\f\v]+) | (?P<line>\n) | (?P<comment>//[^\n]*) | (?P<block>/\*.*?(\*/|$))
  | (?P<number>\$x[0-9a-fA-F]+ | 0x[0-9a-fA-F]+ | \$'.' | \$~[0-9]+ | \d+\.?\d*([eE][+-]?\d+)? | \.\d+)
  | (?P<constant>\$(pi|phi|e)\b)
  | (?P<string>"(\\.|[^"\\])*")
  | (?P<name>[A-Za-z_\#][A-Za-z0-9_.\#]*)
  | (?P<op><<=|>>=|===|!==|==|!=|<=|>=|<<|>>|&&|\|\||\+=|-=|\*=|/=|%=|\^=|\|=|&=|~=|[-+*/%^~&|!<>=?:;,()\[\]])
""", re.X | re.S | re.I)

class Trouble(Exception): pass

class Token:
    __slots__ = ("kind", "text", "line", "comments", "after")
    def __init__(self, kind, text, line):
        self.kind, self.text, self.line, self.comments, self.after = kind, text, line, [], None

def read_words(text, first_line):
    words, at, line, waiting, last_line = [], 0, first_line, [], -1
    while at < len(text):
        m = TOKEN.match(text, at)
        if not m: raise Trouble(f"line {line}: can't read {text[at:at + 10]!r}")
        at, kind, piece = m.end(), m.lastgroup, m.group()
        for k in ("space", "line", "comment", "block", "number", "constant", "string", "name", "op"):
            if m.group(k) is not None: kind = k; break
        if kind == "comment" or kind == "block":
            lines = [piece[2:]] if kind == "comment" else re.sub(r"\*/$", "", piece[2:]).split("\n")
            lines = [clean(x) for x in lines]
            if words and last_line == line and kind == "comment" and words[-1].after is None: words[-1].after = lines[0]
            else: waiting += [x for x in lines if x.strip()]
        elif kind not in ("space", "line"):
            w = Token(kind, piece, line)
            w.comments, waiting = waiting, []
            words.append(w)
            last_line = line
        line += piece.count("\n")
    end = Token("end", "", line)
    end.comments = waiting
    words.append(end)
    return words

def clean(text):
    """a comment that can't break the C code or the module file"""
    return text.replace("*/", "").replace("/*", "").rstrip().rstrip("\\").expandtabs(2).encode("ascii", "replace").decode()

#---------------------------------------------------------------------- the words, as a tree
#
#   ("num", value, text)  ("str", text)  ("var", name)  ("mem", place)  ("set", op, target, value)  ("un", op, a)  ("bin", op, a, b)
#   ("if", when, a, b)    ("seq", [parts])  ("call", name, [arguments])  ("loop", count, body)  ("while", body)   a part is (tree, comments, after)

LEVELS = [("&&", "||"), ("<", ">", "<=", ">=", "==", "===", "!=", "!=="), ("&", "|", "~"), ("+",), ("-",), ("*",), ("/",), ("%", "<<", ">>"), ("^",)]
SETS = ("=", "+=", "-=", "*=", "/=", "%=", "^=", "|=", "&=", "~=")

class Parser:
    def __init__(self, words): self.words, self.at = words, 0

    def see(self): return self.words[self.at]
    def next(self): self.at += 1; return self.words[self.at - 1]
    def is_op(self, *ops): return self.see().kind == "op" and self.see().text in ops
    def fail(self, what): raise Trouble(f"line {self.see().line}: {what}")

    def need(self, op):
        if not self.is_op(op): self.fail(f"expected {op} and not {self.see().text or 'the end'}")
        return self.next()

    def program(self):
        parts, left = [], []
        while self.see().kind != "end":
            tree = self.sequence()
            parts += tree[1]
            if self.see().kind != "end":                    # one ) too many. Reaper's old compiler didn't mind
                if self.is_op(")", "]", ":"): left.append(self.see().line); self.next()
                else: self.fail(f"didn't expect {self.see().text}")
        return ("seq", parts, self.see().comments), left

    def sequence(self):
        parts = []
        while True:
            while self.is_op(";"):
                w = self.next()
                extra = list(w.comments) + ([w.after] if w.after and not parts else [])
                w.comments = []
                if extra: parts.append((None, extra, None))
                if w.after and parts and parts[-1][0] is not None and parts[-1][2] is None: parts[-1] = (parts[-1][0], parts[-1][1], w.after); w.after = None
            if self.see().kind == "end" or self.is_op(")", "]", ",", ":"): break
            first = self.at
            comments = self.see().comments
            self.see().comments = []
            tree = self.expression()
            more, after = [], None
            for w in self.words[first:self.at]:             # comments in the middle of it
                more += w.comments
                w.comments = []
                if w.after:
                    if after: more.append(after)
                    after, w.after = w.after, None
            parts.append((tree, comments + more, after))
            if not self.is_op(";"): break
        return ("seq", parts, [])

    def expression(self):
        when = self.binary(0)
        if not self.is_op("?"): return when
        self.next()
        a = b = None
        if not self.is_op(":"): a = self.expression()
        if self.is_op(":"):
            self.next()
            if not self.is_op(";", ")") and self.see().kind != "end": b = self.expression()
        return ("if", when, a, b)

    def binary(self, level):
        if level == len(LEVELS): return self.unary()
        a = self.binary(level + 1)
        while self.is_op(*LEVELS[level]):
            op = self.next().text
            a = ("bin", op, a, self.binary(level + 1))
        return a

    def unary(self):
        if self.is_op("+"): self.next(); return self.unary()
        if self.is_op("-", "!"):
            op = self.next().text
            return ("un", op, self.unary())
        a = self.value()
        if self.is_op(*SETS):
            op = self.next().text
            if a[0] == "seq" and len(a[1]) == 1: a = a[1][0][0]
            if a[0] not in ("var", "mem", "if") and not (a[0] == "call" and a[1] in ("spl", "slider", "min", "max")): self.fail(f"can't give a value to this")
            return ("set", op, a, self.expression())
        return a

    def value(self):
        w = self.next()
        if w.kind == "number": a = self.number(w)
        elif w.kind == "constant": a = ("num", {"$pi": math.pi, "$phi": 1.618033988749895, "$e": math.e}[w.text.lower()], w.text.lower())
        elif w.kind == "string": a = ("str", w.text)
        elif w.kind == "op" and w.text == "(":
            a = self.sequence()
            self.need(")")
        elif w.kind == "name":
            name = w.text.lower()
            if self.is_op("("): a = self.call(name)
            elif re.fullmatch(r"b[01]{4,}", name): a = ("num", float(int(name[1:], 2)), str(int(name[1:], 2)))          # b0001, an old way to write bits
            else: a = ("var", name, w.text)
        else: self.at -= 1; self.fail(f"didn't expect {w.text or 'the end'}")
        while self.is_op("["):
            self.next()
            place = None
            if not self.is_op("]"): place = self.expression()
            self.need("]")
            if a[0] == "var" and a[1] == "gmem": a = ("mem", place or ("num", 0.0, "0"), "gmem")
            else: a = ("mem", ("bin", "+", a, place) if place and not is_zero(place) else a, "mem")
        return a

    def number(self, w):
        t = w.text.lower()
        if t.startswith("$x") or t.startswith("0x"): v = float(int(t[2:], 16))
        elif t.startswith("$'"): v = float(ord(w.text[2]))
        elif t.startswith("$~"): v = float((1 << int(t[2:])) - 1)
        else: v = float(t)
        return ("num", v, t)

    def call(self, name):
        self.need("(")
        args = []
        while not self.is_op(")"):
            args.append(self.sequence())
            if self.is_op(","): self.next()
            elif not self.is_op(")"): self.fail(f"expected , or ) and not {self.see().text or 'the end'}")
        self.need(")")
        if name == "loop":
            if len(args) < 2: self.fail("loop needs a count and something to do")
            return ("loop", single(args[0]), args[1])
        if name == "while":
            if self.is_op("("):
                self.next()
                body = self.sequence()
                self.need(")")
                return ("whiledo", single(args[0]), body)
            return ("while", args[0])
        if name == "function": self.fail("functions made in the script (function) can't be converted yet")
        return ("call", name, [single(a) for a in args])

def is_zero(a): return a[0] == "num" and a[1] == 0.0

def single(a):
    """without ( ) when there is only one thing in it"""
    while a and a[0] == "seq":
        parts = [p for p in a[1] if p[0]]
        if len(parts) != 1: return a
        a = parts[0][0]
    return a

def replace(a, old, new):
    if a is old: return new
    if a[0] == "seq" and single(a) is old: return new
    return tuple(replace(x, old, new) if isinstance(x, tuple) else x for x in a) if a[0] == "bin" else a

def walk(a, seen):
    """calls seen(tree) for everything in a tree"""
    if a is None: return
    seen(a)
    kind = a[0]
    if kind == "seq":
        for p in a[1]: walk(p[0], seen)
    elif kind == "call":
        for x in a[2]: walk(x, seen)
    elif kind in ("num", "str", "var"): pass
    else:
        for x in a[1:]:
            if isinstance(x, tuple): walk(x, seen)

#---------------------------------------------------------------------- the file

SECTIONS = ("init", "slider", "block", "sample", "gfx", "serialize")

class Slider:
    def __init__(self, index, start, low, high, step, names, label):
        self.index, self.start, self.low, self.high, self.step, self.names, self.label = index, start, low, high, step, names, label

class Script:
    def __init__(self, path):
        self.path = path
        self.name = re.sub(r"\.jsfx$", "", os.path.basename(path), flags=re.I)
        self.desc, self.about, self.sliders, self.code, self.notes, self.size = "", [], [], {}, [], None
        text = open(path, "rb").read()
        try: text = text.decode("utf-8")
        except UnicodeDecodeError: text = text.decode("latin-1")
        section, first, lines = None, 1, []
        parts = []
        for number, line in enumerate(text.replace("\r\n", "\n").replace("\r", "\n").split("\n"), 1):
            m = re.match(r"@([a-zA-Z_]+)\b(.*)", line)
            if m:
                parts.append((section, first, lines))
                section, first, lines = m.group(1).lower(), number + 1, []
                if section == "gfx":
                    numbers = re.findall(r"\d+", m.group(2).split("//")[0])
                    if len(numbers) >= 2: self.size = (int(numbers[0]), int(numbers[1]))
            else: lines.append(line)
        parts.append((section, first, lines))
        for section, first, lines in parts:
            if section is None: self.read_head(lines); continue
            if section not in SECTIONS: self.note(f"@{section} is something Reaper doesn't know either, so it is left out"); continue
            tree, extra = Parser(read_words("\n".join(lines), first)).program()
            for line in extra: self.note(f"line {line}: there was one ) or : too many")
            if section in self.code: self.code[section] = ("seq", self.code[section][1] + tree[1], tree[2])
            else: self.code[section] = tree
        if "serialize" in self.code: self.note("@serialize is left out, so what the script saved in the project isn't saved. a list of values in the module can do that"); del self.code["serialize"]

    def note(self, text):
        if text not in self.notes: self.notes.append(text)

    def read_head(self, lines):
        in_block = False
        for line in lines:
            line = line.strip()
            if in_block or line.startswith("/*"):
                in_block = "*/" not in line
                if line.strip("/* "): self.about.append(clean(line.strip("/* ")))
                continue
            m = re.match(r"x?desc\s*:\s*(.*)", line)
            if m: self.desc = clean(m.group(1)); continue
            m = re.match(r"slider(\d+)\s*:\s*(.*)", line, re.I)
            if m: self.read_slider(int(m.group(1)), m.group(2)); continue
            if line.startswith("//"):
                if line.strip("/-= "): self.about.append(clean(line.strip("/ ")))
                continue
            m = re.match(r"(import|filename|options|in_pin|out_pin|tags|author)\s*:?\s*(.*)", line)
            if m and m.group(1) == "author": self.about.append(clean("author: " + m.group(2)))
            elif m and m.group(1) in ("import", "filename"): self.note(f"it uses another file, which isn't converted: {line}")

    def read_slider(self, index, text):
        m = re.match(r"(?:[A-Za-z_]\w*\s*=\s*)?([^<]*)<([^>{]*)(\{[^}]*\})?[^>]*>?(.*)", text)
        if not m: self.note(f"slider{index} can't be read: {text}"); return
        if m.group(1).strip().startswith("/"): self.note(f"slider{index} chooses a file, which isn't converted"); return
        numbers = [float(x) for x in re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", m.group(2))] + [0.0, 1.0][:0]
        start = re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", m.group(1))
        low, high = (numbers + [0.0, 1.0])[:2] if len(numbers) >= 2 else (0.0, 1.0)
        step = numbers[2] if len(numbers) > 2 else 0.0
        names = [x.strip() for x in m.group(3)[1:-1].split(",")] if m.group(3) else []
        self.sliders.append(Slider(index, float(start[0]) if start else low, min(low, high), max(low, high), step, names, m.group(4).strip()))

#---------------------------------------------------------------------- trying it, to see how much memory it uses. also used by the test

class Enough(Exception): pass

class Tryer:
    """does what the script says. slow, but it is only for a moment"""

    def __init__(self, script, rate=48000.0, size=(240, 160), values=None):
        self.script, self.vars, self.mem, self.gmem = script, {}, {}, {}
        self.spl, self.keys, self.sent, self.bases, self.deepest = [0.0] * 64, [], [], set(), -1
        self.seed, self.steps, self.most_steps, self.written = 0, 0, 10 ** 12, set()
        self.run = {k: self.make(t) for k, t in script.code.items()}
        for x in script.sliders: self.vars[f"slider{x.index}"] = float(x.start if not values else values.get(x.index, x.start))
        self.vars.update(srate=float(rate), num_ch=2.0, tempo=120.0, play_state=1.0, samplesblock=64.0, gfx_w=float(size[0]), gfx_h=float(size[1]))

    def section(self, name):
        if name in self.run: self.run[name]()

    def step(self):
        self.steps += 1
        if self.steps > self.most_steps: raise Enough()

    def make(self, a):
        kind, v = a[0], self.vars
        if kind == "num": n = a[1]; return lambda: n
        if kind == "str": return lambda: 0.0
        if kind == "var":
            name = a[1]
            if re.fullmatch(r"spl\d+", name): i = int(name[3:]); return lambda: self.spl[i]
            return lambda: v.get(name, 0.0)
        if kind == "seq":
            parts = [self.make(p[0]) for p in a[1] if p[0]]
            if len(parts) == 1: return parts[0]
            def seq():
                x = 0.0
                for p in parts: x = p()
                return x
            return seq
        if kind == "mem":
            place, base = self.make(a[1]), self.make(a[1][2]) if a[1][0] == "bin" and a[1][1] == "+" else None
            mem = self.gmem if a[2] == "gmem" else self.mem
            def read():
                i = self.index(place(), base, mem)
                return mem.get(i, 0.0)
            return read
        if kind == "un":
            x = self.make(a[2])
            return (lambda: -x()) if a[1] == "-" else (lambda: float(abs(x()) < 0.00001))
        if kind == "if":
            c, x, y = self.make(a[1]), self.make(a[2]) if a[2] else None, self.make(a[3]) if a[3] else None
            def choose():
                if abs(c()) >= 0.00001: return x() if x else 0.0
                return y() if y else 0.0
            return choose
        if kind == "bin": return self.math(a[1], self.make(a[2]), self.make(a[3]))
        if kind == "set": return self.give(a)
        if kind == "loop":
            count, body = self.make(a[1]), self.make(a[2])
            def loop():
                n = count()
                for i in range(int(n) if n == n and abs(n) < 1e9 else 0): self.step(); body()
                return 0.0
            return loop
        if kind == "while":
            body = self.make(a[1])
            def until():
                while abs(body()) >= 0.00001: self.step()
                return 0.0
            return until
        if kind == "whiledo":
            c, body = self.make(a[1]), self.make(a[2])
            def during():
                while abs(c()) >= 0.00001: self.step(); body()
                return 0.0
            return during
        return self.function(a)

    def index(self, x, base, mem):
        i = int(x + 0.00001) if -1e8 < x < 1e8 else -1
        if mem is self.mem and i > self.deepest: self.deepest = i
        if base and mem is self.mem: self.bases.add(int(max(0.0, min(base(), 1e8))) if base() == base() else 0)
        return i if i >= 0 else -1

    def math(self, op, x, y):
        whole = lambda q: int(q) if q == q and abs(q) < 9e18 else 0
        def divide():
            a, b = x(), y()
            if b == 0.0: return math.nan if a == 0.0 or a != a else math.copysign(math.inf, a) * math.copysign(1.0, b)
            return a / b
        def mod():
            a, b = whole(abs(x())), whole(abs(y()))
            return float(a % b) if b else 0.0
        def shift(q): q &= 0xffffffff; return float(q - (1 << 32) if q >> 31 else q)
        table = {
            "+": lambda: x() + y(), "-": lambda: x() - y(), "*": lambda: x() * y(), "/": divide, "%": mod, "^": lambda: power(x(), y()),
            "<": lambda: float(x() < y()), ">": lambda: float(x() > y()), "<=": lambda: float(x() <= y()), ">=": lambda: float(x() >= y()),
            "==": lambda: float(abs(x() - y()) < 0.00001), "!=": lambda: float(not abs(x() - y()) < 0.00001), "===": lambda: float(x() == y()), "!==": lambda: float(x() != y()),
            "&&": lambda: float(abs(x()) >= 0.00001 and abs(y()) >= 0.00001), "||": lambda: float(abs(x()) >= 0.00001 or abs(y()) >= 0.00001),
            "&": lambda: float(whole(x()) & whole(y())), "|": lambda: float(whole(x()) | whole(y())), "~": lambda: float(whole(x()) ^ whole(y())),
            "<<": lambda: shift(whole(x()) << (whole(y()) & 31)), ">>": lambda: float(int(shift(whole(x()))) >> (whole(y()) & 31)),
        }
        return table[op]

    def give(self, a):
        op, target, value = a[1], a[2], self.make(a[3])
        get = self.make(target)
        put = self.place(target)
        if op == "=":
            def plain():
                x = value()
                put(x)
                return x
            return plain
        box = [0.0, 0.0]
        do = self.math(op[:-1], lambda: box[0], lambda: box[1])
        def change():
            y = value()
            box[0], box[1] = get(), y
            x = do()
            put(x)
            return x
        return change

    def place(self, target):
        if target[0] == "var":
            name = target[1]
            if re.fullmatch(r"spl\d+", name): i = int(name[3:]); return lambda x: self.spl.__setitem__(i, x)
            return lambda x: self.vars.__setitem__(name, x)
        if target[0] == "mem":
            place, base = self.make(target[1]), self.make(target[1][2]) if target[1][0] == "bin" and target[1][1] == "+" else None
            mem = self.gmem if target[2] == "gmem" else self.mem
            def put(x):
                i = self.index(place(), base, mem)
                if i >= 0: mem[i] = x; self.written.add(i)
            return put
        if target[0] == "if":
            c, one, two = self.make(target[1]), self.place(target[2]), self.place(target[3])
            return lambda x: one(x) if abs(c()) >= 0.00001 else two(x)
        if target[0] == "call" and target[1] == "spl":
            which = self.make(target[2][0])
            def put_spl(x):
                i = int(which())
                if 0 <= i < 64: self.spl[i] = x
            return put_spl
        if target[0] == "call" and target[1] == "slider":
            which = self.make(target[2][0])
            return lambda x: self.vars.__setitem__(f"slider{int(which())}", x)
        raise Trouble("can't give a value to this")

    def random(self, most):
        self.seed = (self.seed * 1664525 + 1013904223) & 0xffffffff
        return (self.seed >> 4) / 268435456.0 * max(1.0, math.floor(most))

    def function(self, a):
        name, args = a[1], [self.make(x) for x in a[2]]
        def one(f):
            def safe():
                try: return float(f(args[0]()))
                except (ValueError, OverflowError): return math.nan
            return safe
        simple = {
            "sin": math.sin, "cos": math.cos, "tan": math.tan, "asin": math.asin, "acos": math.acos, "atan": math.atan, "sqr": lambda x: x * x,
            "sqrt": lambda x: math.sqrt(abs(x)), "log": lambda x: math.log(x) if x else -math.inf, "log10": lambda x: math.log10(x) if x else -math.inf,
            "abs": abs, "floor": math.floor, "ceil": math.ceil, "rand": self.random, "sign": lambda x: (x > 0) - (x < 0),
            "invsqrt": lambda x: 1.0 / math.sqrt(x), "exp": lambda x: math.exp(x) if x < 709 else math.inf,
        }
        if name in simple: return one(simple[name])
        if name in ("min", "max"): f = min if name == "min" else max; return lambda: f(args[0](), args[1]())
        if name == "pow": return lambda: power(args[0](), args[1]())
        if name == "atan2": return lambda: math.atan2(args[0](), args[1]())
        if name == "spl":
            def spl():
                i = int(args[0]())
                return self.spl[i] if 0 <= i < 64 else 0.0
            return spl
        if name == "slider": return lambda: self.vars.get(f"slider{int(args[0]())}", 0.0)
        if name == "memset":
            def memset():
                to, x, n = int(args[0]()), args[1](), int(args[2]())
                self.deepest = max(self.deepest, to + n - 1)
                for i in range(to, to + min(n, 10 ** 6)): self.mem[i] = x
                return float(to)
            return memset
        if name == "memcpy":
            def memcpy():
                to, at, n = int(args[0]()), int(args[1]()), int(args[2]())
                self.deepest = max(self.deepest, to + n - 1, at + n - 1)
                for i, x in enumerate([self.mem.get(at + i, 0.0) for i in range(min(n, 10 ** 6))]): self.mem[to + i] = x
                return float(to)
            return memcpy
        if name == "midirecv":
            puts = [self.place(single(x)) for x in a[2]]
            def receive():
                if not self.keys: return 0.0
                status, d1, d2 = self.keys.pop(0)
                values = (0.0, status, d1 + 256 * d2) if len(puts) < 4 else (0.0, status, d1, d2)
                for put, x in zip(puts, values): put(float(x))
                return 1.0
            return receive
        if name == "midisend":
            def send():
                x = [int(f()) for f in args]
                self.sent.append((x[1], x[2] & 255, x[2] >> 8 if len(x) < 4 else x[3]))
                return 1.0
            return send
        def nothing():
            for f in args: f()
            return 0.0
        return nothing

def power(x, y):
    try: r = math.pow(x, y)
    except OverflowError: return math.inf
    except ValueError: return math.inf if x == 0.0 else math.nan
    return r

#---------------------------------------------------------------------- C

C_WORDS = set("""auto break case char const continue default do double else enum extern float for goto if inline int long register restrict return short signed
sizeof static struct switch typedef union unsigned void volatile while s self sr gfx mouse frames frame main params files tables voice nan inf in_ asm
sin cos tan asin acos atan atan2 sqrt log log10 exp floor ceil pow fabs fmin fmax abs div y0 y1 yn j0 j1 jn gamma index time clock rand signal random
left right left_out right_out memory pen points sent keys seed started seen now more click at_x at_y spl gmem trunc trigger number_key""".split())
FUNCTIONS = {"sin": "sin", "cos": "cos", "tan": "tan", "asin": "asin", "acos": "acos", "atan": "atan", "atan2": "atan2", "log": "log", "log10": "log10",
  "exp": "exp", "floor": "floor", "ceil": "ceil", "abs": "fabs", "pow": "pow", "min": "fmin", "max": "fmax", "sign": "jsfx_sign", "sqr": "jsfx_sqr"}
KNOWN = {"srate": "(double)sr", "tempo": "(double)song_tempo", "play_state": "(double)song_playing", "samplesblock": "(double)frames", "num_ch": "2.0",
  "beat_position": "song_beat", "play_position": "(song_beat * 60.0 / (double)song_tempo)", "trigger": "trigger"}
PEN = {"gfx_x": "x", "gfx_y": "y", "gfx_r": "r", "gfx_g": "g", "gfx_b": "b", "gfx_a": "a", "gfx_clear": "clear"}
IGNORED = {"ext_noinit", "pdc_delay", "pdc_bot_ch", "pdc_top_ch", "pdc_midi", "gfx_mode", "gfx_dest", "ext_tail_size", "ext_nodenorm"}
HELD = {"mouse_x", "mouse_y", "mouse_cap", "gfx_w", "gfx_h", "gfx_texth"}

class Text(str):
    """a piece of C, with how tight it holds together (15 = a name, 0 = needs a ( )), and if C thinks that it is a whole number"""
    def __new__(cls, text, tight=15, whole=False):
        x = str.__new__(cls, text)
        x.tight, x.whole = tight, whole
        return x

def hold(x, tight): return x if x.tight >= tight else f"({x})"

class Writer:
    def __init__(self, script, name, group, memory, size):
        self.script, self.name, self.group, self.size = script, name, group, script.size or size
        self.note = script.note
        self.find_names()
        self.find_locals()
        self.find_use(memory)

    #---------- which variables there are, and where

    def find_names(self):
        self.used, self.spelling, self.changed = {}, {}, {}
        for section, tree in self.script.code.items():
            used, changed = set(), set()
            def seen(a):
                if a[0] == "var": used.add(a[1]); self.spelling.setdefault(a[1], a[2])
                if a[0] == "set" and a[2][0] == "var": changed.add(a[2][1])
                if a[0] == "call" and a[1] == "midirecv":
                    for x in a[2]: changed.add(single(x)[1])
            walk(tree, seen)
            self.used[section], self.changed[section] = used, changed
        self.calls = {}
        for section, tree in self.script.code.items():
            calls = set()
            walk(tree, lambda a: calls.add(a[1]) if a[0] == "call" else None)
            self.calls[section] = calls
        self.all_used = set().union(*self.used.values()) if self.used else set()
        self.all_changed = set().union(*self.changed.values()) if self.changed else set()
        self.all_calls = set().union(*self.calls.values()) if self.calls else set()
        self.sliders = {f"slider{x.index}": x for x in self.script.sliders}
        self.shadows = [x for x in self.sliders if x in self.all_changed]
        if self.shadows: self.note("the script turns its own sliders (" + ", ".join(self.shadows) + "). it uses the new value, but the knobs don't move")
        self.free_sliders = sorted(x for x in self.all_used if re.fullmatch(r"slider\d+", x) and x not in self.sliders)
        self.give_pins()

    def give_pins(self):
        taken = set(C_WORDS) | {"seen"}
        self.pins = {}
        for key, x in self.sliders.items():
            base = re.sub(r"[^a-z0-9]+", "_", re.sub(r"\([^)]*\)", "", x.label.lower())).strip("_") or key
            if not base[0].isalpha() or base in ("gfx", "mouse") or base.startswith(("gfx_", "mouse_", "song_", "note_", "last_note", "voice", "midi_", "wired_", "at_", "jsfx")) or re.fullmatch(r"spl\d+", base): base = "p_" + base
            base = base[:24].strip("_")
            name, n = base, 2
            if base in taken: name = f"{base}_{x.index}" if base not in C_WORDS else base + "_knob"
            while name in taken: name = f"{base}_{n}"; n += 1
            taken.add(name)
            self.pins[key] = name

    def is_special(self, name):
        return name in KNOWN or name in PEN or name in IGNORED or name in HELD or name in self.sliders or re.fullmatch(r"spl\d+", name)

    #---------- a variable that is always given a value before it is used can be a local one

    def find_locals(self):
        self.locals = {}
        self.spl_needs = set()
        for section, tree in self.script.code.items():
            others = set().union(*[self.used[x] for x in self.used if x != section])
            early = set()
            have = self.flow(tree, frozenset(), early)
            if section == "sample": self.spl_needs = {x for x in early if re.fullmatch(r"spl\d+", x)} | {x for x in ("spl0", "spl1") if x not in have and x in self.changed["sample"]}
            self.locals[section] = {x for x in self.used[section] if x not in others and x not in early and not self.is_special(x)}
        self.state = sorted(x for x in self.all_used if not self.is_special(x) and not any(x in names for names in self.locals.values()))

    def flow(self, a, have, early):
        """have: what has a value here. early: what is read before it has one. gives have afterwards"""
        if a is None: return have
        kind = a[0]
        if kind == "var":
            if a[1] not in have: early.add(a[1])
            return have
        if kind in ("num", "str"): return have
        if kind == "seq":
            for p in a[1]: have = self.flow(p[0], have, early)
            return have
        if kind == "set":
            if a[2][0] == "var":
                if a[1] != "=": have = self.flow(a[2], have, early)
                return self.flow(a[3], have, early) | {a[2][1]}
            return self.flow(a[3], self.flow(a[2], have, early), early)
        if kind == "if":
            have = self.flow(a[1], have, early)
            return self.flow(a[2], have, early) & self.flow(a[3], have, early)
        if kind == "bin" and a[1] in ("&&", "||"):
            have = self.flow(a[2], have, early)
            self.flow(a[3], have, early)
            return have
        if kind == "loop":
            have = self.flow(a[1], have, early)
            self.flow(a[2], have, early)
            return have
        if kind == "while": return self.flow(a[1], have, early)
        if kind == "whiledo":
            have = self.flow(a[1], have, early)
            self.flow(a[2], have, early)
            return have
        if kind == "call" and a[1] == "midirecv": return have | {single(x)[1] for x in a[2]}
        for x in (a[2] if kind == "call" else a[1:]):
            if isinstance(x, tuple): have = self.flow(x, have, early)
        return have

    #---------- the sound, the memory, and the midi

    def find_use(self, memory):
        code = self.script.code
        numbers = [int(x[3:]) for x in self.all_used if re.fullmatch(r"spl\d+", x)]
        self.any_spl = "spl" in self.all_calls
        has_sample = "sample" in code
        self.writes = any(re.fullmatch(r"spl\d+", x) for x in self.changed.get("sample", ())) or self.any_spl
        self.reads = bool(self.spl_needs) or self.any_spl
        self.takes_midi, self.sends_midi = "midirecv" in self.all_calls, "midisend" in self.all_calls
        self.has_sound = has_sample and (self.writes or self.reads or not (self.takes_midi or self.sends_midi))
        channels = 0
        if self.has_sound: channels = max([2] + [x + 1 for x in numbers])
        if channels > 8: self.note(f"it uses {channels} channels, and only the first 8 are pins"); channels = 8
        self.channels = channels
        self.sends = self.sends_midi and not self.writes
        if self.sends_midi and not self.sends: self.note("midi that the script sends on is left out, because it makes sound too")
        self.is_source = self.has_sound and self.writes and not self.reads
        if self.any_spl and channels == 2: self.note("it can choose between many channels. here there are only two, so set those sliders to 0, 1 or -1")
        self.has_gmem, self.memory = [False], 0
        used = [False]
        def seen(a):
            if a[0] == "mem": (self.has_gmem if a[2] == "gmem" else used)[0] = True
            if a[0] == "call" and a[1] in ("memset", "memcpy"): used[0] = True
        for tree in code.values(): walk(tree, seen)
        self.has_gmem = self.has_gmem[0]
        if self.has_gmem: self.note("gmem is shared between scripts in Reaper. here each module has its own")
        if used[0]: self.memory = memory or self.guess_memory()
        self.controls = self.takes_midi and bool(re.search(r"11\s*\*\s*16|\b176\b|[$0]xb0", open(self.script.path, "rb").read().decode("latin-1"), re.I))

    def guess_memory(self):
        """tries the script for a moment, with the sliders where they begin and at the ends"""
        deepest, bases, grows = -1, set(), False
        starts = [None, {x.index: x.high for x in self.script.sliders}, {x.index: x.low for x in self.script.sliders}]
        for values in starts:
            t = Tryer(self.script, 48000.0, self.size, values)
            t.most_steps = 60000
            begin = time.time()
            for section, times in (("init", 1), ("slider", 1), ("block", 1), ("sample", 300), ("gfx", 1), ("block", 1), ("sample", 100)):
                try:
                    if section == "block": t.keys = [(0x90, 60, 100)]
                    if section == "sample": t.written = set()
                    for _ in range(times):
                        t.steps = 0
                        t.section(section)
                        if time.time() - begin > 1.5: break
                except (Enough, Trouble, ValueError, OverflowError, RecursionError, TypeError): pass
                if section == "sample" and len(t.written) > 60: grows = True             # a new place for nearly each sample, so it is a delay or something like it
            deepest, bases = max(deepest, t.deepest), bases | t.bases
        places = sorted({x for x in bases if x <= 8000000} | {0})
        gaps = [b - a for a, b in zip(places, places[1:])]
        after = max(gaps + [deepest - places[-1] + 1, 0])                  # the last list is probably as long as the longest one before it
        need = max(deepest + 1, places[-1] + after, places[-1] + (131072 if grows else 0))
        size = 256
        while size <= need and size < 8388608: size *= 2
        self.note(f"it has a memory with room for {size} numbers. that is a guess. if it isn't enough, use --memory")
        return size

    #---------- names

    def c_name(self, name):
        x = re.sub(r"[^A-Za-z0-9_]", "_", self.spelling.get(name, name))
        if x in C_WORDS or x in self.pins.values() or x.startswith(("gfx_", "mouse_", "song_", "note_", "last_note", "voice", "midi_", "jsfx", "wired_", "at_", "__")) or re.fullmatch(r"M_\w+|I|NAN|INFINITY|EOF|NULL|BUFSIZ", x): x += "_"
        return x

    def var(self, name, giving=False):
        if name in KNOWN:
            if giving and name == "trigger": return Text("trigger")
            if giving: raise Trouble(f"the script gives {name} a value, and that isn't possible here")
            return Text(KNOWN[name], 14 if KNOWN[name].startswith("(") else 15)
        if name in PEN: return Text(("pen->" if self.section == "gfx" else "s.pen.") + PEN[name])
        if name in ("gfx_w", "gfx_h"): return Text(f"(double){self.name}_{name[4:]}", 14)
        if name == "gfx_texth": return Text("8.0")
        if name in HELD: return Text({"mouse_x": "at_x", "mouse_y": "at_y", "mouse_cap": "click"}[name]) if self.section == "gfx" else Text("0.0")
        if name in self.sliders and name not in self.shadows: return Text(self.pins[name])
        if re.fullmatch(r"spl\d+", name): return Text(name) if int(name[3:]) < self.channels else Text(f"{name}_unused")
        if name in self.locals.get(self.section, ()): return Text(self.c_name(name))
        if self.section == "gfx" and name in self.changed["gfx"]: return Text("*" + self.c_name(name), 14)
        return Text("s." + self.c_name(name))

    #---------- what gives a value

    def number(self, a):
        value, text = a[1], a[2]
        if text == "$pi": return Text("3.14159265358979323846")
        if text == "$e": return Text("2.71828182845904523536")
        if value == int(value) and abs(value) < 1e9: return Text(str(int(value)), 15, True)
        if re.fullmatch(r"\d*\.\d+", text): return Text(text if text[0] != "." else "0" + text)
        return Text(repr(value))

    def when(self, a):
        """for if and while"""
        a = single(a)
        if a[0] == "bin" and a[1] in ("<", ">", "<=", ">=", "==", "!=", "===", "!==", "&&", "||"): return self.value(a)
        if a[0] == "un" and a[1] == "!": return self.value(a)
        if a[0] == "call" and a[1] == "midirecv": return self.value(a)
        x = self.value(a)
        return Text(f"{hold(x, 9)} != 0", 9, True)

    def value(self, a):
        a = single(a)
        kind = a[0]
        if kind == "num": return self.number(a)
        if kind == "str": self.note("texts are only for drawing"); return Text("0.0")
        if kind == "var":
            if a[1] in IGNORED: return Text("0.0")
            return self.var(a[1])
        if kind == "mem": return self.cell(a)
        if kind == "un":
            x = self.when(a[2]) if a[1] == "!" else self.value(a[2])
            if a[1] == "!" and x.endswith(" != 0"): return Text(x[:-5] + " == 0", 9, True)
            return Text(a[1] + hold(x, 14) if not (a[1] == "-" and x.startswith("-")) else f"-({x})", 14, a[1] == "!" or x.whole)
        if kind == "bin": return self.binary(a)
        if kind == "set": return self.give(a)
        if kind == "if":
            one = self.value(a[2]) if a[2] else Text("0.0")
            two = self.value(a[3]) if a[3] else Text("0.0")
            return Text(f"{hold(self.when(a[1]), 4)} ? {hold(one, 3)} : {hold(two, 3)}", 3, one.whole and two.whole)
        if kind == "call": return self.call(a)
        if kind == "seq":
            parts = [p[0] for p in a[1] if p[0]]
            if not parts: return Text("0.0")
            if not any(self.is_block(p) for p in parts): return Text(", ".join(hold(self.value(p), 2) for p in parts), 0)
        lines = self.to("jsfx_value", a, "")                          # a loop in the middle of something. gcc and clang can do this
        return Text("({ double jsfx_value = 0; " + " ".join(x.strip() for x in lines if not x.strip().startswith("//")) + " jsfx_value; })")

    def is_block(self, a):
        found = [False]
        walk(a, lambda x: found.__setitem__(0, True) if x[0] in ("loop", "while", "whiledo") else None)
        return found[0]

    def cell(self, a):
        if a[2] == "gmem": return Text(f"{'(*gmem)' if False else ('gmem' if self.section == 'gfx' else 's.gmem')}[jsfx_at({self.value(a[1])},{self.name}_gmem)]")
        list_name = "memory" if self.section == "gfx" else "s.memory"
        return Text(f"{list_name}[jsfx_at({self.value(a[1])},{self.name}_memory)]")

    def binary(self, a):
        op, x, y = a[1], self.value(a[2]), self.value(a[3])
        if op in ("&&", "||"):
            x, y = self.when(a[2]), self.when(a[3])
            level = 5 if op == "&&" else 4
            left = f"({x})" if (x.tight <= 5 and not (single(a[2])[0] == "bin" and single(a[2])[1] == op)) else x
            return Text(f"{left} {op} {hold(y, 6)}", level, True)
        if op in ("+", "-"): return Text(f"{hold(x, 12)} {op} {hold(y, 13 if op == '-' else 12)}", 12, x.whole and y.whole)
        if op == "*": return Text(f"{hold(x, 13)} * {hold(y, 13 if not re.search(r'[/%]', y) else 14)}", 13, x.whole and y.whole)
        if op == "/":
            if x.whole and y.whole: x = Text(x + ".0") if re.fullmatch(r"\d+", x) else Text("(double)" + hold(x, 14), 14)
            return Text(f"{hold(x, 13)} / {hold(y, 14)}", 13)
        if op == "^":
            if y == "2" and re.fullmatch(r"[\w.]+", x) and not x.whole: return Text(f"{x} * {x}", 13)
            return Text(f"pow({x},{y})")
        if op in ("==", "!="):
            simple = x.whole or y.whole
            if simple: return Text(f"{hold(x, 10)} {op} {hold(y, 10)}", 9, True)
            return Text(("" if op == "==" else "!") + f"jsfx_same({x},{y})", 14, True)
        if op in ("===", "!=="): return Text(f"{hold(x, 10)} {op[:2]} {hold(y, 10)}", 9, True)
        if op in ("<", ">", "<=", ">="): return Text(f"{hold(x, 11)} {op} {hold(y, 11)}", 10, True)
        if op == "|" and y == "0": return Text(f"trunc({x})")
        return Text(f"jsfx_{ {'&': 'and', '|': 'or', '~': 'xor', '%': 'mod', '<<': 'left', '>>': 'right'}[op] }({x},{y})")

    def give(self, a):
        op, target, value = a[1], a[2], a[3]
        target = single(target)
        if target[0] == "var" and target[1] in IGNORED: return self.value(value)
        if target[0] == "if": return self.value(("if", target[1], ("set", op, target[2], value), ("set", op, target[3], value)))
        if target[0] == "call":
            if target[1] != "spl": raise Trouble(f"can't give {target[1]}(...) a value")
            place = f"spl[jsfx_at({self.value(target[2][0])},{self.name}_channels + 1)]"
        elif target[0] == "var": place = self.var(target[1], True)
        else: place = self.cell(target)
        x = self.value(value)
        if op in ("=", "+=", "-=", "*=", "/="): return Text(f"{place} {op} {hold(x, 2)}", 2)
        old = target if target[0] != "call" else target
        return Text(f"{place} = {self.binary(('bin', op[:-1], old, value))}", 2)

    def call(self, a):
        name, args = a[1], a[2]
        if name in FUNCTIONS and args: return Text(f"{FUNCTIONS[name]}({','.join(hold(self.value(x), 1) for x in args)})")
        x = [hold(self.value(y), 1) for y in args if single(y)[0] != "str"]
        if name == "sqrt": return Text(f"sqrt(fabs((double)({x[0]})))")
        if name == "invsqrt": return Text(f"1.0 / sqrt({x[0]})", 13)
        if name == "rand": return Text(f"jsfx_rand({'(uint32_t*)' if self.section == 'gfx' else ''}&s.seed,{x[0] if x else '1'})")
        if name == "spl": return Text(f"spl[jsfx_at({x[0]},{self.name}_channels + 1)]")
        if name == "slider": raise Trouble("slider(...) with a number that is calculated can't be converted")
        if name in ("memset", "memcpy"):
            list_name = "memory" if self.section == "gfx" else "s.memory"
            return Text(f"jsfx_{'set' if name == 'memset' else 'copy'}({list_name},{self.name}_memory,{','.join(x)})", 15)
        if name in ("sliderchange", "slider_automate", "sliderautomate"): return Text("0.0")
        if name == "midirecv":
            places = []
            for y in args:
                places.append("&" + self.var(single(y)[1], True))
            return Text(f"jsfx_receive{'3' if len(args) > 3 else ''}(&s.keys,{','.join(places)})", 15, True)
        if name == "midisend": return Text("0.0")
        if name.startswith("gfx_"): return self.draw(name, args, x)
        if name in ("file_mem", "file_var", "file_open", "file_close", "file_avail", "file_text", "file_riff", "file_rewind"): self.note("files can't be read"); return Text("0.0")
        self.note(f"{name}(...) isn't converted")
        return Text("0.0")

    def draw(self, name, args, x):
        if self.section != "gfx": return Text("0.0")
        on = "pen,points"
        if name == "gfx_setpixel" and len(x) >= 3: return Text(f"jsfx_setpixel({on},{','.join(x[:3])})")
        if name == "gfx_lineto" and len(x) >= 2: return Text(f"jsfx_lineto({on},{x[0]},{x[1]})")
        if name == "gfx_line" and len(x) >= 4: return Text(f"jsfx_line({on},{','.join(x[:4])})")
        if name == "gfx_rectto" and len(x) >= 2: return Text(f"jsfx_rectto({on},{x[0]},{x[1]})")
        if name == "gfx_rect" and len(x) >= 4: return Text(f"jsfx_rect({on},{','.join(x[:4])})")
        if name == "gfx_circle" and len(x) >= 3: return Text(f"jsfx_circle({on},{','.join((x + ['0'])[:4])})")
        if name == "gfx_drawnumber" and x: return Text(f"jsfx_number(pen,{x[0]},{x[1] if len(x) > 1 else 0})")
        if name == "gfx_drawchar" and x: return Text(f"jsfx_char(pen,{x[0]})")
        if name == "gfx_drawstr" and args and single(args[0])[0] == "str": return Text(f"jsfx_text(pen,{single(args[0])[1]})")
        if name == "gfx_getpixel": 
            places = [single(y) for y in args]
            if all(p[0] == "var" for p in places): return Text(f"jsfx_getpixel({on},{','.join('&' + self.var(p[1], True) for p in places)})")
        if name == "gfx_set" and x:
            names, rest = ("r", "g", "b"), x + [x[0]] * (3 - len(x))
            return Text(", ".join([f"pen->{n} = {v}" for n, v in zip(names, rest)] + [f"pen->a = {x[3] if len(x) > 3 else '1'}"]), 0)
        self.note(f"{name}(...) isn't converted, so it doesn't draw that")
        return Text("0.0")

    #---------- what is done, line by line

    def lines(self, a, indent):
        """a tree as C lines"""
        if a is None: return []
        kind = a[0]
        if kind == "seq":
            out = []
            for tree, comments, after in a[1]:
                out += [f"{indent}//{c}" for c in comments]
                more = self.lines(tree, indent) if tree else []
                if after is not None and after.strip():
                    if more: more[0 if len(more) > 1 else -1] += "   //" + after if "//" not in more[0] else ""
                    else: more = [f"{indent}//{after}"]
                out += more
            return out + [f"{indent}//{c}" for c in (a[2] if len(a) > 2 else [])]
        if kind == "if":
            one = self.lines(a[2], indent + "  ") if a[2] else []
            two = self.lines(a[3], indent + "  ") if a[3] else []
            if not has_code(one) and not has_code(two): return self.maybe(a[1], indent)
            if not has_code(one): return self.wrap(f"{indent}if (!({self.when(a[1])}))", two, indent)
            out = self.wrap(f"{indent}if ({self.when(a[1])})", one, indent)
            if not has_code(two): return out
            other = single(a[3])
            if other[0] == "if":
                chain = self.lines(other, indent)
                if chain and chain[0].startswith(indent + "if ("): return self.braced(out, indent) + [f"{indent}else {chain[0].strip()}"] + chain[1:]
            return self.braced(out, indent) + self.wrap(f"{indent}else", two, indent)
        if kind == "loop":
            self.depth += 1
            i = f"jsfx_i{self.depth if self.depth > 1 else ''}"
            body = self.lines(a[2], indent + "  ")
            self.depth -= 1
            count = self.value(a[1])
            many = count if count.whole else f"(int){hold(count, 14)}"
            return self.wrap(f"{indent}for (int {i}={many}; {i}>0; {i}--)", body, indent)
        if kind == "whiledo": return self.wrap(f"{indent}while ({self.when(a[1])})", self.lines(a[2], indent + "  "), indent)
        if kind == "while": return self.do_while(a[1], indent)
        if kind == "call" and a[1] == "midisend": return self.send(a, indent)
        if kind == "call" and a[1] in ("sliderchange", "slider_automate"): return []
        if kind == "set":
            if single(a[2])[0] == "var" and single(a[2])[1] in IGNORED: return self.maybe(a[3], indent)
            value = single(a[3])
            if self.is_block(value) and a[1] == "=":
                place = self.give(("set", "=", a[2], ("num", 0.0, "0")))[:-4]
                return self.to(place, value, indent)
            first = value                                              # x = (x = 1) + 2, which C doesn't promise anything about
            while first[0] == "bin" and first[1] not in ("&&", "||"): first = single(first[2])
            if first[0] == "set" and first[2] == a[2] and first is not value: return self.lines(first, indent) + self.lines(("set", a[1], a[2], replace(value, first, a[2])), indent)
            if value[0] == "seq":                                      # x = (y = 1; z = 2; y + z)
                parts = [p for p in value[1] if p[0]]
                if len(parts) > 1: return self.lines(("seq", parts[:-1]), indent) + self.lines(("set", a[1], a[2], parts[-1][0]), indent)
            return [f"{indent}{self.value(a)};"]
        return self.maybe(a, indent)

    def maybe(self, a, indent):
        """something where nobody asks for the value. only what does something is written"""
        a = single(a)
        found = [False]
        walk(a, lambda x: found.__setitem__(0, True) if x[0] in ("set", "loop", "while", "whiledo") or (x[0] == "call" and x[1] not in FUNCTIONS and x[1] not in ("sqrt", "invsqrt", "spl")) else None)
        if not found[0]: return []
        if a[0] == "call" and a[1] in FUNCTIONS: return []
        text = self.value(a)
        return [] if text == "0.0" else [f"{indent}{text};"]

    def wrap(self, head, body, indent):
        if len(body) == 1 and len(head) + len(body[0].strip()) < 150 and not re.match(r"\s*(//|if|for|while|do\b)", body[0]) and ("//" not in body[0] or True): return [f"{head} {body[0].strip()}"]
        return [f"{head} {{"] + body + [indent + "}"]

    def braced(self, lines, indent): return lines

    def to(self, place, a, indent):
        """the lines that end with giving place the value of a"""
        a = single(a)
        if a is None: return [f"{indent}{place} = 0;"]
        if a[0] == "seq":
            parts = [p for p in a[1]]
            while parts and parts[-1][0] is None: parts.pop()
            if not parts: return [f"{indent}{place} = 0;"]
            last = parts[-1]
            return self.lines(("seq", parts[:-1]), indent) + [f"{indent}//{c}" for c in last[1]] + self.to(place, last[0], indent)
        if a[0] == "if" and (self.is_block(a) or len(self.lines(a, "")) > 1 or place == "more"):
            return self.wrap(f"{indent}if ({self.when(a[1])})", self.to(place, a[2], indent + "  "), indent) + self.wrap(f"{indent}else", self.to(place, a[3], indent + "  "), indent)
        if a[0] in ("loop", "while", "whiledo"): return self.lines(a, indent) + [f"{indent}{place} = 0;"]
        if a[0] == "call" and a[1] == "midisend": return self.send(a, indent) + [f"{indent}{place} = 1;"]
        return [f"{indent}{place} = {self.when(a) if place == 'more' else self.value(a)};"]

    def do_while(self, body, indent):
        parts = [p for p in body[1]]
        while parts and parts[-1][0] is None: parts.pop()
        if not parts: return []
        last = single(parts[-1][0])
        before = self.lines(("seq", parts[:-1]), indent + "  ")
        notes = [f"{indent}//{c}" for c in parts[-1][1]]
        if last[0] == "if" and not last[3] and last[2] and self.goes_on(last[2]) and not has_code(before):
            return notes + before + self.wrap(f"{indent}while ({self.when(last[1])})", self.lines(last[2], indent + "  "), indent)
        if last[0] in ("if", "seq") or self.is_block(last):
            return notes + [f"{indent}int more{self.depth or ''} = 0;".replace(f"more{self.depth or ''}", "more"), f"{indent}do {{"] + before + self.to("more", last, indent + "  ") + [f"{indent}}} while (more);"] if False else \
              notes + [f"{indent}for (int more=1; more; ) {{"] + before + self.to("more", last, indent + "  ") + [indent + "}"]
        if last[0] == "set" or (last[0] == "bin") or last[0] in ("var", "un", "mem", "call", "num"):
            if not has_code(before): return notes + [f"{indent}while ({self.when(last)}) {{ }}"]
            return [f"{indent}do {{"] + before + [n.replace(indent, indent + "  ", 1) for n in notes] + [f"{indent}}} while ({self.when(last)});"]
        raise Trouble("this while can't be converted")

    def goes_on(self, a):
        """1 if the value of this is never 0, as when it ends with midisend"""
        a = single(a)
        if a[0] == "seq":
            parts = [p for p in a[1] if p[0]]
            return bool(parts) and self.goes_on(parts[-1][0])
        return (a[0] == "num" and a[1] != 0.0) or (a[0] == "call" and a[1] == "midisend")

    def send(self, a, indent):
        if not self.sends or self.section not in ("block", "sample"): return []
        x = [hold(self.value(y), 1) for y in a[2]]
        if len(x) < 3: return []
        two = f"jsfx_and({x[2]},255)" if len(x) == 3 else x[2]
        three = f"jsfx_right({x[2]},8)" if len(x) == 3 else x[3]
        self.sent = True
        return [f"{indent}{self.name}_send({x[1]},{two},{three});"]

    #---------- the module

    def write(self):
        script, name = self.script, self.name
        self.depth = 0
        self.sent = False
        has_gfx = "gfx" in script.code
        w, h = self.size
        if max(w, h) > 2000 or w * h > 512 * 400: w, h = min(w, 512), min(h, 400)
        if has_gfx and not script.size: self.note(f"the picture has {w} x {h} points. use --size for another")
        body = {}
        order = [x for x in ("init", "slider", "block", "sample", "gfx") if x in script.code]
        for section in order:
            self.section = section
            indent = "      " if section == "slider" else "    "
            body[section] = self.lines(script.code[section], indent)
        head = []
        used_slider_in_init = any(x in self.used.get("init", ()) for x in self.sliders) or any(x in self.used.get("init", ()) for x in ("tempo", "play_state", "beat_position", "samplesblock"))

        # pins

        pins = []
        for key, x in self.sliders.items():
            low, high = x.low, x.high
            if low == high: high = low + 1.0
            start = min(max(x.start, low), high)
            line = f"in param {self.pins[key]} = {tidy(start)} min {tidy(low)} max {tidy(high)}"
            names = [re.sub(r"[/\s#\"]+", "_", n).strip("_") for n in x.names]
            if names and len(names) == int(high - low) + 1 and len(names) >= 2 and all(names) and len(set(names)) == len(names) and sum(map(len, names)) < 400 and len(names) <= 64: line += " show " + "/".join(names)
            elif x.step >= 1.0 and x.step == int(x.step) and low == int(low) and high == int(high): line += " show whole"
            about = clean(x.label)
            if x.names and " show " not in line: about += " (" + ", ".join(x.names) + ")"
            pins.append(line + (" " * max(1, 60 - len(line)) + "# " + about.replace("#", "") if about and about.lower() != self.pins[key] else ""))
        has_trigger = "trigger" in self.used.get("block", ())
        for x in ("sample", "slider", "init", "gfx"):
            if "trigger" in self.used.get(x, ()): self.note(f"trigger (the keys 1 to 0) only works in @block, and not in @{x}")
        if has_trigger: pins.append("in param number_key = 0 min 0 max 10 show whole" + " " * 13 + "# the script listens to the keys 1 to 0. they are 1 to 10 here")
        ins = ["left", "right"] + [f"in{i + 1}" for i in range(2, self.channels)] if self.has_sound and not self.is_source else []
        outs = ["left_out", "right_out"] + [f"out{i + 1}" for i in range(2, self.channels)] if self.has_sound else []
        for i, x in enumerate(ins): pins.append(f"in signal {x}" + (" = left" if i == 1 else ""))
        for x in outs: pins.append(f"out signal {x}")

        # include:

        include = []
        if self.memory: include.append(f"    enum {{ {name}_memory = {self.memory} }};          // how many numbers there is room for. the last one is for what is outside")
        if self.has_gmem: include.append(f"    enum {{ {name}_gmem = 65536 }};")
        if self.any_spl: include.append(f"    enum {{ {name}_channels = {self.channels} }};")
        if has_gfx: include.append(f"    enum {{ {name}_w = {w}, {name}_h = {h} }};          // points in the picture")

        # state:

        state = []
        doubles = [self.c_name(x) for x in self.state if x not in self.shadows]
        for i in range(0, len(doubles), 10): state.append("    double " + ", ".join(doubles[i:i + 10]) + ";")
        if self.shadows: state.append("    double " + ", ".join(self.shadows) + ";")
        if self.memory: state.append(f"    double memory[{name}_memory];")
        if self.has_gmem: state.append(f"    double gmem[{name}_gmem];")
        if self.sliders: state.append(f"    float seen[{len(self.sliders)}];          // the params, as they were")
        if self.takes_midi: state.append("    jsfx_keys keys;")
        if self.sent: state.append("    jsfx_sent sent;")
        if has_gfx or any(x in self.all_used for x in PEN): state.append("    jsfx_pen pen;")
        if has_gfx: state.append(f"    unsigned int points[{name}_w * {name}_h];")
        if "rand" in self.all_calls: state.append("    uint32_t seed;")
        state.append("    int started;")

        # block:

        block = []
        start_here = used_slider_in_init or (has_code(body.get("init", [])) and self.locals.get("init") is None)
        late_init = used_slider_in_init and "init" in body
        slider_code = body.get("slider", [])
        need_slider = has_code(slider_code) or self.shadows
        if self.shadows and late_init:
            for x in self.shadows: block.append(f"    if (!s.started) s.{x} = {self.pins[x]};")
        if late_init: block += ["    if (!s.started) {"] + self.declare("init", "      ") + ["  " + x for x in body["init"]] + ["    }"]
        if need_slider and self.sliders:
            keys = list(self.sliders)
            now = ", ".join(self.pins[x] for x in keys)
            block.append(f"    const float now[{len(keys)}] = {{ {now} }};")
            block.append("    if (!s.started || memcmp(now,s.seen,sizeof(now))) {          // @slider")
            for x in self.shadows: block.append(f"      if (!s.started || (s.seen[{keys.index(x)}] != now[{keys.index(x)}])) s.{x} = now[{keys.index(x)}];")
            block += self.declare("slider", "      ") + slider_code + ["      memcpy(s.seen,now,sizeof(now));", "    }"]
        elif has_code(slider_code): block += ["    if (!s.started) {"] + self.declare("slider", "      ") + slider_code + ["    }"]
        if late_init or need_slider or has_code(slider_code): block.append("    s.started = 1;")
        else: state.remove("    int started;")
        if not (need_slider and self.sliders) and self.sliders: state = [x for x in state if " seen[" not in x]
        if has_trigger:
            state.insert(0,"    int last_key;")
            block += ["    const int key_now = (int)(number_key + 0.5f);", "    double trigger = ((key_now != s.last_key) && (key_now > 0)) ? (double)(1 << (key_now - 1)) : 0.0;", "    s.last_key = key_now;"]
        if self.takes_midi:
            block.append("    jsfx_listen(&s.keys,last_note_number,last_note_held,last_note_keys,last_note_velocities);")
            if self.controls: block.append("    jsfx_listen_controls(&s.keys,midi_controls);")
        if self.sent and any(f"{name}_send(" in x for x in body.get("block", [])): block += self.send_macro()
        block += self.declare("block", "    ") + body.get("block", [])

        # sample:

        sample = []
        if self.has_sound:
            if self.any_spl:
                sample.append(f"    double spl[{name}_channels + 1] = {{ {', '.join(ins)} }};")
                for i in range(self.channels):
                    if f"spl{i}" in self.used["sample"]: body["sample"] = [re.sub(rf"\bspl{i}\b", f"spl[{i}]", x) for x in body["sample"]]
            else: sample.append("    double " + ", ".join(f"spl{i} = {ins[i] if ins else '0'}" for i in range(self.channels)) + ";")
            if any(int(x[3:]) >= self.channels for x in self.used["sample"] if re.fullmatch(r"spl\d+", x)): sample.append("    double " + ", ".join(f"{x}_unused = 0" for x in sorted(self.used["sample"]) if re.fullmatch(r"spl\d+", x) and int(x[3:]) >= self.channels) + ";")
        if self.sent and any(f"{name}_send(" in x for x in body.get("sample", [])): sample += self.send_macro()
        sample += self.declare("sample", "    ") + body.get("sample", [])
        for i, x in enumerate(outs): sample.append(f"    {x} = (float){f'spl[{i}]' if self.any_spl else f'spl{i}'};")

        # gfx:

        gfx = []
        if has_gfx:
            gfx.append("    jsfx_pen* const pen = (jsfx_pen*)&s.pen;")
            gfx.append("    unsigned int* const points = (unsigned int*)s.points;")
            text = "\n".join(body["gfx"])
            if re.search(r"\bmemory\[|\(memory,", text): gfx.append("    double* const memory = (double*)s.memory;")
            if "gmem[" in text: gfx.append("    double* const gmem = (double*)s.gmem;")
            for x in self.state + self.shadows:
                if x in self.changed["gfx"] and x in self.used["gfx"] and (x in self.shadows or not self.is_special(x)) and x not in self.locals["gfx"]: gfx.append(f"    double* const {self.c_name(x)} = (double*)&s.{self.c_name(x)};")
            if "mouse_x" in self.used["gfx"]: gfx.append(f"    const double at_x = mouse_x / gfx_w * {name}_w;")
            if "mouse_y" in self.used["gfx"]: gfx.append(f"    const double at_y = mouse_y / gfx_h * {name}_h;")
            if "mouse_cap" in self.used["gfx"]: gfx.append("    const double click = mouse_down ? 1.0 : 0.0;"); self.note("only the left mouse button works")
            gfx.append(f"    jsfx_begin(pen,points,{name}_w,{name}_h);")
            gfx += self.declare("gfx", "    ") + body["gfx"]
            gfx.append("    jsfx_show(pen,points);")

        # all of it

        first = f"from the jesusonic script {script.name}" + (f" ({script.desc})" if script.desc and script.desc != script.name else "")
        head.append(f"# {first}, made by jsfx_to_mod.py")
        for x in script.about[:12]: head.append("# " + x.replace("#", ""))
        if script.notes: head += ["#", "# look at this:"] + [f"# - {x}" for x in script.notes]
        out = head + ["", f"module {name}", f"group {self.group}", "uses " + ("gfx jsfx" if False else "jsfx")]
        out += pins
        if has_gfx: out.append(f"size {max(w, 10)} {max(h, 10)}")
        for title, lines in (("include", include), ("state", state), ("init", (self.declare("init", "    ") + body["init"]) if "init" in body and not late_init else []), ("block", block), ("sample", sample), ("gfx", gfx)):
            if title in ("include", "state") and lines or has_code(lines): out += [title + ":"] + lines
        if has_gfx and any(x.startswith("mouse_") for x in self.used["gfx"]): out += ["mouse:", "    (void)mouse_x;          // the clicks are used in gfx:"]
        return "\n".join(x.rstrip() for x in out) + "\n"

    def declare(self, section, indent):
        extra = []
        if section != "block" and "trigger" in self.used.get(section, ()): extra.append(f"{indent}double trigger = 0;")
        if section != "sample":
            for x in sorted(self.used.get(section, ())):
                if re.fullmatch(r"spl\d+", x): extra.append(f"{indent}double {x} = 0;"); self.note(f"{x} is used in @{section}, where there is no sound here")
        return extra + self.declare_locals(section, indent)

    def declare_locals(self, section, indent):
        names = [self.c_name(x) for x in sorted(self.locals.get(section, ()))]
        return [f"{indent}double " + ", ".join(f"{x} = 0" for x in names[i:i + 10]) + ";" for i in range(0, len(names), 10)]

    def send_macro(self):
        return [f"    #define {self.name}_send(msg1,msg2,msg3) do {{ \\",
          "        const int send_status = (int)(msg1), send_key = (int)(msg2) & 127, send_value = (int)(msg3) & 127, send_place = jsfx_place(&s.sent,send_status,send_key,send_value); \\",
          "        if (send_place >= 0) { note_send_part(send_place); note_send(send_status & 15,send_key,((send_status & 0xf0) == 0x90) ? (float)send_value / 127.0f : 0.0f); } \\",
          "        else if ((send_place == -1) && (send_status >= 0xa0)) midi_send(send_status,send_key,send_value); \\",
          "      } while (0)"]

def has_code(lines): return any(x.strip() and not x.strip().startswith("//") for x in lines)

def tidy(x):
    text = repr(round(x, 7))
    return text[:-2] if text.endswith(".0") else text

#---------------------------------------------------------------------- the command

def make_name(text):
    name = re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_") or "script"
    if name.startswith(("gfx_", "mouse_")): name = name.split("_", 1)[1] + "_" + name.split("_", 1)[0]      # those names are Smie's own
    return name if name[0].isalpha() else "x_" + name

def convert(path, name=None, group="from reaper", memory=0, size=(240, 160)):
    script = Script(path)
    if not script.code: raise Trouble("there is no code in it that can be converted, or it isn't a script")
    writer = Writer(script, make_name(name or script.name), group, memory, size)
    return writer, writer.write()

def main():
    paths, options = [], {"out": os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "modules"), "name": None, "group": "from reaper", "memory": "0", "size": "240x160"}
    force, args = False, sys.argv[1:]
    while args:
        x = args.pop(0)
        if x == "--force": force = True
        elif x.startswith("--"):
            if x[2:] not in options or not args: print(__doc__.strip()); return 1
            options[x[2:]] = args.pop(0)
        else: paths.append(x)
    if not paths or not re.fullmatch(r"\d+x\d+", options["size"]) or not options["memory"].isdigit(): print(__doc__.strip()); return 1
    os.makedirs(options["out"], exist_ok=True)
    good = bad = 0
    sys.setrecursionlimit(10000)
    for path in paths:
        if os.path.isdir(path) or path.lower().endswith((".md", ".txt", ".png", ".rpl")): continue
        try:
            w, h = options["size"].split("x")
            writer, text = convert(path, options["name"] if len(paths) == 1 else None, options["group"], int(options["memory"]), (int(w), int(h)))
        except (Trouble, OSError) as error: print(f"{path}: {error}"); bad += 1; continue
        to = os.path.join(options["out"], writer.name + ".mod")
        if os.path.exists(to) and not force: print(f"{path}: {os.path.normpath(to)} is there already. use --force to replace it, or --name"); bad += 1; continue
        with open(to, "w", encoding="utf-8") as f: f.write(text)
        print(f"{os.path.normpath(to)}")
        for x in writer.script.notes: print(f"    {x}")
        good += 1
    if good + bad > 1: print(f"{good} made, {bad} not")
    return 1 if bad else 0

if __name__ == "__main__": sys.exit(main())
