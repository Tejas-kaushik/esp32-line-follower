# Hardware

## Pin map

| Signal | ESP32 GPIO | Notes |
|---|---|---|
| L298N ENA | 25 | Left motor PWM (LEDC) |
| L298N IN1 | 26 | Left motor direction |
| L298N IN2 | 27 | Left motor direction |
| L298N IN3 | 18 | Right motor direction |
| L298N IN4 | 19 | Right motor direction |
| L298N ENB | 23 | Right motor PWM (LEDC) |
| IR S1..S5 | 36, 39, 34, 35, 32 | Analog, **ADC1** |
| Status LED | 2 | On-board |
| Start/mode button | 0 | On-board BOOT button |
| L298N +5V → VIN | — | L298N regulator powers the ESP32 |
| Common ground | — | Battery −, L298N GND, ESP32 GND all tied |

Add a **10 kΩ pull-down from ENA→GND and ENB→GND** so the H-bridge stays
disabled during the ~300 ms boot window before firmware drives the pins —
otherwise the motors can twitch on every reset.

## Why these pins

- **GPIO 6–11 are unusable** — they are wired to the on-board SPI flash. Using
  them crashes or bricks the board.
- **Strapping pins (0, 2, 5, 12, 15)** are sampled at reset. GPIO 12 pulled high
  at boot switches the flash to 1.8 V and the board won't boot. GPIO 2 (the LED)
  is a strapping pin too, which is why nothing must pull it up.
- **All five sensors are on ADC1 (GPIO 32–39).** ADC2 shares hardware with the
  Wi-Fi radio and returns garbage whenever Wi-Fi is active — a subtle failure
  that only appears once you add networking, so the sensors were kept off it
  from the start. GPIO 36 and 39 are the input-only pins labelled VP/VN.

## Power architecture

The most important hardware decision in the project: **the logic supply and the
motor supply are separated.**

```
9 V (6×AA) ──► L298N +12V ──► motor H-bridge
                   │
                   └► on-board 78M05 regulator ──► 5 V ──► ESP32 VIN ──► 3.3 V
```

Motors draw large, spiky currents and cause the battery voltage to sag. If the
ESP32 shared that rail, the sag on acceleration or a wheel stall would brown out
the microcontroller and reset it mid-run. Feeding the ESP32 from the L298N's
regulated 5 V decouples the microcontroller from the motor supply entirely —
motor noise and voltage sag cannot reach it. This is the standard "separate the
power domains" pattern.

### Voltage headroom

The L298N's on-board 78M05 regulator needs roughly 7 V in to hold a clean 5 V
out. A 9 V pack (6×AA) clears that comfortably, even when the motors sag it under
load. A 6 V pack would not — which is why the pack is 6 cells, not 4.

### Safety interlock

Because the L298N generates 5 V and feeds it to the ESP32's VIN, connecting USB
at the same time places two 5 V sources on the same pin and can back-feed the
host's USB port.

> **Rule:** upload with the battery **off** (USB in); run with USB **unplugged**
> (battery on). Never both.

## Known trade-off: the L298N

The L298N uses Darlington output transistors that drop roughly 2 V across the
bridge, so the motors see about 7 V from a 9 V pack rather than the full 9 V.
This is a known limitation of the part. A MOSFET-based driver (TB6612FNG,
DRV8833) would drop ~0.2 V instead and is the natural next upgrade.
