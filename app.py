"""
app.py — Smart Appliance Energy Monitor Backend
Run: python app.py
Requires: pip install flask flask-cors pyserial
"""

import serial, serial.tools.list_ports, threading, time, json, re
from flask import Flask, jsonify
from flask_cors import CORS

app = Flask(__name__)
CORS(app)

# ── Serial config ──────────────────────────────────────────────────────────────
BAUD_RATE = 9600
TIMEOUT   = 2

# Latest parsed data
data_lock = threading.Lock()
latest = {
    "total": 0.0,
    "ac":    0.0,
    "fridge":0.0,
    "washer":0.0,
    "micro": 0.0,
    "lights":0.0,
    "connected": False
}

def find_arduino():
    """Auto-detect Arduino serial port."""
    ports = serial.tools.list_ports.comports()
    for p in ports:
        if any(k in p.description.lower() for k in ["arduino","ch340","cp210","usb serial","ftdi"]):
            return p.device
    # Fallback: return first available port
    return ports[0].device if ports else None

def parse_line(line: str):
    """
    Expected format:
    TOTAL:3.42,AC:1.80,FRIDGE:0.50,WASHER:0.00,MICRO:0.90,LIGHTS:0.22
    """
    d = {}
    for token in line.strip().split(","):
        if ":" in token:
            key, val = token.split(":", 1)
            try:
                d[key.strip().lower()] = float(val.strip())
            except ValueError:
                pass
    return d

def serial_reader():
    """Background thread: read Arduino serial, keep latest dict updated."""
    port = find_arduino()
    if not port:
        print("No Arduino found — serving simulation data")
        simulate()
        return

    print(f"Opening {port} @ {BAUD_RATE} baud")
    while True:
        try:
            with serial.Serial(port, BAUD_RATE, timeout=TIMEOUT) as ser:
                with data_lock:
                    latest["connected"] = True
                while True:
                    raw = ser.readline().decode("utf-8", errors="ignore")
                    parsed = parse_line(raw)
                    if parsed:
                        with data_lock:
                            latest.update(parsed)
                            latest["connected"] = True
        except Exception as e:
            print(f"Serial error: {e} — retrying in 3s")
            with data_lock:
                latest["connected"] = False
            time.sleep(3)

def simulate():
    """Fallback simulation when no Arduino connected."""
    import math
    t = 0
    while True:
        t += 0.05
        ac     = 1.50 + math.sin(t * 0.1) * 0.15
        fridge = 0.15 + math.sin(t * 0.3) * 0.02
        washer = 0.0
        micro  = 0.0
        lights = 0.04 + math.sin(t * 0.5) * 0.003
        total  = ac + fridge + washer + micro + lights
        with data_lock:
            latest.update({"total": round(total,2), "ac": round(ac,2),
                           "fridge": round(fridge,2), "washer": round(washer,2),
                           "micro": round(micro,2), "lights": round(lights,2),
                           "connected": False})
        time.sleep(1)

# ── Routes ─────────────────────────────────────────────────────────────────────
@app.route("/data")
def get_data():
    with data_lock:
        return jsonify(dict(latest))

@app.route("/status")
def status():
    return jsonify({"status": "ok"})

# ── Main ───────────────────────────────────────────────────────────────────────
if __name__ == "__main__":
    t = threading.Thread(target=serial_reader, daemon=True)
    t.start()
    print("Flask server running on http://localhost:5000")
    app.run(host="0.0.0.0", port=5000, debug=False)
