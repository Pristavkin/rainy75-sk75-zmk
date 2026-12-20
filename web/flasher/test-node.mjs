// Unit tests for web/flasher/index.html data-core protocol logic (Node 18+).
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import vm from "node:vm";

const dir = dirname(fileURLToPath(import.meta.url));
const html = readFileSync(join(dir, "index.html"), "utf8");
const ctx = vm.createContext({
  console, TextEncoder, TextDecoder, atob, btoa,
});
for (const [, id, code] of html.matchAll(/<script data-core id="([\w-]+)">([\s\S]*?)<\/script>/g)) {
  vm.runInContext(code, ctx, { filename: `index.html#${id}` });
}
const F = ctx.FlasherCore;

let pass = 0, fail = 0;
function check(name, cond) {
  if (cond) { pass++; console.log("ok - " + name); }
  else { fail++; console.error("not ok - " + name); }
}

// 1. CRC16-XMODEM ("123456789" -> 0x31C3) & Telink CRC16 (0xA001, init 0xFFFF -> 0x4B37)
const digits = new TextEncoder().encode("123456789");
check("crc16Xmodem standard vector", F.crc16Xmodem(digits) === 0x31c3);
check("crc16Telink MODBUS/A001 vector", F.crc16Telink(digits) === 0x4b37);

// 2. CBOR + SMP frame + Serial framing roundtrip
const body = { off: 420, len: 339862, confirm: false, data: Uint8Array.from([1, 2, 3, 4]) };
const pkt = F.smpFrame(F.SMP.WRITE, F.SMP.GROUP_IMG, 1, 7, body);
const lines = F.smpSerialEncode(pkt);
const dec = new F.SerialDecoder();
const out = [];
for (const l of lines) out.push(...dec.push(l));
check("SMP serial encode/decode roundtrip", out.length === 1);
const parsed = F.smpParse(out[0]);
check("SMP header fields preserved", parsed.group === 1 && parsed.cmd === 1 && parsed.seq === 7);
check("SMP CBOR body preserved", parsed.body.off === 420 && parsed.body.len === 339862 && parsed.body.confirm === false && parsed.body.data.length === 4);

// 3. MCUboot header parser
const fakeMcuboot = new Uint8Array(128);
const dv = new DataView(fakeMcuboot.buffer);
dv.setUint32(0, F.MCUBOOT_MAGIC, true);
dv.setUint16(8, 32, true);
dv.setUint32(12, 64, true);
fakeMcuboot[20] = 0; fakeMcuboot[21] = 4; dv.setUint16(22, 1, true);
const mh = F.parseMcubootHeader(fakeMcuboot);
check("MCUboot header valid", mh.ok && mh.version === "0.4.1" && mh.hashRangeEnd === 96);
check("MCUboot rejects non-MCUboot bytes", !F.parseMcubootHeader(new Uint8Array(64)).ok);

// 4. Telink TLNK header parser & OTA segment builder
const fakeTlnk = new Uint8Array(0x20000);
fakeTlnk.set(F.TLNK_MAGIC, 0x20);
new DataView(fakeTlnk.buffer).setUint32(0x18, 0x20000, true);
new DataView(fakeTlnk.buffer).setUint32(0x20000 - 4, 0x12345678, true);
check("TLNK magic & CRC32 detected", F.parseTelinkHeader(fakeTlnk).ok);
const fullDump = new Uint8Array(0xfe000);
fullDump.set(fakeTlnk, 0);
fullDump[0x20] = 0x00; /* simulate dual-bank OTA cleared boot flag from Bridge */
const norm = F.normalizeRestoreImage(fullDump);
check("Bridge backup with cleared 0x20 auto-repairs to 0x4B and trims to ota_size",
  norm.ok && norm.trimmed && norm.repaired && norm.data.length === 0x20000 && norm.data[0x20] === 0x4b);
const seg = F.buildOtaSegment(Uint8Array.from([0xaa, 0xbb]), 0);
check("OTA segment index, padding & CRC16", seg.length === 20 && seg[0] === 0 && seg[2] === 0xaa && seg[3] === 0xbb && seg[4] === 0xff && ((seg[18] | (seg[19] << 8)) === F.crc16Telink(seg.subarray(0, 18))));

// 5. Staging layout & calibration protection (>= 0xFE000 refused)
const stgOk = F.calcStagingLayout(400000);
check("Staging layout valid for 400 KB combined", stgOk.ok && stgOk.stgOffset === 0x80000 && stgOk.stgOffset + 400000 <= 0xfe000);
const stgTooBig = F.calcStagingLayout(600000);
check("Staging refuses image colliding with >= 0xFE000", !stgTooBig.ok);
check("WebHID filter targets wired keyboard (320F:5055), never dongle (5088)",
  F.HID_STOCK.vendorId === 0x320f && F.HID_STOCK.productId === 0x5055 && F.HID_DONGLE_PID === 0x5088);

// 6. Multi-release catalog & Board/Layout/Connectivity/Version picker
const sampleCatalog = F.normalizeReleaseCatalog({
  latest: "v0.4.2",
  releases: [
    {
      version: "v0.4.2",
      built_at: "2026-12-16T00:00:00Z",
      path: "v0.4.2/",
      manifest: {
        version: "v0.4.2",
        bridge: { file: "bridge_ota.bin", size: 90000 },
        builds: [
          { id: "sk75-iso-rf24g", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: true, signed: { file: "sk75-iso-rf24g-zmk.signed.bin", size: 340094 } },
          { id: "sk75-iso", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: false, signed: { file: "sk75-iso-zmk.signed.bin", size: 329400 } },
          { id: "sk75-ansi-rf24g", board: "Womier SK75", layout: "ANSI (81-key)", rf24g: true, signed: { file: "sk75-ansi-rf24g-zmk.signed.bin", size: 340182 } },
          { id: "rainy75-iso-rf24g", board: "Rainy 75 Pro", layout: "ISO-DE (83-key)", rf24g: true, signed: { file: "rainy75-iso-rf24g-zmk.signed.bin", size: 340182 } },
          { id: "rainy75-ansi", board: "Rainy 75 Pro", layout: "ANSI (81-key)", rf24g: false, signed: { file: "rainy75-ansi-zmk.signed.bin", size: 329548 } },
        ],
      },
    },
    {
      version: "v0.4.1-sk75",
      built_at: "2026-12-15T20:00:00Z",
      path: "v0.4.1-sk75/",
      manifest: {
        version: "v0.4.1-sk75",
        bridge: { file: "bridge_ota.bin", size: 89000 },
        builds: [
          { id: "sk75-iso-rf24g", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: true, signed: { file: "sk75-iso-rf24g-zmk.signed.bin", size: 339900 } },
          { id: "rainy75-iso", board: "Rainy 75 Pro", layout: "ISO-DE (83-key)", rf24g: false, signed: { file: "rainy75-iso-zmk.signed.bin", size: 329000 } },
        ],
      },
    },
  ],
});
const p1 = F.resolvePickerState(sampleCatalog, { version: "v0.4.2", board: "Rainy 75 Pro", layout: "ISO-DE (82-key)", rf24g: true });
check("Picker preserves ISO family when switching board (82-key -> 83-key)",
  p1 && p1.build.id === "rainy75-iso-rf24g" && p1.release.path === "v0.4.2/");
const p2 = F.resolvePickerState(sampleCatalog, { version: "v0.4.1-sk75", board: "Womier SK75", layout: "ANSI (81-key)", rf24g: true });
check("Picker falls back gracefully when older release lacks ANSI build",
  p2 && p2.build.id === "sk75-iso-rf24g" && p2.release.path === "v0.4.1-sk75/");
const legacyCat = F.normalizeReleaseCatalog(sampleCatalog.releases[0].manifest);
check("Catalog normalizes legacy single manifest.json fallback",
  legacyCat.releases.length === 1 && legacyCat.releases[0].path === "" && F.connLabel(true) === "USB + BLE + 2.4G Dongle" && F.connLabel(false) === "USB + BLE");

// 7. Pre-release test_image detection
const testCat = F.normalizeReleaseCatalog({
  version: "v0.5.0-testing",
  test_image: true,
  builds: [{ id: "sk75-iso-rf24g", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: true, signed: { file: "a.bin", size: 100 } }],
});
const pt = F.resolvePickerState(testCat, {});
check("Picker exposes testImage=true for pre-release manifests and false for stable",
  pt && pt.testImage === true && pt.versions[0].testImage === true && p1.testImage === false);
const mixedCat = F.normalizeReleaseCatalog({
  latest: "v0.5.0-testing",
  releases: [
    { version: "v0.5.0-testing", path: "v0.5.0-testing/", manifest: { version: "v0.5.0-testing", test_image: true, builds: sampleCatalog.releases[0].manifest.builds } },
    sampleCatalog.releases[0],
    sampleCatalog.releases[1],
  ],
});
check("Catalog puts latest stable first and newest -testing directly below it",
  mixedCat.latest === "v0.4.2" &&
  mixedCat.releases.map((r) => r.version).join(",") === "v0.4.2,v0.5.0-testing,v0.4.1-sk75");

// 8. ZMK Settings (32 KB) & ZMK Combined (~400 KB) backup validators
check("Settings backup validator accepts exact 32 KB and rejects other sizes",
  F.validateSettingsBackup(new Uint8Array(0x8000)).ok && !F.validateSettingsBackup(new Uint8Array(1024)).ok);
const s0Hdr = new Uint8Array(32);
const s0Dv = new DataView(s0Hdr.buffer);
s0Dv.setUint32(0, F.MCUBOOT_MAGIC, true);
s0Dv.setUint16(8, 512, true);
s0Dv.setUint16(10, 0, true);
s0Dv.setUint32(12, 340000, true);
const s0Info = F.parseMcubootSlot0Header(s0Hdr);
const tlvHdr = new Uint8Array(4);
new DataView(tlvHdr.buffer).setUint16(0, F.MCUBOOT_TLV_MAGIC, true);
new DataView(tlvHdr.buffer).setUint16(2, 420, true);
const combSz = F.calcCombinedBackupSize(s0Info, tlvHdr);
check("Combined backup size includes MCUboot (64 KB) + Slot 0 + TLV trailer (<= 504 KB)",
  s0Info.ok && combSz.ok && combSz.total === 0x10000 + 512 + 340000 + 420 && combSz.total <= F.FLASH.MAX_COMBINED);
const hugeS0 = new Uint8Array(32);
new DataView(hugeS0.buffer).setUint32(0, F.MCUBOOT_MAGIC, true);
new DataView(hugeS0.buffer).setUint16(8, 512, true);
new DataView(hugeS0.buffer).setUint32(12, 500000, true);
check("Combined backup refuses > 504 KB image", !F.parseMcubootSlot0Header(hugeS0).ok);

// 9. Telink CRC-32, PE checksum, TLNK .exe extractor & SK75 V0104 patcher guards
const fakeExe = new Uint8Array(0x4000);
fakeExe[0] = 0x4d; fakeExe[1] = 0x5a; /* MZ */
new DataView(fakeExe.buffer).setUint32(0x3c, 0x80, true);
fakeExe[0x80] = 0x50; fakeExe[0x81] = 0x45; /* PE */
const embOff = 0x1000, embSz = 0x2000;
fakeExe.set(F.TLNK_MAGIC, embOff + 0x20);
new DataView(fakeExe.buffer).setUint32(embOff + 0x18, embSz, true);
const embCrc = F.crc32Telink(fakeExe, embOff, embOff + embSz - 4);
new DataView(fakeExe.buffer).setUint32(embOff + embSz - 4, embCrc, true);
const peInfo = F.calcPeChecksum(fakeExe);
check("PE checksum computes offset 0xD8 and non-zero value", peInfo && peInfo.ckOff === 0xd8 && peInfo.checksum > 0);
const ext = F.extractTlnkFromExe(fakeExe);
check("extractTlnkFromExe locates embedded TLNK firmware and verifies Telink CRC-32",
  ext.ok && ext.offset === embOff && ext.size === embSz && ext.crc32 === embCrc);
fakeExe[embOff + 0x100] ^= 0xff; /* corrupt 1 byte */
check("extractTlnkFromExe rejects corrupted CRC-32", !F.extractTlnkFromExe(fakeExe).ok);
check("patchSk75V0104Bin rejects non-SK75 input", !F.patchSk75V0104Bin(new Uint8Array(F.SK75_V0104_SIZE)).ok);

// 10. 3-way Connectivity picker (BLE / 2.4G / Thread) & per-build test_image flag
const otCat = F.normalizeReleaseCatalog({
  releases: [{
    version: "v0.6.0",
    built_at: "2026-12-18T15:00:00Z",
    manifest: {
      version: "v0.6.0",
      test_image: false,
      builds: [
        { id: "sk75-iso-rf24g", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: true },
        { id: "sk75-iso", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: false },
        { id: "sk75-iso-rf24g-openthread", board: "Womier SK75", layout: "ISO-DE (82-key)", rf24g: true, openthread: true, connectivity: "rf24g-openthread", test_image: true },
      ],
    },
  }],
});
const pStable = F.resolvePickerState(otCat, { board: "Womier SK75", layout: "ISO-DE (82-key)", connectivity: "rf24g" });
const pThread = F.resolvePickerState(otCat, { board: "Womier SK75", layout: "ISO-DE (82-key)", connectivity: "rf24g-openthread" });
check("Picker supports 3-way connectivity (rf24g / ble / rf24g-openthread)",
  pStable && pStable.conns.length === 3 && pStable.testImage === false &&
  pThread && pThread.build.id === "sk75-iso-rf24g-openthread" && pThread.testImage === true);
check("connLabel formats Thread testing option clearly",
  F.connLabel("rf24g-openthread").includes("Thread") && F.connLabel("rf24g-openthread").includes("Testing"));

// 11. Dual-bank Stock backup selector (Bank 0 @ 0x0 vs Bank 1 @ 0x40000) & OTA Bridge guard
function makeTlnkProbe(otaSize, cleared) {
  const p = new Uint8Array(64);
  new DataView(p.buffer).setUint32(0x18, otaSize, true);
  p.set(F.TLNK_MAGIC, 0x20);
  if (cleared) p[0x20] = 0x00;
  return p;
}
const b0StockCleared = makeTlnkProbe(118004, true);
const b1BridgeActive = makeTlnkProbe(90036, false);
const pickB0 = F.pickStockBackupBank(b0StockCleared, b1BridgeActive);
check("pickStockBackupBank picks Bank 0 (0x0) when Bank 0 has cleared boot flag",
  pickB0.offset === 0x00000 && pickB0.size === 118004 && pickB0.cleared === true && pickB0.hasTlnk);

const b0BridgeActive = makeTlnkProbe(90036, false);
const b1StockCleared = makeTlnkProbe(118004, true);
const pickB1 = F.pickStockBackupBank(b0BridgeActive, b1StockCleared);
check("pickStockBackupBank picks Bank 1 (0x40000) when Bridge is in Bank 0 and Stock is in Bank 1",
  pickB1.offset === 0x40000 && pickB1.size === 118004 && pickB1.cleared === true && pickB1.hasTlnk);

const stockPayload = new TextEncoder().encode("Rainy 75-1 Stock Firmware");
const bridgePayload = new TextEncoder().encode("...ZMK OTA Bridge...");
check("detectBridgeImage flags SHA-256 match against known bridge hashes",
  F.detectBridgeImage(stockPayload, "40ae8f21e8c0a75a", ["40AE8F21E8C0A75A"]).isBridge === true);
check("detectBridgeImage flags ASCII bridge firmware marker",
  F.detectBridgeImage(bridgePayload, "deadbeef", []).isBridge === true);
check("detectBridgeImage allows genuine Stock firmware through",
  F.detectBridgeImage(stockPayload, "1c502136ce9d7c41", ["40ae8f21e8c0a75a"]).isBridge === false);

console.log(`${pass} passed, ${fail} failed`);
process.exitCode = fail ? 1 : 0;
