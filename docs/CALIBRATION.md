# First-run setup

Four settings in `Config.h` are specific to your physical build. Each is
determined once, then left alone. The dashboard makes all four observable, so
you never guess.

## 1. Motor direction — `INVERT_LEFT`, `INVERT_RIGHT`

Put the robot on the track and hit **Run**.

- Drives forward along the line → both correct, leave as-is.
- Drives *backward* along the line → both motors reversed: set **both** flags to
  `true`.
- Spins or pivots in place → **one** motor reversed: flip **one** flag.

Always fix direction in software, never by re-wiring, so that "forward" means the
same thing everywhere in the code.

## 2. Sensor order — `REVERSE_SENSOR_ORDER`

In IDLE, watch the sensor bars and slide the line under the robot's **left**
side.

- The **S1** bar rises (leftmost) → order correct.
- The **S5** bar rises instead → the array is mirrored: set
  `REVERSE_SENSOR_ORDER = true`.

Index 0 must map to the robot's far-left sensor; everything downstream assumes
it.

## 3. Line polarity — `POLARITY_MODE`

Left on `POLARITY_AUTO`, this is detected during calibration and does not need
setting. The detector uses the fact that, during a sweep, each sensor spends most
of its time over the (wide) white background, so the mean reading sits near the
white level — whichever end of the calibrated range that is, the line is the
other end. It's a majority vote across all five channels so one flaky sensor
can't flip it.

Override only if the printed/observed polarity is wrong: put the line under the
centre sensor and check the bars — the centre bar should read high. If the
outer bars read high with the line centred, polarity is inverted; set
`POLARITY_LINE_HIGH` or `POLARITY_LINE_LOW` explicitly.

## 4. Motor dead-band — `MOTOR_DEADBAND`

The PWM duty at which the wheels first begin to move. Measure it by ramping the
duty from zero and noting where each wheel starts turning; use the higher of the
two. A 9 V pack typically lands around 60. See
[`CONTROL.md`](CONTROL.md#dead-band-compensation) for why it matters.

---

## Sensor calibration (run each session / track)

Calibration maps each channel's raw ADC range onto a normalised 0–1000 scale.
It's stored in NVS flash and survives power-off, so it only needs redoing when
the surface, lighting, or sensor height changes.

1. Hit **Calibrate** (or hold the BOOT button ~2 s). The LED blinks fast.
2. Sweep the whole robot left and right across the line for the full 12 seconds,
   slowly, so **every** sensor passes over both black and white.
3. It saves automatically and returns to IDLE.

**Check the result.** Each channel's calibrated span should be healthy (the code
flags a span below the minimum as a dead channel). A weak span almost always
means the array is mounted too high — lower it toward 5–10 mm and recalibrate.
Matte black tape on matte white paper, away from direct sunlight, gives the
strongest signal.

## Verify before driving

With the line under the centre sensor, the dashboard should show the centre bar
high and **position ≈ 0**. Slide the line left → position goes negative; slide
right → positive. If position moves the *opposite* way, revisit settings 2 and 3
above. Once position tracks correctly by hand, the robot is ready to run.
