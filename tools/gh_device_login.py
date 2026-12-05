#!/usr/bin/env python3
"""GitHub device-flow login: prints a one-time code, then saves the token.

    python tools/gh_device_login.py
    # -> build/ghtoken  (git-ignored)

The token only has the scopes requested below (repo / workflow / read:org).
"""
from __future__ import annotations

import json
import pathlib
import time
import urllib.parse
import urllib.request

CLIENT_ID = "Iv1.b507a08c87ecfe98"   # GitHub CLI public client id
SCOPE = "repo read:org workflow"
ROOT = pathlib.Path(__file__).resolve().parent.parent
TOKEN_FILE = ROOT / "build" / "ghtoken"


def post(url: str, data: dict) -> dict:
    body = urllib.parse.urlencode(data).encode()
    req = urllib.request.Request(url, data=body, headers={
        "Accept": "application/json",
        "Content-Type": "application/x-www-form-urlencoded",
    })
    return json.loads(urllib.request.urlopen(req, timeout=30).read())


def api(token: str, path: str) -> dict:
    req = urllib.request.Request("https://api.github.com" + path, headers={
        "Authorization": f"Bearer {token}",
        "Accept": "application/vnd.github+json",
        "User-Agent": "wordcard",
    })
    return json.loads(urllib.request.urlopen(req, timeout=30).read())


def main() -> int:
    start = post("https://github.com/login/device/code",
                 {"client_id": CLIENT_ID, "scope": SCOPE})
    print("USER_CODE:", start["user_code"], flush=True)
    print("URL:", start["verification_uri"], flush=True)

    deadline = time.time() + start["expires_in"]
    interval = max(5, start.get("interval", 5))
    while time.time() < deadline:
        time.sleep(interval)
        try:
            res = post("https://github.com/login/oauth/access_token", {
                "client_id": CLIENT_ID,
                "device_code": start["device_code"],
                "grant_type": "urn:ietf:params:oauth:grant-type:device_code",
            })
        except Exception as e:  # noqa: BLE001
            print("poll error:", e, flush=True)
            continue
        if "access_token" in res:
            token = res["access_token"]
            TOKEN_FILE.parent.mkdir(parents=True, exist_ok=True)
            TOKEN_FILE.write_text(token + "\n", encoding="utf-8")
            user = api(token, "/user")
            print("AUTHORIZED as", user["login"], flush=True)
            print("token saved to", TOKEN_FILE, flush=True)
            return 0
        err = res.get("error")
        if err == "slow_down":
            interval += 5
        elif err != "authorization_pending":
            print("auth failed:", res, flush=True)
            return 1
        else:
            print("waiting...", flush=True)
    print("expired", flush=True)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
