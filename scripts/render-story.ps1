param([Parameter(Mandatory=$true)][string]$Story,[string]$Godot="godot",[switch]$SkipBuild)
$ErrorActionPreference="Stop"
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root "integrations/godot/demo"
$movie=Join-Path $project "movie.json"
if($SkipBuild -and !(Test-Path -LiteralPath (Join-Path $project "bin/cineforge.dll") -PathType Leaf)){throw "Missing staged extension. Run build-windows.ps1 first."}
Get-Command ffmpeg -ErrorAction Stop | Out-Null
$storyPath=(Resolve-Path $Story).Path
$doc=Get-Content -Raw $storyPath | ConvertFrom-Json
if (!$doc.scenes -or $doc.scenes.Count -gt 128) {throw "Invalid scene list"}
$out=Join-Path $root "build/story"
New-Item -ItemType Directory -Force $out | Out-Null
$backup=[IO.File]::ReadAllBytes($movie)
# Resolve consecutive same-location actor and dropped-object continuity before hashing.
$positions=@{}
$swords=@{}
$objectPositions=@{}
$location=$null
foreach($scene in $doc.scenes){
 if($doc.appearances){
  $scene | Add-Member -NotePropertyName appearances -NotePropertyValue $doc.appearances -Force
 }
 if(!$scene.location -or $scene.location -ne $location){$positions=@{};$swords=@{};$objectPositions=@{}}
 foreach($actor in $scene.actors){
  if($positions.ContainsKey($actor.id)){$actor.start=$positions[$actor.id]}
  if($swords.ContainsKey($actor.id)){
   # Equipment persists at the same location; no implicit sheathing.
   $actor | Add-Member -NotePropertyName sword -NotePropertyValue $swords[$actor.id] -Force
  }
  $swords[$actor.id]=[bool]$actor.sword -or @($scene.actions | Where-Object {$_.kind -eq "draw_sword" -and $_.actor -eq $actor.id}).Count -gt 0
  $positions[$actor.id]=$actor.start
  foreach($move in @($scene.actions | Where-Object {($_.kind -eq "move" -or $_.kind -eq "run") -and $_.actor -eq $actor.id} | Sort-Object end)){
   $positions[$actor.id]=$move.destination
  }
 }
 foreach($obj in $scene.objects){
  if($objectPositions.ContainsKey($obj.id)){$obj.position=$objectPositions[$obj.id]}
  $objectPositions[$obj.id]=$obj.position
  $events=@($scene.object_events | Where-Object {$_.object -eq $obj.id} | Sort-Object tick)
  if($events.Count -gt 0){
   # Object event state must be resolved by the native compiler; do not guess.
   $objectPositions.Remove($obj.id)
  }
 }
 $location=$scene.location
}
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
function Run([string]$exe,[string[]]$argv){
 & $exe @argv
 if($LASTEXITCODE -ne 0){throw "$exe failed: $LASTEXITCODE"}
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
