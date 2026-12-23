/**
 * Emits a standalone Windows PE32+ GUI executable by placing a verified
 * zerolang-leaf-v1 byte range into the pinned `win-gui-envelope.exe` slot.
 *
 * No code is compiled, assembled, or relocated here: the envelope is a pinned
 * binary and the leaf bytes are copied verbatim into its 128-byte RX slot.
 */
import { createHash } from "node:crypto";
import { existsSync, lstatSync, readFileSync, renameSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";

const MODULE_URL: string = import.meta.url;

function buildRoot(): string {
  let path: string = MODULE_URL.startsWith("file://") ? MODULE_URL.slice("file://".length) : MODULE_URL;
  if (path.length >= 3 && path[0] === "/" && path[2] === ":") {
    path = path.slice(1);
  }
  return dirname(dirname(dirname(path)));
}

const SLOT_MAGIC = Buffer.from("ZEROLEAFV1_SLOT\0", "ascii");
const SLOT_CAPACITY = 1024;

export type BuildPeResult =
  | { ok: true; out: string; bytes: number; leafBytes: number; envelopeDigest: string; exeDigest: string }
  | { ok: false; code: string; message: string };

export function findWinGuiEnvelope(): string {
  const candidates = [
    join(dirname(process.execPath), "win-gui-envelope.exe"),
    join(buildRoot(), "dist", "win-gui-envelope.exe"),
  ];
  for (const candidate of candidates) {
    try {
      if (lstatSync(candidate).isFile()) return candidate;
    } catch {
      // Missing or unreadable.
    }
  }
  return "";
}

export function buildWinGuiPe(leafBytes: readonly number[], outPath: string): BuildPeResult {
  if (leafBytes.length === 0 || leafBytes.length > SLOT_CAPACITY) {
    return {
      ok: false,
      code: "capacity-overflow",
      message: `leaf is ${leafBytes.length} bytes; maximum slot capacity is ${SLOT_CAPACITY}`,
    };
  }

  const envelopePath = findWinGuiEnvelope();
  if (envelopePath === "") {
    return {
      ok: false,
      code: "envelope-missing",
      message: "win-gui-envelope.exe not found in dist/ (compile native/win-gui-envelope.c with mingw-w64)",
    };
  }

  const envelope = readFileSync(envelopePath);
  const envelopeDigest = "sha256:" + createHash("sha256").update(envelope).digest("hex");

  const magicAt = envelope.indexOf(SLOT_MAGIC);
  if (magicAt < 0 || magicAt + SLOT_MAGIC.length + SLOT_CAPACITY > envelope.length) {
    return {
      ok: false,
      code: "envelope-mismatch",
      message: "pinned envelope does not contain the ZEROLEAFV1_SLOT marker",
    };
  }

  const slotOffset = magicAt + SLOT_MAGIC.length;
  for (let i = 0; i < SLOT_CAPACITY; i++) {
    if (envelope[slotOffset + i] !== 0xcc) {
      return {
        ok: false,
        code: "envelope-mismatch",
        message: `pinned envelope slot is not 0xCC-padded at +${i}`,
      };
    }
  }

  const outBuf = Buffer.from(envelope);
  for (let i = 0; i < leafBytes.length; i++) {
    outBuf[slotOffset + i] = leafBytes[i] as number;
  }

  const tmpPath = outPath + ".tmp-" + String(process.pid);
  writeFileSync(tmpPath, outBuf);
  if (existsSync(outPath)) {
    try {
      lstatSync(outPath);
    } catch {
      // ignore
    }
  }
  renameSync(tmpPath, outPath);

  const exeDigest = "sha256:" + createHash("sha256").update(outBuf).digest("hex");
  return {
    ok: true,
    out: outPath,
    bytes: outBuf.length,
    leafBytes: leafBytes.length,
    envelopeDigest,
    exeDigest,
  };
}
