"""The command proton-lower-ram-helper: Lutris settings, run, clean. Uses an empty home folder."""
import os
import sqlite3
import subprocess
import sys
import tempfile
import yaml
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
home = tempfile.mkdtemp()
env = {**os.environ, "HOME": home}
env.pop("XDG_DATA_HOME", None)
env.pop("LD_PRELOAD", None)
bad = 0


def ok(text, good, seen=""):
    global bad
    print(f"  {'ok   ' if good else 'WRONG'} {text}{'' if good else f'   {seen!r}'}")
    bad += not good


def do(*args):
    r = subprocess.run([os.path.join(here, "proton-lower-ram-helper"), *args], env=env, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


ok("without Lutris: says so", "no Windows" in do("list")[1], do("list"))
games = os.path.join(home, ".local/share/lutris/games")
os.makedirs(games)
base = sqlite3.connect(os.path.join(home, ".local/share/lutris/pga.db"))
base.execute("create table games (name text, slug text, runner text, installed int, configpath text)")
files = {"epic": ("Epic Games Store", "wine", {"game": {"prefix": home + "/epic"}, "system": {"env": {"A": "1"}, "gamemode": False}}),
         "bare": ("Bare Game", "wine", {"game": {"exe": "x.exe"}}),
         "own": ("Own Preload", "wine", {"system": {"env": {"LD_PRELOAD": "/x/y.so"}}}),
         "none": ("Empty System", "wine", {"system": None}),
         "native": ("Linux Game", "linux", {"game": {}})}
for slug, (name, runner, data) in files.items():
    base.execute("insert into games values (?,?,?,1,?)", (name, slug, runner, slug + "-1"))
    with open(f"{games}/{slug}-1.yml", "w", encoding="utf-8") as f:
        yaml.safe_dump(data, f)
base.commit()


def now(slug):
    with open(f"{games}/{slug}-1.yml", encoding="utf-8") as f:
        return yaml.safe_load(f)


ours = home + "/.local/share/proton-lower-ram-helper/$LIB/libwinemem.so"
ok("not installed: does not switch on", do("on", "epic")[0] != 0 and now("epic") == files["epic"][2])
subprocess.run([os.path.join(here, "install.sh")], env=env, check=True, capture_output=True)
c, o = do("list")
ok("list: Windows programs only", "Epic Games Store" in o and "Linux Game" not in o and "ON" not in o, o)
ok("unknown name: nothing is changed", do("on", "epic", "nonsense")[0] != 0 and now("epic") == files["epic"][2])
do("on", "epic games store")
ok("on: only our entry is added", now("epic")["system"] == {"env": {"A": "1", "LD_PRELOAD": ours}, "gamemode": False}, now("epic"))
ok("on twice: no change", "already" in do("on", "epic")[1] and now("epic")["system"]["env"]["LD_PRELOAD"] == ours)
do("on", "all")
ok("on all: also programs without settings", now("bare")["system"]["env"]["LD_PRELOAD"] == ours == now("none")["system"]["env"]["LD_PRELOAD"])
ok("another LD_PRELOAD stays", now("own")["system"]["env"]["LD_PRELOAD"] == "/x/y.so:" + ours, now("own"))
ok("Linux programs are left alone", now("native") == {"game": {}})
ok("old settings are kept", len(os.listdir(home + "/.local/share/proton-lower-ram-helper/backups")) == 4)
do("off", "all")
ok("off: exactly as before", now("epic") == files["epic"][2] and now("own") == files["own"][2], (now("epic"), now("own")))
c, o = do("run", "sh", "-c", "echo $LD_PRELOAD; exit 7")
ok("run: sets it, passes the exit code on", c == 7 and ours in o, (c, o))
env["LD_PRELOAD"] = "/usr/lib/none.so"
c, o = do("run", "printenv", "LD_PRELOAD")
ok("run: keeps Steam's own entry", "/usr/lib/none.so:" + ours in o, o)
env.pop("LD_PRELOAD")
ok("run: unknown program gives an error", do("run", "/no/such/program")[0] != 0)
os.makedirs(home + "/epic/.winemem")
os.makedirs(home + "/epic/drive_c")
with open(home + "/epic/.winemem/1-2", "wb") as f:
    f.write(b"x" * 3000000)
c, o = do("clean")
ok("clean: only the shared copies", not os.path.exists(home + "/epic/.winemem") and os.path.exists(home + "/epic/drive_c"), o)
ok("memory: works", do("memory")[0] == 0, do("memory"))
do("on", "epic")
r = subprocess.run([os.path.join(here, "install.sh"), "--remove"], env=env, capture_output=True, text=True)
ok("removed: command and libraries are gone, Lutris is off", r.returncode == 0 and not os.path.lexists(home + "/.local/bin/proton-lower-ram-helper")
   and "LD_PRELOAD" not in str(now("epic")), r)
sys.exit(1 if bad else 0)
