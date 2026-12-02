# ESP32 OTA Security Diagram Pack

These are concise diagrams you can paste into notes, redraw on slides, or turn into SmartArt in PowerPoint.

## 1. OTA Trust Flow

```text
Release team
   |
   v
Build -> Hash -> Sign manifest
   |
   v
Server / CDN / Mirror
   |
   v
ESP32 downloader
   |
   v
Verify signature + policy
   |
   v
Write inactive slot
   |
   v
Bootloader selects candidate
   |
   v
Trial boot -> Self-test -> Confirm
```

Use when explaining:

- trust path,
- why TLS is not enough,
- why the server is only one part of the story.

## 2. Security Layers

```text
Layer 1  Transport     HTTPS / TLS
Layer 2  Artifact      Signature / Hash / Manifest
Layer 3  Boot          Secure Boot / Image Verification
Layer 4  Recovery      Rollback / Trial Boot / Confirm
Layer 5  Storage       Flash Encryption / NVS Encryption
Layer 6  Operations    Key Management / Provisioning / Audit

An NVS Key (Non-Volatile Storage Key) is a 128-bit or 256-bit encryption key used to secure data stored in a device's flash memory, specifically within ESP32 IoT applications. It protects sensitive information like Wi-Fi credentials (SSID/passphrase) or security certificates by enabling XTS-AES encryption on dedicated nvs_keys partitions.
XTS-AES (XEX-based tweaked-codebook mode with ciphertext stealing) is the IEEE Standard (1619-2007) and NIST SP800-38E approved standard for encrypting data-at-rest on block-oriented storage devices. It is widely used for full-disk encryption (e.g., BitLocker, FileVault) because it offers robust security against unauthorized access while allowing random access to data sectors
```

Use when explaining:

- defense in depth,
- why security is not one feature,
- how to avoid repetition.

## 3. Threat Map

```text
Attacker type              Typical attack
---------------------------------------------------------
Network attacker           Modify, replay, redirect OTA
Server attacker            Replace hosted firmware
Flash attacker             Rewrite flash or extract data
Release attacker           Steal signing key or poison CI
Failure / accident         Power loss, crash, wrong target
```

Use when explaining:

- threat model,
- why different controls exist,
- why secure boot and rollback solve different problems.

## 4. Rollback vs Anti-Rollback

```text
Rollback
Broken new firmware?
    -> Return to last working image

Anti-rollback
Old signed vulnerable firmware?
    -> Reject it even if signature is valid
```

Use when explaining:

- the difference between availability and vulnerability defense.

## 5. ESP32 Responsibility Split

```text
ESP32 hardware      ROM boot path, eFuse, flash encryption support
Bootloader          App selection, image verification, rollback state
Application         Self-test, confirmation, error reporting
Team / operations   Key protection, signing policy, release review
Factory             Provisioning, debug lock, fuse strategy
```

Use when explaining:

- why the chip is only part of the system,
- why human process still matters.

## 6. OTA State Flow

```text
Download complete
    |
    v
ESP_OTA_IMG_NEW
    |
    v
First boot
    |
    v
ESP_OTA_IMG_PENDING_VERIFY
   / \
  /   \
Pass   Fail or reset
 |        |
 v        v
VALID   INVALID / ABORTED
```

Use when explaining:

- the first-boot trust model,
- why a valid image is not fully trusted immediately.

## 7. Production vs Demo

```text
Classroom demo
Signed OTA + rollback + visible logs

Production
Secure Boot + signed images + flash encryption
+ key management + interface lockdown + provisioning discipline

It is a security feature that prevents rootkits and malware from running before the operating system, gaining full control to the core system and potentially invisibility to antivirus software as a result.
With secure boot on: the bootloader is verified at boot time and if it doesn't match up with what it expects it prevents the system from booting potential malware.

Signed images (in a software context) are container or virtual machine images that use cryptographic signatures to prove their origin and ensure they haven't been tampered with. They serve as a tamper-evident seal, verifying that the image comes from a trusted publisher and its integrity remains intact from creation to deployment.

Flash encryption is a hardware-based security feature used to protect the firmware and data on a device’s external memory (like a SPI flash chip) from physical extraction, tampering, or reverse engineering.It is commonly implemented in Internet of Things (IoT) chips, such as the Espressif ESP32 series, to ensure that the code running on your connected device remains private and secure.


```

Use when explaining:

- why you chose a safe demo route on the LilyGO T32,
- why live eFuse provisioning is not the center of the presentation.
