"""Record the UI from a device running dev/recorder.yaml, pixel for pixel.

    python dev/record.py <host> <out dir> [clip ...]

Every clip becomes <out dir>/<clip>.npz: the frames, the eight LED colours and
the angle of the knob. dev/render.py turns them into videos.
"""
import http.client, os, sys, time
from urllib.parse import quote
import numpy as np

FPS = 30
QUESTION = "Turn off the lights"
ANSWER = "Done, the lights are off."
HELLO = [("Will it rain tomorrow?", "No rain tomorrow. Sunny, 21 degrees in the afternoon."),
         ("Jaka będzie jutro pogoda?", "Jutro będzie słonecznie, po południu 21 stopni."),
         ("Wie wird es morgen?", "Morgen wird es sonnig, nachmittags 21 Grad."),
         ("Wat voor weer wordt het?", "Morgen wordt het zonnig, 's middags 21 graden."),
         ("Quel temps demain ?", "Demain, soleil et 21 degrés l'après-midi."),
         ("¿Qué tiempo hará mañana?", "Mañana hará sol, 21 grados por la tarde.")]


class Device:
    def __init__(self, host):
        self.host = host
        self.http = None
        self.screen = np.zeros(320 * 170, np.uint16)
        self.reset()

    def reset(self):
        self.frames, self.leds, self.knob, self.marks, self.chapters = [], [], [], [], []
        self.angle = self.aim = 0.0

    def get(self, path):
        for attempt in range(4):
            try:
                if self.http is None:
                    self.http = http.client.HTTPConnection(self.host, 8088, timeout=8)
                self.http.request("GET", path)
                return self.http.getresponse().read()
            except (OSError, http.client.HTTPException):
                self.http.close()
                self.http = None
                time.sleep(0.5)
        raise SystemExit("The device does not answer")

    def do(self, path, text=None):
        self.get(path + ("?" + quote(text, safe="") if text is not None else ""))

    def step(self, ms=1000 // FPS):
        raw = self.get(f"/frame?{ms}")
        data = np.frombuffer(raw, np.uint16)
        i, at = 12, 0
        while i < len(data):
            at += int(data[i])
            n = int(data[i + 1])
            self.screen[at:at + n] = data[i + 2:i + 2 + n]
            at += n
            i += 2 + n
        return np.frombuffer(raw[:24], np.uint8).reshape(8, 3)

    def play(self, seconds):
        for _ in range(round(seconds * FPS)):
            led = self.step()
            self.angle += (self.aim - self.angle) * 0.45
            self.frames.append(self.screen.copy())
            self.leds.append(led.copy())
            self.knob.append(self.angle)

    def chapter(self, name):  # dev/film.py cuts at these
        self.chapters.append((name, len(self.frames)))

    def turn(self, n, gap=0.1):
        for _ in range(abs(n)):
            self.do(f"/turn?{1 if n > 0 else -1}")
            self.aim += 18 if n > 0 else -18
            self.play(gap)

    def press(self, path="/click"):
        self.marks.append((len(self.frames), path[1:]))
        self.do(path)

    def talk(self, question, answer, listen=1.5, think=1.9, reply=3.0):
        self.do("/voice?1")
        self.play(listen)
        self.do("/ask", question)
        self.do("/voice?2")
        self.play(think)
        self.do("/answer", answer)
        self.do("/voice?3")
        self.play(reply)
        self.do("/voice?0")

    def start(self, skin=0, lang=0):
        self.reset()
        self.do("/voice?0")
        self.do(f"/lang?{lang}")
        self.do(f"/skin?{skin}")
        self.do("/reset")
        self.do("/time", "10:09")
        self.do("/weather", "sunny:21:40")
        self.step(1500)

    def save(self, path):
        np.savez_compressed(path, frames=np.array(self.frames), leds=np.array(self.leds),
                            knob=np.array(self.knob), marks=np.array([m[0] for m in self.marks]),
                            chapters=np.array([c[0] for c in self.chapters] or [""]),
                            chapter_at=np.array([c[1] for c in self.chapters] or [0]))


# Every screen stays long enough to be read by somebody who sees it for the first time.
def tour(d, skin):
    """Home, a lamp, a conversation. The same in every skin."""
    d.start(skin)
    d.play(1.8)
    d.turn(1); d.play(1.4)                          # the wheel, on Lights
    d.press(); d.play(1.3)                          # Ceiling
    d.press(); d.play(1.0)
    d.turn(-12, 0.1); d.play(0.8); d.turn(12, 0.1); d.play(1.2)
    d.press("/home"); d.play(1.2)
    d.chapter("talk")
    d.talk(QUESTION, ANSWER, 1.8, 2.4, 3.4)
    d.play(0.8)


def control(d):
    d.start(0)
    d.chapter("home"); d.play(1.4)
    d.chapter("menu"); d.turn(1); d.play(1.4); d.turn(1, 1.1); d.turn(1, 1.1); d.turn(-2, 0.5); d.play(0.9)
    d.press(); d.play(1.4)
    d.chapter("dim"); d.turn(1); d.play(1.2)        # Floor lamp
    d.press(); d.play(0.9); d.turn(14, 0.11); d.play(1.4)
    d.chapter("colour")
    d.press(); d.play(0.12); d.press(); d.play(1.0)  # double click
    d.turn(26, 0.1); d.play(1.4)
    d.chapter("heating")
    d.press("/back"); d.play(0.5); d.press("/back"); d.play(0.7)
    d.turn(1); d.play(1.2); d.press(); d.play(1.4)  # Climate
    d.press(); d.play(1.0); d.turn(5, 0.35); d.play(1.6)
    d.chapter("rest")
    d.press("/back"); d.play(0.5); d.press("/back"); d.play(0.7)
    d.turn(1); d.play(1.2); d.press(); d.play(1.8)  # Music
    d.press("/back"); d.play(0.7)
    d.turn(1); d.play(1.2); d.press(); d.play(1.2); d.press(); d.play(0.9)  # Covers
    d.turn(-10, 0.12); d.play(1.6)
    d.press("/home"); d.play(1.6)


def intro(d):
    """The start animation, then the clock."""
    d.start(0)
    d.do("/intro"); d.play(6.0)


def setup(d):
    """The screens of the first start, for the install page."""
    d.start(0)
    for step, name in ((1, "wifi"), (3, "ha")):
        d.do(f"/setup?{step}"); d.play(1.3); d.chapter(name); d.play(0.1)
    d.do("/setup?0")


def conversation(d):
    d.start(0)
    d.play(1.0)
    d.talk(*HELLO[0], 1.8, 2.4, 4.6)
    d.play(1.0)


def languages(d):
    """The same steps in every language, equally long: the film shows them side by side."""
    d.start(0)
    for lang, (question, answer) in enumerate(HELLO):
        d.do(f"/lang?{lang}")
        d.do("/home"); d.chapter(f"lang{lang}"); d.play(1.8)
        d.turn(1); d.play(1.7)
        d.do("/ask", question); d.do("/answer", answer); d.do("/voice?3"); d.play(4.2)
        d.do("/voice?0")


def sky(d):
    """The Flood home screen through a day."""
    d.start(2)
    for clock, weather in (("6:40", "partlycloudy:12:4"), ("12:30", "sunny:24:55"), ("16:15", "rainy:17:28"),
                           ("20:50", "clear-night:14:2"), ("23:30", "clear-night:11:-20"), ("8:05", "snowy:-2:9")):
        d.do("/time", clock); d.do("/weather", weather); d.play(2.4)


CLIPS = {**{f"tour{s}": (lambda d, s=s: tour(d, s)) for s in range(6)},
         "intro": intro, "setup": setup, "control": control, "conversation": conversation, "languages": languages, "sky": sky}

if __name__ == "__main__":
    device, out = Device(sys.argv[1]), sys.argv[2]
    os.makedirs(out, exist_ok=True)
    for name in sys.argv[3:] or CLIPS:
        t = time.time()
        CLIPS[name](device)
        device.save(os.path.join(out, name + ".npz"))
        n = len(device.frames)
        print(f"{name}: {n} frames, {n / FPS:.1f} s, recorded in {time.time() - t:.0f} s", flush=True)
