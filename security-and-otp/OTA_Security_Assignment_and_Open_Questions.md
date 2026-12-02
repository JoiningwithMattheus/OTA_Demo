# OTA Security Questions and Answers - Instructor Key

Do not distribute this full answer key to students. Use the separate student-facing question sheet if you want to reduce generic AI-generated answers.

These questions are designed to be answered with evidence from the demo, code, logs, or a concrete scenario. They avoid pure definition-only prompts where a generic answer is enough.

## 1. Basic Concept

**Q1. In one sentence, what decision is the ESP32 making during secure OTA?**

**Answer:** It is deciding whether downloaded firmware is authentic, unchanged, intended for this device, safe to try, and healthy enough to keep after boot.

## 2. Basic Concept

**Q2. Why is "downloading firmware" not the same as "trusting firmware"?**

**Answer:** Downloading only means bytes arrived from a source. Trusting means the device has verified signed metadata, checked the downloaded image hash, confirmed policy fields such as product and security version, and only then allowed the image to boot.

## 3. Demo Evidence

**Q3. In the successful `good` case, which monitor lines prove that the update was accepted for cryptographic reasons?**

**Answer:** The important lines are `signature OK` and `hash OK`. `signature OK` proves the manifest payload matched the trusted public key, and `hash OK` proves the downloaded firmware bytes matched the SHA-256 value inside the signed manifest.

## 4. Demo Evidence

**Q4. In the successful `good` case, which monitor lines prove that the new firmware actually booted?**

**Answer:** The boot report after reboot shows `app_version=2.0.0`, `partition=ota_1`, and initially `ota_state=PENDING_VERIFY`. That proves the bootloader loaded the OTA image from the inactive slot.

## 5. Code Reading

**Q5. In `app_main.c`, what does the `good` command actually do?**

**Answer:** It builds the URL for `manifest_v2_good.json` using the configured server base URL, then calls `ota_demo_start_from_manifest_url(url)`. So the serial command is only the trigger; the security logic is in `ota_demo.c`.

## 6. Code Reading

**Q6. Why does `ota_demo_start_from_manifest_url()` verify the manifest before downloading and installing the firmware image?**

**Answer:** Because the manifest contains the trusted install policy: firmware URL, size, hash, product, channel, key ID, and security version. If the manifest is not authentic or violates policy, the device should reject early and avoid treating the firmware URL or hash as trustworthy.

## 7. Code Reading

**Q7. What does `http_get_to_buffer()` protect against with `MANIFEST_MAX_BYTES`?**

**Answer:** It limits how much manifest data the device will allocate and read. This reduces the risk of memory exhaustion or oversized malicious metadata on a small microcontroller.

## 8. Crypto Reasoning

**Q8. Why is the image hash inside the signed manifest instead of being trusted from a separate unsigned file?**

**Answer:** If the hash were unsigned, an attacker who replaced the firmware could also replace the hash. Putting the hash inside the signed manifest binds the approved metadata to the exact firmware bytes.

## 9. Crypto Reasoning

**Q9. Does Base64 make the manifest secure? Explain using this project.**

**Answer:** No. Base64 is only text packaging. In this project, the payload and signature are Base64-encoded so they fit cleanly inside JSON. Security comes from ECDSA signature verification and SHA-256 hash comparison, not from Base64.

## 10. Debugging Scenario

**Q10. The ESP32 prints `manifest download failed: ESP_ERR_HTTP_CONNECT`. Name two likely causes in this demo setup.**

**Answer:** The Python HTTP server may not be running or may be running on the wrong port. Another likely cause is that `DEMO_SERVER_BASE_URL` points to the wrong laptop IP or port, or Windows Firewall blocks the ESP32 from reaching the laptop.

## 11. Debugging Scenario

**Q11. The browser opens `http://145.76.81.106:8001/`, but the ESP32 still cannot connect. What should you check next?**

**Answer:** Check that the ESP32 is on the same Wi-Fi network, has an IP address in the same subnet, and that Windows Firewall allows inbound access to the Python server port from other devices, not only from the laptop itself.

## 12. Tamper Case

**Q12. In the `tamper` case, why can the manifest signature pass while the update is still rejected?**

**Answer:** The manifest is genuine, so its signature passes. But the manifest points to a tampered firmware file whose bytes no longer match the signed SHA-256 hash. The hash check fails, so the device rejects the image.

## 13. Tamper Case

**Q13. Which code behavior stops a tampered image from being used after the hash fails?**

**Answer:** The code compares `actual_hash` with `expected_hash`. If they differ, it prints `hash FAIL`, calls `esp_ota_abort(ota_handle)`, and returns an error instead of calling `esp_ota_set_boot_partition()`.

## 14. Rollback Case

**Q14. Why is a signed and hash-correct firmware still not automatically trusted forever after first boot?**

**Answer:** Signature and hash prove authorization and integrity, not runtime health. A release can be correctly signed but still crash or fail hardware checks. That is why ESP-IDF starts new OTA images in a trial state and the app must confirm itself valid.

## 15. Rollback Case

**Q15. What does `PENDING_VERIFY` mean in this demo?**

**Answer:** It means the bootloader has booted a newly selected OTA image, but the application has not yet confirmed that it is healthy. The app must call `esp_ota_mark_app_valid_cancel_rollback()` or the system can roll back.

## 16. Design Judgment

**Q16. If another team says "HTTPS is enough for OTA security," how would you respond?**

**Answer:** HTTPS protects the transport connection, but it does not fully protect firmware trust. Firmware may be cached, mirrored, served by a compromised server, or checked later from flash. A signed manifest lets the device verify the update artifact itself, independent of the transport path.

## 17. Design Judgment

**Q17. Why does the manifest include `product` and `channel` fields?**

**Answer:** They prevent a valid update for one target or release stream from being accepted by another. A firmware can be authentic but still wrong for this board, product, classroom channel, or production channel.

## 18. Design Judgment

**Q18. Why does the demo use a classroom software security version instead of burning ESP32 anti-rollback eFuses live?**

**Answer:** eFuse anti-rollback is closer to production but is irreversible and risky for a classroom demo. The software security floor demonstrates the concept while keeping the board recoverable.

## 19. Applied Scenario

**Q19. Suppose `firmware_v2.bin` is copied to the server correctly, but the manifest was generated with URL `http://145.76.81.106:8000/firmware_v2.bin` while the server is on port `8001`. What happens?**

**Answer:** The manifest signature can still pass because the URL is part of the signed payload. But the ESP32 will try to download the firmware from port `8000`, not `8001`, and the firmware download will fail or hit the wrong service.

## 20. Applied Scenario

**Q20. Suppose a student changes `firmware_v2.bin` manually after `manifest_v2_good.json` was generated. What happens during OTA?**

**Answer:** The manifest signature still passes because the manifest did not change. But the firmware hash no longer matches the signed `image.sha256`, so the device prints `hash FAIL`, aborts the OTA handle, and stays on the current firmware.

## 21. Applied Scenario

**Q21. If the signing private key is stolen, which checks in this demo still help and which do not?**

**Answer:** Hash checks still detect accidental corruption or server-file mismatch, but they do not stop an attacker who can sign a malicious manifest with a matching malicious hash. Product and security-version policy may limit some mistakes, but key theft requires key revocation, rotation, protected release infrastructure, and possibly a firmware update that changes trust anchors.

## 22. Applied Scenario

**Q22. If power is lost halfway through `esp_ota_write()`, why should the device not be permanently bricked?**

**Answer:** The current firmware remains in the active slot while the new image is written to the inactive slot. Unless the OTA process completes and the boot partition is changed, the bootloader can continue booting the previously valid image.

## 23. Code Modification

**Q23. If you wanted to add a `board_revision` field to the manifest, where would the device-side checks belong?**

**Answer:** The field should be parsed in `parse_payload_json()` and checked in `validate_manifest_policy()`. It should be part of the signed payload so an attacker cannot change the target revision without invalidating the manifest signature.

## 24. Code Modification

**Q24. If you wanted to reject images larger than 1 MB even though the partition is larger, where would you add that policy?**

**Answer:** Add it in `validate_manifest_policy()` before downloading the firmware. That way the device rejects the manifest based on signed metadata before spending time and flash writes on a too-large image.

## 25. Comparison

**Q25. Compare `esp_ota_abort()` and rollback in this demo.**

**Answer:** `esp_ota_abort()` is used before the new image becomes a boot candidate, such as when download or hash verification fails. Rollback happens after a new image has already been selected and booted, but the app fails to confirm healthy operation.

## 26. Short Explanation

**Q26. Why does the ESP32 write to the inactive slot instead of overwriting the running firmware directly?**

**Answer:** Writing to the inactive slot keeps the currently working firmware available. If download, verification, power, or first boot fails, the device still has a known-good image to continue from.

## 27. Oral Defense

**Q27. Show one line from the code that proves the ESP32 makes the trust decision locally, not the server.**

**Answer:** Good examples are `verify_payload_signature(...)`, `memcmp(actual_hash, expected_hash, SHA256_BYTES)`, or `esp_ota_set_boot_partition(update_partition)`. The server only hosts files; these local device checks decide whether the update is accepted.

## 28. Oral Defense

**Q28. Explain the difference between "approved release" and "healthy boot" using this demo.**

**Answer:** An approved release passes manifest signature and image hash checks. A healthy boot is proven later by the application self-test. The `broken` case shows the difference: it can be signed and hash-correct, but if self-test fails, rollback rejects it after boot.

## 29. Hard Design Question

**Q29. Can a device fully prevent rollback attacks without eFuse, secure element, TPM, or any trusted monotonic storage?**

**Answer:** Not fully. It can store a software security floor in normal flash or NVS, but an attacker with enough write access may restore old storage. Strong rollback protection needs some state that attackers cannot freely decrease, such as eFuse, secure element storage, or another trusted monotonic counter.

## 30. Hard Design Question

**Q30. Why might supporting many signature algorithms in a bootloader be risky?**

**Answer:** More algorithms and parser paths increase code size and attack surface. Flexibility helps migration, but a small bootloader should minimize complexity. A safer design is to support a small, well-reviewed set and plan explicit key or algorithm migration.

## 31. Hard Design Question

**Q31. What evidence should a release pipeline store so a suspicious update can be audited later?**

**Answer:** It should store the source commit, build logs, build environment, firmware hash, manifest payload, signature, signing key ID, approver identity, timestamp, and publication destination. Without that evidence, it is hard to tell whether a suspicious firmware was built legitimately or injected later.

## 32. Hard Design Question

**Q32. Why is protecting the signing process as important as verifying signatures on the ESP32?**

**Answer:** The ESP32 trusts anything signed by the accepted key. If an attacker compromises the private key or CI/CD signing step, they can produce firmware that passes device-side verification. Signatures are only as trustworthy as the process that controls the private key.
