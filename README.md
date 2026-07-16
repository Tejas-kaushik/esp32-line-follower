# ESP32 Autonomous Line-Following Robot

A line-following robot built from individual components — not a kit — running
custom dual-core firmware on an ESP32, with a real-time PID controller and a
browser dashboard for **live telemetry and on-the-fly gain tuning over Wi-Fi**.

The emphasis of this project is engineering process: a fixed-rate control loop
isolated on its own CPU core, a motor plant that is measured and linearised
before tuning, sensor calibration persisted to flash, and enough instrumentation
to debug the system by reading data instead of guessing.
![The robot](docs/images/robot.png)
*Built from discrete components on a 2WD chassis: ESP32, L298N driver, and a
5-channel IR array mounted ahead of the wheels for look-ahead.*

<!-- Replace these two with your real screenshots. They are the first thing a
     reader sees — keep them. -->
![Dashboard](docs/images/dashboard.jpeg)
*Live dashboard: per-channel IR bars, fused line position, PID term breakdown,
wheel outputs, and the control-loop frequency — all streamed over a WebSocket.*

![Control loop holding 200 Hz under network load](docs/images/loop_rate.jpeg)
*The control loop holds a steady 200 Hz while Wi-Fi streams telemetry, because
the control task and the network run on separate cores.*

---

## Highlights

- **Dual-core FreeRTOS split.** The 200 Hz PID control loop runs as a hard
  real-time periodic task pinned to core 1; Wi-Fi and the WebSocket server run
  on core 0. The two cores share a single state struct guarded by a spinlock,
  with critical sections a few microseconds long. The control-loop frequency
  stays flat under network load — measurable, on the dashboard.
- **Live tuning, no reflashing.** KP, KD, base speed, and corner-slowdown are
  adjusted from browser sliders while the robot drives. Tuning that used to take
  an afternoon of edit-compile-flash cycles takes minutes.
- **A measured, linearised motor plant.** The motors' dead-band (the duty below
  which they don't turn) is measured and compensated in software, so the PID
  controller sees a linear plant instead of fighting a dead zone.
- **Adaptive speed.** A feedforward term scales base speed down with tracking
  error, so the robot runs fast on straights and slows itself into corners
  rather than being globally slow.
- **Self-calibrating sensors.** A sweep learns each channel's min/max and the
  line polarity automatically; the result is stored in NVS flash and survives
  power-off. The robot runs fully untethered — no laptop required.
- **Modular firmware.** Motors, sensors, controller, and the web dashboard are
  separate translation units behind clean interfaces; the `.ino` is a thin
  orchestrator that wires the two tasks together.

## Hardware

| Component | Part |
|---|---|
| MCU | ESP32 DevKit V1 (ESP32-D0WD-V3) |
| Motor driver | L298N dual H-bridge |
| Drivetrain | 2WD chassis, 2× TT gear motors |
| Line sensor | 5-channel IR reflectance array (analog) |
| Power | 6×AA (9 V) pack — motors + logic via the L298N's on-board 5 V regulator |

Full wiring, the pin-selection rationale, and the power architecture are in
[`docs/HARDWARE.md`](docs/HARDWARE.md).

## Architecture

```
                         ESP32 (dual core)
   ┌─────────────────────────────┐   ┌──────────────────────────────┐
   │        CORE 1 (RT)          │   │        CORE 0 (net)          │
   │  controlTask @ 200 Hz       │   │  Wi-Fi SoftAP                │
   │   Sensors::read()           │   │  Async WebSocket server      │
   │   Controller::update()      │   │   - push telemetry @ 20 Hz   │
   │   Motors::drive()           │   │   - parse tuning / commands  │
   │  vTaskDelayUntil (exact dt) │   │                              │
   └──────────────┬──────────────┘   └───────────────┬──────────────┘
                  │      g_shared (portMUX spinlock)  │
                  └───────────────────┬───────────────┘
                                      │
                              browser dashboard
```

The control loop never blocks and never shares a core with the radio stack, so
networking cannot introduce jitter into the control timing.

## The control system

The five IR channels are fused into a single continuous error signal by a
weighted average — when the line straddles two sensors, the position lands
between their weights, which is what lets five discrete sensors behave like one
continuous one. That error drives a PD controller (integral term available but
off by default; on a line follower it mainly winds up through corners):

```
error      = line position                 (-2000 … +2000, 0 = centred)
correction = Kp·error + Kd·d(error)/dt      (derivative is low-pass filtered)
left  = base + correction
right = base - correction
```

The derivation from first principles, the tuning methodology, and the
before/after step responses are in [`docs/CONTROL.md`](docs/CONTROL.md).

## Repository layout

```
firmware/
  firmware.ino      orchestrator: shared state, state machine, button, tasks
  Config.h          every pin and tunable, in one place
  SharedState.h     the inter-core data contract + mutex helpers
  Motors.*          L298N differential drive, hardware PWM, dead-band comp
  Sensors.*         IR acquisition, calibration, NVS persistence, line fusion
  Controller.*      PD control, corner slowdown, lost-line recovery
  WebDashboard.*    Wi-Fi AP + WebSocket telemetry/tuning
  DashboardPage.h   the self-contained dashboard SPA
docs/
  HARDWARE.md       wiring, pin rationale, power architecture
  CONTROL.md        PID from first principles + tuning methodology
  CALIBRATION.md    first-run setup and the four field settings
  images/           screenshots, wiring photos
```

## Build & flash

1. Arduino IDE 2.x, **ESP32 board package v3.x** (v2.x will not compile).
2. Board: **DOIT ESP32 DEVKIT V1**, 115200 baud.
3. Install two libraries via the Library Manager — both by the **ESP32Async**
   publisher (mixing forks from different authors will not compile):
   - `ESPAsyncWebServer` (ESP32Async)
   - `AsyncTCP` (ESP32Async)
4. Open `firmware/firmware.ino` and upload.

> **Power note:** the L298N supplies 5 V to the ESP32's VIN, so **never connect
> USB while the battery is on.** Upload with the battery off; run with USB
> unplugged.

## Run

1. Battery on. Join the Wi-Fi network **`LineBot`** (password `linebot123`).
2. Open **`http://192.168.4.1`**.
3. Hit **Calibrate**, sweep the array across the line for 12 s (saved to flash).
4. Place on the track, hit **Run**, and tune KP/KD live from the sliders.

The on-board BOOT button mirrors the dashboard: tap to run/stop, hold to
calibrate — so the robot is fully usable with no laptop attached.

## What I'd do next

- Data-log the step response to flash and plot the tuning convergence.
- Junction detection → maze solving.
- Wheel encoders for closed-loop odometry and true feedforward.
- Migrate from the L298N to a MOSFET driver (TB6612FNG) to recover the ~2 V lost
  across the Darlington output stage.

## License

MIT — see [`LICENSE`](LICENSE).
