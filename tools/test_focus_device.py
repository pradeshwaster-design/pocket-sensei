"""Exercise focus endpoints on a 0.4.0 device. Requires --run to change device state."""
import argparse
import json
import time
import urllib.error
import urllib.request


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", help="Device URL, for example http://pocket-sensei.local")
    parser.add_argument("--run", action="store_true", help="Allow temporary timer and alarm changes")
    args = parser.parse_args()
    base = args.base.rstrip("/")

    def request(path, body=None, expected=200):
        data = None if body is None else json.dumps(body).encode()
        req = urllib.request.Request(base + path, data=data, headers={"Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=12) as response:
                status, raw = response.status, response.read()
        except urllib.error.HTTPError as error:
            status, raw = error.code, error.read()
        if status != expected:
            raise AssertionError(f"{path}: expected HTTP {expected}, got {status}: {raw[:200]!r}")
        return json.loads(raw)

    status = request("/api/status")
    print(f"Firmware {status.get('fw')}; Wi-Fi connected: {status.get('wifi', {}).get('connected')}")
    if not args.run:
        print("Read-only check complete. Use --run to exercise timer and alarm controls.")
        return
    if status.get("fw") != "0.4.0" or "timer" not in status:
        raise RuntimeError("Run only on the 0.4.0 focus build")
    timer = status["timer"]
    if timer["status"] != "idle" or timer.get("alarmRinging"):
        raise RuntimeError("Timer or alarm is active. Leave it unchanged and try later.")
    started = False
    alarm_id = None
    label = "FT" + format(int(time.time()) & 0xFFFFFF, "06x")

    def action(name, **kwargs):
        return request("/api/timer", {"action": name, **kwargs})["timer"]

    try:
        t = action("start", mode="pomodoro")
        started = True
        assert t["status"] == "running" and t["phase"] == "work"
        assert action("pause")["status"] == "paused"
        assert action("resume")["status"] == "running"
        assert action("hide")["status"] == "running"
        assert action("show")["status"] == "running"
        assert action("skip")["phase"] in ("short_break", "long_break")
        assert action("reset")["status"] == "idle"
        started = False
        request("/api/timer", {"action": "config", "workMin": -1}, expected=400)
        print("PASS timer start, pause, resume, hide, show, skip, reset and validation")

        alarms = request("/api/alarms")["alarms"]
        if len(alarms) >= 4:
            print("SKIP alarm test: all alarm slots are occupied")
            return
        alarm_id = request("/api/alarms", {"hour": 12, "minute": 0, "daysMask": 62,
                                           "label": label, "enabled": False})["id"]
        assert request("/api/alarms/test", {"id": alarm_id})["ringing"]
        assert action("dismiss")["alarmRinging"] is False
        print("PASS alarm create, test and dismiss")
    finally:
        if started:
            action("reset")
        if alarm_id is not None:
            alarms = request("/api/alarms")["alarms"]
            own = next((a for a in alarms if a["id"] == alarm_id and a["label"] == label), None)
            if own:
                current = request("/api/timer")["timer"]
                if current.get("alarmRinging") and current.get("alarmId") == alarm_id:
                    action("dismiss")
                request("/api/alarms/delete", {"id": alarm_id})


if __name__ == "__main__":
    main()
