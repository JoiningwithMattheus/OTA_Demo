# Source Code Explanation Guide

Current status: no implementation source files were present in the workspace
when this document was created. This guide explains the intended source files
from the assignment and gives you a ready structure for your report or oral
presentation.

## System Overview

The OTA system has six main parts:

1. SSBL bootloader: runs after reset and decides which slot to boot.
2. Application: the normal firmware running the device behavior.
3. OTA manager: controls update state and high-level update flow.
4. Flash/slot manager: writes firmware only to the inactive slot.
5. Metadata manager: stores persistent boot and OTA state in flash.
6. Release server: laptop-side HTTP server that hosts firmware images.

## `bootloader/ssbl.c`

Purpose: select and start a firmware image after reset.

Key responsibilities:

- Print `[SSBL]` startup logs.
- Read OTA metadata from flash.
- Validate Slot A and Slot B before booting.
- Prefer `pending_slot` only when the image is complete and marked ready.
- Limit boot attempts for a pending image.
- Fall back to the previous confirmed firmware when validation fails.
- Jump to the selected application slot.

How to explain it:

The SSBL is the decision-maker. It does not download firmware. It only checks
metadata and basic image validity, then starts the safest available firmware.

## `bootloader/boot_metadata.c`

Purpose: provide bootloader-side access to the metadata record.

Key responsibilities:

- Load the metadata struct from its fixed flash address.
- Detect missing, erased, or corrupt metadata.
- Create a default metadata state when needed.
- Update boot attempts, active slot, pending slot, and invalid slot markers.

How to explain it:

The metadata is the communication contract between the running application and
the bootloader. The application writes "what should happen next"; the SSBL reads
that state during reset.

## `ota/ota_metadata.c`

Purpose: application-side metadata handling.

Important fields:

```c
typedef struct {
    uint32_t magic;
    uint32_t active_slot;
    uint32_t pending_slot;
    uint32_t previous_slot;
    uint32_t version;
    uint32_t image_size;
    uint32_t boot_attempts;
    uint32_t state;
    uint32_t crc_or_checksum;
} ota_metadata_t;
```

Suggested states:

```text
EMPTY -> DOWNLOADING -> READY -> PENDING_BOOT -> CONFIRMED
                                      |
                                      v
                                   INVALID
```

How to explain it:

Metadata makes the OTA process reset-safe. If power is lost, the SSBL can still
see whether an image was complete, pending, confirmed, or invalid.

## `ota/ota_flash.c`

Purpose: manage A/B slot addresses and flash writes.

Required functions:

```c
ota_slot_t get_active_slot(void);
ota_slot_t get_inactive_slot(void);
uint32_t get_slot_address(ota_slot_t slot);
uint32_t get_slot_size(ota_slot_t slot);
```

Key responsibilities:

- Keep all slot-selection logic in one place.
- Refuse to write outside slot boundaries.
- Refuse to write the active slot.
- Erase flash in sector-sized units.
- Program flash in page-sized units.
- Track bytes written and write progress.

How to explain it:

The active-slot protection is the core reliability feature. The device keeps
running from one slot while the update is written to the other slot.

## `ota/ota_network.c`

Purpose: communicate with the local release server over Wi-Fi/HTTP.

Key responsibilities:

- Connect to Wi-Fi using Pico W networking support.
- Query available releases and deployment state.
- Download firmware through a fixed-size buffer.
- Report download progress, bytes received, and transfer speed.
- Simulate deterministic interruption when test mode is enabled.

How to explain it:

The firmware image is streamed in chunks. This avoids storing the whole image in
RAM, which matters because Pico W has limited memory.

## `ota/ota_manager.c`

Purpose: implement the OTA state machine.

Expected state flow:

```text
IDLE
UPDATE_REQUESTED
PREPARING
DOWNLOADING
WRITING
READY
PENDING_BOOT
REBOOT
BOOT_VALIDATION
CONFIRMED or RECOVERY
```

Key responsibilities:

- Check whether the server has a requested deployment.
- Select the inactive slot.
- Mark metadata as `DOWNLOADING`.
- Download and write firmware.
- Mark metadata as `READY`.
- Request reboot with pending slot selected.
- Expose OTA progress through logs and `/api/ota`.

How to explain it:

The OTA manager is the coordinator. It does not know low-level flash details and
does not decide boot recovery by itself. It calls the network, flash, and
metadata modules.

## `app/main.c`

Purpose: start the normal firmware application.

Key responsibilities:

- Initialize serial logs.
- Print firmware version, build date, and active slot.
- Run startup self-test.
- Confirm boot if the firmware was pending and self-test passes.
- Mark firmware invalid and reboot if self-test fails.
- Start the Wi-Fi/device API loop.
- Blink LED with a version-specific pattern.

How to explain it:

The application proves the update worked by visibly changing version and LED
behavior. It also confirms to the bootloader that the new firmware is healthy.

## `app/version.h`

Purpose: compile-time firmware identity.

Expected constants:

```c
#define FW_VERSION_MAJOR 1
#define FW_VERSION_MINOR 0
#define FW_VERSION_PATCH 0
#define FW_VERSION_STRING "1.0.0"
#define FW_BUILD_DATE __DATE__
```

How to explain it:

Each release has a visible identity. The demo uses `1.0.0`, `2.0.0`, `3.0.0`,
and a bad `4.0.0` to prove that OTA actually changes the running firmware.

## `app/self_test.c`

Purpose: decide whether a newly booted image is healthy.

Key responsibilities:

- Check basic system startup.
- Check metadata access.
- Check flash boundaries.
- Optionally check network availability.
- Return pass/fail.
- Support one intentionally failing firmware build for rollback demo.

How to explain it:

OTA is not finished when bytes are downloaded. OTA is finished only after the
new firmware boots and confirms itself.

## `server/server.py`

Purpose: local release server and dashboard backend.

Expected endpoints:

```text
GET  /api/releases
GET  /api/device
GET  /api/status
GET  /api/ota
GET  /firmware/<version>
POST /api/deploy
```

Key responsibilities:

- List available firmware files in `server/releases/`.
- Accept a deployment request from the dashboard.
- Serve firmware binaries by version.
- Store current device status reported by the Pico W.
- Store OTA progress for the dashboard.
- Keep a small OTA history for the demo.

How to explain it:

The server is intentionally local and simple. It represents a miniature release
platform without adding cloud infrastructure.

## `server/web/`

Purpose: browser dashboard.

Key responsibilities:

- Show current firmware, slot, Wi-Fi state, and OTA state.
- Show available releases.
- Provide deploy buttons.
- Poll status/progress endpoints.
- Display success, interruption, and rollback visibly.

How to explain it:

The dashboard makes the hidden embedded process observable for an audience.

## Flash Layout To Explain

Fill exact addresses from the linker files when implementation is added:

```text
Flash start:       0x10000000
Bootloader/SSBL:   <from linker script>
Metadata:          <reserved sector address>
Slot A start:      <from linker script>
Slot B start:      <from linker script>
Slot size:         <computed from layout>
Max image size:    slot size minus image header/reserved bytes
```

Important rule:

Do not duplicate these addresses in many files. Put them in one shared header or
linker-generated config so bootloader and application agree.

## Viva-Style Short Explanation

"The system uses two firmware slots. If Slot A is running, OTA writes the new
image to Slot B. Metadata records that Slot B is ready and pending. After reset,
the SSBL reads metadata, validates Slot B, and boots it. The new firmware runs a
self-test. If it passes, it confirms itself. If it fails, metadata marks it
invalid and the SSBL returns to the previous confirmed slot."
