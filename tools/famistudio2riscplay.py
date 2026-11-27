import re
import sys
import unicodedata
from pathlib import Path

NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
CHANNELS = {"Square1": 0, "Square2": 1, "Triangle": 2, "Noise": 3}
FRAMES_PER_UNIT_BPM = 900
MAX_UNITS = 255

LINE = re.compile(r'^\s*(\w+)(.*)$')
ATTR = re.compile(r'(\w+)="((?:[^"]|"")*)"')


def parse(path):
    project = {"songs": []}
    song = channel = pattern = None
    for raw in Path(path).read_text(encoding="utf-8-sig").splitlines():
        m = LINE.match(raw)
        if not m:
            continue
        kind = m.group(1)
        attrs = {k: v.replace('""', '"') for k, v in ATTR.findall(m.group(2))}
        if kind == "Project":
            project.update(attrs)
        elif kind == "Song":
            song = {"attrs": attrs, "custom": {}, "channels": {}}
            project["songs"].append(song)
            channel = pattern = None
        elif kind == "PatternCustomSettings" and song:
            song["custom"][int(attrs["Time"])] = attrs
        elif kind == "Channel" and song:
            channel = {"patterns": {}, "instances": {}}
            song["channels"][attrs["Type"]] = channel
            pattern = None
        elif kind == "Pattern" and channel is not None:
            pattern = []
            channel["patterns"][attrs["Name"]] = pattern
        elif kind == "Note" and pattern is not None:
            pattern.append(attrs)
        elif kind == "PatternInstance" and channel is not None:
            channel["instances"][int(attrs["Time"])] = attrs["Pattern"]
            pattern = None
    return project


def note_index(value):
    m = re.fullmatch(r'([A-G]#?)(-?\d)', value)
    if not m:
        return None
    return int(m.group(2)) * 12 + NOTE_NAMES.index(m.group(1))


def note_hz(index, channel):
    hz = 440.0 * 2 ** ((index - 57) / 12)
    if channel == CHANNELS["Triangle"]:
        hz /= 2
    return max(1, min(65535, round(hz)))


def noise_type(index):
    return 2 if index % 16 >= 8 else 1


def column_layout(song, tempo_mode):
    a = song["attrs"]
    count = int(a["Length"])
    starts, lengths = [], []
    frame = 0.0
    for col in range(count):
        c = song["custom"].get(col, {})
        notes = int(c.get("Length", a["PatternLength"]))
        if tempo_mode == "FamiTracker":
            speed = float(a.get("FamiTrackerSpeed", 6))
            tempo = float(a.get("FamiTrackerTempo", 150))
            scale = speed * 150.0 / tempo
            frames = notes * scale
        else:
            groove_text = c.get("Groove", a.get("Groove", c.get("NoteLength", a.get("NoteLength", "6"))))
            groove = [int(g) for g in groove_text.split(",") if g.strip()]
            frames = sum(groove[i % len(groove)] for i in range(notes))
            scale = 1.0
        starts.append((frame, scale))
        lengths.append(frames)
        frame += frames
    return starts, lengths, frame


def channel_events(channel, ch, starts, lengths):
    events = []
    for col, name in sorted(channel["instances"].items()):
        if col >= len(starts):
            continue
        base, scale = starts[col]
        for n in channel["patterns"].get(name, []):
            t = float(n["Time"]) * scale
            if t >= lengths[col]:
                continue
            value = n.get("Value")
            if value is None:
                continue
            start = round(base + t)
            if value in ("Stop", "Release"):
                events.append((start, None, None))
                continue
            index = note_index(value)
            if index is None:
                continue
            duration = round(float(n["Duration"]) * scale) if "Duration" in n else None
            level = noise_type(index) if ch == CHANNELS["Noise"] else note_hz(index, ch)
            events.append((start, level, duration))
    events.sort(key=lambda e: e[0])
    spans = []
    for i, (start, level, duration) in enumerate(events):
        if level is None:
            continue
        end = events[i + 1][0] if i + 1 < len(events) else None
        if duration is not None:
            end = start + duration if end is None else min(end, start + duration)
        spans.append((start, end, level))
    return spans


def song_steps(song, tempo_mode, warnings):
    starts, lengths, total = column_layout(song, tempo_mode)
    total = round(total)
    spans = {}
    for ctype, channel in song["channels"].items():
        if ctype not in CHANNELS:
            if any(channel["patterns"].values()):
                warnings.append(f'{song["attrs"]["Name"]}: canal {ctype} ignorado')
            continue
        ch = CHANNELS[ctype]
        spans[ch] = [(s, total if e is None else min(e, total), lv)
                     for s, e, lv in channel_events(channel, ch, starts, lengths) if s < total]
    cuts = {0, total}
    onsets = set()
    for items in spans.values():
        for s, e, _ in items:
            cuts.update((s, e))
            onsets.add(s)
    cuts = sorted(c for c in cuts if 0 <= c <= total)
    steps = []
    for a, b in zip(cuts, cuts[1:]):
        if b <= a:
            continue
        state = [0, 0, 0, 0]
        for ch, items in spans.items():
            for s, e, lv in items:
                if s <= a < e:
                    state[ch] = lv
        state = tuple(state)
        if steps and steps[-1][0] == state and a not in onsets:
            steps[-1][1] += b - a
        else:
            steps.append([state, b - a])
    out = []
    for state, units in steps:
        while units > 0:
            chunk = min(units, MAX_UNITS)
            out.append((state, chunk))
            units -= chunk
    return out, total


def identifier(name):
    ascii_name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode()
    ident = re.sub(r'[^0-9a-zA-Z]+', '_', ascii_name).strip('_').lower()
    return "music_" + (ident or "song")


def convert(src, dst):
    project = parse(src)
    tempo_mode = project.get("TempoMode", "FamiStudio")
    warnings = []
    lines = ["#ifndef PONG_MUSIC_H", "#define PONG_MUSIC_H", '#include "riscplay_audio.h"', "",
             "static const uint8_t music_order[] = {0};", ""]
    summary = []
    for song in project["songs"]:
        name = song["attrs"]["Name"]
        ident = identifier(name)
        steps, total = song_steps(song, tempo_mode, warnings)
        loop = 1 if int(song["attrs"].get("LoopPoint", "0")) >= 0 else 0
        if int(song["attrs"].get("LoopPoint", "0")) > 0:
            warnings.append(f"{name}: LoopPoint > 0, a música inteira vai repetir")
        body = ",\n".join(f"    {{{{{s[0]}, {s[1]}, {s[2]}}}, {s[3]}, {u}}}" for s, u in steps)
        lines += [f"static const rp_note_t {ident}_notes[] = {{", body, "};",
                  f"static const rp_pattern_t {ident}_pattern = {{{ident}_notes, {len(steps)}}};",
                  f"static const rp_song_t {ident} = {{&{ident}_pattern, 1, music_order, 1, "
                  f"{FRAMES_PER_UNIT_BPM}, {loop}}};", ""]
        summary.append(f"{ident}: {len(steps)} passos, {total / 60:.2f} s")
    lines += ["#endif", ""]
    Path(dst).write_text("\n".join(lines))
    for s in summary:
        print(s)
    for w in warnings:
        print("aviso:", w)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("uso: famistudio2riscplay.py musica.txt saida.h")
    convert(sys.argv[1], sys.argv[2])
