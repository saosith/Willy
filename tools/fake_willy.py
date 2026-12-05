"""Fake Willy: runs on the laptop and answers the iPhone Shortcuts exactly like the
firmware will (same endpoints, same mood logic as src/brain.cpp), so the phone side
can be set up and tested before the ESP32 arrives. It also plays Willy's sounds
(D-013, same tables as sounds/make_sounds.py) on the laptop speakers.

Run:   python fake_willy.py            (port 8000)
       python fake_willy.py 8000 mute  (no sound)
Phone: http://<laptop IP>:8000/focus/on   /focus/off   /app/open   /app/close   /status
       optional names: ?f=dnd  ?app=instagram
Every request and mood change is printed with a timestamp.
"""
import json
import random
import socket
import sys
import threading
import time
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

# Same numbers as include/config.h
ANNOYED_TO_ANGRY_MS = 10_000
ANGRY_TO_FURIOUS_MS = 20_000
RELIEVED_MS = 3_000
APP_CLOSE_GRACE_MS = 1_000
REOPEN_MEMORY_MS = 10 * 60_000   # D-015

T0 = time.monotonic()


def ms():
    return int((time.monotonic() - T0) * 1000)


class Brain:
    """Python copy of src/brain.cpp."""

    def __init__(self):
        self.focuses, self.apps = set(), set()
        self.mood, self.upset, self.upset_since = "SLEEP", False, 0
        self.last_close, self.relieved, self.relieved_until = 0, False, 0
        self.has_memory, self.memory_upset_ms, self.memory_at = False, 0, 0

    @staticmethod
    def key(name):
        return (name or "").lower()[:16] or "*"

    def on(self, s, name):
        s.add(self.key(name))

    def off(self, s, name):
        k = self.key(name)
        if k == "*":
            s.clear()
        else:
            s.discard(k)

    def update(self, now):
        if not self.focuses:
            self.upset = self.relieved = self.has_memory = False
            self.mood = "SLEEP"
            return self.mood
        if self.apps:
            if not self.upset:
                remember = self.has_memory and now < self.memory_at + REOPEN_MEMORY_MS
                self.upset = True
                self.upset_since = now - self.memory_upset_ms if remember else now
                self.has_memory = False
            self.relieved = False
            t = now - self.upset_since
            self.mood = "FURIOUS" if t >= ANGRY_TO_FURIOUS_MS else "ANGRY" if t >= ANNOYED_TO_ANGRY_MS else "ANNOYED"
            return self.mood
        if self.upset:
            if now < self.last_close + APP_CLOSE_GRACE_MS:
                return self.mood
            self.has_memory = True
            self.memory_upset_ms = self.last_close - self.upset_since
            self.memory_at = self.last_close
            self.upset, self.relieved, self.relieved_until = False, True, now + RELIEVED_MS
        if self.relieved and now < self.relieved_until:
            self.mood = "RELIEVED"
            return self.mood
        self.relieved = False
        self.mood = "WATCH"
        return self.mood


brain = Brain()
lock = threading.Lock()
last_event = 0


def stamp():
    return time.strftime("%H:%M:%S")


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        global last_event
        u = urlparse(self.path)
        q = parse_qs(u.query)
        now = ms()
        with lock:
            if u.path in ("/focus/on", "/focus/off", "/app/open", "/app/close"):
                last_event = now
                name = (q.get("f") or q.get("app") or [""])[0]
                if u.path == "/focus/on":
                    brain.on(brain.focuses, name)
                elif u.path == "/focus/off":
                    brain.off(brain.focuses, name)
                elif u.path == "/app/open":
                    brain.on(brain.apps, name)
                else:
                    brain.off(brain.apps, name)
                    brain.last_close = now
                mood = brain.update(now)
                print(f"{stamp()}  phone -> {u.path} {name}  [{mood}]  (from {self.client_address[0]})")
                self.reply(200, f"ok {mood}\n", "text/plain")
            elif u.path == "/status":
                body = {"mood": brain.update(now), "focus": bool(brain.focuses),
                        "apps": sorted(brain.apps), "uptime_ms": now, "last_event_ms": last_event}
                self.reply(200, json.dumps(body) + "\n", "application/json")
            else:
                self.reply(404, "Willy endpoints: /focus/on /focus/off /app/open /app/close /status\n",
                           "text/plain")

    def reply(self, code, text, ctype):
        b = text.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def log_message(self, *args):   # quiet: we print our own lines
        pass


class Sounds:
    """Plays the buzzer sounds on the laptop, same timing plan as the robot (D-013)."""

    def __init__(self, enabled):
        self.enabled = enabled and sys.platform == "win32"
        self.clips, self.next_at = {}, None
        if not self.enabled:
            return
        import winsound
        sys.path.insert(0, str(Path(__file__).parent.parent / "sounds"))
        import make_sounds as S
        self.winsound = winsound
        import tempfile                     # clips go to a temp folder, not the project
        folder = Path(tempfile.gettempdir()) / "willy_clips"
        folder.mkdir(exist_ok=True)
        for name in ("YAWN_CHIRP", "ON_DUTY", "HMPH", "HMPH2", "GRUMBLE", "SIREN", "YAY"):
            steps = getattr(S, name)
            path = folder / f"{name.lower()}.wav"
            S.render(steps, path)
            self.clips[name] = (str(path), sum(st[2] for st in steps) / 1000)

    def play(self, name):
        if self.enabled:
            path, length = self.clips[name]
            self.winsound.PlaySound(path, self.winsound.SND_FILENAME | self.winsound.SND_ASYNC)
            return length
        return 0

    def mood_changed(self, old, new, t):
        """Sound when entering a mood; returns when to play again (None = once)."""
        self.next_at = None
        if old == "FURIOUS" and self.enabled:
            self.winsound.PlaySound(None, 0)          # stop the looping siren
        if new == "WATCH" and old == "SLEEP":
            self.play("ON_DUTY")
        elif new == "RELIEVED":
            self.play("YAY")
        elif new in ("ANNOYED", "ANGRY", "FURIOUS"):
            self.repeat(new, t)

    def repeat(self, mood, t):
        if mood == "ANNOYED":
            length = self.play(random.choice(("HMPH", "HMPH2")))
            self.next_at = t + length + 3.0   # 3 s of silence after it (Sao)
        elif mood == "ANGRY":
            self.next_at = t + self.play("GRUMBLE") + random.uniform(1.0, 1.5)
        elif mood == "FURIOUS" and self.enabled:     # loop the siren with no gaps until mood changes
            path = self.clips["SIREN"][0]
            ws = self.winsound
            ws.PlaySound(path, ws.SND_FILENAME | ws.SND_ASYNC | ws.SND_LOOP)

    def tick(self, mood, t):
        if self.next_at is not None and t >= self.next_at:
            self.repeat(mood, t)


sounds = None


def ticker():
    """Print mood changes that happen by time alone (10 s, 20 s, 3 s) and run the sounds."""
    last = "SLEEP"
    while True:
        with lock:
            m = brain.update(ms())
        t = time.monotonic()
        if m != last:
            print(f"{stamp()}  mood {last} -> {m}")
            sounds.mood_changed(last, m, t)
            last = m
        else:
            sounds.tick(m, t)
        time.sleep(0.05)


def laptop_ips():
    ips = set()
    try:
        for info in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            ips.add(info[4][0])
    except OSError:
        pass
    # skip 127.x (this laptop only) and 169.254.x (adapter with no real network)
    return sorted(ip for ip in ips if not ip.startswith(("127.", "169.254.")))


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    sounds = Sounds(enabled="mute" not in sys.argv)
    sounds.play("YAWN_CHIRP")   # "waking up"
    print("Fake Willy running. Put one of these in the Shortcuts URLs:")
    for ip in laptop_ips():
        print(f"   http://{ip}:{port}/focus/on   (etc.)")
    print("Sound: " + ("on" if sounds.enabled else "off") + ".  Ctrl+C to stop.\n")
    threading.Thread(target=ticker, daemon=True).start()
    ThreadingHTTPServer(("0.0.0.0", port), Handler).serve_forever()
