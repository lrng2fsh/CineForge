param(
    [Parameter(Mandatory=$true)][string]$Story,
    [string]$Godot="godot",
    [switch]$SkipBuild,
    [string]$Resolver="",
    [ValidateSet("preview","final")][string]$Preset="final",
    [ValidateSet("voxel","lowpoly","cartoon","anime")][string]$VisualStyle="",
    [string]$JobDir="",
    [switch]$Resume
)
$ErrorActionPreference="Stop"
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root "integrations/godot/demo"
$storyOutDir=Join-Path $root "build/story"
New-Item -ItemType Directory -Force $storyOutDir | Out-Null
$lockPath=Join-Path $storyOutDir "render.lock"
if($SkipBuild -and !(Test-Path -LiteralPath (Join-Path $project "bin/cineforge.dll") -PathType Leaf)){throw "Missing staged extension. Run build-windows.ps1 first."}
if($Resume -and !$JobDir){throw "-Resume requires an explicit -JobDir."}
Get-Command ffmpeg -ErrorAction Stop | Out-Null
Get-Command ffprobe -ErrorAction Stop | Out-Null
Get-Command python -ErrorAction Stop | Out-Null
$ffmpeg=(Get-Command ffmpeg).Source
$ffprobe=(Get-Command ffprobe).Source
$pythonExe=(Get-Command python).Source
$mixer=Join-Path $PSScriptRoot "mix-dialogue-audio.py"
$normalizer=Join-Path $PSScriptRoot "normalize-audio.py"
$utf8=New-Object System.Text.UTF8Encoding($false)
$sha=[Security.Cryptography.SHA256]::Create()
function Key([string]$value){
 return [BitConverter]::ToString($sha.ComputeHash($utf8.GetBytes($value))).Replace("-","").ToLowerInvariant()
}
function FileSha([string]$path){
 if(!(Test-Path -LiteralPath $path -PathType Leaf)){return ""}
 $stream=[IO.File]::OpenRead($path)
 try{return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace("-","").ToLowerInvariant()}finally{$stream.Dispose()}
}
function Run([string]$exe,[string[]]$argv){
 $previous=$ErrorActionPreference
 $ErrorActionPreference="Continue"
 try { & $exe @argv } finally { $ErrorActionPreference=$previous }
 if($LASTEXITCODE -ne 0){throw "$exe failed: $LASTEXITCODE"}
}
function RunCapture([string]$exe,[string[]]$argv){
 $previous=$ErrorActionPreference
 $ErrorActionPreference="Continue"
 try { $output = & $exe @argv 2>&1 } finally { $ErrorActionPreference=$previous }
 return @{ ExitCode=$LASTEXITCODE; Output=@($output) }
}
function Write-JsonFile([string]$path,$value){
 $parent=Split-Path -Parent $path
 if($parent){New-Item -ItemType Directory -Force $parent | Out-Null}
 [IO.File]::WriteAllText($path,($value | ConvertTo-Json -Depth 30),$utf8)
}
function Test-MediaFile([string]$file,[int]$expectedFrames,[string]$label,[int]$width,[int]$height){
 if(!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-Item -LiteralPath $file).Length -le 0){throw "$label missing or empty: $file"}
 $probeResult=RunCapture $ffprobe @("-v","error","-print_format","json","-show_streams","-show_format",$file)
 if($probeResult.ExitCode -ne 0){throw "$label ffprobe failed: $($probeResult.Output -join ' ')"}
 $probe=(($probeResult.Output -join "`n") | ConvertFrom-Json)
 $video=@($probe.streams | Where-Object {$_.codec_type -eq "video"}) | Select-Object -First 1
 $audio=@($probe.streams | Where-Object {$_.codec_type -eq "audio"}) | Select-Object -First 1
 if($null -eq $video -or $video.codec_name -ne "h264" -or [int]$video.width -ne $width -or [int]$video.height -ne $height -or $video.r_frame_rate -ne "30/1"){
  throw "$label invalid video stream (codec/size/fps)"
 }
 if([int]$video.nb_frames -ne $expectedFrames){throw "$label frame count mismatch: expected $expectedFrames got $($video.nb_frames)"}
 if($null -eq $audio -or $audio.codec_name -ne "aac" -or [string]$audio.sample_rate -ne "48000" -or [int]$audio.channels -ne 2){
  throw "$label invalid audio stream (codec/rate/channels)"
 }
 $expectedDuration=[double]$expectedFrames/30.0
 $containerDuration=[double]$probe.format.duration
 if([math]::Abs($containerDuration-$expectedDuration) -gt 0.5){throw "$label duration mismatch: expected ~$expectedDuration got $containerDuration"}
 $decodeResult=RunCapture $ffmpeg @("-v","error","-i",$file,"-f","null","-")
 if($decodeResult.ExitCode -ne 0){throw "$label decode failed: $($decodeResult.Output -join ' ')"}
 return [ordered]@{
  file=(Split-Path -Leaf $file)
  bytes=(Get-Item -LiteralPath $file).Length
  sha256=(FileSha $file)
  video_codec=$video.codec_name
  width=[int]$video.width
  height=[int]$video.height
  fps=$video.r_frame_rate
  frames=[int]$video.nb_frames
  video_duration=[double]$video.duration
  container_duration=$containerDuration
  audio_codec=$audio.codec_name
  audio_sample_rate=[string]$audio.sample_rate
  audio_channels=[int]$audio.channels
  decode_ok=$true
 }
}
function Read-GodotTiming([string]$logPath){
 $timing=[ordered]@{ cpu_seconds=$null; cpu_ms_per_frame=$null; gpu_seconds=$null; gpu_ms_per_frame=$null }
 if(!(Test-Path -LiteralPath $logPath)){return $timing}
 foreach($line in Get-Content -LiteralPath $logPath -ErrorAction SilentlyContinue){
  if($line -match 'CPU time:\s+([\d.]+) seconds \(average:\s+([\d.]+) ms/frame\)'){$timing.cpu_seconds=[double]$Matches[1];$timing.cpu_ms_per_frame=[double]$Matches[2]}
  if($line -match 'GPU time:\s+([\d.]+) seconds \(average:\s+([\d.]+) ms/frame\)'){$timing.gpu_seconds=[double]$Matches[1];$timing.gpu_ms_per_frame=[double]$Matches[2]}
 }
 return $timing
}
$presetSettings=if($Preset -eq "preview"){
 @{width=640;height=360;x264_preset="veryfast";x264_crf=28}
}else{
 @{width=1280;height=720;x264_preset="medium";x264_crf=18}
}
$width=[int]$presetSettings.width;$height=[int]$presetSettings.height;$x264Preset=$presetSettings.x264_preset;$crf=[int]$presetSettings.x264_crf
$lockStream=$null
$lockAcquired=$false
$jobId=""
$jobDirFull=""
try{
 try{$lockStream=[IO.File]::Open($lockPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)}
 catch{throw "Another render job is active (lock: $lockPath). Remove a stale lock only after confirming no render is running."}
 $lockAcquired=$true
 $lockBytes=$utf8.GetBytes("pid=$PID started=$((Get-Date).ToUniversalTime().ToString('o'))`n")
 $lockStream.Write($lockBytes,0,$lockBytes.Length);$lockStream.Flush()
 $createdUtc=(Get-Date).ToUniversalTime().ToString("o")
 if($JobDir){
  $jobDirFull=[IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($JobDir))
  if(Test-Path -LiteralPath $jobDirFull -PathType Leaf){throw "JobDir is a file: $jobDirFull"}
  if((Test-Path -LiteralPath $jobDirFull) -and !$Resume -and @(Get-ChildItem -LiteralPath $jobDirFull -Force).Count -gt 0){
   throw "JobDir is not empty; choose a new directory or pass -Resume: $jobDirFull"
  }
 }else{
  $jobId=(Get-Date).ToString("yyyyMMdd-HHmmss")+"-"+([Guid]::NewGuid().ToString("N").Substring(0,8))
  $jobDirFull=Join-Path $root ("build/jobs/"+$jobId)
 }
 if(!(Test-Path -LiteralPath $jobDirFull)){New-Item -ItemType Directory -Force -Path $jobDirFull | Out-Null}
 $clipsDir=Join-Path $jobDirFull "clips"
 $logsDir=Join-Path $jobDirFull "logs"
 New-Item -ItemType Directory -Force $clipsDir,$logsDir | Out-Null
 $manifestPath=Join-Path $jobDirFull "manifest.json"
 $oldManifest=$null
 $oldClips=@{}
 if($Resume -and (Test-Path -LiteralPath $manifestPath)){
  $oldManifest=Get-Content -Raw $manifestPath | ConvertFrom-Json
  if($oldManifest.job_id){$jobId=$oldManifest.job_id}else{$jobId=Split-Path -Leaf $jobDirFull}
  foreach($oldClip in @($oldManifest.clips)){if($null -ne $oldClip){$oldClips[[int]$oldClip.index]=$oldClip}}
  if($oldManifest.created_utc){$createdUtc=$oldManifest.created_utc}
 }elseif(!$jobId){$jobId=Split-Path -Leaf $jobDirFull}
 if(!$SkipBuild){
  & (Join-Path $PSScriptRoot "build-windows.ps1")
 }
 $dllPath=Join-Path $project "bin/cineforge.dll"
 if(!(Test-Path -LiteralPath $dllPath -PathType Leaf)){throw "Missing staged extension: $dllPath"}
 $godotExe=(Get-Command $Godot -ErrorAction Stop).Source
 $revision=(& git -C $root rev-parse HEAD)
 if($LASTEXITCODE -ne 0){throw "Cannot determine engine revision"}
 $dirty=(& git -C $root status --porcelain --untracked-files=normal)
 $cacheAllowed=$true
 $storyPath=(Resolve-Path $Story).Path
 $inputHash=FileSha $storyPath
 # Resolve continuity with the native story compiler (single source of truth).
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
 }elseif(!(Test-Path -LiteralPath $resolverExe -PathType Leaf)){throw "Resolver not found: $resolverExe"}
 $resolvedStory=Join-Path $jobDirFull "resolved-story.json"
 Run $resolverExe @("resolve-story","--input",$storyPath,"--output",$resolvedStory)
 $doc=Get-Content -Raw $resolvedStory | ConvertFrom-Json
 if(!$doc.scenes -or $doc.scenes.Count -gt 128){throw "Invalid scene list"}
 if($VisualStyle){
  foreach($scene in $doc.scenes){$scene | Add-Member -NotePropertyName visual_style -NotePropertyValue $VisualStyle -Force}
  [IO.File]::WriteAllText($resolvedStory,($doc | ConvertTo-Json -Depth 100),$utf8)
 }
 Copy-Item -LiteralPath $resolvedStory -Destination (Join-Path $storyOutDir "resolved-story.json") -Force
 $resolvedHash=FileSha $resolvedStory
 $fileHashes=[ordered]@{}
 foreach($relative in @(
  "integrations/godot/demo/bin/cineforge.dll",
  "integrations/godot/demo/project.godot",
  "integrations/godot/demo/main.gd",
  "integrations/godot/demo/dialogue.gd",
  "integrations/godot/demo/combat_rig.gd",
  "integrations/godot/demo/visual_style.gd",
  "integrations/godot/demo/style_voxel.gd",
  "integrations/godot/demo/style_lowpoly.gd",
  "integrations/godot/demo/style_cartoon.gd",
  "integrations/godot/demo/style_anime.gd",
  "integrations/godot/demo/anime_toon.gdshader",
  "integrations/godot/demo/environment_fx.gd",
  "scripts/render-story.ps1",
  "scripts/render-windows.ps1",
  "scripts/mix-dialogue-audio.py",
  "scripts/normalize-audio.py"
 )){
  $fileHashes[$relative]=FileSha (Join-Path $root $relative)
 }
 $assetsDir=Join-Path $project "assets"
 if(Test-Path -LiteralPath $assetsDir -PathType Container){
  foreach($assetFile in Get-ChildItem -LiteralPath $assetsDir -Recurse -File | Where-Object {$_.Extension -ne ".import"} | Sort-Object FullName){
   $relative=$assetFile.FullName.Substring($root.Length+1).Replace("\","/")
   $fileHashes[$relative]=FileSha $assetFile.FullName
  }
 }
 $godotHash=FileSha $godotExe
 $ffmpegVersionResult=RunCapture $ffmpeg @("-version")
 $ffmpegVersion=if($ffmpegVersionResult.Output.Count -gt 0){[string]$ffmpegVersionResult.Output[0].ToString()}else{"unknown"}
 $hashParts=@()
 foreach($hashKey in ($fileHashes.Keys | Sort-Object)){$hashParts+=$hashKey+"="+$fileHashes[$hashKey]}
 $cacheBase="v4|preset=$Preset|size=${width}x${height}|fps=30|x264=$x264Preset/$crf|godot=$godotHash|ffmpeg=$ffmpegVersion|git=$revision|dirty=$($dirty -join ';')|files=$($hashParts -join ';')"
 $cacheDir=Join-Path $root "build/cache/clips"
 if($cacheAllowed){New-Item -ItemType Directory -Force $cacheDir | Out-Null}
 $machine=[ordered]@{
  computer_name=$env:COMPUTERNAME
  processor_identifier=$env:PROCESSOR_IDENTIFIER
  os=[Environment]::OSVersion.VersionString
  powershell=$PSVersionTable.PSVersion.ToString()
 }
 try{
  $gpu=Get-CimInstance Win32_VideoController | Select-Object -First 1
  if($gpu){$machine["gpu_name"]=$gpu.Name;$machine["gpu_reported_adapter_ram_bytes"]=[int64]$gpu.AdapterRAM}
 }catch{}
 try{
  $cpu=Get-CimInstance Win32_Processor | Select-Object -First 1
  if($cpu){$machine["cpu_name"]=$cpu.Name;$machine["logical_processors"]=[int]$cpu.NumberOfLogicalProcessors}
 }catch{}
 $jobWatch=[Diagnostics.Stopwatch]::StartNew()
 $clipRecords=@()
 $imported=$false
 $godotImportLog=Join-Path $logsDir "godot-import.log"
 function Build-Manifest([string]$status,$finalRecord){
  return [ordered]@{
   schema="cineforge.render-manifest.v1"
   job_id=$jobId
   created_utc=$createdUtc
   updated_utc=(Get-Date).ToUniversalTime().ToString("o")
   status=$status
   preset=$Preset
   settings=[ordered]@{
    width=$width;height=$height;fps=30;x264_preset=$x264Preset;x264_crf=$crf
    audio_codec="aac";audio_sample_rate=48000;audio_channels=2;audio_bitrate="128k"
    audio_normalizer="two-pass loudnorm I=-16 TP=-1.5 LRA=11"
    visual_style_override=$VisualStyle
    cache_key_version=4
   }
   dependencies=[ordered]@{
    git_revision=$revision;git_dirty=$dirty;godot_path=$godotExe;godot_sha256=$godotHash
    ffmpeg_path=$ffmpeg;ffmpeg_version=$ffmpegVersion;python_path=$pythonExe
    files=$fileHashes
   }
   story=[ordered]@{input_path=$storyPath;input_sha256=$inputHash;resolved_path="resolved-story.json";resolved_sha256=$resolvedHash}
   clips=$clipRecords
   concat_seconds=0
   final=$finalRecord
   timings=[ordered]@{elapsed_seconds=[math]::Round($jobWatch.Elapsed.TotalSeconds,3)}
   machine=$machine
  }
 }
 $concatSeconds=0
 $finalRecord=$null
 $expectedTotalFrames=0
 for($i=0;$i -lt $doc.scenes.Count;$i++){
  $scene=$doc.scenes[$i]
  if([int]$scene.fps -ne 30){throw "Renderer currently requires 30 fps"}
  $json=$scene | ConvertTo-Json -Depth 100
  $key=Key ("$cacheBase|scene=$json")
  $expectedFrames=[int]$scene.ticks+1
  $expectedTotalFrames+=$expectedFrames
  $clipName=("scene-{0:D4}.mp4" -f $i)
  $clipPath=Join-Path $clipsDir $clipName
  $metaPath=Join-Path $clipsDir ("scene-{0:D4}.json" -f $i)
  $hasAudio=([bool]$scene.music) -or (@($scene.sfx | Where-Object { $_.audio }).Count -gt 0) -or (@($scene.dialogue | Where-Object { $_.audio }).Count -gt 0)
  $record=$null
  if($Resume -and $oldClips.ContainsKey($i)){
   $old=$oldClips[$i]
   if($old.key -eq $key -and (Test-Path -LiteralPath $clipPath -PathType Leaf) -and (FileSha $clipPath) -eq [string]$old.validation.sha256){
    $old.resumed=$true
    $record=$old
    $clipRecords+=$record
    Write-Host ("Resumed clip {0}: {1}" -f $i,$clipName)
   }
  }
  if($null -eq $record -and $cacheAllowed -and !$hasAudio){
   $cacheFile=Join-Path $cacheDir ($key+".mp4")
   if((Test-Path -LiteralPath $cacheFile -PathType Leaf) -and (Get-Item -LiteralPath $cacheFile).Length -gt 0){
    Copy-Item -LiteralPath $cacheFile -Destination $clipPath -Force
    try{
     $cachedValidation=Test-MediaFile $clipPath $expectedFrames "cached clip $i" $width $height
     $record=[ordered]@{
      index=$i;key=$key;scene_id=[string]$scene.id;location=[string]$scene.location
      resumed=$false;cached=$true;has_audio=$false;render_seconds=0;encode_seconds=0
      godot=[ordered]@{cpu_seconds=$null;cpu_ms_per_frame=$null;gpu_seconds=$null;gpu_ms_per_frame=$null;seconds=0;peak_working_set_bytes=$null;avi_bytes=$null}
      validation=$cachedValidation
     }
     Write-JsonFile $metaPath $record
     $clipRecords+=$record
     Write-Host ("Cached clip {0}: {1}" -f $i,$clipName)
    }catch{
     Remove-Item -LiteralPath $cacheFile -Force -ErrorAction SilentlyContinue
     $record=$null
    }
   }
  }
  if($null -eq $record){
   $clipWatch=[Diagnostics.Stopwatch]::StartNew()
   $sceneMovie=Join-Path $jobDirFull ("scene-{0:D4}-movie.json" -f $i)
   [IO.File]::WriteAllText($sceneMovie,$json,$utf8)
   $avi=Join-Path $jobDirFull ("scene-{0:D4}.avi" -f $i)
   $sceneLog=Join-Path $logsDir ("scene-{0:D4}-godot.log" -f $i)
   $sceneMetrics=Join-Path $logsDir ("scene-{0:D4}-godot-metrics.json" -f $i)
   & (Join-Path $PSScriptRoot "render-windows.ps1") -Godot $Godot -SkipImport:$imported -MoviePath $sceneMovie -Resolution "${width}x${height}" -UserArgs @("--size=${width}x${height}") -MovieOut $avi -LogPath $sceneLog -ImportLogPath $godotImportLog -MetricsPath $sceneMetrics | Out-Host
   $imported=$true
   $renderSeconds=$clipWatch.Elapsed.TotalSeconds
   $godotTiming=Read-GodotTiming $sceneLog
   $metrics=$null
   if(Test-Path -LiteralPath $sceneMetrics){$metrics=Get-Content -Raw $sceneMetrics | ConvertFrom-Json}
   $encodeWatch=[Diagnostics.Stopwatch]::StartNew()
   $duration=([double]$scene.ticks+1.0)/[double]$scene.fps
   if($hasAudio){
    $sceneAudioJson=Join-Path $jobDirFull ("scene-{0:D4}-dialogue.json" -f $i)
    [IO.File]::WriteAllText($sceneAudioJson,$json,$utf8)
    $audioWav=Join-Path $jobDirFull ("scene-{0:D4}-audio.wav" -f $i)
    $audioNorm=Join-Path $jobDirFull ("scene-{0:D4}-audio-normalized.wav" -f $i)
    Run $pythonExe @($mixer,$sceneAudioJson,"--project",$project,"--output",$audioWav)
    Run $pythonExe @($normalizer,$audioWav,$audioNorm)
    Run $ffmpeg @("-y","-i",$avi,"-i",$audioNorm,"-map","0:v:0","-map","1:a:0","-c:v","libx264","-preset",$x264Preset,"-crf","$crf","-pix_fmt","yuv420p","-c:a","aac","-b:a","128k","-ar","48000","-ac","2","-shortest",$clipPath)
   }else{
    Run $ffmpeg @("-y","-i",$avi,"-f","lavfi","-t",("{0:F6}" -f $duration),"-i","anullsrc=r=48000:cl=stereo","-map","0:v:0","-map","1:a:0","-c:v","libx264","-preset",$x264Preset,"-crf","$crf","-pix_fmt","yuv420p","-c:a","aac","-b:a","128k","-ar","48000","-ac","2","-shortest",$clipPath)
   }
   $encodeSeconds=$encodeWatch.Elapsed.TotalSeconds
   $validation=Test-MediaFile $clipPath $expectedFrames "clip $i" $width $height
   $peakBytes=$null;$aviBytes=$null;$godotSeconds=$null
   if($metrics){$peakBytes=$metrics.peak_working_set_bytes;$aviBytes=$metrics.avi_bytes;$godotSeconds=$metrics.seconds}
   $record=[ordered]@{
    index=$i;key=$key;scene_id=[string]$scene.id;location=[string]$scene.location
    resumed=$false;cached=$false;has_audio=$hasAudio
    render_seconds=[math]::Round($renderSeconds,3);encode_seconds=[math]::Round($encodeSeconds,3)
    godot=[ordered]@{cpu_seconds=$godotTiming.cpu_seconds;cpu_ms_per_frame=$godotTiming.cpu_ms_per_frame;gpu_seconds=$godotTiming.gpu_seconds;gpu_ms_per_frame=$godotTiming.gpu_ms_per_frame;seconds=$godotSeconds;peak_working_set_bytes=$peakBytes;avi_bytes=$aviBytes}
    validation=$validation
   }
   Write-JsonFile $metaPath $record
   $clipRecords+=$record
   if($cacheAllowed -and !$hasAudio){Copy-Item -LiteralPath $clipPath -Destination (Join-Path $cacheDir ($key+".mp4")) -Force}
   Write-Host ("Rendered clip {0}: {1}" -f $i,$clipName)
  }
  Write-JsonFile $manifestPath (Build-Manifest "running" $null)
 }
 $concatWatch=[Diagnostics.Stopwatch]::StartNew()
 $concatManifest=Join-Path $jobDirFull "concat.txt"
 $concatLines=@()
 for($i=0;$i -lt $doc.scenes.Count;$i++){$concatLines+=("file 'clips/scene-{0:D4}.mp4'" -f $i)}
 [IO.File]::WriteAllLines($concatManifest,[string[]]$concatLines,$utf8)
 $finalMovie=Join-Path $jobDirFull "movie.mp4"
 Run $ffmpeg @("-y","-f","concat","-safe","1","-i",$concatManifest,"-c","copy",$finalMovie)
 $concatSeconds=$concatWatch.Elapsed.TotalSeconds
 $finalValidation=Test-MediaFile $finalMovie $expectedTotalFrames "final movie" $width $height
 $finalRecord=[ordered]@{
  file="movie.mp4";bytes=$finalValidation.bytes;sha256=$finalValidation.sha256
  video_codec=$finalValidation.video_codec;width=$finalValidation.width;height=$finalValidation.height
  fps=$finalValidation.fps;frames=$finalValidation.frames;video_duration=$finalValidation.video_duration
  container_duration=$finalValidation.container_duration;audio_codec=$finalValidation.audio_codec
  audio_sample_rate=$finalValidation.audio_sample_rate;audio_channels=$finalValidation.audio_channels
  decode_ok=$finalValidation.decode_ok;validation=$finalValidation
 }
 Copy-Item -LiteralPath $finalMovie -Destination (Join-Path $storyOutDir "movie.mp4") -Force
 $finalManifest=Build-Manifest "complete" $finalRecord
 $finalManifest["concat_seconds"]=[math]::Round($concatSeconds,3)
 $finalManifest["timings"]=[ordered]@{elapsed_seconds=[math]::Round($jobWatch.Elapsed.TotalSeconds,3);concat_seconds=[math]::Round($concatSeconds,3)}
 Write-JsonFile $manifestPath $finalManifest
 Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $storyOutDir "manifest.json") -Force
 Write-Host ("Job: "+$jobDirFull)
 Write-Host ("Manifest: "+$manifestPath)
 Write-Host (Join-Path $storyOutDir "movie.mp4")
}finally{
 if($lockStream){$lockStream.Dispose();$lockStream=$null}
 if($lockAcquired -and (Test-Path -LiteralPath $lockPath)){Remove-Item -LiteralPath $lockPath -Force -ErrorAction SilentlyContinue}
}
