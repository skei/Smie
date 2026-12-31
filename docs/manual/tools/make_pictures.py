# takes pictures of graphs in smie's own graph panel. needs Xvfb, jackd (jackd2), xdotool and imagemagick.
#
#   python3 make_pictures.py <folder for the pictures> graph[:keys[:frames[:theme]]] ...
#   PANEL=front python3 make_pictures.py ...         the front of the plugins, and not the graph
#
# keys: 60,64,67 are held down while the picture is taken, or 0. frames: how long to wait, 30 is a second

import os, shutil, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
HOME = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
PANEL = os.environ.get("PANEL", "graph")
W, H = 1900, 1900        # with everything twice as large, so it is sharp on paper

BACK = { "dark": "#212429", "light": "#f3f4f6" }

CONFIG = """[app]
name       = Shots
extensions = files graph knobs front shots
menu       = no
tabs       = no
status     = no
toolbar    =
type       = %s
width      = %i
scale      = 2
height     = %i

[layout]
root       = split-v %s:* shots:24
"""

def main():
    out, items = sys.argv[1], [(i + ":::").split(":")[:4] for i in sys.argv[2:]]
    os.makedirs(out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="smie_shots_")
    config = os.path.join(work, "config", "smie")
    os.makedirs(os.path.join(config, "extensions"))
    shutil.copytree(os.path.join(HERE, "shots"), os.path.join(config, "extensions", "shots"))
    open(os.path.join(config, "shots.cfg"), "w").write(CONFIG % ("effect", W, H, PANEL))
    open(os.path.join(config, "song.cfg"), "w").write("[app]\nname = Song\nextensions = log\ntype = instrument\nmenu = no\ntoolbar =\nwidth = 200\nheight = 150\n")
    theme = items[0][3] or "dark"
    open(os.path.join(config, "settings.cfg"), "w").write("[look]\ntheme = %s\n[sound]\nout = none\nin = none\nmidi_in = none\n" % theme)
    env = dict(os.environ, XDG_CONFIG_HOME=os.path.join(work, "config"), XDG_STATE_HOME=os.path.join(work, "state"),
               XDG_CACHE_HOME=os.path.join(work, "cache"), SMIE_SHOTS=work, SMIE_HOME=HOME, JACK_DEFAULT_SERVER="shots%i" % os.getpid(),
               JACK_NO_AUDIO_RESERVATION="1", LIBGL_ALWAYS_SOFTWARE="1")
    display = 50 + os.getpid() % 400
    env["DISPLAY"] = ":%i" % display
    started = []
    def run(*args, **more):
        p = subprocess.Popen(args, env=env, stdout=open(os.path.join(work, "log"), "a"), stderr=subprocess.STDOUT, **more)
        started.append(p)
        return p
    try:
        other = ":%i" % (display + 400)
        run("Xvfb", other, "-screen", "0", "1000x700x24", "-nolisten", "tcp")
        run("Xvfb", env["DISPLAY"], "-screen", "0", "%ix%ix24" % (W, H), "-nolisten", "tcp")
        run("jackd", "-n", env["JACK_DEFAULT_SERVER"], "-r", "-d", "dummy", "-r", "48000", "-p", "512")
        time.sleep(2)
        smie = run(os.path.join(HOME, "build", "smie"), "--config", "shots", "--name", "shots", "--no-connect")
        song_env = dict(env, DISPLAY=other, XDG_STATE_HOME=os.path.join(work, "state2"))
        started.append(subprocess.Popen([os.path.join(HOME, "build", "smie"), "--config", "song", "--name", "song", "--no-connect",
                       os.path.join(HOME, "examples", "other", "groove.graph")], env=song_env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        time.sleep(4)
        ports = subprocess.run(["jack_lsp"], env=env, capture_output=True, text=True).stdout.split("\n")
        find = lambda name, words: [p for p in ports if p.startswith(name + ":") and any(w in p.lower() for w in words)]
        outs, ins = find("song", ["out"]), find("shots", ["in_", "in ", "input", "side"])
        print("ports", outs[:2], ins)
        for i, port in enumerate(ins[:4]): subprocess.run(["jack_connect", outs[i % 2], port], env=env)
        window = subprocess.run("xdotool search --name Shots | tail -1", shell=True, env=env, capture_output=True, text=True).stdout.strip()
        subprocess.run(["xdotool", "windowmove", window, "0", "0"], env=env)
        for graph, keys, frames, _ in items:
            name = os.path.basename(graph)[:-6]
            ready = os.path.join(work, "ready")
            if os.path.exists(ready): os.remove(ready)
            open(os.path.join(work, "next.tmp"), "w").write("%s %s %s\n" % (os.path.abspath(graph), keys or "0", frames or "45"))
            os.rename(os.path.join(work, "next.tmp"), os.path.join(work, "next"))
            for _ in range(1600):
                if smie.poll() is not None: break
                if os.path.exists(ready):
                    time.sleep(0.02)
                    if open(ready).read().strip() == os.path.abspath(graph): break
                time.sleep(0.05)
            else: print("no answer for", name); continue
            if smie.poll() is not None: print("smie stopped at", name); break
            raw = os.path.join(work, name + ".png")
            subprocess.run(["import", "-window", "root", raw], env=env)
            subprocess.run(["convert", raw, "-crop", "%ix%i+24+%i" % (W - 48, H - 130, 74 if PANEL == "front" else 24), "+repage", "-trim", "+repage", "-bordercolor", BACK[theme], "-border", "24",
                            os.path.join(out, name + os.environ.get("ENDING", "") + ".png")], env=env)
            made = os.path.join(out, name + os.environ.get("ENDING", "") + ".png")       # once more: the first time sometimes leaves empty space below
            subprocess.run(["convert", made, "-trim", "+repage", "-bordercolor", BACK[theme], "-border", "24", made], env=env)
    finally:
        for p in reversed(started):
            p.terminate()
            try: p.wait(5)
            except Exception: p.kill()
        print(open(os.path.join(work, "log")).read()[-600:])
        shutil.rmtree(work, ignore_errors=True)

main()
