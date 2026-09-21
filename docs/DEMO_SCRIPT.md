# Live Demo Script
## Scene 1: Device Online

Show serial terminal and dashboard.

Expected:

```text
Device: Pico-W-01
Firmware: 1.0.0
Slot: A
Status: RUNNING
```

Say:

"The first firmware was installed once over USB. From now on, updates will be
sent over Wi-Fi."

## Scene 2: Release V2

Show available releases on the server:

```text
1.0.0
2.0.0
3.0.0
4.0.0-bad
```

Action: click deploy for `2.0.0`.

Say:

"Because Slot A is active, the OTA manager selects Slot B as the inactive slot."

## Scene 3: Live OTA

Show serial logs:

```text
[OTA] Target version: 2.0.0
[OTA] Active slot: A
[OTA] Inactive slot: B
[OTA] 25%
[OTA] 50%
[OTA] 75%
[OTA] 100%
[FLASH] Slot B written
[OTA] Image READY
```

Say:

"The image is transferred in chunks. The device never stores the whole firmware
image in RAM."

## Scene 4: New Firmware

Expected after reboot:

```text
[SSBL] Pending slot: B
[SSBL] Booting slot B
[SELFTEST] PASS
[BOOT] Firmware confirmed
[APP] Firmware 2.0.0
[APP] Slot B
```

Say:

"Download alone is not enough. The new image is confirmed only after boot
validation passes."

## Scene 5: Interrupted Update

Enable interruption at 50 percent and deploy `3.0.0`.

Expected:

```text
[OTA] 50%
[OTA] SIMULATED NETWORK FAILURE
[OTA] Incomplete image rejected
[APP] Firmware 2.0.0
[APP] Slot B
```

Say:

"The incomplete image is ignored, so the device keeps running the previous
firmware."

## Scene 6: Retry

Disable interruption and deploy `3.0.0` again.

Expected:

```text
[SSBL] Booting slot A
[APP] Firmware 3.0.0
[APP] Slot A
```

Say:

"Retry works because the previous failed attempt did not destroy the active
firmware."

## Scene 7: Bad Firmware Recovery

Deploy `4.0.0-bad`.

Expected:

```text
[SELFTEST] FAIL
[RECOVERY] Marking pending slot invalid
[RECOVERY] Returning to previous firmware
[SSBL] Booting slot A
[APP] Firmware 3.0.0
```

Say:

"This rollback is for reliability, not security. It recovers from a bad
deployment."

## Scene 8: Architecture Summary

Show the architecture slide.

Say:

"The release server requests deployment. The Pico downloads over Wi-Fi, writes
only the inactive slot, records metadata, reboots, and lets the SSBL choose the
next image. If validation fails, metadata sends the device back to the previous
confirmed image."
