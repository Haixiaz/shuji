// Automated Cleanroom & Engineering Invariant Auditor for ShuJi
// Verifies:
//   1. All hand-written C++ (.cpp/.hpp/.h) files are <= 500 physical lines, pure LF (\n), no UTF-8 BOM
//   2. Zero hardcoded developer user-profile paths (C:\Users\<Name>) in source files
//   3. Zero embedded .pdb debug build paths in compiled Release PE (.exe) binaries (ASCII & UTF-16LE)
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

  // Check hardcoded C:\Users\<RealUser> (excluding generic YourName documentation examples)
  const userMatches = txt.match(/C:\\\\?Users\\\\?([A-Za-z0-9_.-]+)/gi) || [];
  for (const m of userMatches) {
    if (!/YourName|Public|Default/i.test(m)) {
      errors.push(`HARDCODED_USER_PATH: ${rel} -> ${m}`);
    }
  }

  if (/\.(cpp|hpp|h)$/.test(rel) && !rel.startsWith('third_party/') && !rel.startsWith('src/third_party/') && !/shaders_embedded|vendor_icons_data/.test(rel)) {
    checkedCpp++;
    const lines = txt.split('\n').length - (txt.endsWith('\n') ? 1 : 0);
    if (lines > 500) {
      errors.push(`FILE_OVER_500_LINES: ${rel} (${lines} lines)`);
    }
  }
}

// Inspect compiled Release binaries if dist/ or build/bin_out exists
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
  checkedBinaries: checkedExes,
  errors
}, null, 2));

if (errors.length > 0) process.exit(1);
