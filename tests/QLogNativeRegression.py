#!/usr/bin/env python3
"""Exercise the QLog process against a fresh profile and verify its native database."""

import json
import os
import re
from pathlib import Path
import socket
import sqlite3
import stat
import subprocess
import sys
import tempfile
import time
import uuid


def exercise(executable, profile):
    env = dict(os.environ, XDG_DATA_HOME=str(profile / "data"),
               XDG_CONFIG_HOME=str(profile / "config"),
               XDG_RUNTIME_DIR=str(profile / "runtime"), QT_QPA_PLATFORM="offscreen",
               QT_LOGGING_RULES="qlog.*.debug=false")
    runtime = Path(env["XDG_RUNTIME_DIR"])
    runtime.mkdir(mode=0o700)
    directory = Path(env["XDG_DATA_HOME"]) / "MadModem" / "QLog-MadModem"
    endpoint = directory / "local-endpoint-v1.json"
    log = profile / "qlog.log"

    def start():
        with log.open("ab") as output:
            process = subprocess.Popen([executable], env=env, stdout=output, stderr=output)
        deadline = time.monotonic() + 15
        while not endpoint.exists() and process.poll() is None and time.monotonic() < deadline:
            time.sleep(0.05)
        if not endpoint.exists() or process.poll() is not None:
            process.kill()
            raise RuntimeError(f"QLog start failed\n{log.read_text(errors='replace')}")
        assert stat.S_IMODE(endpoint.stat().st_mode) == 0o600
        return process

    def stop(process):
        process.terminate()
        process.wait(timeout=10)
        endpoint.unlink(missing_ok=True)

    def request(operation, authenticated=True, **payload):
        ep = json.loads(endpoint.read_bytes())
        token = ep["token"] if authenticated else "incorrect"
        with socket.create_connection(("127.0.0.1", ep["port"]), timeout=8) as sock:
            sock.sendall(json.dumps(dict(operation=operation, token=token, **payload)).encode() + b"\n")
            with sock.makefile("rb") as response:
                result = [json.loads(line) for line in response]
        assert result
        return result

    engine = start()
    records = []
    try:
        empty = request("snapshot")
        assert len(empty) == 1 and empty[0]["ok"], empty
        assert request("open", authenticated=False)[0].get("error")
        revision = empty[0]["revision"]
        for mode, callsign in (("FT8", "K1ABC"), ("FT4", "I1ABC"), ("CW", "G3XYZ"), ("RTTY", "DL1XYZ")):
            record = {
                "call": callsign, "band": "20m", "mode": mode, "station_callsign": "IZ6NNH",
                "start": "2026-01-15T13:27:02Z", "end": "2026-01-15T13:27:59Z",
                "gridsquare": "FN42", "freq": "14.080", "rst_sent": "599", "rst_rcvd": "579",
                "extra": {"APP_MADMODEM_QSO_ID": str(uuid.uuid4()), "STX": "17", "SRX_STRING": "ABC"},
            }
            records.append(record)
            first = request("append", record=record, revision=revision)[0]
            retry = request("append", record=record)[0]
            assert first.get("count") == 1 and retry.get("count") == 0, (first, retry)
            assert first["committed"]["call"] == callsign and first["committed"]["mode"] == mode
            assert first["revision"] != revision
            revision = first["revision"]
        snapshot = request("snapshot")
        assert snapshot[-1]["ok"] and snapshot[-1]["revision"] != empty[-1]["revision"]
        assert {row["row"]["mode"] for row in snapshot[:-1]} == {"FT8", "FT4", "CW", "RTTY"}
        assert {row["row"]["start"] for row in snapshot[:-1]} == {"2026-01-15T13:27:02Z"}
        assert all(row["row"]["extra"]["DXCC"] for row in snapshot[:-1])
        assert len(request("snapshot", revision=snapshot[-1]["revision"])) == 1
        with sqlite3.connect(directory / "qlog.db") as database:
            row = database.execute(
                "SELECT mode, submode, stx, srx_string FROM contacts WHERE callsign='I1ABC'"
            ).fetchone()
            assert row == ("MFSK", "FT4", 17, "ABC"), row
            database.create_function("regexp", 2, lambda pattern, value: bool(re.search(pattern, value or "")))
            database.execute("UPDATE contacts SET comment='edited' WHERE callsign='I1ABC'")
        updated = request("snapshot", revision=snapshot[-1]["revision"])
        assert updated[-1]["revision"] != snapshot[-1]["revision"]
        assert any(entry["row"]["comment"] == "edited" for entry in updated[:-1])
        assert request("open") == [{"ok": True}]
        assert engine.poll() is None
    finally:
        stop(engine)

    engine = start()
    try:
        assert request("append", record=records[0])[0]["count"] == 0
        assert len(request("snapshot")) == 5
        assert not list(profile.rglob("*.adi"))
        assert not list(profile.rglob("*.adif"))
    finally:
        stop(engine)
    print("QLog headless startup, native logbook opening, FT4/FT8/CW/RTTY, restart, revisions and SQLite verified")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="madmodem-qlog-test-") as root:
        exercise(sys.argv[1], Path(root))
