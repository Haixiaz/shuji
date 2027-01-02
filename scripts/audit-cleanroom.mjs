// Automated Cleanroom & Engineering Invariant Auditor for ShuJi (<= 160L, UTF-8 LF)
// Verifies:
//   1. All hand-written C++/HLSL/MJS files are <= 500 physical lines, pure LF (\n), no UTF-8 BOM, no U+FFFD
//   2. Zero hardcoded developer user-profile paths (C:\Users\<Name>) in source files
//   3. Zero TODO/FIXME/DEPRECATED/LEGACY/HACK/UNUSED markers, zero v12/v14 transitional names, zero studio_capture_vlog in src/
//   4. Zero embedded .pdb debug build paths or user-profile paths in compiled Release PE (.exe) binaries
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

function walk(dir, out = []) {
  if (!fs.existsSync(dir)) return out;
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    if (e.name === '.git' || e.name === 'build' || e.name === 'dist' || e.name === 'node_modules') continue;
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p, out);
    else out.push(p);
  }
  return out;
}

const errors = [];
if (fs.existsSync(path.join(repoRoot, 'src', 'third_party'))) {
  errors.push('SRC_THIRD_PARTY_NOT_ISOLATED: move third-party files out of src/ into root third_party/');
}
let checkedCpp = 0;
let checkedHlsl = 0;
let checkedMjs = 0;

for (const abs of walk(repoRoot)) {
  const rel = path.relative(repoRoot, abs).replace(/\\/g, '/');
  if (/\.(ico|png|jpg|svg|zip|exe)$/i.test(rel)) continue;

  const buf = fs.readFileSync(abs);
  if (buf.length >= 3 && buf[0] === 0xEF && buf[1] === 0xBB && buf[2] === 0xBF) {
    errors.push(`UTF8_BOM_FOUND: ${rel}`);
  }
  const txt = buf.toString('utf8');
  if (txt.includes('\r\n')) {
    errors.push(`CRLF_FOUND: ${rel}`);
  }
  if (txt.includes('\uFFFD')) {
    errors.push(`UTF8_FFFD_FOUND: ${rel}`);
  }

  const userMatches = txt.match(/C:\\\\?Users\\\\?([A-Za-z0-9_.-]+)/gi) || [];
  for (const m of userMatches) {
    if (!/YourName|Public|Default/i.test(m)) {
      errors.push(`HARDCODED_USER_PATH: ${rel} -> ${m}`);
    }
  }

  const isGenerated = /shaders_embedded|vendor_icons_data/.test(rel);
  const isThirdParty = rel.startsWith('third_party/') || rel.startsWith('src/third_party/');

  if (!isThirdParty && !isGenerated) {
    const lines = txt.split('\n').length - (txt.endsWith('\n') ? 1 : 0);
    if (/\.(cpp|hpp|h)$/.test(rel)) {
      checkedCpp++;
      if (lines > 500) errors.push(`FILE_OVER_500_LINES: ${rel} (${lines} lines)`);
    } else if (/\.(hlsl|hlsli)$/.test(rel)) {
      checkedHlsl++;
      if (lines > 500) errors.push(`HLSL_OVER_500_LINES: ${rel} (${lines} lines)`);
    } else if (/\.mjs$/.test(rel)) {
      checkedMjs++;
      if (lines > 500) errors.push(`MJS_OVER_500_LINES: ${rel} (${lines} lines)`);
    }
  }

  if ((rel.startsWith('src/') || rel === 'CMakeLists.txt') && !isGenerated) {
    if (rel.includes('studio_capture_vlog') || /studio_capture_vlog|vlog_after_capture/i.test(txt)) {
      errors.push(`TEMP_VLOG_CAPTURE_IN_SRC: ${rel}`);
    }
    if (/(?:^|\/)[^/]*(?:v12|v14)[^/]*$/i.test(rel)) {
      errors.push(`TRANSITIONAL_VERSION_FILENAME: ${rel}`);
    }
    if (/\b(?:TODO|FIXME|DEPRECATED|LEGACY|HACK|UNUSED)\b/i.test(txt)) {
      errors.push(`LEGACY_MARKER_IN_SRC: ${rel}`);
    }
  }
}

const exeDirs = [path.join(repoRoot, 'dist'), path.join(repoRoot, 'build', 'bin_out')];
let checkedExes = 0;
for (const d of exeDirs) {
  if (!fs.existsSync(d)) continue;
  for (const fn of fs.readdirSync(d)) {
    if (!fn.endsWith('.exe')) continue;
    checkedExes++;
    const raw = fs.readFileSync(path.join(d, fn));
    const latin = raw.toString('latin1');
    if (/[A-Za-z]:\\[^\0"<>|]{1,160}\.pdb/i.test(latin)) {
      errors.push(`PE_PDB_PATH_LEAK: ${path.join(path.basename(d), fn)}`);
    }
    const u16 = raw.toString('utf16le');
    if (/C:\\Users\\(?!Public|Default|YourName)[A-Za-z0-9_.-]+/i.test(latin) ||
        /C:\\Users\\(?!Public|Default|YourName)[A-Za-z0-9_.-]+/i.test(u16)) {
      errors.push(`PE_USER_PATH_LEAK: ${path.join(path.basename(d), fn)}`);
    }
  }
}

console.log(JSON.stringify({
  ok: errors.length === 0,
  checkedHandwrittenCpp: checkedCpp,
  checkedHandwrittenHlsl: checkedHlsl,
  checkedHandwrittenMjs: checkedMjs,
  checkedBinaries: checkedExes,
  errors
}, null, 2));

if (errors.length > 0) process.exit(1);
