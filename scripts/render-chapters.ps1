[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string[]]$Stories,
    [string]$Godot = "godot",
    [ValidateSet("preview","final")][string]$Preset = "preview",
    [string]$OutputDir,
    [string]$Output,
    [switch]$SkipBuild,
    [switch]$Resume,
    [switch]$CarryState,
    [string]$Resolver
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$utf8 = New-Object System.Text.UTF8Encoding($false)
if ($Stories.Count -eq 0 -or $Stories.Count -gt 128) { throw "Provide 1-128 chapter stories." }
if (!$OutputDir) { $OutputDir = Join-Path $root ("build/chapters/" + (Get-Date -Format "yyyyMMdd-HHmmss")) }
if ([IO.Path]::IsPathRooted($OutputDir)) { $outDir = [IO.Path]::GetFullPath($OutputDir) } else { $outDir = [IO.Path]::GetFullPath((Join-Path (Get-Location).Path $OutputDir)) }
if (Test-Path -LiteralPath $outDir) {
    if (!$Resume -and @(Get-ChildItem -LiteralPath $outDir -Force).Count -gt 0) { throw "OutputDir is not empty: $outDir (choose a new directory or pass -Resume)." }
} else { New-Item -ItemType Directory -Force $outDir | Out-Null }
$renderScript = Join-Path $PSScriptRoot "render-story.ps1"
function FileSha([string]$path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($path)
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace("-", "").ToLowerInvariant() } finally { $stream.Dispose(); $sha.Dispose() }
}
function Run-Native([string]$exe, [string[]]$arguments, [string]$logPath) {
    $previous = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $exe @arguments *> $logPath } finally { $ErrorActionPreference = $previous }
    if ($LASTEXITCODE -ne 0) { throw "$exe failed ($LASTEXITCODE); see $logPath" }
}
$chapterRecords = @()
$chapterFiles = @()
$totalFrames = 0
$started = (Get-Date).ToUniversalTime().ToString("o")
$watch = [Diagnostics.Stopwatch]::StartNew()
$previousResolved = $null
for ($i = 0; $i -lt $Stories.Count; $i++) {
    $storyPath = (Resolve-Path -LiteralPath $Stories[$i]).Path
    $chapterDir = Join-Path $outDir ("chapter-{0:D2}" -f ($i + 1))
    $jobDir = Join-Path $chapterDir "job"
    $log = Join-Path $chapterDir "render.log"
    New-Item -ItemType Directory -Force $chapterDir | Out-Null
    if ($CarryState -and $previousResolved -and (Test-Path -LiteralPath $previousResolved -PathType Leaf)) {
        $chainedStory = Join-Path $chapterDir "story.with-state.json"
        Run-Native "python" @((Join-Path $PSScriptRoot "apply-chapter-state.py"), "--previous", $previousResolved, "--chapter", $storyPath, "--output", $chainedStory) (Join-Path $chapterDir "carry-state.log")
        $storyPath = $chainedStory
    }
    $renderArgs = @("-ExecutionPolicy", "Bypass", "-File", $renderScript, "-Story", $storyPath, "-Godot", $Godot, "-Preset", $Preset, "-JobDir", $jobDir, "-SkipBuild")
    if ($Resume) { $renderArgs += "-Resume" }
    if ($Resolver) { $renderArgs += @("-Resolver", (Resolve-Path -LiteralPath $Resolver).Path) }
    Run-Native "powershell" $renderArgs $log
    $manifestPath = Join-Path $jobDir "manifest.json"
    if (!(Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw "Missing chapter manifest: $manifestPath" }
    $manifest = Get-Content -Raw -LiteralPath $manifestPath | ConvertFrom-Json
    if ($manifest.status -ne "complete" -or -not $manifest.final.decode_ok) { throw "Chapter failed validation: $storyPath" }
    $clip = Join-Path $jobDir "movie.mp4"
    if (!(Test-Path -LiteralPath $clip -PathType Leaf)) { throw "Missing chapter movie: $clip" }
    $chapterFiles += $clip
    $previousResolved = Join-Path $jobDir "resolved-story.json"
    $frames = [int]$manifest.final.frames
    $totalFrames += $frames
    $chapterRecords += [ordered]@{
        index = $i + 1
        story = $storyPath
        story_sha256 = (FileSha $storyPath)
        job_manifest = $manifestPath.Substring($outDir.Length + 1).Replace("\", "/")
        movie = $clip.Substring($outDir.Length + 1).Replace("\", "/")
        frames = $frames
        width = [int]$manifest.final.width
        height = [int]$manifest.final.height
        decode_ok = [bool]$manifest.final.decode_ok
        bytes = [int64]$manifest.final.bytes
        sha256 = [string]$manifest.final.sha256
        elapsed_seconds = if ($manifest.timings) { [double]$manifest.timings.elapsed_seconds } else { $null }
    }
}
$concatList = Join-Path $outDir "chapters.txt"
$lines = @()
foreach ($file in $chapterFiles) { $lines += ("file '" + $file.Replace("\", "/").Replace("'", "'\''") + "'") }
[IO.File]::WriteAllLines($concatList, $lines, $utf8)
$finalPath = if ($Output) { [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)) } else { Join-Path $outDir "movie.mp4" }
New-Item -ItemType Directory -Force (Split-Path -Parent $finalPath) | Out-Null
$concatLog = Join-Path $outDir "concat.log"
Run-Native "ffmpeg" @("-y", "-f", "concat", "-safe", "0", "-i", $concatList, "-c", "copy", "-movflags", "+faststart", $finalPath) $concatLog
$ffprobe = (Get-Command ffprobe).Source
$probeJson = Join-Path $outDir "final-probe.json"
Run-Native $ffprobe @("-v", "error", "-select_streams", "v:0", "-count_frames", "-show_entries", "stream=width,height,r_frame_rate,nb_read_frames,codec_name", "-show_entries", "format=duration", "-of", "json", $finalPath) $probeJson
$probe = Get-Content -Raw -LiteralPath $probeJson | ConvertFrom-Json
$vstream = @($probe.streams)[0]
if ([int]$vstream.nb_read_frames -ne $totalFrames) { throw "Final chapter movie frame mismatch: expected $totalFrames, got $($vstream.nb_read_frames)" }
$decodeLog = Join-Path $outDir "final-decode.log"
Run-Native "ffmpeg" @("-v", "error", "-i", $finalPath, "-f", "null", "-") $decodeLog
$watch.Stop()
$finalHash = FileSha $finalPath
$finalBytes = (Get-Item -LiteralPath $finalPath).Length
$manifestOut = [ordered]@{
    schema = "cineforge.chapter-render.v1"
    created_utc = (Get-Date).ToUniversalTime().ToString("o")
    started_utc = $started
    wall_seconds = [math]::Round($watch.Elapsed.TotalSeconds, 3)
    preset = $Preset
    chapters = $chapterRecords
    final = [ordered]@{
        path = $finalPath
        width = [int]$vstream.width
        height = [int]$vstream.height
        fps = [string]$vstream.r_frame_rate
        frames = [int]$vstream.nb_read_frames
        duration_seconds = [double]$probe.format.duration
        codec = [string]$vstream.codec_name
        decode_ok = $true
        bytes = $finalBytes
        sha256 = $finalHash
    }
}
$manifestPath = Join-Path $outDir "chapters-manifest.json"
[IO.File]::WriteAllText($manifestPath, (($manifestOut | ConvertTo-Json -Depth 30) + "`n"), $utf8)
Write-Host ("Chapters rendered: {0}" -f $Stories.Count)
Write-Host ("Movie: " + $finalPath)
Write-Host ("Manifest: " + $manifestPath)
Write-Host ("Frames: {0} | bytes: {1} | SHA256: {2}" -f $totalFrames, $finalBytes, $finalHash)
