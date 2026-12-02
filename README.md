# Embedded Systems & Dual-Slot A/B OTA Firmware Platform (RP2040 / Pico W)

Bare-metal and SDK-level embedded systems engineering on **RP2040 / Raspberry Pi Pico W**, featuring a custom **second-stage A/B OTA bootloader**, **hardware power instrumentation**, **PIO protocol state machines**, **DMA**, **multicore synchronization**, and **TinyUSB HID**.

---

## Dual-Slot A/B OTA Boot Architecture (`ota-ab-bootloader/`)

```mermaid
flowchart TD
    ROM["RP2040 Boot ROM"] --> Boot2["Pico SDK boot2 (QSPI/XIP init)"]
    Boot2 --> SSBL["Custom Second-Stage Bootloader (ssbl.c @ 0x10000000)"]
    SSBL --> Meta["Redundant Metadata Sectors (0x10020000 / 0x10021000)"]
    SSBL -->|Active Slot A| SlotA["Slot A Application (0x10022000, 956 KB)"]
    SSBL -->|Pending / Active Slot B| SlotB["Slot B Application (0x10111000, 956 KB)"]
    SlotA -->|lwIP HTTP Chunked Download| SlotB
    SlotB -->|Self-test passes -> confirm; fails -> watchdog rollback| SSBL
```

---

## Modules Overview

| Directory | Focus Area | Key Technologies & Files |
| :--- | :--- | :--- |
| `ota-ab-bootloader/` | Dual-slot Wi-Fi A/B OTA bootloader & self-test rollback | `bootloader/ssbl.c`, `bootloader/boot_metadata.c`, `ota/ota_manager.c`, `ota/ota_network.c`, `ota/ota_flash.c`, custom linker overrides (`linker/slot_a/`, `linker/slot_b/`), Flask release server (`server/server.py`) |
| `rp2040-power-and-sleep-modes/` | Low-power profiling & telemetry bridge | `PowerAndSleepMode.cpp`, `blink.pio`, I2C drivers for **INA238** power monitor (`ina238.cpp/.hpp`) and **MAX17048** battery fuel gauge (`max17048.cpp/.hpp`), dual-Pico UART logger (`PicoUart1Bridge.cpp`, `sender_main.c`) |
| `rp2040-dmx512-pio/` | Deterministic DMX512 lighting protocol via PIO | Custom PIO assembly (`dmx.pio`), `main.c`, CMake PIO header generation |
| `rp2040-dma/` | Direct Memory Access controller transfers | `src/main.cpp`, memory-to-memory & peripheral DMA pipeline (`README.md`) |
| `rp2040-multicore/` | Dual-core Cortex-M0+ execution & FIFO synchronization | `main.c`, multicore design notes (`Answer.md`) |
| `rp2040-pio-basics/` | Programmable I/O (PIO) state-machine fundamentals | `PIO_Implementation.c`, `shift_out.pio`, `hellp.pio` |
| `rp2040-usb-hid/` | Custom USB HID peripheral firmware | TinyUSB descriptors (`usb_descriptors.c`, `tusb_config.h`), `main.c`, logbook notes |
| `security-and-otp/` | Embedded OTA security & OTP architecture notes | `security_otp_answers.md`, ESP32 OTA security design & threat model notes |

---

## Building the A/B OTA Firmware (`ota-ab-bootloader/`)

1. Copy `ota-ab-bootloader/include/wifi_config.example.h` to `ota-ab-bootloader/include/wifi_config.h` and configure your Wi-Fi credentials (git-ignored).
2. Set `OTA_SERVER_HOST` in `ota-ab-bootloader/include/ota_config.h` to your local Flask server IP.
3. Build with Raspberry Pi Pico SDK 2.3.0 (`app_slot_a`, `app_slot_b`, and `ssbl` targets):
   ```bash
   cmake -S ota-ab-bootloader -B build -DPICO_BOARD=pico_w
   cmake --build build
   ```
4. Run the release server:
   ```bash
   python ota-ab-bootloader/server/server.py
   ```
