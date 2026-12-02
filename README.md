# RETRO LCD 17in1 — handheld LCD game console (ESP32‑S3 + 3.5" ILI9488)

Firmware for a pocket console with 17 games: 15 in the style of classic 1980s LCD handhelds,
plus 2 bonus arcade games (a space shooter and a brick breaker).
Every game has **GAME A** (easier) and **GAME B** (faster/harder), high scores are saved to flash,
and the classic rules apply: **3 misses = game over**, misses are cleared at **200 and 500 points**.

Graphics are drawn like a real segment LCD: every element shows a faint "ghost" segment and turns black when active.
The mechanics are inspired by the originals, while all graphics and names are original (no copyrighted characters).

| Code | Game | Controls |
|---|---|---|
| FP-24 | Chef – flip the food | L ← / R → |
| EG-26 | Eggs – catch from 4 chutes | L1/L2/R1/R2 = 4 baskets |
| FR-27 | Fire – bounce the jumpers | L ← / R → |
| ID-29 | Fort Defence | L1/L2/R1/R2 = 4 posts |
| MH-06 | Manhole – cover the holes | L1/L2/R1/R2 = 4 holes |
| MB-108 | Juggler | L ← / R → |
| ML-102 | Cement Plant | 4 hoppers, same button twice = open valve |
| MC-25 | Pipe Eggs (faster variant) | L1/L2/R1/R2 |
| OC-22 | Octopus – grab the treasure | L to boat / R to chest |
| PR-21 | Parachute | L ← / R → |
| PG-23 | Deck – catch bottles, avoid anchors | L ← / R → |
| SP-30 | Tennis | L1/R1 up, L2/R2 down |
| YM-105 | Jumper | any side button = jump |
| TF-104 | Fish – bucket and tank | L ← / R → |
| TL-28 | Turtle Bridge | L ← / R → |
| GX-16 | Galaxy Raid – space shooter, auto‑fire (bonus) | hold L / R, or drag the ship with a finger |
| BR-17 | Brick Breaker – paddle and ball (bonus) | hold L / R, or drag the paddle with a finger |

## Parts list

### Main parts

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32‑S3 dual Type‑C dev board, **N16R8** module (16 MB flash, 8 MB OPI PSRAM) | PSRAM is required (screen buffer) |
| 1 | 3.5" IPS TFT, **ILI9488**, 480×320, 4‑wire SPI, 14‑pin, with resistive touch (XPT2046) | |
| 1 | Adafruit‑style **bq25185** USB / DC / solar charger with **3.3 V buck** (product 6092) | charges the battery and powers the board |
| 1 | Heltec **3.7 V LiPo 3000 mAh**, PL103665 | check the connector polarity before plugging in! |
| 1 | Mini speaker **8 Ω 2 W**, Ø23 mm, ultra‑thin | sold in pairs, one is enough |
| 1 | **PAM8302** mono class‑D amplifier module (2.5 W) | drives the speaker, has a volume knob |
| 7 | Kailh mute tact switch **6×6 mm** (7.3 mm or 4.3 mm height) | ON/OFF, MENU, OK, L1, L2, R1, R2 |

### Small parts needed in addition

| Qty | Part | Purpose |
|---|---|---|
| 2 | Resistor **100 kΩ** | battery voltage divider (needed for low‑battery protection) |
| 1 | **JST‑PH 2.0** 2‑pin plug with wires (pigtail) | battery connector, fits the charger's socket |
| – | Thin silicone wire (26–30 AWG), perfboard, M2 screws | assembly |
| – | Female‑female dupont jumper wires (~20) | connecting the display without soldering |
| – | Enclosure (e.g. 3D printed) | |

## Buttons

| Button | Menu | In game |
|---|---|---|
| **ON/OFF** (top edge) | hold 1.5 s = power off | short = pause, hold = power off |
| **MENU/EXIT** (top edge) | settings | back to menu |
| **PAUSE/OK** (top edge) | select | pause / resume |
| **L1 / L2** (left top/bottom) | up / down | see the game table |
| **R1 / R2** (right top/bottom) | up / down | see the game table |

Power on: hold ON/OFF for about 0.5 s. The console goes to sleep automatically after 5 minutes idle in the menu/pause.
### High scores

Every game keeps a **top‑10 list for GAME A and for GAME B** (saved in flash, survives power‑off).
When a finished game makes the list, the console asks for a name (up to 6 letters) on an on‑screen keyboard:
tap the letters, or use L/R to move and OK to type; the last name is remembered, so one OK press is enough.
The list is shown afterwards with the new entry highlighted. Open the lists any time from a game's
start screen (**TOP 10** button, or L2/R2). MENU → Clear records empties all lists.

### Touch screen

- **Game list:** tap a game to open it, drag the list up/down to scroll.
- **Game screen / settings:** tap GAME A or GAME B to start, tap **<** in the top bar to go back.
- **While playing:** tap the top bar (score area) to pause; in Galaxy Raid and Brick Breaker drag your finger to move.
- **Pause / game over:** tap the on‑screen **OK** or **MENU** buttons.
- On the very first start the console asks for a touch calibration (touch the arrow tips; OK skips).
  It can be repeated any time: MENU → Touch calibration.

The display only redraws the parts of the screen that changed, so the fast games run smoothly over SPI.

## Wiring

![Wiring diagram](docs/wiring.svg)

(Also available as [PNG](docs/wiring.png) for printing.)

**Autodesk Fusion / EAGLE schematic:** [`docs/retro-lcd-17in1.sch`](docs/retro-lcd-17in1.sch)
— open it in Fusion (*File → Open → Open from my computer*) or in EAGLE 9.
The symbol library is embedded in the file, so no extra libraries are needed.
Parts are connected with net labels; the symbols have no PCB footprints yet
(assign packages before switching to the PCB editor).

### ILI9488 display (14 pins)

| Display pin | ESP32‑S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CS | GPIO 10 |
| RESET | GPIO 14 |
| DC/RS | GPIO 9 |
| SDI (MOSI) | GPIO 11 |
| SCK | GPIO 12 |
| LED | GPIO 21 |
| **SDO (MISO)** | **DO NOT CONNECT** (the ILI9488 does not release the line and blocks touch) |
| T_CLK | GPIO 12 |
| T_CS | GPIO 8 |
| T_DIN | GPIO 11 |
| T_DO | GPIO 13 |
| T_IRQ | not connected |

### Buttons (one leg to the GPIO, the other to GND — no resistors needed)

| Function | GPIO |
|---|---|
| ON/OFF | 2 |
| MENU/EXIT | 4 |
| PAUSE/OK | 5 |
| L1 (left top) | 6 |
| L2 (left bottom) | 7 |
| R1 (right top) | 15 |
| R2 (right bottom) | 16 |

### Speaker — PAM8302 amplifier (never connect the 8 Ω speaker directly to a GPIO!)

| PAM8302 pin | Connect to |
|---|---|
| VIN | VBAT (battery +, works from 2.0–5.5 V) |
| GND | GND |
| A+ | GPIO 17 |
| A− | GND |
| SD | GPIO 18 (the firmware switches the amplifier off in sleep) |
| OUT + / OUT − | speaker + / − |

The output is bridged: **the speaker − must NOT be connected to GND**, only to OUT −.
Set the volume with the small knob on the module, and in the menu (MENU → Sound).

### Power (bq25185 with 3.3 V buck)

- LiPo battery → charger BAT input; USB‑C / solar → charger input.
- Charger **3V3** output → **3V3** pin of the ESP32‑S3 board, GND → GND.
- There is no power switch: the **ON/OFF** button puts the console into deep sleep
  (backlight, sound and the PAM8302 amplifier are switched off).
- The battery connects with a **JST‑PH 2.0** plug, so it can be unplugged. If the Heltec plug does not fit,
  cut it off (one wire at a time!) and solder on a JST‑PH 2.0 pigtail, checking the polarity
  against the + / − marks on the charger with a multimeter first.
- **Unplug the battery before connecting USB to the ESP32 board** (e.g. to flash new firmware),
  so two 3.3 V supplies never run at the same time. Charge through the charger's USB‑C socket.
- Battery sense: VBAT → 100 kΩ → **GPIO 1** → 100 kΩ → GND. The firmware shows **LOW BATTERY**
  below 3.5 V and saves + goes to sleep after 10 s below 3.35 V, to protect the LiPo
  (thresholds in `config.h`). Without the divider (`#define PIN_BAT -1`) there is no protection.
- "Power off" is ESP32 deep sleep (backlight and sound are switched off).
  Dev boards have a power LED and other parts that still draw a little current in sleep,
  so a sleeping console slowly drains the battery: charge it every few weeks,
  or remove the board's power LED to make the battery last longer.
- Check the charger's 3.3 V buck current rating — the ESP32‑S3 plus display backlight
  typically draw about 150–250 mA (Wi‑Fi is not used).

## Building and flashing

**PlatformIO (recommended):** open the folder in VS Code with PlatformIO → *Upload*.
The LovyanGFX library is downloaded automatically. If the COM port does not appear on first flash:
hold BOOT, press RESET, release BOOT, and use the USB‑C port labelled "USB" (native).

**Arduino IDE:** install the *esp32 by Espressif* boards and the *LovyanGFX* library.
Create a folder `RetroLCD`, copy all files from `src/` into it and rename `main.cpp` to `RetroLCD.ino`.
Settings: *ESP32S3 Dev Module*, Flash Size **16MB**, PSRAM **OPI PSRAM**, USB CDC On Boot **Enabled**,
Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)**.

## Troubleshooting

| Symptom | Fix (`config.h`) |
|---|---|
| Inverted colours | `TFT_INVERT true` |
| Red and blue swapped | `TFT_BGR true` |
| Glitches / noise on screen | `TFT_SPI_FREQ 27000000` |
| Touch in the wrong place | MENU → Touch calibration |
| "No PSRAM" message | select OPI PSRAM in the board settings |
| Different pins | edit `config.h` (avoid GPIO 26–37, 19, 20, 43, 44, 0, 3, 45, 46) |

## Code structure

- `config.h` – pins and settings
- `hw.h / hw.cpp` – display, buttons, sound, sleep, battery
- `lcd.h` – LCD‑style drawing (segments, 7‑segment display, figures)
- `game.h` – game base class (score, misses, speed)
- `games.cpp` – the 17 games
- `scores.h / scores.cpp` – top‑10 tables per game and mode
- `main.cpp` – menu, A/B selection, pause, settings, name entry and score lists

To add a game, create a class derived from `Game` (methods `reset`, `step`, `press`, `draw`) and add it to the `GAMES` array.
