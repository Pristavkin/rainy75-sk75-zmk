# Security Policy

## Official distribution

This fork is hosted at
**[github.com/jfiedelak/rainy75-sk75-zmk](https://github.com/jfiedelak/rainy75-sk75-zmk)**
(forked from upstream **[github.com/scholzri/rainy75-zmk](https://github.com/scholzri/rainy75-zmk)**).

### Prebuilt firmware (GitHub Actions only)

Unlike upstream `scholzri/rainy75-zmk` (which distributes source code only), this fork publishes **prebuilt firmware binaries** built transparently and reproducibly via **public GitHub Actions**:

- **Only official download source:**
  **[github.com/jfiedelak/rainy75-sk75-zmk/releases](https://github.com/jfiedelak/rainy75-sk75-zmk/releases)**
- **Expected release files:** `*-zmk.signed.bin`, `*-combined.bin`, `bridge_ota.bin`, and `manifest.json` (with **SHA-256 checksums** for every file).
- **Never shipped by this repository:** No `.exe` firmware updaters, no `.bat` scripts, no Lua loaders, and no `.zip` archives containing executables.
- You can inspect every workflow run in the public **Actions** tab or build everything yourself from source (`./build.sh`, see [INSTALL.md](INSTALL.md)).

### Official web pages

Only grant USB (Web Serial / WebHID) or Bluetooth (Web Bluetooth) access on these exact hosts:

- **Firmware Web Tools Hub:** `https://jfiedelak.github.io/rainy75-sk75-zmk/`
  - WebFlasher: `.../flasher/`
  - Live Keyboard Settings: `.../config/`
  - ZMK Serial Monitor: `.../console/`
  - Latency Benchmark: `.../bench/`
  - Thread Provisioning: `.../thread/`
- **Custom ZMK Studio (this fork):** `https://jfiedelak.github.io/zmk-studio/`
  - Source & desktop releases (`.exe`/`.msi`/`.dmg`/`.AppImage`/`.deb`, built via public GitHub Actions): **[github.com/jfiedelak/zmk-studio](https://github.com/jfiedelak/zmk-studio)**
  - Desktop builds are currently **unsigned** (Windows) / **ad-hoc signed** (macOS); the Web App requires no installation.
- **Upstream project (original authors):** `https://github.com/scholzri/rainy75-zmk` and `https://scholzri.github.io/rainy75-zmk/config/`

Check host names carefully — look-alike domains (e.g. `jfiedelak-zmk.github.io`, `jfiedelak.github.io.example.com`, or copied repos under unrelated accounts) are **not** official.

## Which pages may talk to your keyboard

A web page can reach your keyboard only after you click its **Connect** button and pick the device in the browser's own picker (Web Serial, WebHID, or Web Bluetooth). The browser remembers that permission for that single origin.

> **Important:** The same serial port (and, on a paired host, the same Bluetooth service) also accepts firmware updates. The MCUboot dual-slot setup supports safe rollback for unconfirmed test images, but the bootloader does **not** enforce cryptographic signatures against an untrusted web page yet. Treat granting USB/BLE access to a web page like installing software.

To revoke access in Chrome or Edge:
1. Click the **site settings icon** (sliders/lock) to the left of the address bar.
2. Remove permissions under **USB devices / Serial ports** and **Bluetooth devices**.

## Verifying downloads

1. Download **only** from `https://github.com/jfiedelak/rainy75-sk75-zmk/releases` (or let the official WebFlasher load a release directly).
2. Verify the file's SHA-256 hash against the `manifest.json` attached to the same release:
   - **Windows (PowerShell):** `Get-FileHash <file.bin> -Algorithm SHA256`
   - **Linux / macOS:** `sha256sum <file.bin>` (or `shasum -a 256 <file.bin>`)
3. Optionally confirm that the corresponding GitHub Actions workflow run passed cleanly on the release tag.

## Impersonation / fake "firmware download" sites

Scam accounts sometimes copy open-source keyboard repositories and publish GitHub Pages sites with fake "Download Latest Release" buttons that serve **malware** (for example, Windows Lua-loaders: `Application.bat` → `luau.exe` + an obfuscated payload).

How to recognize a fake:

- It serves a `.bat`, `.exe` firmware updater, or suspicious `.zip` loader instead of `.bin` + `manifest.json` from GitHub Releases.
- It instructs you to *"hold Escape and drag a `.uf2` onto the `RAINY75` USB drive"* — the Rainy 75 Pro and Womier SK75 have **no UF2 / mass-storage bootloader**; that procedure is physically impossible on this hardware.
- It is not hosted under `github.com/jfiedelak` / `jfiedelak.github.io` (or upstream `github.com/scholzri` / `scholzri.github.io`).

### Known instances (reported upstream)

| Date | Site | Payload SHA-256 | Status |
|------|------|-----------------|--------|
| 2026-07 | `hxxps://adventsundaysliminess908[.]github[.]io` (copied repo, no attribution) | `5d93a476398c736984b0e4de4091f65d0cba13f2d9153b04b2eaf16565df734c` | Reported to GitHub (abuse/DSA), VirusTotal, Google Safe Browsing, Microsoft SmartScreen |

URLs above are defanged on purpose — do not visit them.

## Reporting

Found another impersonator, a suspicious download, or a vulnerability in the firmware or web tools?
Please open an issue in **[github.com/jfiedelak/rainy75-sk75-zmk/issues](https://github.com/jfiedelak/rainy75-sk75-zmk/issues)**. For sensitive vulnerabilities, use GitHub's private vulnerability reporting (**Security → Report a vulnerability**) if enabled on the repository.
