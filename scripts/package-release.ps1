param(
    [string]$Version = "",
    [string]$OutputDir = "",
    [switch]$SkipBuild
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$utf8 = New-Object System.Text.UTF8Encoding($false)
$sha = [Security.Cryptography.SHA256]::Create()
function Run([string]$exe, [string[]]$argv) {
    $previous = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $exe @argv | Out-Host } finally { $ErrorActionPreference = $previous }
    if ($LASTEXITCODE -ne 0) { throw "$exe failed: $LASTEXITCODE" }
}
function FileSha([string]$path) {
    $stream = [IO.File]::OpenRead($path)
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace("-", "").ToLowerInvariant() } finally { $stream.Dispose() }
}
if (!$Version) { $Version = "dev-" + (Get-Date -Format "yyyyMMdd-HHmmss") }
if ($Version -notmatch '^[A-Za-z0-9._-]+$') { throw "Version may contain only letters, digits, dot, underscore and hyphen." }
$planner = Join-Path $root "build/director/Release/cineforge.exe"
if (!$SkipBuild) {
    Run "cmake" @("-S", $root, "-B", (Join-Path $root "build/director"), "-G", "Visual Studio 17 2022", "-A", "x64")
    Run "cmake" @("--build", (Join-Path $root "build/director"), "--config", "Release", "--target", "cineforge")
}
if (!(Test-Path -LiteralPath $planner -PathType Leaf)) { throw "Missing native CLI: $planner" }
$dll = Join-Path $root "integrations/godot/demo/bin/cineforge.dll"
if (!(Test-Path -LiteralPath $dll -PathType Leaf)) { throw "Missing staged Godot extension: $dll" }
$releaseRoot = if ($OutputDir) { [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDir)) } else { Join-Path $root "build/release" }
New-Item -ItemType Directory -Force $releaseRoot | Out-Null
$stage = Join-Path $releaseRoot ("CineForge-" + $Version)
$zip = Join-Path $releaseRoot ("CineForge-" + $Version + ".zip")
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
function Copy-ItemChecked([string]$source, [string]$destination) {
    if (!(Test-Path -LiteralPath $source)) { return }
    $parent = Split-Path -Parent $destination
    if ($parent) { New-Item -ItemType Directory -Force $parent | Out-Null }
    Copy-Item -LiteralPath $source -Destination $destination -Recurse -Force
}
foreach ($dir in @("docs", "scripts", "examples", "config", "library", "benchmarks", "applications", "engine", "tests")) {
    Copy-ItemChecked (Join-Path $root $dir) (Join-Path $stage $dir)
}
foreach ($file in @("CMakeLists.txt", "AGENTS.md", "README.md")) {
    Copy-ItemChecked (Join-Path $root $file) (Join-Path $stage $file)
}
Copy-ItemChecked (Join-Path $root "integrations/godot") (Join-Path $stage "integrations/godot")
New-Item -ItemType Directory -Force (Join-Path $stage "bin") | Out-Null
Copy-Item -LiteralPath $planner -Destination (Join-Path $stage "bin/cineforge.exe") -Force
# Exclude caches, generated caches and local artifacts from the staged package.
Get-ChildItem -LiteralPath $stage -Recurse -Force | Where-Object {
    $_.PSIsContainer -and ($_.Name -eq ".godot" -or $_.Name -eq "__pycache__")
} | Sort-Object { $_.FullName.Length } -Descending | ForEach-Object {
    if (Test-Path -LiteralPath $_.FullName) { Remove-Item -LiteralPath $_.FullName -Recurse -Force -ErrorAction SilentlyContinue }
}
Get-ChildItem -LiteralPath $stage -Recurse -Force -File | Where-Object {
    $_.Extension -in @(".import", ".pyc") -or $_.Name -eq "render.lock"
} | ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
$revisionRaw = (& git -C $root rev-parse HEAD 2>$null)
$revision = if ($LASTEXITCODE -eq 0) { [string]$revisionRaw } else { "unknown" }
$dirty = @(& git -C $root status --porcelain --untracked-files=normal)
$createdUtc = (Get-Date).ToUniversalTime().ToString("o")
$readme = @"
# CineForge $Version release package

This is a local prototype package, not a production-ready or provider-verified release.
It contains the native resolver/CLI (`bin/cineforge.exe`), Godot demo project with staged
extension (`integrations/godot/demo/bin/cineforge.dll`), original assets, docs, scripts,
examples and source for reproducibility.

The public repository has no confirmed project-wide root license in this snapshot; treat
all bundled source/assets accordingly and do not redistribute third-party content until
licensing is confirmed.

## Windows quick start (PowerShell)
1. Install Godot 4.3 and FFmpeg/FFprobe on PATH.
2. Build nothing for a prebuilt run; verify the staged DLL is current for this package.
3. Render an example into an isolated job:
   ``powershell -ExecutionPolicy Bypass -File scripts/render-story.ps1 -Story examples/cinematics.json -Godot <path-to-godot-console.exe> -SkipBuild -Preset final``
4. Inspect the job manifest: ``build/jobs/<job-id>/manifest.json``; a stable copy is written
   to ``build/story/movie.mp4`` and ``build/story/manifest.json``.
5. Creator commands: ``scripts/studio.ps1 -Command library|new|preview|edit|render`` with
   checked-in ``library/`` presets and ``benchmarks/challenge-20.json``; see
   ``docs/CREATOR_WORKFLOW.md`` and ``docs/STYLE_PROVIDERS.md``.

Generated: $createdUtc
Git revision: $revision
"@
[IO.File]::WriteAllText((Join-Path $stage "README-RELEASE.md"), $readme, $utf8)
$files = @()
foreach ($file in Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName) {
    $relative = $file.FullName.Substring($stage.Length + 1).Replace("\", "/")
    $files += [ordered]@{ path = $relative; bytes = $file.Length; sha256 = (FileSha $file.FullName) }
}
$manifest = [ordered]@{
    schema = "cineforge.release.v1"
    version = $Version
    created_utc = $createdUtc
    git_revision = $revision
    git_dirty = $dirty
    artifacts = [ordered]@{
        cli = [ordered]@{ path = "bin/cineforge.exe"; sha256 = (FileSha (Join-Path $stage "bin/cineforge.exe")); bytes = (Get-Item -LiteralPath (Join-Path $stage "bin/cineforge.exe")).Length }
        godot_extension = [ordered]@{ path = "integrations/godot/demo/bin/cineforge.dll"; sha256 = (FileSha (Join-Path $stage "integrations/godot/demo/bin/cineforge.dll")); bytes = (Get-Item -LiteralPath (Join-Path $stage "integrations/godot/demo/bin/cineforge.dll")).Length }
    }
    files = $files
}
$manifestPath = Join-Path $stage "release-manifest.json"
[IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 20), $utf8)
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, [IO.Compression.CompressionLevel]::Optimal, $false)
$zipHash = FileSha $zip
[IO.File]::WriteAllText($zip + ".sha256", "$zipHash  $(Split-Path -Leaf $zip)`n", $utf8)
Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $releaseRoot ("CineForge-" + $Version + ".manifest.json")) -Force
Write-Host ("Release directory: " + $stage)
Write-Host ("Release package: " + $zip)
Write-Host ("SHA256: " + $zipHash)
