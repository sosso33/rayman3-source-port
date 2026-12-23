#!/usr/bin/env python3
"""
rsession.py — pilote une session rppc (serveur CGS hors écran + ATSServer) pour Rayman 3.

  rsession.py start [--visible]     serveur d'affichage (instantanés, ou fenêtre visible pour jouer) + ATSServer
  rsession.py launch CHEMIN_INVITÉ [VAR=val|--opt…]  lance une application CFM par LaunchCFMApp (journal run/app.log)
  rsession.py snap [SORTIE.png]     instantané de l'écran (PNG) + liste des fenêtres sur la sortie standard
  rsession.py input 'ligne\\nligne' rejoue un script d'entrées (click X Y, key CODE CAR, text …, wait MS…)
  rsession.py stop                  arrête tous les processus de la session

État dans $R3ENV/run. Domaine de courtier propre : r3-session.

EN: rsession.py — drives an rppc session (offscreen CGS server + ATSServer) for Rayman 3.

  rsession.py start [--visible]     display server (snapshots, or visible window to play) + ATSServer
  rsession.py launch GUEST_PATH [VAR=val|--opt…]  launches a CFM application with LaunchCFMApp
                                    (log run/app.log)
  rsession.py snap [OUTPUT.png]     screen snapshot (PNG) + list of windows on standard output
  rsession.py input 'line\\nline'    replays an input script (click X Y, key CODE CAR, text …, wait MS…)
  rsession.py stop                  stops all processes of the session

State in $R3ENV/run. Own broker domain: r3-session.
"""
import os
import signal
import subprocess
import sys
import time

ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
RPPC = f"{ENV}/rosetta-ppc/build/rppc"
ROOT = f"{ENV}/guest-root"
RUN = f"{ENV}/run"
ATS = "/System/Library/Frameworks/ApplicationServices.framework/Frameworks/ATS.framework/Support/ATSServer"
LAUNCH = "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"
LOG, SNAP, SCRIPT = (os.path.join(RUN, n) for n in ("cgs.log", "s.ppm", "input.txt"))
DOMAIN = "r3-session"

sys.path.insert(0, f"{ENV}/rosetta-ppc/tests/tiger")
from run_textedit_tests import viewer_pid  # noqa: E402


def env():
    return dict(os.environ, RPPC_MACHD_DOMAIN=DOMAIN)


def spawn(args, log_name, extra=None):
    out = open(os.path.join(RUN, log_name), "ab")
    return subprocess.Popen(args, env=dict(env(), **(extra or {})), stdout=out, stderr=out,
                            start_new_session=True).pid


def viewer():
    v = viewer_pid(LOG) if os.path.exists(LOG) else None
    if not v:
        sys.exit("pas de visionneuse : lancer « start »")
    return v


def start(visible=False):
    os.makedirs(RUN, exist_ok=True)
    for f in (LOG, SNAP):
        if os.path.exists(f):
            os.unlink(f)
    open(SCRIPT, "w").close()
    display = "--display" if visible else "--display=snapshot:" + SNAP
    spawn([RPPC, "--cgs", display, "--log", LOG, "--root", ROOT], "server.out",
          {"RPPC_DISPLAY_INPUT": SCRIPT, "RPPC_NATIVE_STATS": "1"})
    t0 = time.monotonic()
    while time.monotonic() - t0 < 30:
        time.sleep(0.3)
        if os.path.exists(LOG) and viewer_pid(LOG):
            break
    else:
        sys.exit("serveur d'affichage absent après 30 s")
    spawn([RPPC, "--root", ROOT, ATS], "ats.out")
    time.sleep(2)
    print("session prête, visionneuse", viewer_pid(LOG))


def launch(path, extra_args):
    """extra_args : VAR=valeur (environnement) ou --option (passée à rppc, ex. --trace).
    EN: extra_args: VAR=value (environment) or --option (passed to rppc, e.g. --trace)."""
    extra = dict(kv.split("=", 1) for kv in extra_args if not kv.startswith("--"))
    opts = [a for a in extra_args if a.startswith("--")]
    pid = spawn([RPPC, *opts, "--log", os.path.join(RUN, "app.log"), "--root", ROOT, LAUNCH, path], "app.out",
                extra)
    print("lancé, pid", pid)


def snap(out):
    v = viewer()
    txt = SNAP + ".txt"
    for f in (SNAP, txt):
        if os.path.exists(f):
            os.unlink(f)
    os.kill(v, signal.SIGUSR1)
    t0 = time.monotonic()
    while not os.path.exists(txt) and time.monotonic() - t0 < 10:
        time.sleep(0.05)
    time.sleep(0.3)
    if os.path.exists(txt):
        sys.stdout.write(open(txt, encoding="utf-8", errors="replace").read())
    if os.path.exists(SNAP):
        subprocess.run(["sips", "-s", "format", "png", SNAP, "--out", out], capture_output=True)
        print("image :", out)


def replay(text):
    v = viewer()
    with open(SCRIPT, "w") as f:
        f.write(text.replace("\\n", "\n").rstrip("\n") + "\n")
    os.kill(v, signal.SIGUSR2)


def stop():
    subprocess.run(["pkill", "-9", "-f", f"{RPPC} "])
    print("arrêté")


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "start":
        start("--visible" in sys.argv)
    elif cmd == "launch":
        launch(sys.argv[2], sys.argv[3:])
    elif cmd == "snap":
        snap(sys.argv[2] if len(sys.argv) > 2 else os.path.join(RUN, "screen.png"))
    elif cmd == "input":
        replay(sys.argv[2])
    elif cmd == "stop":
        stop()
    else:
        sys.exit(__doc__)
