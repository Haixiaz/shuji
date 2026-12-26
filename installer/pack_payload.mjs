// Deterministic Zstd Payload Archiver for ShuJi Native Offline Installer (ShuJi-Setup-v1.1.0-win64.exe)
// Packs compiled Release binaries + resources + templates into generated/payload_embedded.hpp
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import crypto from 'node:crypto';

const [,, repoRootArg, buildDirArg] = process.argv;
if (!repoRootArg || !buildDirArg) {
  console.error('Usage: node pack_payload.mjs <repo_root> <build_dir>');
  process.exit(1);
}

const repoRoot = path.resolve(repoRootArg);
const buildDir = path.resolve(buildDirArg);
const binOut = path.join(buildDir, 'bin_out');

const entries = [
  { disk: path.join(binOut, 'shujid.exe'),              arc: 'bin/shujid.exe' },
  { disk: path.join(binOut, 'shuji-studio.exe'),        arc: 'bin/shuji-studio.exe' },
  { disk: path.join(binOut, 'shuji-tide.exe'),          arc: 'bin/shuji-tide.exe' },
  { disk: path.join(binOut, 'shuji-uninstall.exe'),     arc: 'bin/shuji-uninstall.exe' },
  { disk: path.join(repoRoot, 'res/shuji.ico'),         arc: 'res/shuji.ico' },
  { disk: path.join(repoRoot, 'plugin/plugin.json'),    arc: 'plugin/plugin.json' },
  { disk: path.join(repoRoot, 'plugin/assets/logo.svg'),arc: 'plugin/assets/logo.svg' },
  { disk: path.join(repoRoot, 'plugin/mcp_config.template.json'), arc: 'plugin/mcp_config.template.json' },
  { disk: path.join(repoRoot, 'plugin/hooks.template.json'),      arc: 'plugin/hooks.template.json' },
  { disk: path.join(repoRoot, 'config/guard_policy.example.json'),arc: 'config/guard_policy.example.json' },
  { disk: path.join(repoRoot, 'LICENSE'),               arc: 'LICENSE' },
  { disk: path.join(repoRoot, 'NOTICE'),                arc: 'NOTICE' },
  { disk: path.join(repoRoot, 'README.md'),             arc: 'README.md' },
  { disk: path.join(repoRoot, 'README.zh-CN.md'),       arc: 'README.zh-CN.md' }
];

const chunks = [];
chunks.push(Buffer.from('SHUJIPAK', 'ascii'));
const countBuf = Buffer.alloc(4);
countBuf.writeUInt32LE(entries.length, 0);
chunks.push(countBuf);

let totalRawFiles = 0;
for (const e of entries) {
  if (!fs.existsSync(e.disk)) {
    throw new Error(`Missing required installer payload file: ${e.disk}`);
  }
  const data = fs.readFileSync(e.disk);
  totalRawFiles += data.length;
  const pbuf = Buffer.from(e.arc, 'utf8');
  const hdr = Buffer.alloc(2 + pbuf.length + 4);
  hdr.writeUInt16LE(pbuf.length, 0);
  pbuf.copy(hdr, 2);
  hdr.writeUInt32LE(data.length, 2 + pbuf.length);
  chunks.push(hdr, data);
}

const rawPak = Buffer.concat(chunks);
const sha256Hex = crypto.createHash('sha256').update(rawPak).digest('hex');
const compressed = zlib.zstdCompressSync(rawPak, {
  params: { [zlib.constants.ZSTD_c_compressionLevel]: 19 }
});

const outHdrDir = path.join(buildDir, 'generated');
fs.mkdirSync(outHdrDir, { recursive: true });
const outHdrPath = path.join(outHdrDir, 'payload_embedded.hpp');

const lines = [];
lines.push('#pragma once');
lines.push('// Auto-generated Zstd-compressed offline payload for ShuJi-Setup-v1.1.0-win64.exe');
lines.push('#include <cstddef>');
lines.push('#include <cstdint>');
lines.push('namespace shuji::installer_payload {');
lines.push(`inline constexpr size_t kUncompressedSize = ${rawPak.length}ULL;`);
lines.push(`inline constexpr size_t kCompressedSize = ${compressed.length}ULL;`);
lines.push(`inline constexpr uint32_t kEstimatedInstallKb = ${Math.ceil(totalRawFiles / 1024)}U;`);
lines.push(`inline constexpr const char* kPayloadSha256 = "${sha256Hex}";`);
lines.push('alignas(16) inline const uint8_t kCompressedData[] = {');

const perLine = 20;
for (let i = 0; i < compressed.length; i += perLine) {
  const slice = compressed.subarray(i, Math.min(i + perLine, compressed.length));
  const hexes = [];
  for (let j = 0; j < slice.length; ++j) hexes.push('0x' + slice[j].toString(16).padStart(2, '0'));
  lines.push('  ' + hexes.join(',') + (i + perLine < compressed.length ? ',' : ''));
}
lines.push('};');
lines.push('} // namespace shuji::installer_payload\n');

fs.writeFileSync(outHdrPath, Buffer.from(lines.join('\n'), 'utf8'));
console.log(`PACKED_OK: files=${entries.length} raw=${rawPak.length}B zstd=${compressed.length}B sha256=${sha256Hex}`);
