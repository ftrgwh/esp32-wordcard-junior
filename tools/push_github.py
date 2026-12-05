#!/usr/bin/env python3
"""Create the GitHub repo (if needed) and push main + tags with a PAT.

    # 1) 一次性准备：把 PAT 写进 build/pat.txt（文件不会被提交）
    # 2) 运行：
    python tools/push_github.py

Token 需要 classic PAT 的 `repo` 权限（fine-grained 也行，需 Contents: RW
+ Administration: RW 才能建仓库）。也可以放在环境变量 GH_PAT 里。
"""
from __future__ import annotations

import base64
import json
import os
import pathlib
import subprocess
import sys
import urllib.error
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = "esp32-wordcard-junior"
DESCRIPTION = ("ESP32-C3 + ST7735 offline vocabulary trainer "
               "(word list, random quiz, 4-key UI)")
PRIVATE = True


def token() -> str:
    env = os.environ.get("GH_PAT", "").strip()
    if env:
        return env
    path = ROOT / "build" / "pat.txt"
    if path.exists():
        return path.read_text(encoding="utf-8").strip()
    sys.exit("把 PAT 写进 build/pat.txt（或设置 GH_PAT 环境变量）后重试")


def api(method: str, path: str, payload: dict | None = None, tok: str = "") -> tuple[int, dict]:
    data = json.dumps(payload).encode() if payload is not None else None
    req = urllib.request.Request(
        "https://api.github.com" + path, data=data, method=method,
        headers={"Authorization": f"Bearer {tok}", "Accept": "application/vnd.github+json",
                 "User-Agent": "wordcard", "Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            return r.status, json.loads(r.read() or b"{}")
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read() or b"{}")


def git(*args: str, env_extra: dict | None = None) -> subprocess.CompletedProcess:
    env = dict(os.environ)
    if env_extra:
        env.update(env_extra)
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, env=env)


def main() -> int:
    tok = token()
    status, me = api("GET", "/user", tok=tok)
    if status != 200:
        sys.exit(f"token 无效: {status} {me.get('message')}")
    login = me["login"]
    print(f"user: {login}")

    status, repo = api("POST", "/user/repos",
                       {"name": REPO, "description": DESCRIPTION,
                        "private": PRIVATE, "has_issues": True, "has_wiki": False}, tok=tok)
    if status == 201:
        print(f"created: {repo['html_url']}")
    elif status == 422:
        status, repo = api("GET", f"/repos/{login}/{REPO}", tok=tok)
        print(f"exists: {repo.get('html_url')}")
    else:
        sys.exit(f"建仓库失败: {status} {repo.get('message')}")

    url = f"https://github.com/{login}/{REPO}.git"
    auth = base64.b64encode(f"x-access-token:{tok}".encode()).decode()
    header = ["-c", f"http.extraHeader=AUTHORIZATION: basic {auth}"]

    git("remote", "remove", "origin")
    git("remote", "add", "origin", url)

    for args in (("-u", "origin", "main"), ("origin", "--tags")):
        r = git(*header, "push", *args)
        out = (r.stdout + r.stderr).strip()
        safe = out.replace(auth, "<redacted>")
        print(safe.splitlines()[-1] if safe else "", flush=True)
        if r.returncode != 0:
            print(safe)
            return 1

    print(f"\npushed -> {repo['html_url']}")
    print(f"git remote: origin -> {url}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
