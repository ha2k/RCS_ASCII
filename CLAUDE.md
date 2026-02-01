# CLAUDE.md - RCS_ASCII Codebase Guide

## Project Overview

**RCS_ASCII** is a **Processing-based GUI application** that serves as a serial remote controller for the **Studer A820MCH** multichannel tape recorder. It sends ASCII commands over a serial port (9600 baud) to control transport, speed, equalization, and channel settings on the hardware device.

**Author:** David Smitmajer (2013)

## Repository Structure

```
RCS_ASCII/
├── RCS_1.0.pde                    # Version 1.0 - Basic 6-button controller (manual draw)
├── RCS_2_0/                       # Version 2.0 - ControlP5 + image-based buttons
│   ├── RCS_2_0.pde
│   └── data/                      # Button image assets (.png, .psd)
├── RCS_2_1/                       # Version 2.1 - Full-featured Processing controller
│   ├── RCS_2_1.pde               # Processing source file (830 lines)
│   ├── data/                      # GUI image assets
│   ├── application.linux32/       # Precompiled Linux 32-bit distribution
│   ├── application.linux64/       # Precompiled Linux 64-bit distribution
│   ├── application.macosx/        # Precompiled macOS distribution (.app)
│   └── application.windows32/     # Precompiled Windows 32-bit distribution
├── RCS_Web/                       # ** Web version — ESP32 WiFi bridge **
│   ├── esp32_firmware/
│   │   └── esp32_firmware.ino     # ESP32 Arduino firmware (WiFi + WebSocket + Serial)
│   └── web/
│       └── index.html             # Standalone web UI for development/testing
├── data/                          # Root-level image assets
└── CLAUDE.md                      # This file
```

### Version History

| Version | File | Description |
|---------|------|-------------|
| 1.0 | `RCS_1.0.pde` | Basic controller with 6 hand-drawn rectangle buttons (STOP, PLAY, RECORD, FWD, RWD, EDIT). Uses manual `mousePressed()` hit detection. |
| 2.0 | `RCS_2_0/RCS_2_0.pde` | Introduces ControlP5 library with image-based buttons. Simpler UI. |
| 2.1 | `RCS_2_1/RCS_2_1.pde` | Full-featured Processing controller with radio buttons, sliders, toggles, 8-channel support, EQ settings, wind/vari speed, keyboard shortcuts, and console output. |
| Web | `RCS_Web/` | **ESP32 WiFi version.** Web-based UI served by ESP32, communicates via WebSocket, bridges WiFi to serial UART for the Studer A820. Works on any device with a browser. |

## Technology Stack

- **Language:** Processing (.pde) — compiles to Java
- **IDE:** Processing IDE (required for building/running)
- **GUI Library:** ControlP5 (radio buttons, sliders, toggles, bangs, textfields, textarea)
- **Serial Library:** Processing Serial + RXTX (cross-platform serial I/O)
- **Graphics:** JOGL (OpenGL bindings, bundled in distributions)

## Key Dependencies

| Library | Purpose |
|---------|---------|
| `controlP5.jar` | Advanced UI controls (RadioButton, Slider, Toggle, Bang, Textfield, Textarea, ListBox) |
| `serial.jar` | Processing serial communication |
| `RXTXcomm.jar` | Cross-platform serial port access (with native libs per OS) |
| `core.jar` | Processing core runtime |

## Architecture & Code Patterns

### Application Structure (RCS_2_1.pde)

The code follows standard Processing conventions with three main sections:

1. **Global variables** (lines 1-27): Serial port, UI state, ControlP5 objects
2. **`setup()`** (lines 30-605): Window initialization, all UI control creation
3. **`draw()`** (lines 608-621): Render loop — background, title text, serial read
4. **Event handlers** (lines 623-830):
   - `input()` — COM port selection via textfield
   - `keyPressed()` — Keyboard shortcuts
   - `controlEvent()` — All button/slider/radio dispatching

### Serial Communication Protocol

Commands are sent as **3-character ASCII codes** followed by carriage return (char 13):

| Command | ASCII | Action |
|---------|-------|--------|
| STP | `S` `T` `P` `\r` | Stop |
| PLY | `P` `L` `Y` `\r` | Play |
| REC | `R` `E` `C` `\r` | Record |
| RWD | `R` `W` `D` `\r` | Rewind |
| FWD | `F` `W` `D` `\r` | Forward |
| EDI | `E` `D` `I` `\r` | Edit |
| RPL | `R` `P` `L` `\r` | Reverse Play |
| ZLO | `Z` `L` `O` `\r` | Zero Locator |
| RTI | `R` `T` `I` `\r` | Reset Timer |
| SSA | `S` `S` `A` `\r` | Speed 3.75 IPS |
| SSB | `S` `S` `B` `\r` | Speed 7.5 IPS |
| SSC | `S` `S` `C` `\r` | Speed 15 IPS |
| SSD | `S` `S` `D` `\r` | Speed 30 IPS |
| SCR | `S` `C` `R` `\r` | EQ: CCIR |
| SNB | `S` `N` `B` `\r` | EQ: NAB |
| TM? | `T` `M` `?` `\r` | Query timecode |
| EQ? | `E` `Q` `?` `\r` | Query EQ norm |
| NS? | `N` `S` `?` `\r` | Query nominal speed |
| VS? | `V` `S` `?` `\r` | Query vari speed |

Characters are sent **one byte at a time** via `port.write()`.

### Keyboard Shortcuts

| Key | Action |
|-----|--------|
| `q` | Deactivate all transport buttons |
| `j` | Rewind |
| `l` | Forward |
| `k` | Stop |
| `p` | Play |
| `r` | Record |
| `e` | Edit |

### UI Layout (670x520 window)

- **Top row** (y=25): 6 transport buttons — REWD, FOWD, STOP, PLAY, RECO, EDIT
- **Second row** (y=135): Speed buttons (3.75, 7.5, 15, 30), Zero Locator, Reset Timer, Reverse Play
- **Left side** (y=190): EQ radio buttons (ICE, NAB)
- **Right side** (y=135): Wind speed and vari speed sliders (range 0-24575)
- **Channel selectors** (y=245): 8 channels with RD/SF toggles
- **Input/Sync/Repro** (y=355): 8 channels with INPT/SYNC/REPR mode switches
- **Bottom right** (y=355): Serial console, COM selector, RX toggle, status queries

## Development Guide

### Prerequisites

- [Processing IDE](https://processing.org/download) (version 2.x was used for original development)
- ControlP5 library (install via Processing IDE: Sketch > Import Library > Add Library)
- A serial device or virtual serial port for testing

### Building & Running

1. Open any `.pde` file in the Processing IDE
2. Click the **Run** button (or press Ctrl+R / Cmd+R)
3. To export standalone applications: File > Export Application

### Exporting Platform Distributions

Processing can export to Linux, macOS, and Windows from the IDE. Pre-built distributions are included in `RCS_2_1/application.*/`.

### Code Conventions

- **Variable naming:** Short, abbreviated names (e.g., `cp5`, `r`, `s`, `l`, `b`, `chx`, `chy`)
- **Comments:** Mix of Czech and English (e.g., "BUTTONY" = buttons, "POSUNY" = movements, "RYCHLOST" = speed, "KONZOLE" = console)
- **UI construction:** Each control group creates a new `ControlP5` instance and font; uses chained builder pattern
- **Event handling:** Single `controlEvent()` method dispatches based on event name and value using if-chains
- **Serial writes:** Individual character-by-character writes (not string writes)
- **Indentation:** Mixed — uses both 2-space and inconsistent indentation; chained method calls use incremental indentation

### Important Notes for AI Assistants

1. **This is a Processing project, not standard Java.** Files use `.pde` extension and Processing-specific APIs (`setup()`, `draw()`, `size()`, `fill()`, etc.).
2. **No build system or package manager.** The Processing IDE is the build tool. There are no Makefiles, Gradle files, or package.json.
3. **No automated tests.** Testing is manual against real hardware.
4. **No .gitignore.** Binary files (JARs, executables, native libs) are tracked in git. Be cautious with large file additions.
5. **Precompiled distributions are checked in.** The `application.*` directories contain full runnable apps with bundled JRE dependencies. These are generated by the Processing IDE export function.
6. **Serial port dependency.** The app requires a real or virtual serial port. Without one connected, the app will throw errors on button presses (the `port` object may be null if COM selection hasn't happened).
7. **ControlP5 re-instantiation pattern.** The code creates new `ControlP5(this)` instances repeatedly for each control group — this is unusual but functional.
8. **Czech language in comments.** Some variable names and comments are in Czech: "posun" (movement), "rychlost" (speed), "zloc" (zero locator), "konzole" (console).
9. **The `data/` directories** contain PNG image assets used by ControlP5 for button skins and must remain alongside the .pde files.
10. **Font "Andale Mono"** is used throughout — this is a system font that may not be available on all machines.

---

## RCS_Web — ESP32 WiFi Version

### Architecture

```
[Browser] <--WiFi/WebSocket--> [ESP32] <--UART 9600 baud--> [Studer A820MCH]
```

The ESP32 acts as a bridge between a web browser and the Studer's serial interface:

1. **ESP32** creates a WiFi access point (or joins an existing network)
2. **ESP32** serves a single-page web UI on port 80
3. **Browser** connects via WebSocket on port 81
4. **User** clicks buttons in the web UI
5. **ESP32** receives WebSocket messages and writes ASCII commands to UART2
6. **Studer** serial responses are forwarded back to all connected browsers

### Hardware Wiring

| ESP32 Pin | Connection |
|-----------|------------|
| GPIO 17 (TX2) | Studer A820 Serial RX |
| GPIO 16 (RX2) | Studer A820 Serial TX |
| GND | Studer A820 GND |

### WebSocket Protocol

**Browser -> ESP32:**

| Message | Description |
|---------|-------------|
| `CMD:STP` | Send 3-char command + CR to serial (STP, PLY, REC, RWD, FWD, EDI, etc.) |
| `CMD:TM?` | Send query command (TM?, EQ?, NS?, VS?) |
| `SPD:1024` | Wind speed slider value (0-24575) |
| `VSP:1024` | Vari speed slider value (0-24575) |

**ESP32 -> Browser:**

| Message | Description |
|---------|-------------|
| `RX:data` | Serial data received from Studer |
| `LOG:message` | Status/info messages |

### ESP32 Firmware Setup

**Prerequisites:**
- Arduino IDE with ESP32 board support (or PlatformIO)
- **WebSockets** library by Markus Sattler (install via Library Manager)

**Steps:**
1. Open `RCS_Web/esp32_firmware/esp32_firmware.ino` in Arduino IDE
2. Install board: Tools > Board > Boards Manager > search "esp32" > install
3. Install library: Sketch > Include Library > Manage Libraries > search "WebSockets" by Markus Sattler
4. Configure WiFi mode at top of file (`USE_AP`, SSID, password)
5. Select board: Tools > Board > ESP32 Dev Module
6. Upload to ESP32

**WiFi Modes:**
- **AP mode** (default): ESP32 creates network "Studer_A820" (password: "studer820"). Connect your phone/laptop to this network, then open `http://192.168.4.1`
- **STA mode**: Set `USE_AP` to `false` and enter your network credentials. ESP32 joins your network and prints its IP to Serial Monitor.

### Standalone Web UI

`RCS_Web/web/index.html` is a standalone copy of the web interface for development:
- Open directly in a browser (no server needed)
- Enter the ESP32 IP address and click Connect
- Or use URL parameter: `index.html?ip=192.168.4.1`
- When served by the ESP32, the IP input bar hides automatically

### Web UI Features

All features from the Processing v2.1 app are replicated:
- Transport controls (RWD, FWD, STOP, PLAY, REC, EDIT) with radio-button behavior
- Speed selection (3.75, 7.5, 15, 30 IPS)
- EQ norm selection (CCIR, NAB)
- Utility buttons (Zero Locator, Reset Timer, Reverse Play)
- Wind speed and vari speed sliders (0-24575)
- 8-channel RD/SF selectors
- 8-channel Input/Sync/Repro mode switches
- Status queries (Timecode, EQ Norm, Nominal Speed, Vari Speed)
- Console with timestamped log
- Keyboard shortcuts (same as Processing version)
- Connection status indicator with auto-reconnect
- Responsive design — works on desktop, tablet, and phone
