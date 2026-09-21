# Raspberry Pi Pico W Advanced OTA Demo

Current status: this workspace did not contain source code when the
documentation was created. The files in `docs/` and `presentation/` explain the intended implementation, testing procedure, references, and demo flow.

## What The Demo Proves

- Firmware can be updated over Wi-Fi after the first USB installation.
- The active firmware slot is never overwritten.
- Firmware downloads are chunked instead of loaded fully into RAM.
- Incomplete downloads are rejected.
- A newly booted firmware must pass self-test before it is confirmed.
- Failed firmware can roll back to the previous working slot.
- Device state and OTA progress are visible through logs and HTTP APIs.

## Expected Project Structure

Use this structure when the implementation is added:

```text
bootloader/
  ssbl.c
  ssbl.h
  boot_metadata.c
app/
  main.c
  application.c
  version.h
  self_test.c
ota/
  ota_manager.c
  ota_manager.h
  ota_flash.c
  ota_flash.h
  ota_metadata.c
  ota_metadata.h
  ota_network.c
  ota_network.h
server/
  server.py
  releases/
  web/
docs/
presentation/
```

## Hardware And Software Needed

- Raspberry Pi Pico W
- USB cable
- Wi-Fi network on 2.4 GHz
- Serial terminal, for example PuTTY, minicom, or `screen`
- Raspberry Pi Pico C/C++ SDK
- CMake and ARM GCC toolchain
- Python 3 for the local OTA release server
- Optional: LaTeX distribution with Beamer to build the slides

## First Installation

The first installation is done once over USB:

1. Build the bootloader and initial firmware.
2. Hold `BOOTSEL` while plugging in the Pico W.
3. Copy the generated `.uf2` file to the `RPI-RP2` drive.
4. Open serial at `115200` baud.
5. Confirm the initial firmware prints:

```text
[SSBL] Starting
[SSBL] Active slot: A
[APP] Firmware 1.0.0
[APP] Slot A
[WIFI] Connected
```

After this, future firmware changes should use OTA instead of USB flashing.

## Build Guide

Typical Pico SDK build shape:

```powershell
cmake -S . -B build -DPICO_BOARD=pico_w -DWIFI_SSID="YourWifi" -DWIFI_PASSWORD="YourPassword"
cmake --build build
```

Expected release outputs:

```text
server/releases/firmware-1.0.0.bin
server/releases/firmware-2.0.0.bin
server/releases/firmware-3.0.0.bin
server/releases/firmware-4.0.0-bad.bin
```

## Run The Local OTA Server

From the project root:

```powershell
cd server
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install flask
python server.py
```

Open the dashboard:

```text
http://localhost:5000
```

Expected server endpoints:

```text
GET  /api/releases
GET  /api/device
GET  /api/status
GET  /api/ota
GET  /firmware/<version>
POST /api/deploy
```

## Demo Test Sequence

### Test A: Successful OTA

1. Start with firmware `1.0.0` in Slot A.
2. In the dashboard, deploy `2.0.0`.
3. Watch serial logs reach 100 percent.
4. Device reboots.
5. Confirm:

```text
[APP] Firmware 2.0.0
[APP] Slot B
[BOOT] Firmware confirmed
```

Pass condition: active slot changes from A to B.

### Test B: Interrupted OTA

1. Enable the deterministic interruption mode:

```text
OTA_TEST_INTERRUPT_PERCENT=50
```

2. Deploy `3.0.0`.
3. Confirm the download stops at 50 percent.
4. Confirm the active firmware remains `2.0.0` in Slot B.

Pass condition: incomplete Slot A image is not booted.

### Test C: Retry OTA

1. Disable interruption mode.
2. Deploy `3.0.0` again.
3. Confirm download and write reach 100 percent.
4. Device reboots.
5. Confirm:

```text
[APP] Firmware 3.0.0
[APP] Slot A
```

Pass condition: retry succeeds and slot switches B -> A.

### Test D: Bad Firmware Recovery

1. Deploy intentional failing release `4.0.0-bad`.
2. Firmware boots but self-test fails.
3. Device marks the pending slot invalid and reboots.
4. SSBL selects previous working firmware.

Pass condition:

```text
[SELFTEST] FAIL
[RECOVERY] Returning to previous firmware
[APP] Firmware 3.0.0
[APP] Slot A
```

## Presentation Files

- Main slides: `presentation/ota_demo.tex`
- Reference/provenance notes: `docs/REFERENCES.md`
- Code explanation notes: `docs/SOURCE_CODE_EXPLANATION.md`
- Live demo script: `docs/DEMO_SCRIPT.md`
- Detailed implementation tutorial: `docs/IMPLEMENTATION_TUTORIAL.md`

Build the slides:

```powershell
cd presentation
pdflatex ota_demo.tex
pdflatex ota_demo.tex
```

## Troubleshooting

- Pico does not connect to Wi-Fi: check SSID/password, use 2.4 GHz, and verify the build defines.
- Server unreachable: confirm laptop and Pico W are on the same network and use the laptop IP address, not `localhost`, inside device firmware.
- OTA stops early: verify simulated interruption is disabled unless testing failure.
- New firmware does not boot: check image size, slot boundary, metadata state, and vector/header validation.
- Device keeps rolling back: inspect self-test result and pending boot attempt counter.
- Flash write crashes: ensure flash erase/program code follows Pico SDK flash safety rules.

## Known Limitations

- This demo intentionally excludes cryptographic signatures, secure boot, authentication, authorization, flash encryption, and anti-rollback security.
- The rollback mechanism is reliability-oriented only.
- The local Flask server is for demonstration, not production deployment.
