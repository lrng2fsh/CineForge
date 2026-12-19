param(
    [ValidateSet("Release", "Debug")][string]$Configuration = "Release",
    [ValidateRange(1, 64)][int]$Jobs = 4
)
$ErrorActionPreference = "Stop"
# ValidateSet is case-insensitive; CMake build type names are canonical.
$Configuration = if ($Configuration -ieq "Debug") { "Debug" } else { "Release" }
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root "integrations/godot"
# Keep the legacy build/godot tree intact and isolate Debug and Release.
$build = Join-Path $root ("build/godot-" + $Configuration.ToLowerInvariant())
$native = Join-Path $build "native"
$bin = Join-Path $source "demo/bin"
function Invoke-Checked {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed with exit code $LASTEXITCODE" }
}
Invoke-Checked "cmake" @("-S", $source, "-B", $build, "-G", "Visual Studio 17 2022", "-A", "x64", "-DCMAKE_BUILD_TYPE=$Configuration", "-DCINEFORGE_GODOT_OUTPUT_DIRECTORY=$native")
Invoke-Checked "cmake" @("--build", $build, "--config", $Configuration, "--target", "cineforge_godot", "--parallel", "$Jobs")
$dll = Join-Path $native "cineforge.dll"
if (!(Test-Path -LiteralPath $dll -PathType Leaf) -or (Get-Item -LiteralPath $dll).Length -eq 0) {
    throw "CineForge extension missing after build: $dll"
}
New-Item -ItemType Directory -Force -Path $bin | Out-Null
# Always stage the selected configuration, including on incremental builds.
Copy-Item -LiteralPath $dll -Destination (Join-Path $bin "cineforge.dll") -Force
Write-Host "Built $Configuration extension: $(Join-Path $bin 'cineforge.dll')"
