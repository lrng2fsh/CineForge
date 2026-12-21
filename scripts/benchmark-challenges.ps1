[CmdletBinding()]
param(
    [string]$Manifest,
    [string]$Godot = "godot",
    [ValidateSet("preview","final")][string]$Preset = "preview",
    [string]$OutputDir,
    [string]$FFmpeg = "ffmpeg",
    [switch]$PlanOnly,
    [switch]$SkipBuild,
    [switch]$SkipNativeBuild,
    [switch]$Resume,
    [string[]]$Case
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$utf8 = New-Object System.Text.UTF8Encoding($false)
if (!$Manifest) { $Manifest = Join-Path $root "benchmarks/challenge-20.json" }
if (!(Test-Path -LiteralPath $Manifest -PathType Leaf)) { throw "Manifest not found: $Manifest" }
$manifestPath = (Resolve-Path -LiteralPath $Manifest).Path
if (!$OutputDir) { $OutputDir = Join-Path $root ("build/benchmarks/run-" + (Get-Date -Format "yyyyMMdd-HHmmss")) }
if ([IO.Path]::IsPathRooted($OutputDir)) { $outDir = [IO.Path]::GetFullPath($OutputDir) } else { $outDir = [IO.Path]::GetFullPath((Join-Path (Get-Location).Path $OutputDir)) }
if (Test-Path -LiteralPath $outDir) {
    if (!$Resume -and @(Get-ChildItem -LiteralPath $outDir -Force).Count -gt 0) { throw "OutputDir is not empty: $outDir. Choose a new directory or pass -Resume." }
} else { New-Item -ItemType Directory -Force $outDir | Out-Null }

function FileSha([string]$path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($path)
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace("-", "").ToLowerInvariant() } finally { $stream.Dispose(); $sha.Dispose() }
}
function Write-JsonFile([string]$path, $value) {
    $parent = Split-Path -Parent $path
    if ($parent) { New-Item -ItemType Directory -Force $parent | Out-Null }
    [IO.File]::WriteAllText($path, (($value | ConvertTo-Json -Depth 100) + "`n"), $utf8)
}
function Read-JsonFile([string]$path) {
    $text = [IO.File]::ReadAllText($path, $utf8)
    if ($text.Length -gt 0 -and $text[0] -eq [char]0xFEFF) { $text = $text.Substring(1) }
    return ($text | ConvertFrom-Json)
}
function Invoke-Native([string]$Exe, [string[]]$Arguments, [string]$LogPath) {
    $previous = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $Exe @Arguments *> $LogPath } finally { $ErrorActionPreference = $previous }
    return $LASTEXITCODE
}
function Get-Stats($values) {
    $items = @($values | Where-Object { $_ -ne $null } | ForEach-Object { [double]$_ })
    if ($items.Count -eq 0) { return [ordered]@{ count = 0; min = $null; avg = $null; median = $null; max = $null; sum = 0 } }
    $sorted = @($items | Sort-Object)
    $mid = [int][math]::Floor($sorted.Count / 2)
    $median = if ($sorted.Count % 2 -eq 1) { $sorted[$mid] } else { ($sorted[$mid - 1] + $sorted[$mid]) / 2.0 }
    $sum = ($items | Measure-Object -Sum).Sum
    return [ordered]@{ count = $items.Count; min = [math]::Round($sorted[0], 3); avg = [math]::Round($sum / $items.Count, 3); median = [math]::Round($median, 3); max = [math]::Round($sorted[-1], 3); sum = [math]::Round($sum, 3) }
}
function Get-Tail([string]$path, [int]$lines = 12) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { return "" }
    return ((Get-Content -LiteralPath $path -Tail $lines -ErrorAction SilentlyContinue) -join "`n")
}

$planner = Join-Path $root "build/director/Release/cineforge.exe"
if (!$SkipNativeBuild) {
    $prev = $ErrorActionPreference; $ErrorActionPreference = "Continue"
    try {
        & cmake -S $root -B (Join-Path $root "build/director") -G "Visual Studio 17 2022" -A x64 *> (Join-Path $outDir "build-planner-config.log")
        if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
        & cmake --build (Join-Path $root "build/director") --config Release --target cineforge --parallel 4 *> (Join-Path $outDir "build-planner.log")
        if ($LASTEXITCODE -ne 0) { throw "Planner build failed" }
    } finally { $ErrorActionPreference = $prev }
}
if (!(Test-Path -LiteralPath $planner -PathType Leaf)) { throw "Planner not found: $planner" }
$renderScript = Join-Path $PSScriptRoot "render-story.ps1"
if (!(Test-Path -LiteralPath $renderScript -PathType Leaf)) { throw "Missing render script: $renderScript" }
$challengeManifest = Read-JsonFile $manifestPath
if ([string]$challengeManifest.schema -ne "cineforge.challenge.v1") { throw "Unsupported challenge manifest schema." }
if (!(Test-Path -LiteralPath $FFmpeg)) { $FFmpeg = (Get-Command $FFmpeg -ErrorAction SilentlyContinue).Source }
$ffmpegExe = if ($FFmpeg) { $FFmpeg } else { "ffmpeg" }

$selectedCases = @($challengeManifest.cases)
if ($Case) { $selectedCases = @($selectedCases | Where-Object { $Case -contains $_.id }) }
if ($selectedCases.Count -eq 0) { throw "No cases selected." }
$seen = @{}
foreach ($entry in $selectedCases) {
    if (!$entry.id -or $seen.ContainsKey($entry.id)) { throw "Duplicate or missing challenge case id." }
    $seen[$entry.id] = $true
}

$machine = [ordered]@{
    computer_name = $env:COMPUTERNAME
    processor_identifier = $env:PROCESSOR_IDENTIFIER
    os = [Environment]::OSVersion.VersionString
    powershell = $PSVersionTable.PSVersion.ToString()
}
try { $cpu = Get-CimInstance Win32_Processor | Select-Object -First 1; if ($cpu) { $machine["cpu_name"] = $cpu.Name; $machine["logical_processors"] = [int]$cpu.NumberOfLogicalProcessors } } catch {}
try { $gpu = Get-CimInstance Win32_VideoController | Select-Object -First 1; if ($gpu) { $machine["gpu_name"] = $gpu.Name; $machine["gpu_reported_adapter_ram_bytes"] = [int64]$gpu.AdapterRAM } } catch {}
$revisionRaw = (& git -C $root rev-parse HEAD 2>$null)
$revision = if ($LASTEXITCODE -eq 0) { [string]$revisionRaw } else { "unknown" }
$dirty = @(& git -C $root status --porcelain --untracked-files=normal)
$startedUtc = (Get-Date).ToUniversalTime().ToString("o")
$benchwatch = [Diagnostics.Stopwatch]::StartNew()
$caseReports = @()
$allFailures = @()

foreach ($entry in $selectedCases) {
    $caseId = [string]$entry.id
    $caseDir = Join-Path $outDir $caseId
    New-Item -ItemType Directory -Force $caseDir | Out-Null
    $caseLog = Join-Path $caseDir "case.log"
    "=== ${caseId}: $($entry.title) ===" | Set-Content -LiteralPath $caseLog -Encoding UTF8
    $caseRecord = [ordered]@{
        id = $caseId
        title = [string]$entry.title
        category = [string]$entry.category
        prompt = [string]$entry.prompt
        duration_seconds = [int]$entry.duration_seconds
        expected = $entry.expected
        status = "pending"
        plan_seconds = $null
        plan_ok = $false
        failures = @()
        variants = @()
    }
    $promptPath = Join-Path $caseDir "prompt.txt"
    [IO.File]::WriteAllText($promptPath, [string]$entry.prompt, $utf8)
    $baseStory = Join-Path $caseDir "story-base.json"
    $planLog = Join-Path $caseDir "plan.log"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $code = Invoke-Native $planner @("plan", "--prompt-file", $promptPath, "--duration", "$([int]$entry.duration_seconds)", "--output", $baseStory) $planLog
    $sw.Stop()
    $caseRecord.plan_seconds = [math]::Round($sw.Elapsed.TotalSeconds, 3)
    if ($code -ne 0 -or !(Test-Path -LiteralPath $baseStory -PathType Leaf)) {
        $msg = "plan failed (exit $code): " + (Get-Tail $planLog 3)
        $caseRecord.status = "plan_failed"
        $caseRecord.failures += $msg
        $allFailures += "${caseId}: $msg"
        Add-Content -LiteralPath $caseLog -Value $msg
        $caseReports += $caseRecord
        continue
    }
    $caseRecord.plan_ok = $true
    $styles = @("voxel")
    if ($entry.styles) { $styles = @($entry.styles) }
    if ($styles.Count -eq 0) { $styles = @("voxel") }
    $variantFailed = $false
    foreach ($style in $styles) {
        $variantId = "${caseId}-${style}"
        $variantDir = if ($styles.Count -gt 1) { Join-Path $caseDir $style } else { $caseDir }
        New-Item -ItemType Directory -Force $variantDir | Out-Null
        $variant = [ordered]@{
            id = $variantId
            style = $style
            status = "pending"
            story_path = $null
            resolved_path = $null
            info_path = $null
            resolve_seconds = $null
            info_seconds = $null
            checks = [ordered]@{ passed = $false; failures = @() }
            info = $null
            render = $null
            samples = @()
            black_segments = $null
            black_seconds = $null
            error = $null
        }
        $storyPath = Join-Path $variantDir "story.json"
        $editLog = Join-Path $variantDir "edit.log"
        $code = Invoke-Native $planner @("story-edit", "--input", $baseStory, "--output", $storyPath, "--style", $style) $editLog
        if ($code -ne 0) {
            $variant.status = "edit_failed"
            $variant.error = "story-edit failed (exit $code): " + (Get-Tail $editLog 3)
            $variant.checks.failures = @($variant.error)
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: $($variant.error)"
            continue
        }
        $variant.story_path = $storyPath.Substring($outDir.Length + 1).Replace("\", "/")
        $resolvedPath = Join-Path $variantDir "resolved-story.json"
        $resolveLog = Join-Path $variantDir "resolve.log"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $code = Invoke-Native $planner @("resolve-story", "--input", $storyPath, "--output", $resolvedPath) $resolveLog
        $sw.Stop()
        $variant["resolve_seconds"] = [math]::Round($sw.Elapsed.TotalSeconds, 3)
        if ($code -ne 0) {
            $variant.status = "resolve_failed"
            $variant.error = "resolve-story failed (exit $code): " + (Get-Tail $resolveLog 3)
            $variant.checks.failures = @($variant.error)
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: $($variant.error)"
            continue
        }
        $variant.resolved_path = $resolvedPath.Substring($outDir.Length + 1).Replace("\", "/")
        $infoPath = Join-Path $variantDir "info.json"
        $infoLog = Join-Path $variantDir "info.log"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $code = Invoke-Native $planner @("story-info", "--input", $storyPath, "--output", $infoPath) $infoLog
        $sw.Stop()
        $variant["info_seconds"] = [math]::Round($sw.Elapsed.TotalSeconds, 3)
        if ($code -ne 0) {
            $variant.status = "info_failed"
            $variant.error = "story-info failed (exit $code): " + (Get-Tail $infoLog 3)
            $variant.checks.failures = @($variant.error)
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: $($variant.error)"
            continue
        }
        $variant.info_path = $infoPath.Substring($outDir.Length + 1).Replace("\", "/")
        $info = Read-JsonFile $infoPath
        $variant.info = [ordered]@{
            scenes = [int]$info.scenes
            total_frames = [int]$info.total_frames
            duration_seconds = [double]$info.duration_seconds
            actors = @($info.actors | ForEach-Object { [ordered]@{ id = $_.id; role = $_.role } })
            visual_styles = @($info.visual_styles)
            actions = [int]$info.actions
            dialogue = [int]$info.dialogue
            objects = [int]$info.objects
            shots = [int]$info.shots
            sfx = [int]$info.sfx
        }
        $checkFailures = @()
        $expected = $entry.expected
        if ($info.total_frames -ne [int]$expected.total_frames) { $checkFailures += "frames $($info.total_frames) != $($expected.total_frames)" }
        if ([int]$info.scenes -lt [int]$expected.min_scenes) { $checkFailures += "scenes $($info.scenes) < $($expected.min_scenes)" }
        if (@($info.actors).Count -lt [int]$expected.min_actors) { $checkFailures += "actors $(@($info.actors).Count) < $($expected.min_actors)" }
        if ([bool]$expected.dialogue) { if ([int]$info.dialogue -lt 1) { $checkFailures += "expected dialogue" } } elseif ([int]$info.dialogue -ne 0) { $checkFailures += "unexpected dialogue" }
        if ([bool]$expected.objects) { if ([int]$info.objects -lt 1) { $checkFailures += "expected objects" } } elseif ([int]$info.objects -ne 0) { $checkFailures += "unexpected objects" }
        if (@($info.visual_styles) -notcontains $style) { $checkFailures += "style $style missing from story info" }
        $variant.checks.failures = $checkFailures
        $variant.checks.passed = ($checkFailures.Count -eq 0)
        if (!$variant.checks.passed) {
            $variant.status = "check_failed"
            $variant.error = ($checkFailures -join "; ")
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: $($checkFailures -join '; ')"
            continue
        }
        if ($PlanOnly) {
            $variant.status = "planned"
            $caseRecord.variants += $variant
            continue
        }
        $jobDir = Join-Path $variantDir "job"
        $renderLog = Join-Path $variantDir "render.log"
        $renderArgs = @("-ExecutionPolicy", "Bypass", "-File", $renderScript, "-Story", $storyPath, "-Godot", $Godot, "-Preset", $Preset, "-JobDir", $jobDir, "-SkipBuild")
        if ($Resume) { $renderArgs += "-Resume" }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $code = Invoke-Native "powershell" $renderArgs $renderLog
        $sw.Stop()
        if ($code -ne 0) {
            $variant.status = "render_failed"
            $variant.error = "render-story failed (exit $code): " + (Get-Tail $renderLog 6)
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: render-story failed (exit $code)"
            continue
        }
        $jobManifestPath = Join-Path $jobDir "manifest.json"
        if (!(Test-Path -LiteralPath $jobManifestPath -PathType Leaf)) {
            $variant.status = "render_failed"
            $variant.error = "render manifest missing"
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: render manifest missing"
            continue
        }
        $jobManifest = Read-JsonFile $jobManifestPath
        $clips = @($jobManifest.clips)
        $cpuValues = @($clips | ForEach-Object { $_.godot.cpu_ms_per_frame })
        $gpuValues = @($clips | ForEach-Object { $_.godot.gpu_ms_per_frame })
        $peakValues = @($clips | ForEach-Object { [int64]$_.godot.peak_working_set_bytes })
        $peakMax = if ($peakValues.Count -gt 0) { ($peakValues | Measure-Object -Maximum).Maximum } else { 0 }
        $renderSeconds = [math]::Round($sw.Elapsed.TotalSeconds, 3)
        $manifestSeconds = if ($jobManifest.timings) { [double]$jobManifest.timings.elapsed_seconds } else { $renderSeconds }
        $clipRender = @($clips | ForEach-Object { [double]$_.render_seconds })
        $clipEncode = @($clips | ForEach-Object { [double]$_.encode_seconds })
        $variant.render = [ordered]@{
            job_manifest = $jobManifestPath.Substring($outDir.Length + 1).Replace("\", "/")
            job_id = [string]$jobManifest.job_id
            preset = [string]$jobManifest.preset
            status = [string]$jobManifest.status
            wall_seconds = $renderSeconds
            manifest_elapsed_seconds = $manifestSeconds
            concat_seconds = if ($jobManifest.concat_seconds -ne $null) { [double]$jobManifest.concat_seconds } else { $null }
            final = [ordered]@{
                width = [int]$jobManifest.final.width
                height = [int]$jobManifest.final.height
                frames = [int]$jobManifest.final.frames
                decode_ok = [bool]$jobManifest.final.decode_ok
                bytes = [int64]$jobManifest.final.bytes
                sha256 = [string]$jobManifest.final.sha256
            }
            clips = $clips.Count
            clip_render_seconds = [math]::Round(($clipRender | Measure-Object -Sum).Sum, 3)
            clip_encode_seconds = [math]::Round(($clipEncode | Measure-Object -Sum).Sum, 3)
            cpu_ms_per_frame_avg = if ($cpuValues.Count -gt 0) { [math]::Round((($cpuValues | Measure-Object -Average).Average), 3) } else { $null }
            gpu_ms_per_frame_avg = if ($gpuValues.Count -gt 0) { [math]::Round((($gpuValues | Measure-Object -Average).Average), 3) } else { $null }
            peak_working_set_bytes_max = [int64]$peakMax
        }
        $renderFailures = @()
        $expectedWidth = if ($Preset -eq "preview") { 640 } else { 1280 }
        $expectedHeight = if ($Preset -eq "preview") { 360 } else { 720 }
        if ($jobManifest.status -ne "complete") { $renderFailures += "manifest status $($jobManifest.status)" }
        if (-not [bool]$jobManifest.final.decode_ok) { $renderFailures += "decode failed" }
        if ([int]$jobManifest.final.frames -ne [int]$info.total_frames) { $renderFailures += "final frames $($jobManifest.final.frames) != story frames $($info.total_frames)" }
        if ([int]$jobManifest.final.width -ne $expectedWidth -or [int]$jobManifest.final.height -ne $expectedHeight) { $renderFailures += "resolution mismatch" }
        if ($renderFailures.Count -gt 0) {
            $variant.status = "render_check_failed"
            $variant.error = ($renderFailures -join "; ")
            $variantFailed = $true
            $caseRecord.variants += $variant
            $allFailures += "${variantId}: $($renderFailures -join '; ')"
            continue
        }
        # Sample contact sheet and bounded black-frame scan on the rendered movie.
        $moviePath = Join-Path $jobDir "movie.mp4"
        if (Test-Path -LiteralPath $moviePath -PathType Leaf) {
            $sampleDir = Join-Path $variantDir "samples"
            New-Item -ItemType Directory -Force $sampleDir | Out-Null
            $sheet = Join-Path $sampleDir "contact-sheet.png"
            $prev = $ErrorActionPreference; $ErrorActionPreference = "Continue"
            try {
                & $ffmpegExe -y -v error -i $moviePath -vf "select='not(mod(n,300))',scale=320:-1,tile=3x2" -frames:v 1 $sheet *> (Join-Path $variantDir "samples.log")
            } finally { $ErrorActionPreference = $prev }
            if (Test-Path -LiteralPath $sheet -PathType Leaf) { $variant.samples = @($sheet.Substring($outDir.Length + 1).Replace("\", "/")) }
            $blackLog = Join-Path $variantDir "blackdetect.log"
            $prev = $ErrorActionPreference; $ErrorActionPreference = "Continue"
            try { & $ffmpegExe -hide_banner -nostats -i $moviePath -vf "blackdetect=d=0.5:pix_th=0.08" -an -f null - *> $blackLog } finally { $ErrorActionPreference = $prev }
            $blackText = if (Test-Path -LiteralPath $blackLog) { Get-Content -LiteralPath $blackLog -Raw } else { "" }
            $starts = [regex]::Matches($blackText, "black_start:([0-9.]+)")
            $durations = [regex]::Matches($blackText, "black_duration:([0-9.]+)")
            $variant.black_segments = $starts.Count
            $blackTotal = 0.0
            foreach ($match in $durations) { $blackTotal += [double]$match.Groups[1].Value }
            $variant.black_seconds = [math]::Round($blackTotal, 3)
        }
        $variant.status = "rendered"
        $caseRecord.variants += $variant
        Add-Content -LiteralPath $caseLog -Value ("rendered ${style}: {0} frames, decode={1}, {2} bytes, render={3}s, cpu={4}ms/f, gpu={5}ms/f" -f $variant.render.final.frames, $variant.render.final.decode_ok, $variant.render.final.bytes, $variant.render.wall_seconds, $variant.render.cpu_ms_per_frame_avg, $variant.render.gpu_ms_per_frame_avg)
    }
    $caseRecord.status = if ($variantFailed) { "failed" } elseif ($PlanOnly) { "planned" } else { "rendered" }
    if ($variantFailed) { $caseRecord.failures += "one or more style variants failed" }
    $caseReports += $caseRecord
}

$benchwatch.Stop()
$allVariants = @()
foreach ($caseReport in $caseReports) { $allVariants += @($caseReport.variants) }
$rendered = @($allVariants | Where-Object { $_.status -eq "rendered" })
$planned = @($allVariants | Where-Object { $_.status -eq "planned" })
$failedVariants = @($allVariants | Where-Object { $_.status -notin @("rendered", "planned") })
$renderSeconds = @($rendered | ForEach-Object { $_.render.wall_seconds })
$planSeconds = @($caseReports | ForEach-Object { $_.plan_seconds })
$totalFrames = 0
foreach ($v in $rendered) { $totalFrames += [int]$v.render.final.frames }
$summary = [ordered]@{
    schema = "cineforge.benchmark.v1"
    manifest = [ordered]@{ path = $manifestPath; sha256 = (FileSha $manifestPath); cases = $selectedCases.Count; variants = $allVariants.Count }
    mode = if ($PlanOnly) { "plan-only" } else { "render" }
    preset = if ($PlanOnly) { $null } else { $Preset }
    godot = if ($PlanOnly) { $null } else { $Godot }
    started_utc = $startedUtc
    finished_utc = (Get-Date).ToUniversalTime().ToString("o")
    wall_seconds = [math]::Round($benchwatch.Elapsed.TotalSeconds, 3)
    git_revision = $revision
    git_dirty = $dirty
    machine = $machine
    counts = [ordered]@{
        cases = $caseReports.Count
        variants = $allVariants.Count
        planned_ok = @($caseReports | Where-Object { $_.plan_ok }).Count
        rendered_ok = $rendered.Count
        planned_only_ok = $planned.Count
        failed_cases = @($caseReports | Where-Object { $_.status -ne "rendered" -and $_.status -ne "planned" }).Count
        failed_variants = $failedVariants.Count
        total_frames_rendered = $totalFrames
        black_segments = (@($rendered | ForEach-Object { [int]$_.black_segments }) | Measure-Object -Sum).Sum
    }
    timing = [ordered]@{
        plan_seconds = Get-Stats $planSeconds
        render_seconds = Get-Stats $renderSeconds
    }
    failures = $allFailures
    cases = $caseReports
}
$reportPath = Join-Path $outDir "benchmark-report.json"
Write-JsonFile $reportPath $summary

$md = New-Object System.Text.StringBuilder
[void]$md.AppendLine("# CineForge challenge benchmark report")
[void]$md.AppendLine("")
[void]$md.AppendLine(("- Mode: **{0}**{1}" -f $summary.mode, $(if ($summary.preset) { " | Preset: **$($summary.preset)**" } else { "" })))
[void]$md.AppendLine(("- Manifest: {0} ({1} cases, {2} style variants), SHA-256 {3}" -f $manifestPath, $selectedCases.Count, $allVariants.Count, $summary.manifest.sha256))
[void]$md.AppendLine(("- Git: {0} (dirty: {1})" -f $revision, ($dirty.Count -gt 0)))
[void]$md.AppendLine(("- Host: {0} / {1} / {2}" -f $machine.computer_name, $machine.cpu_name, $machine.gpu_name))
[void]$md.AppendLine(("- Wall time: {0} s | Plan p50 {1} s, avg {2} s | Render p50 {3} s, avg {4} s, max {5} s | Rendered frames: {6}" -f $summary.wall_seconds, $summary.timing.plan_seconds.median, $summary.timing.plan_seconds.avg, $summary.timing.render_seconds.median, $summary.timing.render_seconds.avg, $summary.timing.render_seconds.max, $totalFrames))
[void]$md.AppendLine("")
[void]$md.AppendLine("| Case | Variant | Status | Frames | Decode | Render s | CPU ms/f | GPU ms/f | Peak WS MB | Bytes | Black seg |")
[void]$md.AppendLine("|---|---|---|---:|---|---:|---:|---:|---:|---:|---:|")
foreach ($v in $allVariants) {
    $r = $v.render
    $values = if ($r) { @($r.final.frames, $r.final.decode_ok, $r.wall_seconds, $r.cpu_ms_per_frame_avg, $r.gpu_ms_per_frame_avg, [math]::Round($r.peak_working_set_bytes_max / 1MB, 1), $r.final.bytes, $v.black_segments) } else { @($v.info.total_frames, "-", "-", "-", "-", "-", "-", "-") }
    [void]$md.AppendLine(("| {0} | {1} | {2} | {3} | {4} | {5} | {6} | {7} | {8} | {9} | {10} |" -f $v.id, $v.style, $v.status, $values[0], $values[1], $values[2], $values[3], $values[4], $values[5], $values[6], $values[7]))
}
[void]$md.AppendLine("")
[void]$md.AppendLine("## Failures")
if ($allFailures.Count -eq 0) { [void]$md.AppendLine("None.") } else { foreach ($failure in $allFailures) { [void]$md.AppendLine("- $failure") } }
[void]$md.AppendLine("")
[void]$md.AppendLine("Deterministic checks cover native planning/resolution, exact 1800-frame budget, expected cast/scene/dialogue/object counts, explicit visual style, full H.264/AAC decode, resolution/frame-count validation and optional black-frame scan. Visual quality review is sampled via per-variant contact sheets.")
$reportMd = Join-Path $outDir "benchmark-report.md"
[IO.File]::WriteAllText($reportMd, $md.ToString(), $utf8)
Write-Host ("Benchmark report: " + $reportPath)
Write-Host ("Benchmark summary: " + $reportMd)
Write-Host ("Cases: {0} planned, {1} style variants, {2} rendered, {3} failed; wall {4}s" -f $summary.counts.planned_ok, $summary.counts.variants, $summary.counts.rendered_ok, $summary.counts.failed_variants, $summary.wall_seconds)
if ($summary.counts.failed_variants -gt 0) { exit 1 }
return 0
