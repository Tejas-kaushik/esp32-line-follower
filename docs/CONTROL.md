# Control system

## From five sensors to one error signal

The IR array gives five discrete readings. A PID controller needs a single,
*continuous* error. The bridge is a weighted average of the normalised channel
values against fixed positional weights:

```
weight  = [ -2000, -1000, 0, +1000, +2000 ]     (far-left … centre … far-right)
position = Σ(norm[i] · weight[i]) / Σ(norm[i])
```

- Line under the centre sensor only → `position ≈ 0`.
- Line under the far-left sensor only → `position ≈ -2000`.
- Line straddling the two right sensors → `position ≈ +1500`.

Because a straddled line produces a value *between* two weights, five discrete
sensors behave like one continuous position sensor. That continuity is what
makes smooth proportional control possible. If `Σ(norm)` falls below a floor, no
channel sees the line and the fusion reports "line lost".

Each channel is normalised against its own calibrated min/max, so per-sensor
variation and ambient light are cancelled out before fusion. A channel whose
calibrated span is implausibly small is treated as dead and ignored.

## The controller

```
error      = position                         (-2000 … +2000)
derivative = low-pass filtered Δerror
integral   = clamped Σerror                    (anti-windup)

correction = Kp·error + Kd·derivative + Ki·integral

left  = base + correction
right = base - correction
```

**Proportional** reacts to how far off the line the robot is *now*. Alone it
overshoots and oscillates: it's still turning hard as it crosses the centre.

**Derivative** reacts to how fast the error is *changing*. It is the brake on P
— as the robot swings back toward centre, the error is falling fast, so D
subtracts from the correction and damps the overshoot. The derivative is
low-pass filtered because raw ADC noise makes the raw difference jumpy, and a
jumpy D term makes the robot twitch on straights.

**Integral** accumulates past error to remove steady-state bias. On a line
follower it mostly winds up through long corners and does more harm than good,
so it is left at zero by default (the anti-windup clamp is there for when it
isn't).

`dt` is constant (the loop runs at a fixed 200 Hz), so it folds into the gains
rather than appearing explicitly.

## Dead-band compensation

Below a certain PWM duty the motors don't turn at all — static friction plus the
L298N's voltage drop swallow the command. That dead zone sits in the *middle* of
the controller's output range: the first ~25% of commanded effort produces zero
motion. To a PID controller that is a hard nonlinearity, and it makes tuning
fight the plant.

The fix is to remap the command range `[1..255]` onto `[deadband..255]`, so the
smallest non-zero command already produces motion. The controller then sees an
approximately linear plant, and the gains behave predictably. The dead-band
value is measured directly, by ramping the duty up and noting where each wheel
starts to turn.

## Adaptive speed (feedforward)

Rather than run at one globally-safe speed, base speed scales *down* with the
magnitude of the tracking error:

```
base = BASE_SPEED − |error|·CORNER_SLOWDOWN / 2000     (floored at MIN_BASE_SPEED)
```

On a straight the error is near zero and the robot runs at full base speed.
Entering a corner the error spikes and base speed drops, giving the robot time
to swing round instead of overshooting. This is a feedforward term — it acts on
the measured error directly rather than through the feedback loop — and it's the
mechanism that lets the robot be *fast on straights and safe in corners* at the
same time.

## Lost-line recovery

When no channel sees the line, the controller steers hard toward the side the
line was last seen on, at a reduced forward speed, for up to a timeout. That
forward component matters: the inner wheel is clamped to stop rather than
reverse, so recovery is a tight forward *arc*, not a pivot in place — a pivoting
robot has no forward motion with which to re-acquire the line and just spins.
Past the timeout, the controller signals a stop.

## Tuning methodology

Gains are tuned live from the dashboard while watching the position plot, in a
fixed order:

1. Start `Kd = 0`, a low base speed, and raise `Kp` until the robot tracks the
   line but visibly oscillates side to side. Back off ~20%.
2. Raise `Kd` until the oscillation damps out and the plot goes smooth. Too much
   `Kd` reintroduces twitchiness on straights.
3. Only now raise base speed. A higher speed exposes tuning that looked fine
   slow, so re-check steps 1–2 at the new speed.
4. Leave `Ki` at zero unless a persistent steady-state offset appears.

Reading the plot: a lazy drift off the line means `Kp` is too low; a sustained
snake means `Kp` is too high for the current `Kd`; a fast buzz means `Kd` is too
high or the derivative filter is too light.

<!-- Add your own before/after plots here once captured:
![Oscillating: Kp too high](images/step_oscillating.png)
![Tuned: critically damped](images/step_tuned.png)
-->

## Final gains

Record the values the robot actually runs well at:

| Gain | Value |
|---|---|
| Kp | _fill in_ |
| Kd | _fill in_ |
| Ki | 0 |
| Base speed | _fill in_ |
| Corner slowdown | _fill in_ |
| Measured dead-band | _fill in_ |
