# Detailed Implementation And Demo Tutorial

This guide is written as a step-by-step build path. Follow it in order. Do not
start by writing the bootloader, because bootloaders are hard to debug. First
make the server, then a normal Pico W app, then metadata, then slot writing,
then the SSBL.

## 0. The Basic Idea

Normal firmware update:

```text
Running Slot A
  -> download new firmware into Slot B
  -> mark Slot B as pending
  -> reboot
  -> SSBL boots Slot B
  -> app self-test passes
  -> Slot B is confirmed
```

Failure case:

```text
Running Slot A
  -> download bad firmware into Slot B
  -> reboot
  -> Slot B self-test fails
  -> metadata marks Slot B invalid
  -> reboot
  -> SSBL boots Slot A again
```

The important theory:

- Flash is non-volatile memory. Metadata survives reset.
- The active slot must never be overwritten.
- OTA is not complete after download. It is complete only after the new firmware
  boots and confirms itself.
- This demo is about reliability, not security.

## 1. Install And Verify The Toolchain

Recommended beginner path on Windows:

1. Install Git.
2. Install CMake.
3. Install ARM GCC, usually `arm-none-eabi-gcc`.
4. Install the Raspberry Pi Pico VS Code extension, or set up the SDK manually.
5. Clone the Pico SDK:

```powershell
mkdir E:\pico
cd E:\pico
git clone https://github.com/raspberrypi/pico-sdk.git
cd pico-sdk
git submodule update --init
```

6. Set the SDK path for this terminal:

```powershell
$env:PICO_SDK_PATH="E:\pico\pico-sdk"
```

7. Test with a simple Pico W blink or hello-world project before starting OTA.

Pass condition:

```text
You can build a Pico W UF2 and see serial output at 115200 baud.
```

If this does not work, stop here. OTA debugging is much harder if the basic SDK
setup is not already working.

## 2. Create The Project Skeleton

From `E:\OTA_Demo`:

```powershell
mkdir bootloader, app, ota, include, linker, server, server\releases, server\web
```

Recommended final structure:

```text
include/
  ota_flash_layout.h
  ota_metadata.h
bootloader/
  ssbl.c
  boot_metadata.c
app/
  main.c
  version.h
  self_test.c
ota/
  ota_manager.c
  ota_flash.c
  ota_metadata.c
  ota_network.c
linker/
  ssbl.ld
  slot_a.ld
  slot_b.ld
server/
  server.py
  releases/
```

Build in small milestones:

1. Laptop server works with fake device state.
2. Pico W app connects to Wi-Fi and prints version.
3. App can read/write metadata.
4. App can erase/write only the inactive slot.
5. App can download firmware in chunks.
6. SSBL can boot Slot A.
7. SSBL can switch A/B.
8. Self-test confirmation and rollback work.

## 3. Add The Main `CMakeLists.txt`

Start with this shape:

```cmake
cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(pico_w_ota_demo C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_library(ota_common
    ota/ota_flash.c
    ota/ota_metadata.c
)
target_include_directories(ota_common PUBLIC include)
target_link_libraries(ota_common
    pico_stdlib
    pico_flash
    hardware_flash
)

add_executable(app_slot_a
    app/main.c
    app/self_test.c
    ota/ota_manager.c
    ota/ota_network.c
)
target_include_directories(app_slot_a PRIVATE include app ota)
target_link_libraries(app_slot_a
    ota_common
    pico_stdlib
    pico_cyw43_arch_lwip_threadsafe_background
)
target_compile_definitions(app_slot_a PRIVATE
    FW_VERSION_STRING="1.0.0"
    FW_VERSION_NUMBER=100
    FW_DEMO_BLINK_COUNT=1
    WIFI_SSID="${WIFI_SSID}"
    WIFI_PASSWORD="${WIFI_PASSWORD}"
    OTA_SERVER_HOST="${OTA_SERVER_HOST}"
)
pico_enable_stdio_usb(app_slot_a 1)
pico_enable_stdio_uart(app_slot_a 0)
pico_add_extra_outputs(app_slot_a)

add_executable(ssbl
    bootloader/ssbl.c
    bootloader/boot_metadata.c
)
target_include_directories(ssbl PRIVATE include bootloader)
target_link_libraries(ssbl ota_common pico_stdlib hardware_flash)
pico_enable_stdio_usb(ssbl 1)
pico_enable_stdio_uart(ssbl 0)
pico_add_extra_outputs(ssbl)
```

Later, add custom linker files:

```cmake
target_link_options(ssbl PRIVATE "-T${CMAKE_SOURCE_DIR}/linker/ssbl.ld")
target_link_options(app_slot_a PRIVATE "-T${CMAKE_SOURCE_DIR}/linker/slot_a.ld")
```

Then create `app_slot_b` as a second target linked to `slot_b.ld`.

Why two app targets?

RP2040 code normally runs from fixed XIP flash addresses. Slot A and Slot B have
different addresses, so the clean classroom-demo solution is to build one binary
for Slot A and another binary for Slot B:

```text
firmware-2.0.0-slot-a.bin
firmware-2.0.0-slot-b.bin
```

The dashboard can show only "version 2.0.0", but internally the server must send
the image built for the target slot.

## 4. Define The Flash Layout Once

Create `include/ota_flash_layout.h`.

For a Pico W with 2 MB flash, a practical demo layout is:

```c
#pragma once

#include <stdint.h>

#define OTA_FLASH_BASE_ADDR        0x10000000u
#define OTA_FLASH_SIZE_BYTES       (2u * 1024u * 1024u)

#define OTA_BOOTLOADER_OFFSET      0x00000000u
#define OTA_BOOTLOADER_SIZE        0x00020000u  /* 128 KB */

#define OTA_METADATA_PRIMARY_OFF   0x00020000u
#define OTA_METADATA_BACKUP_OFF    0x00021000u
#define OTA_METADATA_SECTOR_SIZE   0x00001000u  /* 4 KB */

#define OTA_SLOT_A_OFFSET          0x00022000u
#define OTA_SLOT_SIZE              0x000EF000u  /* 956 KB */
#define OTA_SLOT_B_OFFSET          (OTA_SLOT_A_OFFSET + OTA_SLOT_SIZE)

#define OTA_SLOT_A_ADDR            (OTA_FLASH_BASE_ADDR + OTA_SLOT_A_OFFSET)
#define OTA_SLOT_B_ADDR            (OTA_FLASH_BASE_ADDR + OTA_SLOT_B_OFFSET)

typedef enum {
    OTA_SLOT_A = 0,
    OTA_SLOT_B = 1,
    OTA_SLOT_NONE = 0xffffffffu
} ota_slot_t;
```

Theory:

- `OTA_SLOT_A_ADDR` is the memory address used when jumping or reading through
  XIP.
- `OTA_SLOT_A_OFFSET` is the flash offset used by `flash_range_erase()` and
  `flash_range_program()`.
- Do not scatter these addresses across the project. One header avoids mistakes.

Memory map:

```text
0x10000000  SSBL, 128 KB
0x10020000  Metadata primary, 4 KB
0x10021000  Metadata backup, 4 KB
0x10022000  Slot A, 956 KB
0x10111000  Slot B, 956 KB
0x10200000  End of 2 MB flash
```

## 5. Create Metadata Types

Create `include/ota_metadata.h`.

```c
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "ota_flash_layout.h"

#define OTA_METADATA_MAGIC   0x4f544131u  /* "OTA1" */
#define OTA_METADATA_FORMAT  1u
#define OTA_MAX_BOOT_ATTEMPTS 1u

typedef enum {
    OTA_IMAGE_EMPTY = 0,
    OTA_IMAGE_ACTIVE,
    OTA_IMAGE_DOWNLOADING,
    OTA_IMAGE_READY,
    OTA_IMAGE_PENDING_BOOT,
    OTA_IMAGE_CONFIRMED,
    OTA_IMAGE_INVALID
} ota_image_state_t;

typedef struct {
    uint32_t magic;
    uint32_t format;
    uint32_t sequence;
    uint32_t active_slot;
    uint32_t pending_slot;
    uint32_t previous_slot;
    uint32_t target_version;
    uint32_t image_size;
    uint32_t boot_attempts;
    uint32_t state;
    uint32_t checksum;
} ota_metadata_t;

bool ota_metadata_read(ota_metadata_t *out);
bool ota_metadata_write(const ota_metadata_t *metadata);
void ota_metadata_default(ota_metadata_t *metadata);
```

Theory:

- `magic` tells you whether flash contains valid metadata or random erased data.
- `sequence` lets you choose the newest metadata copy if you use primary and
  backup sectors.
- `pending_slot` tells SSBL which slot to try after reboot.
- `previous_slot` is needed for rollback.
- `checksum` is basic corruption detection, not a security signature.

## 6. Implement Metadata Read/Write

Implementation idea for `ota/ota_metadata.c`:

```c
#include "ota_metadata.h"
#include "hardware/flash.h"
#include "pico/flash.h"
#include <string.h>

static uint32_t simple_checksum(const ota_metadata_t *m) {
    const uint32_t *words = (const uint32_t *)m;
    uint32_t sum = 0;
    for (unsigned i = 0; i < (sizeof(*m) / 4u) - 1u; ++i) {
        sum ^= words[i];
    }
    return sum;
}

void ota_metadata_default(ota_metadata_t *m) {
    memset(m, 0, sizeof(*m));
    m->magic = OTA_METADATA_MAGIC;
    m->format = OTA_METADATA_FORMAT;
    m->active_slot = OTA_SLOT_A;
    m->pending_slot = OTA_SLOT_NONE;
    m->previous_slot = OTA_SLOT_NONE;
    m->state = OTA_IMAGE_CONFIRMED;
    m->checksum = simple_checksum(m);
}
```

When reading:

1. Read primary metadata from `OTA_FLASH_BASE_ADDR + OTA_METADATA_PRIMARY_OFF`.
2. Read backup metadata from `OTA_FLASH_BASE_ADDR + OTA_METADATA_BACKUP_OFF`.
3. Validate `magic`, `format`, and checksum.
4. If both are valid, choose the larger `sequence`.
5. If neither is valid, return default metadata.

When writing:

1. Increment `sequence`.
2. Recalculate checksum.
3. Erase one metadata sector.
4. Program one page or one padded sector buffer.
5. Write the backup sector too.

Important Pico flash rule:

Flash erase/program functions use flash offsets, not XIP addresses. Use:

```c
flash_range_erase(OTA_METADATA_PRIMARY_OFF, OTA_METADATA_SECTOR_SIZE);
flash_range_program(OTA_METADATA_PRIMARY_OFF, page_buffer, FLASH_PAGE_SIZE);
```

Use `flash_safe_execute()` around erase/program operations because RP2040 runs
code from XIP flash.

## 7. Implement Slot Functions

Create `ota/ota_flash.c`.

```c
#include "ota_metadata.h"
#include "ota_flash_layout.h"

ota_slot_t get_active_slot(void) {
    ota_metadata_t m;
    ota_metadata_read(&m);
    return (ota_slot_t)m.active_slot;
}

ota_slot_t get_inactive_slot(void) {
    return get_active_slot() == OTA_SLOT_A ? OTA_SLOT_B : OTA_SLOT_A;
}

uint32_t get_slot_offset(ota_slot_t slot) {
    return slot == OTA_SLOT_A ? OTA_SLOT_A_OFFSET : OTA_SLOT_B_OFFSET;
}

uint32_t get_slot_address(ota_slot_t slot) {
    return slot == OTA_SLOT_A ? OTA_SLOT_A_ADDR : OTA_SLOT_B_ADDR;
}

uint32_t get_slot_size(ota_slot_t slot) {
    (void)slot;
    return OTA_SLOT_SIZE;
}
```

Add safety checks before every write:

```text
if target slot == active slot -> reject
if image size > slot size -> reject
if write offset + chunk size > slot boundary -> reject
```

This is one of the easiest parts to explain in your demo:

"The function `get_inactive_slot()` guarantees that the update target is the
slot that is not currently running."

## 8. Build The Local Release Server First

Create `server/server.py`.

Minimal server design:

```python
from pathlib import Path
from flask import Flask, abort, jsonify, request, send_file, render_template_string

app = Flask(__name__)
BASE = Path(__file__).resolve().parent
RELEASES = BASE / "releases"

deployment = {
    "requested": False,
    "version": None,
    "interrupt_percent": None,
}

device = {
    "device": "Pico-W-01",
    "firmware": "unknown",
    "slot": "unknown",
    "ota_state": "OFFLINE",
    "ip": None,
}

ota = {
    "state": "IDLE",
    "version": None,
    "progress": 0,
    "bytes_received": 0,
    "bytes_total": 0,
}

def release_versions():
    versions = set()
    for path in RELEASES.glob("firmware-*-slot-*.bin"):
        name = path.stem
        version = name.removeprefix("firmware-").split("-slot-")[0]
        versions.add(version)
    return sorted(versions)

@app.get("/")
def index():
    return render_template_string("""
    <h1>Pico W OTA Manager</h1>
    <pre id="status"></pre>
    <h2>Releases</h2>
    <div id="releases"></div>
    <script>
    async function refresh() {
      const status = await (await fetch('/api/status')).json();
      const ota = await (await fetch('/api/ota')).json();
      const releases = await (await fetch('/api/releases')).json();
      document.querySelector('#status').textContent =
        JSON.stringify({device: status, ota: ota}, null, 2);
      document.querySelector('#releases').innerHTML = releases.releases.map(v =>
        `<button onclick="deploy('${v}')">Deploy ${v}</button>`
      ).join('<br>');
    }
    async function deploy(version) {
      await fetch('/api/deploy', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({version})
      });
      refresh();
    }
    setInterval(refresh, 1000);
    refresh();
    </script>
    """)

@app.get("/api/releases")
def api_releases():
    return jsonify({"releases": release_versions()})

@app.post("/api/deploy")
def api_deploy():
    data = request.get_json(force=True)
    version = data["version"]
    if version not in release_versions():
        abort(404, "release not found")
    deployment.update({
        "requested": True,
        "version": version,
        "interrupt_percent": data.get("interrupt_percent"),
    })
    return jsonify(deployment)

@app.get("/api/deployment")
def api_deployment():
    slot = request.args.get("slot", "").lower()
    version = deployment["version"]
    if not deployment["requested"] or not version:
        return jsonify({"requested": False})
    filename = RELEASES / f"firmware-{version}-slot-{slot}.bin"
    if not filename.exists():
        abort(404, "slot-specific firmware not found")
    return jsonify({
        "requested": True,
        "version": version,
        "firmware_url": f"/firmware/{version}/slot-{slot}",
        "interrupt_percent": deployment["interrupt_percent"],
    })

@app.get("/firmware/<version>/<slot>")
def firmware(version, slot):
    filename = RELEASES / f"firmware-{version}-{slot}.bin"
    if not filename.exists():
        abort(404)
    return send_file(filename, mimetype="application/octet-stream")

@app.get("/api/status")
def api_status():
    return jsonify(device)

@app.post("/api/status")
def api_status_update():
    device.update(request.get_json(force=True))
    return jsonify(device)

@app.get("/api/ota")
def api_ota():
    return jsonify(ota)

@app.post("/api/ota")
def api_ota_update():
    ota.update(request.get_json(force=True))
    return jsonify(ota)

if __name__ == "__main__":
    RELEASES.mkdir(exist_ok=True)
    app.run(host="0.0.0.0", port=5000, debug=True)
```

Run it:

```powershell
cd E:\OTA_Demo\server
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install flask
python server.py
```

Find your laptop IP:

```powershell
ipconfig
```

Use that IP in the Pico firmware. The Pico cannot use `localhost`, because
`localhost` would mean the Pico itself, not your laptop.

## 9. Write The First Pico W Application

Before OTA, write a normal app that:

1. Initializes USB serial.
2. Prints firmware version.
3. Connects to Wi-Fi.
4. Posts status to the server.
5. Blinks the LED in a version-specific pattern.

Example `app/version.h`:

```c
#pragma once

#ifndef FW_VERSION_STRING
#define FW_VERSION_STRING "1.0.0"
#endif

#ifndef FW_VERSION_NUMBER
#define FW_VERSION_NUMBER 100
#endif

#ifndef FW_DEMO_BLINK_COUNT
#define FW_DEMO_BLINK_COUNT 1
#endif
```

Example `app/main.c` shape:

```c
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "version.h"
#include "ota_metadata.h"
#include <stdio.h>

static void blink_version_pattern(void) {
    for (int i = 0; i < FW_DEMO_BLINK_COUNT; ++i) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
        sleep_ms(120);
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
        sleep_ms(120);
    }
    sleep_ms(800);
}

int main(void) {
    stdio_init_all();
    sleep_ms(2000);

    printf("[APP] Firmware %s\n", FW_VERSION_STRING);

    ota_metadata_t metadata;
    ota_metadata_read(&metadata);
    printf("[APP] Slot %s\n", metadata.active_slot == OTA_SLOT_A ? "A" : "B");

    if (cyw43_arch_init()) {
        printf("[WIFI] init failed\n");
        return 1;
    }

    cyw43_arch_enable_sta_mode();
    printf("[WIFI] Connecting...\n");

    int rc = cyw43_arch_wifi_connect_timeout_ms(
        WIFI_SSID,
        WIFI_PASSWORD,
        CYW43_AUTH_WPA2_AES_PSK,
        30000
    );

    if (rc) {
        printf("[WIFI] connect failed\n");
    } else {
        printf("[WIFI] connected\n");
    }

    while (true) {
        blink_version_pattern();
        /* later: ota_manager_poll(); */
    }
}
```

Build:

```powershell
cmake -S . -B build -DPICO_BOARD=pico_w -DWIFI_SSID="YourWifi" -DWIFI_PASSWORD="YourPassword" -DOTA_SERVER_HOST="192.168.1.10"
cmake --build build
```

Pass condition:

```text
[APP] Firmware 1.0.0
[APP] Slot A
[WIFI] connected
```

## 10. Add Startup Self-Test

Create `app/self_test.c`.

The self-test should be simple and deterministic:

```c
#include <stdbool.h>
#include <stdio.h>

bool self_test_run(void) {
#ifdef FW_FORCE_SELFTEST_FAIL
    printf("[SELFTEST] Application FAIL\n");
    return false;
#else
    printf("[SELFTEST] System PASS\n");
    printf("[SELFTEST] Flash PASS\n");
    printf("[SELFTEST] Application PASS\n");
    return true;
#endif
}
```

Use it at startup:

```c
if (metadata.pending_slot == metadata.active_slot) {
    if (self_test_run()) {
        metadata.pending_slot = OTA_SLOT_NONE;
        metadata.state = OTA_IMAGE_CONFIRMED;
        ota_metadata_write(&metadata);
        printf("[BOOT] Firmware confirmed\n");
    } else {
        metadata.state = OTA_IMAGE_INVALID;
        metadata.active_slot = metadata.previous_slot;
        ota_metadata_write(&metadata);
        printf("[RECOVERY] Returning to previous firmware\n");
        watchdog_reboot(0, 0, 100);
    }
}
```

Build `4.0.0-bad` with:

```cmake
target_compile_definitions(app_slot_b PRIVATE FW_FORCE_SELFTEST_FAIL=1)
```

## 11. Implement Chunked OTA Download

Do not load the whole firmware into RAM.

Device-side flow:

```text
poll /api/deployment?slot=<inactive>
if requested:
  read version and firmware URL
  erase inactive slot
  stream HTTP response chunks
  write chunks to flash page buffer
  update progress
  mark metadata READY/PENDING_BOOT
  reboot
```

Use a small buffer:

```c
#define OTA_TRANSFER_BUFFER_SIZE 1024u
#define OTA_FLASH_PAGE_BUFFER_SIZE FLASH_PAGE_SIZE
```

Flash write detail:

- HTTP chunks may be any size.
- RP2040 flash programming is page-based.
- Accumulate bytes until one flash page is full.
- Program a page.
- At the end, pad the final page with `0xff` and program it.

Pseudo-code:

```c
while (http_read(buffer, sizeof(buffer), &bytes_read)) {
    if (interrupt_test_enabled && percent >= interrupt_percent) {
        mark_update_failed();
        return false;
    }

    ota_flash_write_stream(target_slot, buffer, bytes_read);
    received += bytes_read;
    progress = received * 100 / total;
    printf("[OTA] %u%%\n", progress);
    post_progress_to_server(progress, received, total);
}
```

After success:

```c
metadata.previous_slot = metadata.active_slot;
metadata.pending_slot = target_slot;
metadata.state = OTA_IMAGE_PENDING_BOOT;
metadata.target_version = downloaded_version;
metadata.image_size = received;
metadata.boot_attempts = 0;
ota_metadata_write(&metadata);
watchdog_reboot(0, 0, 100);
```

After failure:

```c
metadata.pending_slot = OTA_SLOT_NONE;
metadata.state = OTA_IMAGE_INVALID;
ota_metadata_write(&metadata);
printf("[OTA] Incomplete image rejected\n");
```

## 12. Implement Basic Image Validation

The SSBL should reject obvious bad images.

Minimum checks:

1. `image_size > 0`.
2. `image_size <= OTA_SLOT_SIZE`.
3. Initial stack pointer points into SRAM.
4. Reset handler points inside the selected slot.
5. Metadata says the image is `PENDING_BOOT` or `CONFIRMED`.

RP2040 SRAM range:

```text
0x20000000 to about 0x20042000
```

Validation pseudo-code:

```c
bool slot_image_basic_valid(ota_slot_t slot, uint32_t image_size) {
    uint32_t base = get_slot_address(slot);
    uint32_t *vectors = (uint32_t *)base;
    uint32_t initial_sp = vectors[0];
    uint32_t reset_handler = vectors[1];

    if (image_size == 0 || image_size > OTA_SLOT_SIZE) return false;
    if (initial_sp < 0x20000000u || initial_sp > 0x20042000u) return false;
    if (reset_handler < base || reset_handler >= base + OTA_SLOT_SIZE) return false;

    return true;
}
```

## 13. Implement The SSBL

The SSBL is a small bootloader. It should not connect to Wi-Fi. Its job is only:

1. Read metadata.
2. Decide the slot.
3. Validate the slot.
4. Jump to the app.

SSBL decision logic:

```text
if metadata is invalid:
  boot Slot A

if pending_slot exists and boot_attempts < max:
  increment boot_attempts
  write metadata
  boot pending_slot

else:
  boot active_slot

if chosen image invalid:
  mark chosen slot invalid
  boot previous confirmed slot
```

Jump-to-application shape:

```c
typedef void (*entry_fn_t)(void);

static void jump_to_slot(ota_slot_t slot) {
    uint32_t app_base = get_slot_address(slot);
    uint32_t *vectors = (uint32_t *)app_base;
    uint32_t initial_sp = vectors[0];
    uint32_t reset_handler = vectors[1];

    printf("[SSBL] Booting slot %s\n", slot == OTA_SLOT_A ? "A" : "B");
    sleep_ms(50);

    __disable_irq();

    /* Use the SDK/CMSIS vector-table register for your SDK version. */
    *((volatile uint32_t *)(PPB_BASE + M0PLUS_VTOR_OFFSET)) = app_base;

    __asm volatile ("msr msp, %0" :: "r" (initial_sp) : );
    ((entry_fn_t)reset_handler)();
}
```

Important:

- This code must match the Pico SDK headers you are using.
- If `PPB_BASE` or `M0PLUS_VTOR_OFFSET` is not visible, include the correct SDK
  hardware header or use the SDK's `scb_hw->vtor` style.
- Keep the SSBL small. Do not put OTA download logic in it.

## 14. Link Slot A And Slot B Correctly

Copy the SDK default linker script and change only the flash origin and length.

Concept for `linker/slot_a.ld`:

```ld
MEMORY
{
    FLASH(rx) : ORIGIN = 0x10022000, LENGTH = 0x000EF000
    RAM(rwx)  : ORIGIN = 0x20000000, LENGTH = 256k
}
```

Concept for `linker/slot_b.ld`:

```ld
MEMORY
{
    FLASH(rx) : ORIGIN = 0x10111000, LENGTH = 0x000EF000
    RAM(rwx)  : ORIGIN = 0x20000000, LENGTH = 256k
}
```

Do not use only these tiny snippets as full linker scripts. Use the official
Pico SDK default linker script as the base and change the `FLASH` memory region.

Build output names should make the target slot clear:

```text
server/releases/firmware-1.0.0-slot-a.bin
server/releases/firmware-1.0.0-slot-b.bin
server/releases/firmware-2.0.0-slot-a.bin
server/releases/firmware-2.0.0-slot-b.bin
server/releases/firmware-3.0.0-slot-a.bin
server/releases/firmware-3.0.0-slot-b.bin
server/releases/firmware-4.0.0-slot-a.bin
server/releases/firmware-4.0.0-slot-b.bin
```

## 15. First Installation

For development, the first installation can be two USB flashes:

1. Flash SSBL.
2. Flash initial app linked for Slot A.

This still satisfies the concept:

```text
FIRST INSTALLATION: USB
FUTURE UPDATES: Wi-Fi OTA
```

After the first install, do not use USB for version changes during the demo.

Expected startup:

```text
[SSBL] Starting
[SSBL] Active slot: A
[SSBL] Booting slot A
[APP] Firmware 1.0.0
[APP] Slot A
[WIFI] connected
```

## 16. Prepare Firmware Versions

Build visible differences:

```text
1.0.0 -> one LED blink
2.0.0 -> two LED blinks
3.0.0 -> three LED blinks
4.0.0-bad -> self-test fail
```

In CMake, compile the same source with different definitions:

```cmake
target_compile_definitions(app_v2_slot_b PRIVATE
    FW_VERSION_STRING="2.0.0"
    FW_VERSION_NUMBER=200
    FW_DEMO_BLINK_COUNT=2
)
```

For the bad release:

```cmake
target_compile_definitions(app_v4_bad_slot_b PRIVATE
    FW_VERSION_STRING="4.0.0-bad"
    FW_VERSION_NUMBER=400
    FW_DEMO_BLINK_COUNT=4
    FW_FORCE_SELFTEST_FAIL=1
)
```

## 17. Add Device Status Reporting

Minimum for the demo:

The Pico periodically posts JSON to the laptop server:

```json
{
  "device": "Pico-W-01",
  "firmware": "2.0.0",
  "slot": "B",
  "ota_state": "RUNNING",
  "wifi": true,
  "ip": "192.168.1.42"
}
```

The server exposes that through:

```text
GET /api/status
```

If your teacher strictly requires the API to live on the Pico itself, add a
small Pico HTTP server later with:

```text
GET /api/status
GET /api/ota
```

For demo reliability, implement server-side mirrored status first. Then add the
device HTTP server only after OTA is stable.

## 18. Exact Live Demo Procedure

### Before Class

1. Build all release binaries.
2. Copy them into `server/releases/`.
3. Start the server:

```powershell
cd E:\OTA_Demo\server
.\.venv\Scripts\Activate.ps1
python server.py
```

4. Open dashboard:

```text
http://localhost:5000
```

5. Find laptop IP:

```powershell
ipconfig
```

6. Open serial terminal at `115200` baud.
7. Boot Pico W and wait for:

```text
[APP] Firmware 1.0.0
[APP] Slot A
[WIFI] connected
```

### Demo A: Successful Update

Action:

```text
Dashboard -> Deploy 2.0.0
```

Say:

"Slot A is active, so the OTA manager writes the new image to Slot B."

Expected logs:

```text
[OTA] Update requested
[OTA] Target version: 2.0.0
[OTA] Active slot: A
[OTA] Inactive slot: B
[OTA] 25%
[OTA] 50%
[OTA] 75%
[OTA] 100%
[FLASH] Slot B written
[OTA] Pending boot: B
[SSBL] Booting slot B
[SELFTEST] System PASS
[BOOT] Firmware confirmed
[APP] Firmware 2.0.0
[APP] Slot B
```

Pass condition:

```text
Firmware 2.0.0, Slot B, two LED blinks
```

### Demo B: Interrupted Update

Action:

```text
Dashboard -> Deploy 3.0.0 with interrupt_percent = 50
```

Expected logs:

```text
[OTA] Target version: 3.0.0
[OTA] Active slot: B
[OTA] Inactive slot: A
[OTA] 50%
[OTA] SIMULATED NETWORK FAILURE
[OTA] Incomplete image rejected
[APP] Firmware 2.0.0
[APP] Slot B
```

Pass condition:

```text
Firmware is still 2.0.0. Slot B is still active.
```

### Demo C: Retry

Action:

```text
Dashboard -> Deploy 3.0.0 without interruption
```

Expected:

```text
[SSBL] Booting slot A
[BOOT] Firmware confirmed
[APP] Firmware 3.0.0
[APP] Slot A
```

Pass condition:

```text
Firmware 3.0.0, Slot A, three LED blinks
```

### Demo D: Bad Firmware Recovery

Action:

```text
Dashboard -> Deploy 4.0.0-bad
```

Expected:

```text
[SSBL] Booting slot B
[APP] Firmware 4.0.0-bad
[SELFTEST] Application FAIL
[RECOVERY] Marking Slot B invalid
[RECOVERY] Returning to previous firmware
[SSBL] Booting slot A
[APP] Firmware 3.0.0
[APP] Slot A
```

Pass condition:

```text
Bad firmware does not remain active.
Device returns to Firmware 3.0.0 in Slot A.
```

## 19. What To Say When Explaining The Code

Use this short explanation:

"The app polls the local server for deployment requests. When an update is
requested, it chooses the inactive slot, erases that slot, downloads the image in
chunks, and writes flash page by page. Then it writes metadata saying the new
slot is pending and reboots. The SSBL reads metadata after reset and boots the
pending slot only if the image looks valid. The new app must pass self-test
before it is confirmed. If self-test fails, metadata marks it invalid and the
SSBL returns to the previous confirmed slot."

## 20. Debugging Order

If something fails, debug in this order:

1. Serial output works.
2. Wi-Fi connects.
3. Server is reachable from another device on the same Wi-Fi.
4. Pico can fetch a small test text file.
5. Pico can write dummy data to inactive flash.
6. Metadata survives reboot.
7. SSBL can boot Slot A.
8. SSBL can boot Slot B.
9. OTA writes a full image.
10. Self-test confirms the image.
11. Rollback works.

Do not debug everything at once. Each step proves one layer.

## 21. Minimum Completion Checklist

You are demo-ready when these are true:

- Initial app boots from Slot A.
- Dashboard shows device status.
- Deploy `2.0.0` changes A -> B.
- Deploy interrupted `3.0.0` keeps `2.0.0` active.
- Retry `3.0.0` changes B -> A.
- Deploy bad `4.0.0` rolls back to `3.0.0`.
- Serial logs clearly show `[SSBL]`, `[OTA]`, `[FLASH]`, `[SELFTEST]`, and
  `[RECOVERY]`.
- You can explain the references in `docs/REFERENCES.md`.

