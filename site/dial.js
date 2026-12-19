// EasyDV site: the flasher's progress as a tuning dial with a waterfall under it
// SPDX-License-Identifier: GPL-3.0-or-later
// Only the needle and the scale say something: the spectrum and the waterfall are drawn from noise, not from the radio
const BINS = 193, STEP_MS = 120;
const TINTS = ["#0e3a49", "#135a6e", "#1b8296", "#3fb6b8", "#a8e0c8", "#ffb454"];
const noise = (a, b) => { const x = Math.sin(a * 127.1 + b * 311.7) * 43758.5453; return x - Math.floor(x); };

export function dial(box) {
  const canvas = document.createElement("canvas");
  canvas.setAttribute("aria-hidden", "true");
  box.append(canvas);
  const calm = matchMedia("(prefers-reduced-motion: reduce)");
  let done = 0, total = 100, time = 0, timer = null;

  function draw() {
    const w = box.clientWidth, h = w < 560 ? 210 : 290;
    if (!w) return;
    const dpr = Math.min(2, devicePixelRatio || 1), W = Math.round(w * dpr), H = h * dpr;
    if (canvas.width !== W || canvas.height !== H) { canvas.width = W; canvas.height = H; canvas.style.height = `${h}px`; }
    const g = canvas.getContext("2d"), left = 18, span = w - 2 * left, x = v => left + v / total * span;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, w, h);
    // the scale
    const big = [10, 20, 25, 50, 100].find(n => span * n / total >= 52) || 100, small = big === 25 ? 5 : big / 4;
    g.font = `${w < 560 ? 13 : 15}px Sora, system-ui, sans-serif`;
    g.textAlign = "center";
    for (let v = 0; v <= total; v += small) {
      const main = v % big === 0;
      g.fillStyle = main ? "#e9f3f6" : "#6f8d98";
      g.fillRect(x(v) - (main ? 1 : .5), main ? 30 : 42, main ? 2 : 1, main ? 26 : 14);
      if (main) g.fillText(v, x(v), 21);
    }
    g.fillStyle = "#6f8d98";
    g.fillRect(left, 56, span, 1);
    // what is behind the needle
    const top = w < 560 ? 112 : 136, at = x(done), row = 10;
    g.fillStyle = "#0a1b22";
    g.fillRect(left, top, span, h - top - 8);
    g.save();
    g.beginPath();
    g.rect(left, 0, at - left, h - 8);
    g.clip();
    for (let y = top, r = 0; y < h - 8; y += row, r++)
      for (let b = 0; b < BINS && left + b / BINS * span < at; b++) {
        const v = Math.abs(Math.sin(b * .37) * .6 + Math.sin(b * .11 + 1) * .35) + noise(b, time - r) * .35;
        g.fillStyle = TINTS[Math.min(5, Math.floor(v * 4.6))];
        g.fillRect(left + b / BINS * span, y, span / BINS + .6, row + .3);
      }
    g.strokeStyle = "#e9f3f6";
    g.lineWidth = 1.4;
    g.beginPath();
    for (let px = left; px <= at; px += 3) {
      const b = (px - left) / span * 720;
      const y = top - 16 - 14 * Math.abs(Math.sin(b * .21)) - noise(Math.round(px), time) * 16 - 32 * Math.exp(-(((px - at + 8) / 14) ** 2));
      px === left ? g.moveTo(px, y) : g.lineTo(px, y);
    }
    g.stroke();
    g.restore();
    g.fillStyle = "#ff8a0a";
    g.fillRect(at - 2, 28, 4, h - 36);
    g.beginPath();
    g.moveTo(at - 10, 24); g.lineTo(at + 10, 24); g.lineTo(at, 40);
    g.fill();
  }
  const stop = () => { clearInterval(timer); timer = null; };
  const tick = () => {
    if (!box.isConnected) return stop();
    if (document.hidden || calm.matches) return;
    time++;
    draw();
  };
  new ResizeObserver(draw).observe(box);
  document.fonts?.ready.then(draw);
  return {
    stop,
    // parts are counted on the scale; bytes and other large or tiny totals show as percent. One of one is the end
    set(d, n) {
      if (n >= 20 && n <= 400) { total = n; done = d; }
      else if (n === 1 && d === 1) done = total;
      else { total = 100; done = n ? 100 * d / n : 0; }
      done = Math.max(0, Math.min(total, done));
      draw();
      if (!timer) timer = setInterval(tick, STEP_MS);
    },
  };
}
