# Pushing this to GitHub

Do this once. Replace `YOUR_USERNAME` with your GitHub username.

## 1. Add your screenshots first

Copy your two dashboard screenshots into `docs/images/` as `dashboard.png` and
`loop_rate.png` (see `docs/images/README.md`). The README references them by
name.

## 2. Fill in your final gains

Open `docs/CONTROL.md`, scroll to **Final gains**, and enter the KP / KD / base
speed / corner-slowdown / dead-band values you tuned to. Two minutes, and it
turns "I tuned a PID" into "here are the numbers".

## 3. Create the repo on GitHub

On github.com → **New repository** → name it e.g. `esp32-line-follower` →
**Public** → do **not** initialise with a README (you already have one) →
Create.

## 4. Push from the project folder

```bash
cd path/to/linebot

git init
git add .
git commit -m "ESP32 dual-core line-following robot with live Wi-Fi tuning dashboard"
git branch -M main
git remote add origin https://github.com/YOUR_USERNAME/esp32-line-follower.git
git push -u origin main
```

## 5. Polish the repo page

- **About** (top-right on the repo page): a one-line description and topics —
  `esp32`, `freertos`, `pid-control`, `embedded-systems`, `cpp`, `robotics`,
  `arduino`, `websocket`.
- Confirm the two images render on the front page. If not, check the filenames
  match exactly (case-sensitive on GitHub).
- If you record a demo video, add a link near the top of the README.

## Commit hygiene going forward

Use clear, conventional messages — recruiters do read commit history:

```
feat:     a new capability            e.g. feat: add junction detection
fix:      a bug fix                    e.g. fix: clamp inner wheel to prevent pivot
docs:     documentation only          e.g. docs: add tuning methodology
refactor: restructuring, no behaviour change
```

A tidy history of `feat:` / `fix:` / `docs:` reads far better than a wall of
"update" and "final v2 real".
