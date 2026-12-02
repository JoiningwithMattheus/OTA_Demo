# References And Provenance

This file records the sources used for the OTA demo design and the parts of the implementation they justify. Use it in your report to show that the
architecture is based on official or relevant technical documentation.

## Primary References

| Topic | Source | Used For |
|---|---|---|
| Pico W hardware | Raspberry Pi Pico-series documentation: https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html | Confirms Pico W is RP2040-based, has Wi-Fi, and has 2 MB onboard flash. |
| Pico SDK setup | Raspberry Pi C/C++ SDK documentation: https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html | Build process, `PICO_BOARD=pico_w`, SDK/examples source, and first USB flashing workflow. |
| Flash erase/program | Pico SDK hardware flash API: https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#hardware_flash | Safe use of flash erase/program functions, XIP constraints, sector/page programming concerns. |
| Pico W networking | Pico SDK networking API: https://www.raspberrypi.com/documentation/pico-sdk/networking.html#pico_cyw43_arch | Use of CYW43 Wi-Fi driver integration and lwIP TCP/IP stack. |
| HTTP client model | lwIP HTTP client documentation: https://www.nongnu.org/lwip/2_1_x/group__httpc.html | Streaming/callback-based HTTP transfer design for chunked firmware download. |
| Local release server | Flask quickstart: https://flask.palletsprojects.com/en/stable/quickstart/ | Local HTTP endpoints such as `GET /api/releases` and `POST /api/deploy`. |

## What Came From The Project Brief

The following requirements came from the project assignment text supplied in the chat:

- A/B firmware slots.
- SSBL boot selection.
- Persistent OTA metadata.
- Chunked firmware transfer.
- Startup self-test and boot confirmation.
- Interrupted-transfer demonstration.
- Rollback after failed validation.
- Local release server and dashboard.
- Demo scenes from initial firmware through recovery.

## What Is Original Project Design

The following design choices are prepared specifically for this demo:

- The metadata state names: `EMPTY`, `ACTIVE`, `DOWNLOADING`, `READY`,
  `PENDING_BOOT`, `CONFIRMED`, `INVALID`.
- The deterministic demo cases: successful update, interrupted update, retry,
  bad firmware rollback, and repeated slot switching.
- The suggested module boundaries in `bootloader/`, `app/`, `ota/`, and
  `server/`.
- The explanation structure in `docs/SOURCE_CODE_EXPLANATION.md`.

## Important Citation Notes

- The official Raspberry Pi documentation should be cited for hardware facts,
  SDK build setup, Pico W Wi-Fi support, and flash programming constraints.
- The lwIP documentation should be cited for HTTP client behavior if the
  device implementation uses lwIP callbacks.
- The Flask documentation should be cited only for the laptop-side release
  server implementation.
- Do not claim this project implements production OTA security. The assignment
  explicitly excludes signatures, secure boot, encryption, authentication,
  authorization, and anti-rollback security.

## Suggested Report Bibliography Entries

```bibtex
@misc{raspberrypi_pico_series,
  author = {{Raspberry Pi Ltd}},
  title = {{Raspberry Pi Pico-series Documentation}},
  howpublished = {\url{https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html}},
  note = {Accessed 2026-08-26}
}

@misc{raspberrypi_pico_sdk,
  author = {{Raspberry Pi Ltd}},
  title = {{Raspberry Pi Pico C/C++ SDK Documentation}},
  howpublished = {\url{https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html}},
  note = {Accessed 2026-08-26}
}

@misc{raspberrypi_hardware_flash,
  author = {{Raspberry Pi Ltd}},
  title = {{Pico SDK Hardware Flash API}},
  howpublished = {\url{https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#hardware_flash}},
  note = {Accessed 2026-08-26}
}

@misc{raspberrypi_networking,
  author = {{Raspberry Pi Ltd}},
  title = {{Pico SDK Networking Libraries}},
  howpublished = {\url{https://www.raspberrypi.com/documentation/pico-sdk/networking.html#pico_cyw43_arch}},
  note = {Accessed 2026-08-26}
}

@misc{lwip_http_client,
  author = {{lwIP Project}},
  title = {{HTTP Client}},
  howpublished = {\url{https://www.nongnu.org/lwip/2_1_x/group__httpc.html}},
  note = {Accessed 2026-08-26}
}

@misc{flask_quickstart,
  author = {{Pallets Projects}},
  title = {{Flask Quickstart}},
  howpublished = {\url{https://flask.palletsprojects.com/en/stable/quickstart/}},
  note = {Accessed 2026-08-26}
}
```
