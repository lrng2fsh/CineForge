param([string]$Godot = "godot", [switch]$Mp4, [switch]$Build)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root "integrations/godot/demo"
function Invoke-Checked {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed with exit code $LASTEXITCODE" }
}
$godotExe = (Get-Command $Godot -ErrorAction Stop).Source
if ($Build) {
    & (Join-Path $PSScriptRoot "build-windows.ps1")
}
$dll = Join-Path $project "bin/cineforge.dll"
if (!(Test-Path -LiteralPath $dll -PathType Leaf) -or (Get-Item -LiteralPath $dll).Length -eq 0) {
    throw "Missing CineForge extension. Run scripts/build-windows.ps1 first, or pass -Build."
}
New-Item -ItemType Directory -Force -Path (Join-Path $root "build") | Out-Null
Invoke-Checked $godotExe @("--headless","--path",$project,"--editor","--import")
$out = Join-Path $root "build/cineforge-demo.avi"
# Do not mistake a previous successful render for a new one.
if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Force }
Invoke-Checked $godotExe @("--path",$project,"--fixed-fps","30","--write-movie",$out)
if (!(Test-Path $out) -or (Get-Item $out).Length -eq 0) { throw "Movie output missing or empty" }
if ($Mp4) {
    $mp4Path = Join-Path $root "build/cineforge-demo.mp4"
    Invoke-Checked "ffmpeg" @("-y","-i",$out,"-c:v","libx264","-pix_fmt","yuv420p",$mp4Path)
    Write-Host "MP4: $mp4Path"
}
Write-Host "AVI: $out"
