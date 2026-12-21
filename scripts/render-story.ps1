param([Parameter(Mandatory=$true)][string]$Story,[string]$Godot="godot",[switch]$SkipBuild,[string]$Resolver="")
$ErrorActionPreference="Stop"
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root "integrations/godot/demo"
$movie=Join-Path $project "movie.json"
if($SkipBuild -and !(Test-Path -LiteralPath (Join-Path $project "bin/cineforge.dll") -PathType Leaf)){throw "Missing staged extension. Run build-windows.ps1 first."}
Get-Command ffmpeg -ErrorAction Stop | Out-Null
$storyPath=(Resolve-Path $Story).Path
$out=Join-Path $root "build/story"
New-Item -ItemType Directory -Force $out | Out-Null
function Run([string]$exe,[string[]]$argv){
 $previous=$ErrorActionPreference
 $ErrorActionPreference="Continue"
 try { & $exe @argv } finally { $ErrorActionPreference=$previous }
 if($LASTEXITCODE -ne 0){throw "$exe failed: $LASTEXITCODE"}
}
# Continuity is resolved by the native story compiler, the single source of truth.
$resolverExe=$Resolver
if(!$resolverExe){
 $resolverExe=Join-Path $root "build/director/Release/cineforge.exe"
 $resolverBuild=Join-Path $root "build/director"
 $needsResolver=!(Test-Path -LiteralPath $resolverExe -PathType Leaf)
 if(!$needsResolver){
  $stamp=(Get-Item -LiteralPath $resolverExe).LastWriteTimeUtc
  $newer=@(Get-ChildItem -LiteralPath (Join-Path $root "engine"),(Join-Path $root "applications"),(Join-Path $root "CMakeLists.txt") -Recurse -File | Where-Object {$_.LastWriteTimeUtc -gt $stamp})
  $needsResolver=$newer.Count -gt 0
 }
 if($needsResolver){
  Run "cmake" @("-S",$root,"-B",$resolverBuild,"-G","Visual Studio 17 2022","-A","x64")
  Run "cmake" @("--build",$resolverBuild,"--config","Release","--target","cineforge")
 }
} elseif(!(Test-Path -LiteralPath $resolverExe -PathType Leaf)){throw "Resolver not found: $resolverExe"}
$resolvedStory=Join-Path $out "resolved-story.json"
Run $resolverExe @("resolve-story","--input",$storyPath,"--output",$resolvedStory)
$doc=Get-Content -Raw $resolvedStory | ConvertFrom-Json
if(!$doc.scenes -or $doc.scenes.Count -gt 128){throw "Invalid scene list"}
$backup=[IO.File]::ReadAllBytes($movie)
$utf8=New-Object System.Text.UTF8Encoding($false)
$clips=@()
# Cache only silent scenes; external speech assets need their own dependency tracking.
$revision=(& git -C $root rev-parse HEAD)
if($LASTEXITCODE -ne 0){throw "Cannot determine engine revision"}
$dirty=(& git -C $root status --porcelain --untracked-files=normal)
$cacheAllowed= !$dirty
$sha=[Security.Cryptography.SHA256]::Create()
function Key([string]$value){
 return [BitConverter]::ToString($sha.ComputeHash($utf8.GetBytes($value))).Replace("-","").ToLowerInvariant()
}
try {
 $i=0
 $built=$false
 foreach($scene in $doc.scenes){
  if($scene.fps -ne 30){throw "Renderer currently requires 30 fps"}
  $json=$scene | ConvertTo-Json -Depth 100
  $clip=Join-Path $out ("scene-{0:D4}.mp4" -f $i)
  $key=Key ("v1|$revision|$Godot|$json")
  $cached=Join-Path $out ("cache-"+$key+".mp4")
  $hasAudio=@($scene.dialogue | Where-Object { $_.audio }).Count -gt 0
  if($cacheAllowed -and !$hasAudio -and (Test-Path $cached) -and (Get-Item $cached).Length -gt 0){
   Copy-Item $cached $clip -Force
  } else {
   if (!$built -and !$SkipBuild) {
    & (Join-Path $PSScriptRoot "build-windows.ps1")
    $built=$true
   }
   [IO.File]::WriteAllText($movie,$json,$utf8)
   & (Join-Path $PSScriptRoot "render-windows.ps1") -Godot $Godot
   Run "ffmpeg" @("-y","-i",(Join-Path $root "build/cineforge-demo.avi"),"-c:v","libx264","-pix_fmt","yuv420p","-c:a","aac","-ar","48000",$clip)
   if($cacheAllowed -and !$hasAudio){Copy-Item $clip $cached -Force}
  }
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
