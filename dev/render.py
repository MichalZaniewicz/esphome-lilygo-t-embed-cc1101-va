"""Turn recordings (dev/record.py) into the videos and pictures of the README.

    python dev/render.py <recordings> <out dir> [name ...]

The screen is the recording itself. The body around it is drawn here: an
illustration, not a photo of the device. Needs numpy, Pillow and ffmpeg.
"""
import os, subprocess, sys, urllib.request
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FPS = 30
BG = (13, 15, 18)
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".cache")
FONT = "https://github.com/google/fonts/raw/main/ofl/redhatdisplay/RedHatDisplay%5Bwght%5D.ttf"


def font(size, weight=700):
    path = os.path.join(CACHE, "RedHatDisplay.ttf")
    if not os.path.exists(path):
        os.makedirs(CACHE, exist_ok=True)
        urllib.request.urlretrieve(FONT, path)
    f = ImageFont.truetype(path, size)
    f.set_variation_by_axes([weight])
    return f


class Clip:
    def __init__(self, folder, name):
        with np.load(os.path.join(folder, name + ".npz")) as d:
            px = d["frames"].astype(np.uint32)
            self.leds, self.knob, self.marks = d["leds"], d["knob"], set()
            for m in d["marks"]:
                self.marks.update(range(int(m), int(m) + 5))
        r, g, b = px >> 11, (px >> 5) & 63, px & 31
        rgb = np.stack([r * 255 // 31, g * 255 // 63, b * 255 // 31], -1).astype(np.uint8)
        self.rgb = rgb.reshape(-1, 170, 320, 3)

    def __len__(self):
        return len(self.rgb)

    def screen(self, i, size):
        return Image.fromarray(self.rgb[min(i, len(self) - 1)]).resize(size, Image.LANCZOS)


class Body:
    """The device, seen from the front. `s` is the scale: the screen is 320s x 170s."""

    def __init__(self, s):
        self.s = s
        u = lambda v: round(v * s)
        self.size = (u(524), u(214))
        self.screen_at, self.screen_size = (u(24), u(22)), (u(320), u(170))
        self.c, self.r = (u(434), u(107)), u(56)
        k = 3
        im = Image.new("RGBA", (self.size[0] * k, self.size[1] * k))
        d = ImageDraw.Draw(im)
        w, h = im.size
        d.rounded_rectangle((0, 0, w - 1, h - 1), u(26) * k, (58, 62, 68))
        d.rounded_rectangle((u(1.5) * k, u(1.5) * k, w - 1 - u(1.5) * k, h - 1 - u(1.5) * k), u(25) * k, (31, 34, 38))
        d.rounded_rectangle((u(12) * k, u(12) * k, u(356) * k, h - u(12) * k), u(15) * k, (6, 7, 8))
        self.body = im.resize(self.size, Image.LANCZOS)
        # Glow of each LED around the knob.
        yy, xx = np.mgrid[0:self.size[1], 0:self.size[0]].astype(np.float32)
        dx, dy = xx - self.c[0], yy - self.c[1]
        dist, ang = np.hypot(dx, dy), np.arctan2(dx, -dy)
        self.glow = []
        for i in range(8):
            a = np.abs((ang - i * np.pi / 4 + np.pi) % (2 * np.pi) - np.pi)
            ring = np.exp(-((dist - self.r * 1.17) / (self.r * 0.085)) ** 2) * np.exp(-(a / 0.36) ** 2)
            soft = np.exp(-((dist - self.r * 1.17) / (self.r * 0.34)) ** 2) * np.exp(-(a / 0.5) ** 2) * 0.35
            self.glow.append((ring + soft)[..., None])
        self.alpha = np.asarray(self.body)[..., 3:4].astype(np.float32) / 255
        self.base = np.asarray(self.body)[..., :3].astype(np.float32)

    def knob(self, angle, pressed):
        k, r = 3, self.r
        n = (2 * r + 4) * k
        im = Image.new("RGBA", (n, n))
        d = ImageDraw.Draw(im)
        c, rr = n / 2, r * k * (0.975 if pressed else 1)
        d.ellipse((c - rr, c - rr, c + rr, c + rr), (84, 88, 94))
        for i in range(48):
            a = np.radians(angle + i * 7.5)
            x, y = np.sin(a), -np.cos(a)
            d.line((c + x * rr * .9, c + y * rr * .9, c + x * rr * .985, c + y * rr * .985), (38, 41, 45), round(r * k * .035))
        f = rr * 0.87
        d.ellipse((c - f, c - f, c + f, c + f), (47, 50, 55) if not pressed else (40, 43, 47))
        f = rr * 0.83
        d.ellipse((c - f, c - f, c + f, c + f), (39, 42, 46) if not pressed else (34, 36, 40))
        a = np.radians(angle)
        x, y, m = c + np.sin(a) * rr * .66, c - np.cos(a) * rr * .66, rr * .055
        d.ellipse((x - m, y - m, x + m, y + m), (150, 156, 163))
        return im.resize((n // k, n // k), Image.LANCZOS)

    def draw(self, clip, i):
        i = min(i, len(clip) - 1)
        px = self.base.copy()
        for g, c in zip(self.glow, clip.leds[i]):
            if c.any():
                px += g * c.astype(np.float32) * 1.25
        im = Image.fromarray(np.clip(px, 0, 255).astype(np.uint8)).convert("RGBA")
        im.putalpha(self.body.getchannel("A"))
        im.paste(clip.screen(i, self.screen_size), self.screen_at)
        knob = self.knob(float(clip.knob[i]), i in clip.marks)
        im.alpha_composite(knob, (self.c[0] - knob.width // 2, self.c[1] - knob.height // 2))
        return im


def canvas(w, h):
    y = np.linspace(0, 1, h)[:, None, None]
    top, low = np.array([24, 28, 33]), np.array(BG)
    noise = np.random.default_rng(1).random((h, w, 1))
    return Image.fromarray((np.broadcast_to(top + (low - top) * y, (h, w, 3)) + noise).astype(np.uint8)).convert("RGBA")


def ease(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def words(im, xy, text, size, weight=700, fill=(255, 255, 255), a=1.0, anchor="mm"):
    if a <= 0:
        return
    layer = Image.new("RGBA", im.size)
    ImageDraw.Draw(layer).text(xy, text, font=font(size, weight), fill=(*fill, round(255 * a)), anchor=anchor)
    im.alpha_composite(layer)


def write(path, size, frames, fps=FPS, quality=None):
    args = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % size,
            "-r", str(FPS), "-i", "-"]
    if path.endswith(".webp"):
        args += ["-vf", f"fps={fps}", "-c:v", "libwebp_anim", "-quality", str(quality or 72), "-compression_level", "4",
                 "-loop", "0"]
    else:
        args += ["-c:v", "libx264", "-crf", str(quality or 17), "-preset", "medium", "-pix_fmt", "yuv420p", "-movflags", "+faststart"]
    p = subprocess.Popen(args + [path], stdin=subprocess.PIPE)
    n = 0
    for im in frames:
        p.stdin.write(im.convert("RGB").tobytes())
        n += 1
    p.stdin.close()
    if p.wait():
        raise SystemExit("ffmpeg failed: " + path)
    print(f"{os.path.basename(path)}: {n / FPS:.1f} s, {os.path.getsize(path) / 1e6:.2f} MB", flush=True)


# --- the pieces ---------------------------------------------------------------
W, H = 1280, 720


def device_scene(clip, start=0, end=None, captions=(), step=1.0, scale=2.2, title_y=92):
    """captions: (second, headline, line under it)"""
    body, bg = Body(scale), canvas(W, H)
    x, y = (W - body.size[0]) // 2, 176
    end = end or len(clip)
    n = int((end - start) / step)
    for f in range(n):
        im = bg.copy()
        im.alpha_composite(body.draw(clip, start + int(f * step)), (x, y))
        t = f / FPS
        for j, (at, head, sub) in enumerate(captions):
            until = captions[j + 1][0] if j + 1 < len(captions) else n / FPS + 1
            if at <= t < until:
                a = min(ease((t - at) / 0.35), ease((until - t) / 0.25))
                words(im, (W / 2, title_y - 14), head, 44, 800, a=a)
                words(im, (W / 2, title_y + 34), sub, 23, 500, (160, 170, 178), a)
        yield im


def card(lines, seconds):
    bg = canvas(W, H)
    for f in range(round(seconds * FPS)):
        a = min(ease(f / FPS / 0.4), ease((seconds - f / FPS) / 0.3))
        im = bg.copy()
        for y, text, size, weight, fill in lines:
            words(im, (W / 2, y), text, size, weight, fill, a)
        yield im


NAMES = ["Dial", "Machine", "Flood", "Lens"]


def skins_grid(clips, w=1280, start=0, end=None):
    """The same visit in all four skins at once."""
    sw = (w - 3 * 32) // 2
    sh = sw * 170 // 320
    h = 2 * (sh + 58) + 24
    bg = canvas(w, h)
    end = end or min(len(c) for c in clips)
    mask = Image.new("L", (sw * 2, sh * 2))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, sw * 2 - 1, sh * 2 - 1), 28, 255)
    mask = mask.resize((sw, sh), Image.LANCZOS)
    for s, name in enumerate(NAMES):
        words(bg, (32 + (s % 2) * (sw + 32), 24 + (s // 2) * (sh + 58) + sh + 26), name, 24, 700, anchor="lm")
    for i in range(start, end):
        im = bg.copy()
        for s, clip in enumerate(clips):
            im.paste(clip.screen(i, (sw, sh)), (32 + (s % 2) * (sw + 32), 24 + (s // 2) * (sh + 58)), mask)
        yield im


def small(frames, w):
    for im in frames:
        yield im.resize((w, round(im.height * w / im.width / 2) * 2), Image.LANCZOS)


def main():
    src, out = sys.argv[1], sys.argv[2]
    want = sys.argv[3:]
    os.makedirs(out, exist_ok=True)
    clip = lambda n: Clip(src, n)
    P = lambda n: os.path.join(out, n)
    white, grey = (255, 255, 255), (160, 170, 178)

    def crop(frames):  # only the device, for the clips inside the README
        for im in frames:
            yield im.crop((44, 150, 1236, 674)).resize((800, 352), Image.LANCZOS)

    def do(name):
        return not want or name in want

    if do("conversation"):
        write(P("conversation.webp"), (800, 352), crop(device_scene(clip("conversation"))), 20)
    if do("control"):
        write(P("control.webp"), (800, 352), crop(device_scene(clip("control"))), 20)
    if do("languages"):
        write(P("languages.webp"), (800, 352), crop(device_scene(clip("languages"))), 20)
    if do("skins"):
        frames = small(skins_grid([clip(f"tour{s}") for s in range(4)]), 800)
        first = next(frames)
        write(P("skins.webp"), first.size, (im for part in ([first], frames) for im in part), 15, 66)
    if do("sky"):
        c = clip("sky")
        write(P("sky.webp"), (640, 340), (c.screen(i, (640, 340)) for i in range(len(c))), 15)
    if do("stills"):
        for s in range(4):
            c = clip(f"tour{s}")
            Image.fromarray(c.rgb[24]).resize((640, 340), Image.LANCZOS).save(P(f"skin-{NAMES[s].lower()}.webp"), quality=92)
        im = canvas(1280, 640)
        body = Body(2.0)
        im.alpha_composite(body.draw(clip("control"), 150), ((1280 - body.size[0]) // 2, 176))
        words(im, (640, 82), "Voice assistant and Home Assistant remote", 44, 800)
        words(im, (640, 134), "ESPHome for the LilyGO T-Embed CC1101", 25, 500, grey)
        im.convert("RGB").save(P("social-preview.png"))
        im.convert("RGB").save(P("hero.webp"), quality=90)
    if do("trailer"):
        def film():
            yield from card([(318, "One knob for the whole home", 60, 800, white),
                             (388, "A voice assistant and Home Assistant remote for the LilyGO T-Embed CC1101", 25, 500, grey)], 2.6)
            yield from device_scene(clip("control"), captions=[
                (0, "Turn, press, done", "Your devices come from Home Assistant on their own"),
                (3.1, "Brightness on the knob", "The LED ring follows the screen"),
                (4.9, "Double press for colour", "Every lamp that has one"),
                (9.0, "Heating to half a degree", "The temperature now and the one you want"),
                (13.6, "Music, blinds, fans, scenes", "Whatever is in your home")])
            yield from device_scene(clip("conversation"), captions=[
                (0, "Just say it", "Wake word on USB power, hold the knob on battery"),
                (5.0, "The answer, spoken and on screen", "Any Assist pipeline you already use")])
            grid = skins_grid([clip(f"tour{s}") for s in range(4)], 1050, 0, 410)
            bg = canvas(W, H)
            for im in grid:
                full = bg.copy()
                part = im.crop((0, 0, im.width, min(im.height, 648)))
                full.paste(part, ((W - im.width) // 2, 72))
                words(full, (W / 2, 42), "Four skins, switched on the device", 36, 800)
                yield full
            yield from device_scene(clip("languages"), step=1.6, captions=[
                (0, "Six screen languages", "English, Polish, German, Dutch, French, Spanish")])
            yield from card([(300, "Open source. Built on ESPHome.", 54, 800, white),
                             (372, "github.com/MichalZaniewicz/esphome-lilygo-t-embed-cc1101-va", 26, 500, grey)], 3.2)
        write(P("trailer.mp4"), (W, H), film())


if __name__ == "__main__":
    main()
