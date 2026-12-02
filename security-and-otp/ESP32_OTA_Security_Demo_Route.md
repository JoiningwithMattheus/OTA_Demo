# ESP32 OTA Security Demo Route

## Runnable Demo Package

The runnable version of this plan is now prepared in this folder:

- `README.md` - full setup and run instructions
- `esp32_ota_demo/` - ESP-IDF firmware project
- `scripts/` - build, sign, serve, flash, and monitor helpers
- `docs/DEMO_RUNBOOK.md` - presenter checklist and live script
- `docs/SECURITY_DESIGN.md` - report-style design notes
- `docs/SERIAL_LOG_EXAMPLES.md` - backup logs for slides or screenshots
- `docs/TROUBLESHOOTING.md` - recovery guide

Start with `README.md`, then use `docs/DEMO_RUNBOOK.md` during the live presentation.

## Why This Route Is Better Than a Live eFuse Gamble

Your LilyGO T32 is a real board, not a simulation. Features such as Secure Boot provisioning and anti-rollback based on eFuses can be irreversible. If anything goes wrong live, the demo can die hard.

For class, you want:

- fast setup,
- easy recovery,
- repeatable outcomes,
- and simple explanations.

So the live demo should show OTA security behavior, not maximal irreversible provisioning.

## Demo Architecture

### Device side

- ESP32 on LilyGO T32
- two OTA partitions
- rollback enabled
- self-test logic in app startup
- serial output for every decision

### Update side

- simple HTTP or HTTPS server on your laptop or a local network
- signed firmware images
- one valid update
- one tampered update
- one validly signed but intentionally failing update

### Human-visible signals

Use at least one of:

- serial monitor logs,
- LED blink pattern,
- version string on boot,
- button-triggered self-test report.

If your specific T32 variant has no convenient onboard LED, serial logs are enough.

## Four-Demo Storyboard

## Demo 0 - Pre-class proof

Before class, test everything end to end at least twice.

Prepare:

- version 1 good image
- version 2 good image
- version 3 tampered or unsigned image
- version 4 validly signed but fails self-test

Record one backup video from your phone in case Wi-Fi or flashing behaves badly in class.

## Demo 1 - Show the trusted baseline

Start with version 1 running.

What to show on serial:

- app version
- chip revision
- active OTA partition
- current OTA image state
- whether self-test is required

What to say:

"This is the currently trusted firmware. The board is alive, and the security layer has a baseline to compare against."

## Demo 2 - Valid signed update succeeds

Trigger OTA from version 1 to version 2.

Expected story:

1. manifest or metadata accepted,
2. signature verification passes,
3. image downloads,
4. image hash matches,
5. boot partition is updated,
6. board reboots,
7. version 2 runs self-test,
8. app confirms validity,
9. version 2 becomes stable.

What to narrate:

- Authenticity: the device accepted this because it was signed by the right key.
- Integrity: the hash matched.
- Recovery logic: the new image is not fully trusted until it confirms health.

## Demo 3 - Tampered update is rejected

Trigger OTA using a modified image or mismatched signed metadata.

Expected story:

1. board receives update attempt,
2. verifier detects signature or hash mismatch,
3. update is rejected,
4. running firmware stays on version 2.

What to narrate:

"The server can send us bytes, but the board still decides what is trustworthy."

Best audience takeaway:

This is why HTTPS alone is not the whole story. Even if a server path is wrong or content is replaced, the device has its own trust rule.

## Demo 4 - Signed but broken update rolls back

Trigger OTA from version 2 to version 4, where version 4 is validly signed but intentionally fails self-test.

How to force failure safely:

- fail a boot-time self-test deliberately,
- or reboot before calling the validity-confirmation function,
- or have a build flag that simulates application startup failure.

Expected story:

1. update is accepted because authenticity and integrity are correct,
2. new app boots once,
3. self-test fails or confirmation never happens,
4. device reboots,
5. bootloader marks image bad or aborted,
6. previous valid firmware is restored.

What to narrate:

"A valid signature proves who approved the code. It does not prove that the code is healthy after boot. That is why rollback exists."

## Anti-Rollback: Recommended Class Treatment

Do not make anti-rollback the center of the live demo unless you already tested it on a spare board.

Safer approach:

- explain anti-rollback on slides,
- show logs or screenshots from a pre-tested run,
- say clearly that this uses irreversible chip state,
- and separate it from the main live story.

Good sentence to use:

"Rollback helps me recover from a broken update. Anti-rollback stops an attacker from pushing me back to an older vulnerable update."

## Suggested ESP-IDF Features To Mention

These are the most relevant concepts to mention in class:

- signed app verification for OTA
- rollback enable
- OTA partitioning
- `esp_ota_set_boot_partition()`
- `esp_ota_mark_app_valid_cancel_rollback()`
- `esp_ota_mark_app_invalid_rollback_and_reboot()`
- anti-rollback via security version and eFuse

If your ESP32 chip revision supports it and you have prepared safely:

- Secure Boot v2
- flash encryption

## Recommended On-Screen Serial Messages

Keep messages short and obvious:

```text
[BOOT] version=1.0.0 slot=ota_0 state=VALID
[OTA] checking metadata...
[OTA] signature OK
[OTA] hash OK
[OTA] switching boot partition to ota_1
[BOOT] version=2.0.0 slot=ota_1 state=PENDING_VERIFY
[SELFTEST] sensors OK, network OK
[SELFTEST] confirming firmware valid
```

For tampered update:

```text
[OTA] checking metadata...
[OTA] signature FAIL
[OTA] reject update, staying on current firmware
```

For rollback:

```text
[BOOT] version=4.0.0 slot=ota_0 state=PENDING_VERIFY
[SELFTEST] simulated failure
[SELFTEST] marking firmware invalid and requesting rollback
[BOOT] version=2.0.0 slot=ota_1 state=VALID
```

## Time Budget

If your full security section is about 15 minutes inside a group lecture:

- 3 min: theory framing
- 3 min: ESP32 building blocks
- 4 min: demo
- 3 min: Q&A
- 2 min: assignment or open questions

If you have more time:

- add anti-rollback and flash encryption discussion
- add one "what if the signing key is stolen?" question

## Pre-Class Checklist

- Board powers reliably from USB
- Correct serial port known
- Laptop hotspot or lab Wi-Fi tested
- OTA server tested from the board's network
- Images already built and named clearly
- Signed good image verified
- Tampered image verified to fail
- Broken image verified to roll back
- One backup phone video recorded
- One screenshot of good logs and one screenshot of rollback logs saved

## If Something Breaks In Class

### Network fails

Use your screenshots and explain the control flow. Do not improvise new provisioning steps.

### Board does not reconnect

Show the pre-recorded serial logs and continue the theory. The theory still stands.

### Update succeeds but rollback case misbehaves

Switch to explanation mode:

- explain `PENDING_VERIFY`,
- show the intended state transitions,
- mention that this path had been tested before class.

### Worst case

Do not get trapped doing long debugging live. A classroom demo should prove a point, not become a support session.

## Final Recommendation

Use the live demo to show:

- accepted signed update,
- rejected tampered update,
- automatic rollback after failed first boot.

Use slides to explain:

- Secure Boot v2,
- flash encryption,
- anti-rollback,
- and why production hardening is stronger than the classroom-safe route.

That gives you a demo that is technically honest, visually understandable, and much less likely to betray you in front of the room.

## Official References

- OTA docs: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html
- Secure Boot v2 docs: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/secure-boot-v2.html
- Flash encryption docs: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/flash-encryption.html
