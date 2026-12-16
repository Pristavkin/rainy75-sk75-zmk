#!/usr/bin/env python3
"""Collect recent GitHub Release firmware bundles for same-origin GitHub Pages.

Populates <out>/<tag>/ with manifest.json + *.bin for up to --limit published
releases (newest first) and writes <out>/releases.json so the WebFlasher can
offer current + previous firmware releases without CORS issues.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PRERELEASE_RE = re.compile(r"-(testing|rc|beta|alpha)([.-]|$)", re.IGNORECASE)


def is_prerelease_entry(entry: dict) -> bool:
    mf = entry.get("manifest") or {}
    if mf.get("test_image") or entry.get("is_prerelease"):
        return True
    return bool(PRERELEASE_RE.search(str(entry.get("version") or "")))


def order_releases(releases: list[dict]) -> tuple[str, list[dict]]:
    """Place latest stable release first, newest pre-release(s) directly below it, then older stables."""
    if not releases:
        return "", []
    stable = [r for r in releases if not is_prerelease_entry(r)]
    prereleases = [r for r in releases if is_prerelease_entry(r)]
    if stable:
        ordered = [stable[0], *prereleases, *stable[1:]]
        return stable[0]["version"], ordered
    return prereleases[0]["version"], prereleases


def run(cmd: list[str], check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(cmd, check=check, text=True, capture_output=True)


def list_github_releases(limit: int) -> list[dict]:
    if not shutil.which("gh"):
        return []
    r = run(
        [
            "gh", "release", "list",
            "--limit", str(max(limit * 2, 20)),
            "--json", "tagName,isDraft,isPrerelease,publishedAt",
        ],
        check=False,
    )
    if r.returncode != 0:
        print(f"Note: gh release list failed ({r.stderr.strip()}); using local only.", file=sys.stderr)
        return []
    items = json.loads(r.stdout or "[]")
    return [x for x in items if not x.get("isDraft")]


def copy_bundle(src: Path, dst: Path) -> dict | None:
    mf_path = src / "manifest.json"
    if not mf_path.is_file():
        return None
    manifest = json.loads(mf_path.read_text(encoding="utf-8"))
    dst.mkdir(parents=True, exist_ok=True)
    for f in src.iterdir():
        if f.is_file() and (f.name == "manifest.json" or f.suffix == ".bin"):
            shutil.copy2(f, dst / f.name)
    return manifest


def download_release_bundle(tag: str, dst: Path) -> dict | None:
    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        r = run(["gh", "release", "download", tag, "--dir", str(tmp_dir), "--pattern", "manifest.json"], check=False)
        if r.returncode != 0 or not (tmp_dir / "manifest.json").is_file():
            print(f"Skipping release {tag}: no manifest.json", file=sys.stderr)
            return None
        r2 = run(["gh", "release", "download", tag, "--dir", str(tmp_dir), "--pattern", "*.bin"], check=False)
        if r2.returncode != 0:
            print(f"Skipping release {tag}: failed to download .bin assets ({r2.stderr.strip()})", file=sys.stderr)
            return None
        return copy_bundle(tmp_dir, dst)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True, help="Output directory (e.g. web/flasher/firmware)")
    ap.add_argument("--local-dir", default="", help="Optional freshly built firmware directory")
    ap.add_argument("--limit", type=int, default=10, help="Maximum number of releases to bundle")
    args = ap.parse_args()

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    releases: list[dict] = []
    seen_versions: set[str] = set()

    # 1. Fresh local build takes precedence (always newest)
    if args.local_dir:
        local_src = Path(args.local_dir)
        mf_path = local_src / "manifest.json"
        if mf_path.is_file():
            mf = json.loads(mf_path.read_text(encoding="utf-8"))
            ver = str(mf.get("version") or "local").strip()
            rel_dir = out_dir / ver
            copied = copy_bundle(local_src, rel_dir)
            if copied:
                releases.append({
                    "version": ver,
                    "built_at": copied.get("built_at", ""),
                    "is_prerelease": bool(copied.get("test_image") or PRERELEASE_RE.search(ver)),
                    "path": f"{ver}/",
                    "manifest": copied,
                })
                seen_versions.add(ver)
                print(f"Bundled local release {ver} ({len(copied.get('builds', []))} builds)")

    # 2. Published GitHub releases (newest first)
    for item in list_github_releases(args.limit):
        if len(releases) >= args.limit:
            break
        tag = item.get("tagName", "")
        if not tag or tag in seen_versions:
            continue
        mf = download_release_bundle(tag, out_dir / tag)
        if mf:
            ver = str(mf.get("version") or tag)
            releases.append({
                "version": tag,
                "built_at": mf.get("built_at") or item.get("publishedAt", ""),
                "is_prerelease": bool(item.get("isPrerelease") or mf.get("test_image") or PRERELEASE_RE.search(tag)),
                "path": f"{tag}/",
                "manifest": mf,
            })
            seen_versions.add(tag)
            seen_versions.add(ver)
            print(f"Bundled GitHub release {tag} ({len(mf.get('builds', []))} builds)")

    if not releases:
        print("Warning: no releases with manifest.json found.", file=sys.stderr)
        return 0

    latest_ver, ordered = order_releases(releases)
    catalog = {
        "latest": latest_ver,
        "releases": ordered,
    }
    (out_dir / "releases.json").write_text(json.dumps(catalog, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {out_dir / 'releases.json'} with {len(ordered)} release(s) (latest stable: {catalog['latest']}).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
