"""the woods. (one tree.)"""
from press import *
def scraggly(h, seed=5, lean=.08):                    # a parking-lot tree that has been hit by at least one car
    r = np.random.default_rng(seed); w = int(h * .9); im = Image.new("L", (w, h)); d = ImageDraw.Draw(im)
    def limb(x, y, a, l, t, k):
        n = 5
        for _ in range(n):
            a += r.normal(0, .13); x2, y2 = x + np.sin(a) * l / n, y - np.cos(a) * l / n; d.line((x, y, x2, y2), fill=255, width=max(2, int(t))); d.ellipse((x2 - t / 2, y2 - t / 2, x2 + t / 2, y2 + t / 2), fill=255); x, y, t = x2, y2, t * .93
        if k: [limb(x, y, a + s * r.uniform(.35, .85), l * r.uniform(.55, .8), t * .66, k - 1) for s in ((-1, 1) if r.random() < .85 else (r.choice([-1, 1]),))]
    limb(w * .48, h, lean, h * .36, h * .045, 4); limb(w * .485, h * .70, -1.05, h * .20, h * .022, 2); return np.asarray(im) / 255.0
