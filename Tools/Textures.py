"""Paint Skyward's original tileable textures. No photos, scans or outside images: everything is computed here.
<any python with numpy> Tools/Textures.py OUT_DIR [name ...]     Writes <Name>_C (color), _N (normal, DirectX Y) and _M (R ambient occlusion, G roughness, B height)."""
import struct, sys, time, zlib
from pathlib import Path
import numpy as np
S = 2048
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True); only = set(sys.argv[2:])
hexc = lambda h: np.array([h >> 16 & 255, h >> 8 & 255, h & 255]) / 255.
mix = lambda a, b, t: a + (b - a) * (t[..., None] if np.ndim(a) and np.ndim(t) == 2 else t)
step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def png(name, a):
    a = (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8); h, w, c = a.shape; raw = np.concatenate([np.zeros((h, 1), np.uint8), a.reshape(h, -1)], 1).tobytes()
    ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    (out / f"{name}.png").write_bytes(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, {3: 2, 4: 6}[c], 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 3)) + ch(b"IEND", b""))


def fbm(seed, beta=1.8, lo=1, hi=700, sx=1., sy=1., n=S):
    """Tileable noise with a power-law spectrum, 0..1. sx, sy stretch it."""
    g = np.random.default_rng(seed); fy, fx = np.meshgrid(np.fft.fftfreq(n) * n * sy, np.fft.rfftfreq(n) * n * sx, indexing="ij"); f = np.hypot(fx, fy); a = np.where((f >= lo) & (f <= hi), np.maximum(f, 1) ** -beta, 0)
    x = np.fft.irfft2(a * np.exp(2j * np.pi * g.random(f.shape)), s=(n, n)); r = np.argsort(np.argsort(x[::8, ::8].ravel())); lo_, hi_ = np.percentile(x, (1, 99)); return np.clip((x - lo_) / (hi_ - lo_), 0, 1)


def cells(seed, n, jitter=.9, warp=None, ny=None, S=S):
    """Tileable Worley noise: nearest distance, second distance, cell id (0..1), in cell units."""
    ny = ny or n; g = np.random.default_rng(seed); P = .5 + (g.random((ny, n, 2)) - .5) * jitter; I = g.random((ny, n)); y, x = np.mgrid[0:S, 0:S].astype(np.float32); x, y = x / S * n, y / S * ny
    if warp is not None: x, y = x + warp[0], y + warp[1]
    cx, cy = np.floor(x).astype(int), np.floor(y).astype(int); d1 = np.full((S, S), 9., np.float32); d2 = d1.copy(); idx = np.zeros((S, S), np.float32)
    for j in (-1, 0, 1):
        for i in (-1, 0, 1):
            u, v = (cx + i) % n, (cy + j) % ny; d = np.hypot(cx + i + P[v, u, 0] - x, cy + j + P[v, u, 1] - y); near = d < d1; d2 = np.where(near, d1, np.minimum(d2, d)); idx = np.where(near, I[v, u], idx); d1 = np.where(near, d, d1)
    return d1, d2, idx


def blur(a, r):
    n = a.shape[0]; f = np.fft.rfftfreq(n) * n; F = np.fft.fftfreq(n) * n; k = np.exp(-2 * (np.pi * r / n) ** 2 * (F[:, None] ** 2 + f[None] ** 2)); return np.fft.irfft2(np.fft.rfft2(a) * k, s=a.shape)


def normal(h, k):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k * h.shape[0] / 2048; dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k * h.shape[0] / 2048; n = np.stack([-dx, -dy, np.ones_like(h)], -1); return n / np.linalg.norm(n, axis=-1, keepdims=True) * .5 + .5


def save(name, c, h, k, rough, occ=None):
    occ = np.clip(1 - 2.2 * np.maximum(0, blur(h, 14) - h), .25, 1) if occ is None else occ
    png(name + "_C", c); png(name + "_N", normal(h, k)); png(name + "_M", np.stack([occ, np.broadcast_to(rough, h.shape), h], -1))


def stamp(layers, x, y, patch, mask):
    """Paint a patch into several tileable layers through a mask."""
    n = patch[0].shape[0]; r, c = (np.arange(n) + int(y)) % layers[0].shape[0], (np.arange(n) + int(x)) % layers[0].shape[1]; ix = np.ix_(r, c)
    for L, p in zip(layers, patch): m = mask if L.ndim == 2 else mask[..., None]; L[ix] = L[ix] * (1 - m) + p * m


# ------------------------------------------------------------------------------------------------ ground
def meadow():
    """Soft layered grass, painted blade by blade from dark to light."""
    g = np.random.default_rng(1); m = fbm(2, 1.6, 1, 60); c = mix(hexc(0x27502f), hexc(0x3d6b33), m); h = .15 * fbm(3); n = 56; yy, xx = np.mgrid[0:n, 0:n] - n / 2; N = 52000
    ramp = [hexc(x) for x in (0x2f6136, 0x3f7f3a, 0x5b9c3e, 0x7fb845, 0xa9cf55)]
    for i in range(N):
        t = i / N; a = g.normal(-1.57, .75); L = g.uniform(13, 25); w = g.uniform(1.5, 3.0); u = xx * np.cos(a) + yy * np.sin(a); v = -xx * np.sin(a) + yy * np.cos(a) + g.uniform(-.018, .018) * u * u; s = (u + L) / (2 * L); hw = w * np.sqrt(np.clip(1 - s, 0, 1)) * (s > 0)
        mask = np.clip(hw - np.abs(v) + .6, 0, 1) * (s < 1)
        if not mask.any(): continue
        x, y = g.random(2) * S; tone = np.clip(t * 3.1 + g.normal(0, .55) + 1.1 * (m[int(y) % S, int(x) % S] - .5), 0, 3.99); k = int(tone); col = ramp[k] + (ramp[k + 1] - ramp[k]) * (tone - k); shade = .72 + .42 * np.clip(s, 0, 1); stamp((c, h), x - n / 2, y - n / 2, (col * shade[..., None], .2 + .55 * t + .25 * np.clip(s, 0, 1) - .06 * np.abs(v) / w), mask * .92)
    save("Meadow", c, blur(h, .8), 5.5, .84 - .12 * h)


def soil():
    """Warm packed earth with pebbles, for worn edges and under trees."""
    a, b = fbm(11, 1.7), fbm(12, 1.1, 8); h = .55 * a + .2 * b; c = mix(hexc(0x5d4338), hexc(0x9a7352), np.clip(a * .8 + b * .3, 0, 1))
    for sd, n in ((13, 26), (14, 47), (15, 80)):
        d1, d2, i = cells(sd, n, 1.); r = .16 + .22 * i; p = np.clip(1 - d1 / r, 0, 1) * (i > .45); k = step(0, .35, p); h = h * (1 - k) + (h * .6 + .55 * np.sqrt(p)) * k; c = mix(c, mix(hexc(0x8b7a72), hexc(0xd2b596), i) * (.72 + .4 * np.sqrt(p))[..., None], k)
    save("Soil", c, h, 11, .92)


def cliff():
    """Layered, chiselled rock: broad planes, leaning strata, fine cracks."""
    w1, w2 = fbm(21, 2.0, 1, 40) - .5, fbm(22, 2.0, 1, 40) - .5; h = np.zeros((S, S), np.float32); tone = h.copy()
    for sd, n, amp in ((23, 5, .5), (24, 11, .3), (25, 23, .14)):
        d1, d2, i = cells(sd, n, 1., (w1 * 1.5, w2 * 1.5), ny=int(n * 1.6)); g = np.random.default_rng(sd); a = i * 6.283; y, x = np.mgrid[0:S, 0:S] / S; plane = np.clip(1.1 - d1 * (1 + .5 * np.cos(a)), 0, 1); crack = step(.0, .10, d2 - d1); h += amp * (plane * .6 + i * .5) * (.35 + .65 * crack); tone += amp * (i - .5) * 1.3 - amp * .55 * (1 - crack)
    band = np.sin((np.mgrid[0:S, 0:S][0] / S * 7 + w1 * 1.1) * 2 * np.pi); f = fbm(26, 1.25, 6); h += .07 * band + .10 * f; h = (h - h.min()) / (h.max() - h.min()); t = np.clip(.5 + tone * 1.1 + .28 * (h - .5) + .16 * band + .22 * (f - .5), 0, 1)
    ramp = np.array([hexc(x) for x in (0x3a3150, 0x5f5076, 0x877491, 0xb59aa4, 0xe3c6b7)]); q = t * 3.999; k = q.astype(int); c = ramp[k] + (ramp[k + 1] - ramp[k]) * (q - k)[..., None]
    edge = np.clip((h - blur(h, 5)) * 9, 0, 1); c = mix(c, np.broadcast_to(hexc(0xf6dcc4), c.shape), edge * .55); save("Cliff", c, h, 22, .88 - .1 * edge)


def stone():
    """Warm carved limestone with faint veins, pits and hand-tooled strokes."""
    a, b, f = fbm(31, 1.9, 1, 90), fbm(32, 1.2, 10), fbm(33, 1.0, 40, 900, sx=.35); v = np.abs(fbm(34, 1.9, 1, 60) - .5); vein = step(.022, 0, v); d1, _, i = cells(35, 60, 1.); pit = step(.17, .05, d1) * (i > .72)
    h = np.clip(.62 + .16 * (a - .5) + .20 * (b - .5) + .10 * (f - .5) - .35 * pit - .10 * vein, 0, 1); c = mix(hexc(0xc99f80), hexc(0xf4dfbf), np.clip(.55 * a + .45 * b, 0, 1)); c = mix(c, np.broadcast_to(hexc(0xa97b6e), c.shape), .45 * vein + .5 * pit); c *= (.93 + .14 * f)[..., None]; save("Stone", c, h, 10, .70 + .14 * b)


def paving():
    """Irregular flagstones with moss in the joints."""
    w = (fbm(41, 2., 1, 30) - .5) * .5; d1, d2, i = cells(42, 8, .85, (w, np.roll(w, 700, 0))); gap = d2 - d1; top = step(.03, .15, gap); a, b = fbm(43, 1.5, 2), fbm(44, 1.1, 12); h = top * (.62 + .18 * i + .12 * (a - .5)) + .10 * b
    c = mix(hexc(0xa88375), hexc(0xecd2ad), np.clip(.45 * i + .35 * a + .3 * b, 0, 1)); c *= (.86 + .2 * step(.05, .3, gap))[..., None]; moss = np.clip(1 - top + .55 * step(.6, .9, a) * (1 - step(.12, .32, gap)), 0, 1); c = mix(c, mix(hexc(0x355f35), hexc(0x86ad48), b), moss); save("Paving", c, blur(h, 1), 14, .78 + .16 * moss)


def bark():
    """Long twisting ridges."""
    w = (fbm(51, 2., 1, 20) - .5); x = np.mgrid[0:S, 0:S][1] / S; h = np.zeros((S, S))
    for k, amp, sd in ((9, .5, 52), (19, .3, 53), (41, .16, 54)): p = fbm(sd, 1.8, 1, 60, sx=1, sy=2.4) - .5; h += amp * (1 - np.abs(np.sin((x * k + w * 3.2 + p * 2.1) * np.pi))) ** 1.4
    f = fbm(55, 1.1, 10, 900, sx=1, sy=.3); h = np.clip(h * .95 + .12 * f, 0, 1); c = mix(hexc(0x35232f), hexc(0x9b6a55), np.clip(h * 1.15, 0, 1)); c = mix(c, np.broadcast_to(hexc(0xd0a27c), c.shape), step(.62, .95, h) * .55); c = mix(c, np.broadcast_to(hexc(0x5d8a45), c.shape), step(.62, .85, fbm(56, 1.9, 1, 40)) * .45); save("Bark", c, h, 16, .9)


# ------------------------------------------------------------------------------------------------ cut-outs
def leafshape(n, a, L, w, curl):
    yy, xx = np.mgrid[0:n, 0:n] - n / 2; u = xx * np.cos(a) + yy * np.sin(a); v = -xx * np.sin(a) + yy * np.cos(a) + curl * u * u / L; s = np.clip((u + L) / (2 * L), 0, 1); hw = w * np.sin(np.pi * s ** .75) ** .8; return np.clip(hw - np.abs(v) + .5, 0, 1) * (np.abs(u) < L), s, v / np.maximum(hw, .5)


def leaves():
    """Four leafy sprays on one sheet. Gray-green tone only: the tree supplies the color."""
    n = 1024; half = n; c = np.zeros((S, S, 3)); al = np.zeros((S, S)); nx = np.zeros((S, S)); ny = nx.copy(); g = np.random.default_rng(61)
    for q in range(4):
        ox, oy = (q % 2) * n, (q // 2) * n; M = 330
        for i in range(M):
            t = i / M; ang = g.random() * 6.283; r = 432 * np.sqrt(g.random()) * (1 - .28 * t); x, y = ox + n / 2 + r * np.cos(ang), oy + n / 2 + r * np.sin(ang); a = ang + g.normal(0, .55); L = g.uniform(44, 66); w = L * g.uniform(.34, .46); p = 180
            m, s, v = leafshape(p, a, L, w, g.uniform(-.25, .25)); rib = np.exp(-(v * 9) ** 2); veins = .5 + .5 * np.sin((s * 11 + np.abs(v) * 2.6) * 6.283); tone = (.40 + .46 * t + g.normal(0, .08)) * (.84 + .22 * s) + .10 * rib - .05 * veins * (1 - rib) - .10 * (v > 0); warm = g.normal(0, .05); col = np.stack([tone * (.93 + warm), tone, tone * (.80 - warm)], -1)
            tilt = .55 * v + g.normal(0, .18); px, py = -np.sin(a) * tilt + .30 * np.cos(ang) * r / 432, np.cos(a) * tilt + .30 * np.sin(ang) * r / 432; X, Y = int(x - p / 2), int(y - p / 2); x0, y0, x1, y1 = max(X, ox + 4), max(Y, oy + 4), min(X + p, ox + n - 4), min(Y + p, oy + n - 4); ds = np.s_[y0:y1, x0:x1]; ss = np.s_[y0 - Y:y1 - Y, x0 - X:x1 - X]; k = m[ss]
            for L_, v_ in ((c, col), (nx, px), (ny, py)): kk = k[..., None] if L_.ndim == 3 else k; L_[ds] = L_[ds] * (1 - kk) + v_[ss] * kk
            al[ds] = np.maximum(al[ds], k)
    bleed(c, al); nz = np.sqrt(np.clip(1 - nx ** 2 - ny ** 2, .05, 1)); png("Leaves_C", np.concatenate([c, al[..., None]], -1)); png("Leaves_N", np.stack([nx * .5 + .5, ny * .5 + .5, nz * .5 + .5], -1))


def bleed(c, al):
    """Push edge color outward so distant copies do not get dark fringes."""
    k = (al > .5).astype(float); a = blur(k, 24) + 1e-4
    for i in range(3): f = np.clip(blur(c[..., i] * k, 24) / a, 0, 1); c[..., i] = np.where(al > .5, c[..., i], f)


def feather():
    """One flight feather, tip up. Tone only, tinted in the material."""
    n = 1024; y, x = np.mgrid[0:n, 0:n] / n; s = 1 - y; mid = .5 + .035 * np.sin(s * 2.6); hw = .27 * np.clip(s / .22, 0, 1) ** .7 * np.clip((1 - s) / .62, 0, 1) ** .55; v = (x - mid) / np.maximum(hw * np.where(x < mid, .72, 1.05), 1e-3); barb = np.sin((s * 210 - np.abs(v) * 26 + .7 * np.sin(s * 30)) * 6.283 * .5); f = fbm(71, 1.2, 4, 500, n=n); split = np.clip((np.abs(v) - .62) * 4, 0, 1) * step(.60, .75, fbm(72, 1.0, 5, 40, sx=.2, sy=2., n=n)); al = np.clip((1 - np.abs(v)) * 40, 0, 1) * (split < .55); shaft = np.exp(-((x - mid) / (.010 * (1.2 - s))) ** 2) * (s < .97); al = np.maximum(al, shaft > .4)
    tone = np.clip(.70 + .12 * barb + .16 * (f - .5) - .16 * np.abs(v) ** 2 + .24 * shaft, 0, 1); c = np.stack([tone, tone * .98, tone * .93], -1); al = al.astype(float); bleed(c, al); h = .5 + .10 * barb + .5 * shaft - .25 * v * v; png("Feather_C", np.concatenate([c, al[..., None]], -1)); png("Feather_N", normal(h, 8))


def fabric():
    """Woven cloth with a stitched sun-and-wave pattern. Alpha of the color map marks the gold thread."""
    y, x = np.mgrid[0:S, 0:S] / S; f = fbm(81, 1.7, 1, 90); T = 170; warp, weft = np.sin(x * T * 2 * np.pi), np.sin(y * T * 2 * np.pi); over = ((np.floor(x * T) + np.floor(y * T)) % 2); h = .45 + .16 * np.where(over, np.abs(warp), np.abs(weft)); n = 4; u, v = (x * n + .5 * (np.floor(y * n) % 2)) % 1 - .5, (y * n) % 1 - .5; r, a = np.hypot(u, v), np.arctan2(v, u); sun = np.maximum(step(.012, .004, np.abs(r - .13)), step(.012, .004, np.abs(r - .085))); ray = step(.010, .003, np.abs(np.sin(a * 6)) * r) * (r > .16) * (r < .16 + .06 * (1 + np.cos(a * 12)) / 2 + .04); dot = step(.026, .018, r); gold = np.clip(np.maximum(np.maximum(sun, ray), dot), 0, 1)
    wv = np.abs(((y * n * 1.0 + .5 + .035 * np.sin(x * n * 4 * np.pi)) % 1) - .5); gold = np.maximum(gold, step(.010, .004, wv)); h = h + gold * (.28 + .08 * np.sin((x + y) * 420 * np.pi)); tone = np.clip(.66 + .22 * (f - .5) + .16 * (h - .5), 0, 1); c = np.stack([tone] * 3, -1); png("Fabric_C", np.concatenate([c, gold[..., None]], -1)); png("Fabric_N", normal(h, 7))


def water():
    """Two scales of crossing ripples, plus foam."""
    a, b = fbm(91, 2.2, 3, 60), fbm(92, 1.9, 10, 200, sx=.7); h = .7 * a + .3 * b; png("Water_N", normal(h, 26)); w = (fbm(93, 2., 1, 30) - .5) * 1.4; d1, d2, _ = cells(94, 14, 1., (w, np.roll(w, 500, 1))); e1, e2, _ = cells(95, 33, 1., (w, w)); foam = np.clip(step(.16, .02, d2 - d1) * .8 + step(.2, .02, e2 - e1) * .5, 0, 1) * (.5 + .7 * fbm(96, 1.6, 2, 60)); streak = fbm(97, 1.2, 2, 500, sx=1., sy=.09); png("Water_M", np.stack([np.clip(foam, 0, 1), streak, h], -1))


def noise():
    """Four soft noises for large-scale color variation and cloud shape."""
    png("Noise_M", np.stack([fbm(101, 2.0, 1, 200), fbm(102, 1.6, 2, 500), fbm(103, 1.3, 6, 800)], -1)[::2, ::2])


for f in (meadow, soil, cliff, stone, paving, bark, leaves, feather, fabric, water, noise):
    if only and f.__name__ not in only: continue
    t = time.time(); f(); print("TEX", f.__name__, round(time.time() - t, 1), "s", flush=True)
