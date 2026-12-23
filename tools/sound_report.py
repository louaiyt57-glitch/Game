#!/usr/bin/env python3
"""sound_report: numbers and pictures for the WAVs sound_render writes (we cannot listen, so we measure).

usage: python3 tools/sound_report.py RENDER_DIR [--png OUT_DIR] [--csv FILE]

Per file: length, peak dBFS, RMS dBFS (gated: only 20 ms frames above -60 dBFS count), loudest 400 ms RMS, crest factor,
clipped samples (hard: at full scale; soft: in the top of the mixer's tanh, |x| >= 95 % of its 28000 ceiling), clicks (sample jumps that stand
far out of the local signal), DC offset, spectral centroid, band energy (sub <80 Hz, low 80-300, mid 300-4k, high 4k-12k, and air >12 kHz,
which should be empty), and a verdict against PLAN 4.6:
  * no clipping, no clicks, no DC, no energy above 12 kHz that is not intended (air < -30 dB of the total);
  * effects -14 to -8 dBFS RMS in the mix, music 6 to 10 dB under the effects (checked on the mixes' fx / music stems);
  * one-shots on their own: loudest 400 ms between -26 and -6 dBFS (menu sounds -34 to -22), peak <= -1 dBFS.
Spectrograms (PNG): one per mix, loop, song and the sound board, plus one contact sheet of every one-shot.
Needs numpy and PIL (both present); no matplotlib.
"""
import os, sys, wave, math, glob
import numpy as np

FS = 44100
CEIL = 28000.0          # the mixer's soft-clip ceiling (tanh(x) * 28000)
BANDS = [("sub", 0, 80), ("low", 80, 300), ("mid", 300, 4000), ("high", 4000, 12000), ("air", 12000, 22050)]


def load(path):
    with wave.open(path, "rb") as w:
        n, ch, sw, fr = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        raw = w.readframes(n)
    assert sw == 2 and fr == FS, path
    x = np.frombuffer(raw, dtype="<i2").astype(np.float64)
    if ch > 1:
        x = x.reshape(-1, ch).mean(axis=1)
    return x


def db(v, floor=-120.0):
    return 20 * math.log10(v) if v > 1e-12 else floor


def frames_rms(x, n):
    m = len(x) // n
    if m == 0:
        return np.array([np.sqrt(np.mean(x ** 2))]) if len(x) else np.zeros(1)
    return np.sqrt(np.mean(x[: m * n].reshape(m, n) ** 2, axis=1))


def clicks(x):
    """count sample-to-sample jumps far out of the local signal: second difference vs its own running RMS"""
    if len(x) < 4096:
        return 0, 0.0
    e = x[2:] - 2 * x[1:-1] + x[:-2]
    k = np.ones(1024) / 1024
    loc = np.sqrt(np.convolve(e ** 2, k, mode="same")) + 1e-9
    bad = (np.abs(e) > 0.04 * 32768) & (np.abs(e) > 9 * loc)
    idx = np.nonzero(bad)[0]
    if len(idx) == 0:
        return 0, 0.0
    ev = 1 + int(np.sum(np.diff(idx) > 200))
    return ev, float(np.max(np.abs(e[idx]))) / 32768


def spectrum_stats(x):
    n = 4096
    if len(x) < n:
        x = np.pad(x, (0, n - len(x)))
    hop = n // 2
    win = np.hanning(n)
    m = 1 + (len(x) - n) // hop
    P = np.zeros(n // 2 + 1)
    for i in range(m):
        seg = x[i * hop: i * hop + n]
        if np.max(np.abs(seg)) < 30:
            continue
        P += np.abs(np.fft.rfft(seg * win)) ** 2
    f = np.fft.rfftfreq(n, 1 / FS)
    tot = P.sum() + 1e-20
    cent = float((f * P).sum() / tot)
    shares = {b: float(P[(f >= lo) & (f < hi)].sum() / tot) for b, lo, hi in BANDS}
    return cent, shares


def analyse(path):
    x = load(path)
    a = np.abs(x)
    peak = a.max() if len(a) else 0.0
    f20 = frames_rms(x, 882)
    act = f20[f20 > 32768 * 10 ** (-60 / 20)]
    rms = float(np.sqrt(np.mean(act ** 2))) if len(act) else 0.0
    st = frames_rms(x, 17640)          # 400 ms
    st_max = float(st.max()) if len(st) else 0.0
    cl, clmag = clicks(x)
    cent, shares = spectrum_stats(x)
    return dict(
        name=os.path.relpath(path), dur=len(x) / FS, peak=db(peak / 32768), rms=db(rms / 32768), st_max=db(st_max / 32768),
        crest=db(peak / 32768) - db(rms / 32768), hard=int(np.sum(a >= 32767)), soft=int(np.sum(a >= 0.95 * CEIL)),
        clicks=cl, clickmag=clmag, dc=float(np.mean(x)) / 32768 * 100, cent=cent, shares=shares, x=x)


def short_term(x, gate=-45.0):
    st = frames_rms(x, 17640)
    v = np.array([db(s / 32768) for s in st])
    return v[v > gate]


def verdict(r):
    w = []
    if r["hard"]:
        w.append("CLIP")
    if r["soft"] > 20:
        w.append("soft-clip %d" % r["soft"])
    if r["clicks"]:
        w.append("CLICKS %d" % r["clicks"])
    if abs(r["dc"]) > 0.5:
        w.append("DC %.2f%%" % r["dc"])
    if r["shares"]["air"] > 1e-3:
        w.append("air %.0f dB" % (10 * math.log10(r["shares"]["air"])))
    base = os.path.basename(r["name"])
    if base.startswith(("ab_", "boss_", "chapter_", "ui_")):
        lo, hi = (-34, -22) if base.startswith("ui_") else (-26, -6)   # menu sounds sit quieter, over the menu music
        if r["peak"] > -1:
            w.append("peak>-1")
        if r["st_max"] > hi:
            w.append("too loud")
        if r["st_max"] < lo:
            w.append("too quiet")
    return ", ".join(w) if w else "ok"


# ---------------------------------------------------------------- pictures
def colormap(v):
    """v 0..1 -> calm navy -> teal -> warm yellow"""
    stops = np.array([[10, 14, 30], [30, 60, 120], [40, 150, 160], [240, 200, 90], [255, 250, 220]], dtype=np.float64)
    p = np.clip(v, 0, 1) * (len(stops) - 1)
    i = np.minimum(p.astype(int), len(stops) - 2)
    t = (p - i)[..., None]
    return (stops[i] * (1 - t) + stops[i + 1] * t).astype(np.uint8)


def spectrogram_img(x, w=900, h=220, fmax=16000):
    from PIL import Image
    n = 2048
    if len(x) < n:
        x = np.pad(x, (0, n - len(x)))
    hop = max(64, (len(x) - n) // w)
    m = max(1, 1 + (len(x) - n) // hop)
    win = np.hanning(n)
    S = np.empty((n // 2 + 1, m))
    for i in range(m):
        S[:, i] = np.abs(np.fft.rfft(x[i * hop: i * hop + n] * win))
    f = np.fft.rfftfreq(n, 1 / FS)
    # log-frequency rows from 30 Hz to fmax
    rows = np.geomspace(30, fmax, h)[::-1]
    idx = np.searchsorted(f, rows).clip(0, len(f) - 1)
    L = 20 * np.log10(S[idx] / (n * 16384) + 1e-9)
    v = (L + 90) / 80
    img = Image.fromarray(colormap(v)).resize((w, h))
    return img


def label(img, text):
    from PIL import ImageDraw
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, 8 + 6 * len(text), 13], fill=(10, 14, 30))
    d.text((4, 1), text, fill=(230, 230, 230))
    return img


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 1
    root = args[0]
    png = args[args.index("--png") + 1] if "--png" in args else None
    csv = args[args.index("--csv") + 1] if "--csv" in args else None
    files = sorted(glob.glob(os.path.join(root, "**", "*.wav"), recursive=True))
    res = [analyse(p) for p in files]
    hdr = "%-44s %6s %7s %7s %7s %6s %4s %5s %4s %6s %6s  %4s %4s %4s %4s %6s  %s" % (
        "file", "len s", "peak", "rms", "max400", "crest", "clip", "soft", "clk", "dc%", "cent", "sub", "low", "mid", "hi", "air dB", "verdict")
    print(hdr)
    print("-" * len(hdr))
    bad = 0
    for r in res:
        s = r["shares"]
        v = verdict(r)
        bad += v != "ok"
        print("%-44s %6.2f %7.1f %7.1f %7.1f %6.1f %4d %5d %4d %6.2f %6.0f  %4.0f %4.0f %4.0f %4.0f %6.0f  %s" % (
            r["name"][-44:], r["dur"], r["peak"], r["rms"], r["st_max"], r["crest"], r["hard"], r["soft"], r["clicks"], r["dc"], r["cent"],
            100 * s["sub"], 100 * s["low"], 100 * s["mid"], 100 * s["high"], 10 * math.log10(s["air"] + 1e-12), v))
    print("\n%d files, %d with a remark" % (len(res), bad))

    # loudness of the categories in the gameplay mixes (stems), vs the plan's targets
    print("\nmix loudness (400 ms windows above -45 dBFS; median / 90th percentile)    targets: fx -14..-8 dBFS, music 6..10 dB under fx")
    by = {os.path.basename(r["name"]): r for r in res}
    for w in ("stage", "boss", "menu"):
        fx, mu, full = by.get("mix_%s_fx.wav" % w), by.get("mix_%s_music.wav" % w), by.get("mix_%s_full.wav" % w)
        if not fx or not mu:
            continue
        a, b = short_term(fx["x"]), short_term(mu["x"])
        fm, f9 = (np.median(a), np.percentile(a, 90)) if len(a) else (-99, -99)
        mm, m9 = (np.median(b), np.percentile(b, 90)) if len(b) else (-99, -99)
        gapdb = fm - mm
        ok_fx = -14 <= fm <= -8 or w == "menu"
        ok_gap = 6 <= gapdb <= 10 or w == "menu"
        lim = full["soft"] if full else -1
        print("  %-6s fx %6.1f / %6.1f   music %6.1f / %6.1f   gap %5.1f dB   full-mix soft-clip samples %d   %s%s" % (
            w, fm, f9, mm, m9, gapdb, lim, "fx ok" if ok_fx else "FX OFF TARGET", "" if ok_gap else ", MUSIC GAP OFF TARGET"))
    if csv:
        with open(csv, "w") as f:
            f.write("file,len,peak,rms,max400,crest,clip,soft,clicks,dc,centroid,sub,low,mid,high,air\n")
            for r in res:
                s = r["shares"]
                f.write("%s,%.3f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%.3f,%.0f,%.4f,%.4f,%.4f,%.4f,%.6f\n" % (
                    r["name"], r["dur"], r["peak"], r["rms"], r["st_max"], r["crest"], r["hard"], r["soft"], r["clicks"], r["dc"], r["cent"],
                    s["sub"], s["low"], s["mid"], s["high"], s["air"]))
    if png:
        from PIL import Image
        os.makedirs(png, exist_ok=True)
        for r in res:
            b = os.path.basename(r["name"])
            if b.startswith(("mix_", "loop_", "song_", "soundboard")):
                label(spectrogram_img(r["x"], w=1200 if b.startswith("soundboard") else 900), b).save(os.path.join(png, b[:-4] + ".png"))
        shots = [r for r in res if os.path.basename(r["name"]).startswith(("ab_", "boss_", "chapter_", "ui_"))]
        if shots:
            cw, ch, cols = 300, 110, 4
            sheet = Image.new("RGB", (cw * cols, ch * ((len(shots) + cols - 1) // cols)), (10, 14, 30))
            for i, r in enumerate(shots):
                sheet.paste(label(spectrogram_img(r["x"], w=cw - 4, h=ch - 4), os.path.basename(r["name"])[:-4]), ((i % cols) * cw + 2, (i // cols) * ch + 2))
            sheet.save(os.path.join(png, "oneshots_sheet.png"))
        print("\npictures in", png)
    return 0


if __name__ == "__main__":
    sys.exit(main())
