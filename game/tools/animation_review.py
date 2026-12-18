"""Build a self-contained native animation review from battle --screen wardrobe --review DIR.
Requires NumPy, Pillow and FFmpeg. Intermediate RGBA is only removed with --clean.
"""

import argparse
import csv
import json
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


def sheets(frames, path, name):
    # Sample the complete cycle, including the last recovery frame.
    sample = np.rint(np.linspace(0, len(frames) - 1, 60)).astype(int)
    for view in range(2):
        sheet = Image.new("RGB", (10 * 256, 6 * 154), "#0c111a")
        draw = ImageDraw.Draw(sheet)
        for k, idx in enumerate(sample):
            x, y = (k % 10) * 256, (k // 10) * 154
            thumb = (
                Image.fromarray(frames[idx, view])
                .convert("RGB")
                .resize((254, 142), Image.Resampling.LANCZOS)
            )
            sheet.paste(thumb, (x, y))
            draw.text((x + 5, y + 142), f"{idx + 1:03}   {idx / 60:.3f} s", fill="#dcc9a0")
        sheet.save(path / (name + ("-depth" if view else "") + ".jpg"), quality=92)
    d = frames[:, 1, :, :, 0].astype(np.int16)
    if np.count_nonzero(d) < 100 or np.count_nonzero(d[0]) > d[0].size * 0.88:
        raise ValueError("Empty or missing depth pass for " + name)
    # A temporal median removes sub-pixel grass flicker around planted boots.
    if len(d) >= 120:
        d = np.partition(np.lib.stride_tricks.sliding_window_view(d, 3, axis=0), 1, axis=-1)[..., 1]
    diff = np.abs(np.diff(d, axis=0)).astype(np.float32)
    density = diff.sum(axis=0)
    # Use a local scale to retain small shifts on breathing clips.
    high = np.percentile(density[density > 0], 99.6) if density.max() > 0 else 1
    value = np.clip(density / high, 0, 1) ** 0.64
    colours = np.array([[8, 15, 24], [29, 76, 111], [17, 171, 169], [255, 174, 62], [255, 246, 213]])
    heat = np.stack([np.interp(value, np.linspace(0, 1, 5), a) for a in colours.T], axis=2)
    Image.fromarray(heat.astype(np.uint8)).save(path / (name + "-heat.png"))
    return int(diff.mean(axis=(1, 2)).argmax()) + (3 if len(frames) >= 120 else 2)


def encode(frames, target):
    _, _, h, w, _ = frames.shape
    args = [
        "ffmpeg",
        "-loglevel",
        "error",
        "-y",
        "-f",
        "rawvideo",
        "-pixel_format",
        "rgba",
        "-video_size",
        f"{w}x{h * 2}",
        "-framerate",
        "60",
        "-i",
        "pipe:0",
        "-vf",
        "split=2[a][b];[a]crop=iw:ih/2:0:0[l];[b]crop=iw:ih/2:0:ih/2[r];[l][r]hstack",
        "-an",
        "-c:v",
        "libx264",
        "-threads",
        "6",
        "-crf",
        "16",
        "-preset",
        "veryfast",
        "-g",
        "15",
        "-pix_fmt",
        "yuv420p",
        "-movflags",
        "+faststart",
        str(target),
    ]
    with subprocess.Popen(args, stdin=subprocess.PIPE) as proc:
        for frame in frames:
            proc.stdin.write(frame.tobytes())
        proc.stdin.close()
        if proc.wait():
            raise RuntimeError("Failed video export")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("dir", type=Path)
    parser.add_argument("--clean", action="store_true")
    parser.add_argument("--only", nargs="+")
    parser.add_argument("--metrics", type=Path, help="CSV from test_catalogue.exe for the same build")
    opts = parser.parse_args()
    path = opts.dir.resolve()
    data = []
    for row in csv.DictReader((path / "clips.csv").read_text().splitlines()):
        name = row["clip"]
        if not name.replace("-", "").isalnum():
            raise ValueError(name)
        n, h, w = map(int, (row["frames"], row["height"], row["width"]))
        raw = path / (name + ".rgba")
        video = path / (name + ".mp4")
        if raw.exists() and (not opts.only or name in opts.only):
            frames = np.memmap(raw, dtype=np.uint8, mode="r", shape=(2, n, h, w, 4)).swapaxes(0, 1)
            peak = sheets(frames, path, name)
            encode(frames, video)
            del frames
            if opts.clean:
                raw.unlink()
            print(name, n, "frames, peak motion at", peak, flush=True)
        if video.exists():
            data.append([name, n])
    template = Path(__file__).with_name("animation_review.html").read_text(encoding="utf-8")
    metrics = {}
    if opts.metrics:
        lengths = dict(data)
        with opts.metrics.open(encoding="utf-8-sig") as f:
            for row in csv.DictReader(f):
                name = row["clip"]
                if lengths.get(name) == int(row["samples"]):
                    metrics[name] = [float(row[field]) for field in (
                        "peak_jump_mm", "joint", "frame", "peak_turn_deg", "axis_joint", "axis_frame"
                    )]
    page = template.replace("@CLIPS@", json.dumps(data)).replace("@METRICS@", json.dumps(metrics))
    (path / "index.html").write_text(page, encoding="utf-8")


if __name__ == "__main__":
    main()
