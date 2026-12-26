param(
    [string]$BuildDir = "",
    [string]$DistDir  = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $RepoRoot "build" }
if (-not $DistDir)  { $DistDir  = Join-Path $RepoRoot "dist" }

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
New-Item -ItemType Directory -Force -Path $DistDir  | Out-Null

# Locate Visual Studio 2022 VsDevCmd.bat
$vsCandidates = @(
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
)
$vsCmd = $vsCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $vsCmd) { throw "Visual Studio 2022 Build Tools (VsDevCmd.bat) not found." }

# Locate Node.js (>= 22.15 for built-in Zstd payload archiver)
$nodeExe = "node"
if (-not (Get-Command $nodeExe -ErrorAction SilentlyContinue)) {
    if (Test-Path "C:\Program Files\nodejs\node.exe") { $nodeExe = "C:\Program Files\nodejs\node.exe" }
}

Write-Host "[1/4] Building Stage 1 Native C++20 Binaries (shujid, shuji-studio, shuji-tide, shuji-uninstall)..." -ForegroundColor Cyan
cmd /c "`"$vsCmd`" -arch=x64 -host_arch=x64 >nul && cmake -S `"$RepoRoot`" -B `"$BuildDir`" && cmake --build `"$BuildDir`" --config Release --parallel"
if ($LASTEXITCODE -ne 0) { throw "Stage 1 CMake Release build failed ($LASTEXITCODE)" }

Write-Host "[2/4] Packing Zstd Level-19 Offline Payload with Windows CNG SHA-256 Digest..." -ForegroundColor Cyan
& $nodeExe (Join-Path $RepoRoot "installer\pack_payload.mjs") $RepoRoot $BuildDir
if ($LASTEXITCODE -ne 0) { throw "pack_payload.mjs failed ($LASTEXITCODE)" }

Write-Host "[3/4] Building Stage 2 Self-Contained Windows Native Offline Installer (ShuJi-Setup-v1.3.1-win64.exe)..." -ForegroundColor Cyan
cmd /c "`"$vsCmd`" -arch=x64 -host_arch=x64 >nul && cmake -S `"$RepoRoot`" -B `"$BuildDir`" && cmake --build `"$BuildDir`" --config Release --target shuji-setup --parallel"
if ($LASTEXITCODE -ne 0) { throw "Stage 2 Installer build failed ($LASTEXITCODE)" }

$binOut   = Join-Path $BuildDir "bin_out"
$setupSrc = Join-Path $binOut "ShuJi-Setup-v1.3.1-win64.exe"
$setupDst = Join-Path $DistDir "ShuJi-Setup-v1.3.1-win64.exe"
Copy-Item -LiteralPath $setupSrc -Destination $setupDst -Force

Write-Host "[4/4] Assembling Portable Edition Zip & SHA256SUMS.txt..." -ForegroundColor Cyan
$portStage = Join-Path $BuildDir "portable_stage\ShuJi-Portable-v1.3.1-win64"
if (Test-Path $portStage) { Remove-Item -LiteralPath $portStage -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $portStage "bin") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $portStage "res") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $portStage "config") | Out-Null

foreach ($b in @("shujid.exe", "shuji-studio.exe", "shuji-tide.exe", "shuji-uninstall.exe")) {
    Copy-Item -LiteralPath (Join-Path $binOut $b) -Destination (Join-Path $portStage "bin\$b") -Force
}
Copy-Item -LiteralPath (Join-Path $RepoRoot "res\shuji.ico") -Destination (Join-Path $portStage "res\shuji.ico") -Force
Copy-Item -Path (Join-Path $RepoRoot "plugin") -Destination (Join-Path $portStage "plugin") -Recurse -Force
Copy-Item -LiteralPath (Join-Path $RepoRoot "config\guard_policy.example.json") -Destination (Join-Path $portStage "config\guard_policy.example.json") -Force
foreach ($doc in @("LICENSE", "NOTICE", "README.md", "README.zh-CN.md")) {
    $dp = Join-Path $RepoRoot $doc
    if (Test-Path $dp) { Copy-Item -LiteralPath $dp -Destination (Join-Path $portStage $doc) -Force }
}
[System.IO.File]::WriteAllBytes((Join-Path $portStage "portable.flag"), [System.Text.Encoding]::UTF8.GetBytes("portable=1`n"))

# Export binary-locked SKILL.md inside portable bundle
$skillDir = Join-Path $portStage "plugin\skills\shuji"
New-Item -ItemType Directory -Force -Path $skillDir | Out-Null
$skillDoc = (& (Join-Path $portStage "bin\shujid.exe") --skill-doc) -join "`n"
[System.IO.File]::WriteAllBytes((Join-Path $skillDir "SKILL.md"), [System.Text.Encoding]::UTF8.GetBytes($skillDoc + "`n"))

$zipDst = Join-Path $DistDir "ShuJi-Portable-v1.3.1-win64.zip"
if (Test-Path $zipDst) { Remove-Item -LiteralPath $zipDst -Force }
Compress-Archive -Path $portStage -DestinationPath $zipDst -CompressionLevel Optimal -Force

$shaLines = @()
foreach ($art in @($setupDst, $zipDst)) {
    $h = (Get-FileHash -LiteralPath $art -Algorithm SHA256).Hash.ToLowerInvariant()
    $nm = Split-Path -Leaf $art
    $shaLines += "$h  $nm"
}
[System.IO.File]::WriteAllBytes((Join-Path $DistDir "SHA256SUMS.txt"), [System.Text.Encoding]::UTF8.GetBytes(($shaLines -join "`n") + "`n"))
Write-Host "BUILD_RELEASE_COMPLETE -> $DistDir" -ForegroundColor Green
