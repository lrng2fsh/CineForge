param([string]$Godot = "godot", [switch]$Mp4)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root "integrations/godot/demo"
$build = Join-Path $root "build/godot"
$source = Join-Path $root "integrations/godot"
function Invoke-Checked {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed with exit code $LASTEXITCODE" }
}
$godotExe = (Get-Command $Godot -ErrorAction Stop).Source
Invoke-Checked "cmake" @("-S",$source,"-B",$build,"-G","Visual Studio 17 2022","-A","x64")
Invoke-Checked "cmake" @("--build",$build,"--config","Release","--parallel")
Invoke-Checked $godotExe @("--headless","--path",$project,"--editor","--import")
$out = Join-Path $root "build/cineforge-demo.avi"
Invoke-Checked $godotExe @("--path",$project,"--fixed-fps","30","--write-movie",$out)
if (!(Test-Path $out) -or (Get-Item $out).Length -eq 0) { throw "Movie output missing or empty" }
if ($Mp4) {
    $mp4Path = Join-Path $root "build/cineforge-demo.mp4"
    Invoke-Checked "ffmpeg" @("-y","-i",$out,"-c:v","libx264","-pix_fmt","yuv420p",$mp4Path)
    Write-Host "MP4: $mp4Path"
}
Write-Host "AVI: $out"
