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