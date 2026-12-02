from pathlib import Path

from flask import Flask, jsonify, send_file

app = Flask(__name__)

# !!! Always resolve relative to this Python file,
# so the script works regardless of the current PowerShell folder.

PROJECT_ROOT = Path(__file__).resolve().parent.parent
FIRMWARE = PROJECT_ROOT / "build" / "app_slot_b.bin"

VERSION = "2.0.0"


@app.get("/")
def index():
    if not FIRMWARE.exists():
        return jsonify(
            status="error",
            message="Firmware file not found",
            expected_path=str(FIRMWARE),
        ), 404

    return jsonify(
        status="ok",
        firmware_version=VERSION,
        firmware_file="app_slot_b.bin",
        size=FIRMWARE.stat().st_size,
    )


@app.get("/firmware.bin")
def firmware():
    if not FIRMWARE.exists():
        return jsonify(
            status="error",
            message="Firmware file not found",
            expected_path=str(FIRMWARE),
        ), 404

    return send_file(
        FIRMWARE,
        mimetype="application/octet-stream",
        as_attachment=False,
        download_name="firmware.bin",
    )


if __name__ == "__main__":
    print(f"Firmware: {FIRMWARE}")

    if FIRMWARE.exists():
        print(f"Size:     {FIRMWARE.stat().st_size} bytes")
    else:
        print("ERROR:    Firmware file does not exist yet.")

    print("Server:   http://0.0.0.0:5000")

    app.run(
        host="0.0.0.0",
        port=5000,
        debug=False,
    )