#!/usr/bin/env python3
"""xemu_trace.py — relevé des commandes graphiques d'un jeu qui tourne dans xemu, par son moniteur QEMU
(lancer xemu avec -monitor tcp:127.0.0.1:PORT,server,nowait).

    xemu_trace.py FICHIER [SECONDES] [PORT]

Active nv2a_pgraph_method et nv2a_pgraph_surface_target / render_to_texture pendant SECONDES (0,15 par défaut,
environ une image et demie), écrit dans FICHIER, puis les coupe. Le jeu continue.

EN: xemu_trace.py — record of the graphics commands of a game running in xemu, through its QEMU monitor
(launch xemu with -monitor tcp:127.0.0.1:PORT,server,nowait).

    xemu_trace.py FILE [SECONDS] [PORT]

Enables nv2a_pgraph_method and nv2a_pgraph_surface_target / render_to_texture for SECONDS (0.15 by default,
about a frame and a half), writes to FILE, then turns them off. The game keeps running.
"""
import socket
import sys
import time

path = sys.argv[1]
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 0.15
port = int(sys.argv[3]) if len(sys.argv) > 3 else 45550
s = socket.create_connection(('127.0.0.1', port))
s.settimeout(2)
time.sleep(0.3)
try:
    s.recv(65536)
except OSError:
    pass


def cmd(c, w=0.05):
    s.send(c.encode() + b'\n')
    time.sleep(w)
    try:
        s.recv(65536)
    except OSError:
        pass


EV = ['nv2a_pgraph_method', 'nv2a_pgraph_surface_target', 'nv2a_pgraph_surface_render_to_texture']
cmd('logfile ' + path)
for e in EV:
    cmd('trace-event %s on' % e)
time.sleep(secs)
for e in EV:
    cmd('trace-event %s off' % e)
cmd('logfile /dev/null', 0.5)
