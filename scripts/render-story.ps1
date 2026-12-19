param([Parameter(Mandatory=$true)][string]$Story,[string]$Godot="godot")
$ErrorActionPreference="Stop"
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root "integrations/godot/demo"
$movie=Join-Path $project "movie.json"
$storyPath=(Resolve-Path $Story).Path
$doc=Get-Content -Raw $storyPath | ConvertFrom-Json
if (!$doc.scenes -or $doc.scenes.Count -gt 128) {throw "Invalid scene list"}
$out=Join-Path $root "build/story"
New-Item -ItemType Directory -Force $out | Out-Null
$backup=[IO.File]::ReadAllBytes($movie)
$utf8=New-Object System.Text.UTF8Encoding($false)
$clips=@()
function Run([string]$exe,[string[]]$argv){
 & $exe @argv
 if($LASTEXITCODE -ne 0){throw "$exe failed: $LASTEXITCODE"}
}
try {
 $i=0
 foreach($scene in $doc.scenes){
  if($scene.fps -ne 30){throw "Renderer currently requires 30 fps"}
  $json=$scene | ConvertTo-Json -Depth 100
  [IO.File]::WriteAllText($movie,$json,$utf8)
  & (Join-Path $PSScriptRoot "render-windows.ps1") -Godot $Godot
  $clip=Join-Path $out ("scene-{0:D4}.mp4" -f $i)
  Run "ffmpeg" @("-y","-i",(Join-Path $root "build/cineforge-demo.avi"),"-c:v","libx264","-pix_fmt","yuv420p","-c:a","aac","-ar","48000",$clip)
  $clips+=("file 'scene-{0:D4}.mp4'" -f $i)
  $i++
 }
 $manifest=Join-Path $out "concat.txt"
 [IO.File]::WriteAllLines($manifest,[string[]]$clips,$utf8)
 Run "ffmpeg" @("-y","-f","concat","-safe","1","-i",$manifest,"-c","copy",(Join-Path $out "movie.mp4"))
} finally {
 [IO.File]::WriteAllBytes($movie,$backup)
}
Write-Host (Join-Path $out "movie.mp4")
