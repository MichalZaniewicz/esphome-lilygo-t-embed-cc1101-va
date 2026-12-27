"""The trailer: recordings of the screen, a narrator, subtitles and music.

    python dev/film.py <recordings> <work dir> <out.mp4>

Needs what dev/render.py needs, and edge-tts 7.3 or newer. The narration decides
how long a scene lasts; a scene that runs out of recording rests on its last frame.
"""
import asyncio, os, subprocess, sys
from PIL import Image, ImageDraw
from render import FPS, H, W, Body, Clip, canvas, ease, font, skins_grid, words, NAMES

ANDREW, ASKER, DEVICE = "en-US-AndrewNeural", "en-US-BrianNeural", "en-US-AvaNeural"
GREY = (160, 170, 178)
REPO = "github.com/MichalZaniewicz/esphome-lilygo-t-embed-cc1101-va"

# picture, from second, to second, speed, headline, lines
# A line: voice, text with | between subtitles, earliest start within the scene.
SCENES = [
    ("control", 0, 0.9, 1, "Voice assistant and Home Assistant remote",
     [(ANDREW, "This is the LilyGO T-Embed CC1101.|With this firmware, it becomes a voice assistant|and a remote for your whole home.", 0.5)]),
    ("control", 0.9, 2.95, 1, "Your home on a knob",
     [(ANDREW, "Turn the knob, and there is your home.|You don't type in a list:|Home Assistant tells the device what you have.", 0.3)]),
    ("control", 2.95, 4.85, 1, "Turn to dim",
     [(ANDREW, "Open a lamp, and turn to dim it.|The light ring follows along.", 0.2)]),
    ("control", 4.85, 8.4, 1, "Press twice for colour",
     [(ANDREW, "Press twice, and the same knob picks the colour.", 0.2)]),
    ("control", 8.4, 12.95, 1, "Heating, half a degree at a time",
     [(ANDREW, "Heating moves in half degrees,|with the current temperature right below.", 0.6)]),
    ("control", 12.95, 19.6, 1, "Music, blinds, fans, scenes",
     [(ANDREW, "Music, blinds, fans, scenes and the vacuum|all work the same way.", 0.6)]),
    ("conversation", 0, 9.2, 0.9, "Or just ask",
     [(ASKER, "Will it rain tomorrow?", 1.0),
      (DEVICE, "No rain tomorrow.|Sunny, 21 degrees in the afternoon.", 5.25)]),
    ("tour5", 8.9, 15, 1, "Any Assist pipeline",
     [(ANDREW, "It uses the Assist pipeline you already have.|On USB power it listens for a wake word.|On battery, hold the knob and talk.", 0.2)]),
    ("skins", 2.6, 13.6, 1, "Six skins",
     [(ANDREW, "There are six skins:|Dial, Vinyl, Flood, Lens, Board, and Cosmos.|Switch them on the device whenever you like.", 0.4)]),
    ("sky", 0, 9.6, 1, "Flood follows your sky",
     [(ANDREW, "In Flood, the home screen is a small landscape|that follows your sun and your weather.", 0.4)]),
    ("languages", 0, 23.4, 2.2, "Six screen languages",
     [(ANDREW, "The screen speaks six languages:|English, Polish, German, Dutch, French, and Spanish.", 0.4)]),
    ("outro", 0, 0, 1, "",
     [(ANDREW, "It's open source, and built on ESPHome.|Find it on GitHub, and install it from your browser.", 0.4)]),
]


def seconds(path):
    return float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", path],
                                capture_output=True, text=True, check=True).stdout)


async def speak(voice, text, path):
    import edge_tts
    if os.path.exists(path):
        return
    for attempt in range(6):  # the service drops connections now and then
        try:
            await edge_tts.Communicate(text, voice, rate="+12%" if voice == DEVICE else "+4%").save(path)
            return
        except Exception as e:
            print("retry", path, type(e).__name__)
            await asyncio.sleep(3 + 3 * attempt)
    raise SystemExit("edge-tts kept failing")


async def voices(work):
    jobs = []
    for i, scene in enumerate(SCENES):
        for j, (voice, text, _) in enumerate(scene[5]):
            jobs.append(speak(voice, text.replace("|", " "), os.path.join(work, f"{i:02}_{j}.mp3")))
    await asyncio.gather(*jobs)


def plan(work):
    """[(start, length)] of scenes, [(start, file)] of voices, [(from, to, text)] of subtitles"""
    at, scenes, clips, subs = 0.0, [], [], []
    for i, (_, a, b, speed, _, lines) in enumerate(SCENES):
        t = 0.0
        for j, (_, text, earliest) in enumerate(lines):
            path = os.path.join(work, f"{i:02}_{j}.mp3")
            t = max(t, earliest)
            d = seconds(path)
            clips.append((at + t, path))
            parts = text.split("|")
            total, s = sum(len(p) for p in parts), at + t
            for p in parts:
                e = s + (d - 0.25) * len(p) / total
                subs.append((s, e, p))
                s = e
            t += d
        length = max((b - a) / speed, t + 0.45) + (1.6 if i == len(SCENES) - 1 else 0)
        scenes.append((at, length))
        at += length
    return scenes, clips, subs, at


def sound(work, clips, total):
    here = os.path.dirname(os.path.abspath(__file__))
    music, out = os.path.join(work, "music.wav"), os.path.join(work, "sound.m4a")
    subprocess.run([sys.executable, os.path.join(here, "music.py"), music, str(total + 1)], check=True)
    inputs, parts = ["-i", music], []
    for i, (at, path) in enumerate(clips, 1):
        inputs += ["-i", path]
        parts.append(f"[{i}]aresample=44100,aformat=channel_layouts=stereo,adelay={int(at * 1000)}:all=1[v{i}]")
    parts += ["".join(f"[v{i + 1}]" for i in range(len(clips))) + f"amix=inputs={len(clips)}:normalize=0,apad=whole_dur={total + 1}[voice]",
              "[0]volume=0.13[m]", "[voice]asplit[key][say]",
              "[m][key]sidechaincompress=threshold=0.03:ratio=4:attack=80:release=700[low]",
              f"[low][say]amix=inputs=2:normalize=0,atrim=0:{total},loudnorm=I=-16:TP=-1.5:LRA=11[out]"]
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", *inputs, "-filter_complex", ";".join(parts), "-map", "[out]",
                    "-ar", "48000", "-c:a", "aac", "-b:a", "128k", out], check=True)
    return out


def subtitle(im, text):
    f = font(25, 600)
    w = f.getlength(text)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((W / 2 - w / 2 - 18, 664, W / 2 + w / 2 + 18, 706), 10, (40, 45, 51))
    d.text((W / 2, 684), text, font=f, fill=(255, 255, 255), anchor="mm")


def pictures(source, scenes, subs):
    body, bg = Body(2.2), canvas(W, H)
    x = (W - body.size[0]) // 2
    grid = None
    for (name, a, b, speed, head, _), (at, length) in zip(SCENES, scenes):
        if name == "skins":
            grid = skins_grid([Clip(source, f"tour{s}") for s in range(len(NAMES))], 1200, round(a * FPS), cols=3)
        elif name != "outro":
            clip = Clip(source, name)
        first, last = round(at * FPS), round((at + length) * FPS)
        still = None
        for f in range(first, last):
            t = f / FPS - at
            im = bg.copy()
            i = min(round((a + t * speed) * FPS), max(round(b * FPS) - 1, 0))
            if name == "skins":
                still = next(grid, still)
                im.paste(still, ((W - still.width) // 2, 90))
                words(im, (W / 2, 44), head, 38, 800, a=ease(t / 0.35))
            elif name == "outro":
                k = ease(t / 0.5)
                words(im, (W / 2, 292), "Open source. Built on ESPHome.", 54, 800, a=k)
                words(im, (W / 2, 364), REPO, 27, 500, GREY, k)
                words(im, (W / 2, 424), "Like it? Star it on GitHub, or buy me a coffee.", 24, 500, (122, 240, 196), k)
            else:
                im.alpha_composite(body.draw(clip, i), (x, 150))
                words(im, (W / 2, 84), head, 44, 800, a=min(ease(t / 0.35), ease((length - t) / 0.25)))
            now = f / FPS
            for s, e, text in subs:
                if s <= now < e:
                    subtitle(im, text)
            yield im


def main():
    source, work, out = sys.argv[1:4]
    os.makedirs(work, exist_ok=True)
    asyncio.run(voices(work))
    scenes, clips, subs, total = plan(work)
    for scene, (at, length) in zip(SCENES, scenes):
        print(f"{at:6.1f} s  {length:5.1f} s  {scene[0]}: {scene[4]}")
    audio = sound(work, clips, total)
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}",
                          "-r", str(FPS), "-i", "-", "-i", audio, "-map", "0:v", "-map", "1:a", "-c:v", "libx264", "-crf", "21",
                          "-preset", "slow", "-pix_fmt", "yuv420p", "-c:a", "copy", "-movflags", "+faststart", out], stdin=subprocess.PIPE)
    for im in pictures(source, scenes, subs):
        p.stdin.write(im.convert("RGB").tobytes())
    p.stdin.close()
    if p.wait():
        raise SystemExit("ffmpeg failed")
    print(f"{out}: {total:.1f} s, {os.path.getsize(out) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
