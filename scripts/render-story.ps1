param([Parameter(Mandatory=$true)][string]$Story,[string]$Godot="godot",[switch]$SkipBuild,[string]$Resolver="")
$ErrorActionPreference="Stop"
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root "integrations/godot/demo"
$movie=Join-Path $project "movie.json"
if($SkipBuild -and !(Test-Path -LiteralPath (Join-Path $project "bin/cineforge.dll") -PathType Leaf)){throw "Missing staged extension. Run build-windows.ps1 first."}
Get-Command ffmpeg -ErrorAction Stop | Out-Null
Get-Command python -ErrorAction Stop | Out-Null
$mixer=Join-Path $PSScriptRoot "mix-dialogue-audio.py"
$normalizer=Join-Path $PSScriptRoot "normalize-audio.py"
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
  $key=Key ("v3|$revision|$Godot|$json")
  $cached=Join-Path $out ("cache-"+$key+".mp4")
  $hasAudio=([bool]$scene.music) -or (@($scene.sfx | Where-Object { $_.audio }).Count -gt 0) -or (@($scene.dialogue | Where-Object { $_.audio }).Count -gt 0)
  if($cacheAllowed -and !$hasAudio -and (Test-Path $cached) -and (Get-Item $cached).Length -gt 0){
   Copy-Item $cached $clip -Force
  } else {
   if (!$built -and !$SkipBuild) {
    & (Join-Path $PSScriptRoot "build-windows.ps1")
    $built=$true
   }
   [IO.File]::WriteAllText($movie,$json,$utf8)
   & (Join-Path $PSScriptRoot "render-windows.ps1") -Godot $Godot
   $avi=Join-Path $root "build/cineforge-demo.avi"
   if($hasAudio){
    $sceneAudioJson=Join-Path $out ("scene-{0:D4}-dialogue.json" -f $i)
    [IO.File]::WriteAllText($sceneAudioJson,$json,$utf8)
    $audioWav=Join-Path $out ("scene-{0:D4}-audio.wav" -f $i)
    $audioNorm=Join-Path $out ("scene-{0:D4}-audio-normalized.wav" -f $i)
    Run "python" @($mixer,$sceneAudioJson,"--project",$project,"--output",$audioWav)
    Run "python" @($normalizer,$audioWav,$audioNorm)
    Run "ffmpeg" @("-y","-i",$avi,"-i",$audioNorm,"-map","0:v:0","-map","1:a:0","-c:v","libx264","-pix_fmt","yuv420p","-c:a","aac","-b:a","128k","-ar","48000","-ac","2","-shortest",$clip)
   } else {
    $duration=([double]$scene.ticks+1.0)/[double]$scene.fps
    Run "ffmpeg" @("-y","-i",$avi,"-f","lavfi","-t",("{0:F6}" -f $duration),"-i","anullsrc=r=48000:cl=stereo","-map","0:v:0","-map","1:a:0","-c:v","libx264","-pix_fmt","yuv420p","-c:a","aac","-b:a","128k","-ar","48000","-ac","2","-shortest",$clip)
   }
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
