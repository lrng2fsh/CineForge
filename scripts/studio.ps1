[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidateSet("library","new","preview","edit","render")][string]$Command,
    [string]$Prompt,
    [string]$PromptFile,
    [ValidateRange(2,300)][int]$Duration = 12,
    [string]$Story,
    [string]$Output,
    [ValidateSet("voxel","lowpoly","cartoon","anime")][string]$Style,
    [ValidateSet("both","audio","bubbles","none")][string]$DialogueMode,
    [string]$Scene,
    [ValidateSet("day","dawn","dusk","night")][string]$Time,
    [ValidateSet("clear","rain","snow")][string]$Weather,
    [string]$WorldPreset,
    [ValidateSet("adventure","ambient","silent")][string]$MusicPreset,
    [switch]$ApplyCharacterLibrary,
    [ValidateSet("characters","worlds","styles","audio")][string]$LibraryType,
    [ValidateSet("preview","final")][string]$Preset = "preview",
    [string]$Godot = "godot",
    [string]$JobDir,
    [switch]$Resume,
    [switch]$SkipBuild,
    [switch]$SkipNativeBuild,
    [string]$Resolver
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$libraryDir = Join-Path $root "library"
$utf8 = New-Object System.Text.UTF8Encoding($false)
$planner = Join-Path $root "build/director/Release/cineforge.exe"

function Resolve-UserPath([string]$path) {
    if (!$path) { throw "Path is required." }
    if ([IO.Path]::IsPathRooted($path)) { return [IO.Path]::GetFullPath($path) }
    return [IO.Path]::GetFullPath((Join-Path (Get-Location).Path $path))
}
function Resolve-InputPath([string]$path) {
    $full = Resolve-UserPath $path
    if (!(Test-Path -LiteralPath $full -PathType Leaf)) { throw "File not found: $full" }
    return $full
}
function Run-Captured([string]$Exe, [string[]]$Arguments) {
    $previous = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $Exe @Arguments | Out-Host } finally { $ErrorActionPreference = $previous }
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed ($LASTEXITCODE)" }
}
function Ensure-Planner {
    if (!$SkipNativeBuild) {
        Run-Captured "cmake" @("-S", $root, "-B", (Join-Path $root "build/director"), "-G", "Visual Studio 17 2022", "-A", "x64")
        Run-Captured "cmake" @("--build", (Join-Path $root "build/director"), "--config", "Release", "--target", "cineforge")
    }
    if (!(Test-Path -LiteralPath $planner -PathType Leaf)) {
        throw "Planner not found: $planner. Build it first or omit -SkipNativeBuild."
    }
}
function Read-JsonFile([string]$path) {
    $text = [IO.File]::ReadAllText($path, $utf8)
    if ($text.Length -gt 0 -and $text[0] -eq [char]0xFEFF) { $text = $text.Substring(1) }
    return ($text | ConvertFrom-Json)
}
function Write-JsonFile([string]$path, $value) {
    $parent = Split-Path -Parent $path
    if ($parent) { New-Item -ItemType Directory -Force $parent | Out-Null }
    [IO.File]::WriteAllText($path, (($value | ConvertTo-Json -Depth 100) + "`n"), $utf8)
}
function Read-Library([string]$type) {
    $path = Join-Path $libraryDir ($type + ".json")
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Library file missing: $path" }
    return (Read-JsonFile $path)
}
function Apply-AudioPreset($doc, [string]$presetName) {
    $audioLibrary = Read-Library "audio"
    $entry = $audioLibrary.presets.PSObject.Properties[$presetName]
    if (!$entry) { throw "Unknown music preset: $presetName" }
    $preset = $entry.Value
    foreach ($sc in @($doc.scenes)) {
        if ($presetName -eq "silent") {
            $sc.PSObject.Properties.Remove("music")
            $sc.PSObject.Properties.Remove("sfx")
            continue
        }
        if ($preset.music) { $sc | Add-Member -NotePropertyName music -NotePropertyValue $preset.music -Force }
        $events = @{}
        if ($sc.sfx) {
            foreach ($existing in @($sc.sfx)) {
                if ($existing) { $events["$($existing.tick)|$($existing.audio)"] = $existing }
            }
        }
        if ($preset.scene_start) {
            $key = "0|$($preset.scene_start)"
            if (!$events.ContainsKey($key)) { $events[$key] = [pscustomobject]@{ tick = 0; audio = $preset.scene_start } }
        }
        if ($preset.step -and [int]$preset.step_interval_ticks -gt 0) {
            foreach ($action in @($sc.actions)) {
                if ($action.kind -in @("move", "run")) {
                    $stepCount = 0
                    for ($tick = [int]$action.begin; $tick -lt [int]$action.end -and $stepCount -lt 12; $tick += [int]$preset.step_interval_ticks) {
                        $key = "$tick|$($preset.step)"
                        if (!$events.ContainsKey($key)) { $events[$key] = [pscustomobject]@{ tick = $tick; audio = $preset.step } }
                        $stepCount++
                    }
                }
            }
        }
        $list = @($events.Values | Sort-Object tick, audio | Select-Object -First 128)
        if ($list.Count -gt 0) { $sc | Add-Member -NotePropertyName sfx -NotePropertyValue $list -Force }
        elseif ($sc.PSObject.Properties["sfx"]) { $sc.PSObject.Properties.Remove("sfx") }
    }
    return $doc
}

if ($Command -eq "library") {
    $types = @("characters", "worlds", "styles", "audio")
    if ($LibraryType) { $types = @($LibraryType) }
    $result = [ordered]@{ schema = "cineforge.library.v1" }
    foreach ($type in $types) {
        $data = Read-Library $type
        $result[$type] = $data.$type
        Write-Host ("{0}:" -f $type)
        foreach ($prop in $data.$type.PSObject.Properties) {
            $entry = $prop.Value
            $detail = ""
            if ($type -eq "characters") { $detail = ("role={0} height={1}" -f $entry.role, $entry.height) }
            elseif ($type -eq "worlds") { $detail = ("{0} | {1} / {2} / {3} | seed={4} fog={5}" -f $entry.label, $entry.biome, $entry.time, $entry.weather, $entry.seed, $entry.fog) }
            elseif ($type -eq "audio") { $detail = ("{0} | music={1} | step={2}" -f $entry.label, $entry.music, $entry.step) }
            else { $detail = ("{0} | provider={1}{2}" -f $entry.label, $entry.provider, $(if ($entry.default) { " | default" } else { "" })) }
            Write-Host ("  {0}: {1}" -f $prop.Name, $detail)
        }
    }
    if ($Output) {
        $outPath = Resolve-UserPath $Output
        Write-JsonFile $outPath $result
        Write-Host ("Library JSON: " + $outPath)
    }
    return
}

if ($Command -eq "new") {
    if (($Prompt -and $PromptFile) -or (!$Prompt -and !$PromptFile)) { throw "Specify exactly one of -Prompt or -PromptFile." }
    $workDir = Join-Path $root "build/studio"
    New-Item -ItemType Directory -Force $workDir | Out-Null
    $storyPath = if ($Output) { Resolve-UserPath $Output } else { Join-Path $workDir "story.json" }
    Ensure-Planner
    $args = @("plan")
    if ($PromptFile) { $args += @("--prompt-file", (Resolve-InputPath $PromptFile)) } else { $args += @("--prompt", $Prompt) }
    $args += @("--duration", "$Duration", "--output", $storyPath)
    Run-Captured $planner $args
    if ($Style -or $DialogueMode -or $Time -or $Weather) {
        $editArgs = @("story-edit", "--input", $storyPath, "--output", $storyPath)
        if ($Style) { $editArgs += @("--style", $Style) }
        if ($DialogueMode) { $editArgs += @("--dialogue-mode", $DialogueMode) }
        if ($Time) { $editArgs += @("--time", $Time) }
        if ($Weather) { $editArgs += @("--weather", $Weather) }
        Run-Captured $planner $editArgs
    }
    if (!$MusicPreset) { $MusicPreset = "adventure" }
    if (!$Style) {
        $Style = "anime"
        Run-Captured $planner @("story-edit", "--input", $storyPath, "--output", $storyPath, "--style", $Style)
    }
    if ($ApplyCharacterLibrary -or $WorldPreset -or $MusicPreset) {
        $doc = Read-JsonFile $storyPath
        if ($MusicPreset) { $doc = Apply-AudioPreset $doc $MusicPreset }
        if ($ApplyCharacterLibrary) {
            $library = Read-Library "characters"
            $appearances = $doc.appearances
            if (!$appearances) { Write-Host "No story appearances matched the character library." }
            else {
                foreach ($prop in @($appearances.PSObject.Properties)) {
                    $key = $prop.Name.ToLowerInvariant()
                    $match = $library.characters.PSObject.Properties[$key]
                    if ($match) { $appearances.$($prop.Name) = $match.Value }
                }
            }
        }
        if ($WorldPreset) {
            $worlds = Read-Library "worlds"
            $worldEntry = $worlds.worlds.PSObject.Properties[$WorldPreset]
            if (!$worldEntry) { throw "Unknown world preset: $WorldPreset" }
            foreach ($sc in $doc.scenes) {
                if ($Scene -and $sc.id -ne $Scene) { continue }
                $w = [ordered]@{ biome = $worldEntry.Value.biome; seed = $worldEntry.Value.seed; time = $worldEntry.Value.time; fog = $worldEntry.Value.fog; weather = $worldEntry.Value.weather }
                $sc | Add-Member -NotePropertyName world -NotePropertyValue $w -Force
            }
        }
        Write-JsonFile $storyPath $doc
        $resolvedCheck = Join-Path $workDir "story.validation.json"
        Run-Captured $planner @("resolve-story", "--input", $storyPath, "--output", $resolvedCheck)
    }
    Write-Host ("Story JSON: " + $storyPath)
    return
}

if ($Command -eq "preview") {
    if (!$Story) { throw "Specify -Story." }
    $storyPath = Resolve-InputPath $Story
    Ensure-Planner
    $infoPath = if ($Output) { Resolve-UserPath $Output } else { Join-Path $root "build/studio/story-info.json" }
    Run-Captured $planner @("story-info", "--input", $storyPath, "--output", $infoPath)
    $info = Read-JsonFile $infoPath
    Write-Host ("Story preview: {0} scenes, {1} frames ({2}s at {3} fps)" -f $info.scenes, $info.total_frames, $info.duration_seconds, $info.fps)
    Write-Host ("Actors: " + (($info.actors | ForEach-Object { "{0}({1})" -f $_.id, $_.role }) -join ", "))
    Write-Host ("Styles: " + ($info.visual_styles -join ", ") + (" | Actions: {0} | Dialogue: {1} | Objects: {2} | SFX: {3}" -f $info.actions, $info.dialogue, $info.objects, $info.sfx))
    foreach ($sc in $info.scene_list) {
        Write-Host ("  {0}: {1} ({2}/{3}/{4}, fog={5}, style={6}, mode={7}) {8} ticks, actors={9}, actions={10}, dialogue={11}" -f $sc.id, $sc.location, $sc.biome, $sc.time, $sc.weather, $sc.fog, $sc.visual_style, $sc.dialogue_mode, $sc.ticks, $sc.actors.Count, $sc.actions, $sc.dialogue)
    }
    Write-Host ("Info JSON: " + $infoPath)
    return
}

if ($Command -eq "edit") {
    if (!$Story -or !$Output) { throw "Specify -Story and -Output." }
    if (!$Style -and !$DialogueMode -and !$Time -and !$Weather -and !$WorldPreset -and !$ApplyCharacterLibrary -and !$MusicPreset) {
        throw "Specify at least one edit (-Style, -DialogueMode, -Time, -Weather, -WorldPreset, -MusicPreset or -ApplyCharacterLibrary)."
    }
    $storyPath = Resolve-InputPath $Story
    $outPath = Resolve-UserPath $Output
    Ensure-Planner
    $needsJson = [bool]($ApplyCharacterLibrary -or $WorldPreset -or $MusicPreset)
    $editPath = if ($needsJson) { Join-Path $root ("build/studio/edit-" + [Guid]::NewGuid().ToString("N") + ".json") } else { $outPath }
    New-Item -ItemType Directory -Force (Split-Path -Parent $editPath) | Out-Null
    if ($Style -or $DialogueMode -or $Time -or $Weather) {
        $editArgs = @("story-edit", "--input", $storyPath, "--output", $editPath)
        if ($Style) { $editArgs += @("--style", $Style) }
        if ($DialogueMode) { $editArgs += @("--dialogue-mode", $DialogueMode) }
        if ($Time) { $editArgs += @("--time", $Time) }
        if ($Weather) { $editArgs += @("--weather", $Weather) }
        if ($Scene) { $editArgs += @("--scene", $Scene) }
        Run-Captured $planner $editArgs
    } elseif ($needsJson) {
        Copy-Item -LiteralPath $storyPath -Destination $editPath -Force
    }
    if ($needsJson) {
        $doc = Read-JsonFile $editPath
        if ($MusicPreset) { $doc = Apply-AudioPreset $doc $MusicPreset }
        if ($ApplyCharacterLibrary) {
            $library = Read-Library "characters"
            $appearances = $doc.appearances
            if ($appearances) {
                foreach ($prop in @($appearances.PSObject.Properties)) {
                    $key = $prop.Name.ToLowerInvariant()
                    $match = $library.characters.PSObject.Properties[$key]
                    if ($match) { $appearances.$($prop.Name) = $match.Value }
                }
            }
        }
        if ($WorldPreset) {
            $worlds = Read-Library "worlds"
            $worldEntry = $worlds.worlds.PSObject.Properties[$WorldPreset]
            if (!$worldEntry) { throw "Unknown world preset: $WorldPreset" }
            $matched = $false
            foreach ($sc in $doc.scenes) {
                if ($Scene -and $sc.id -ne $Scene) { continue }
                $matched = $true
                $w = [ordered]@{ biome = $worldEntry.Value.biome; seed = $worldEntry.Value.seed; time = $worldEntry.Value.time; fog = $worldEntry.Value.fog; weather = $worldEntry.Value.weather }
                $sc | Add-Member -NotePropertyName world -NotePropertyValue $w -Force
            }
            if (!$matched) { throw "Unknown scene: $Scene" }
        }
        Write-JsonFile $editPath $doc
        $resolvedCheck = Join-Path $root "build/studio/edit.validation.json"
        Run-Captured $planner @("resolve-story", "--input", $editPath, "--output", $resolvedCheck)
        if ($editPath -ne $outPath) { Copy-Item -LiteralPath $editPath -Destination $outPath -Force; Remove-Item -LiteralPath $editPath -Force -ErrorAction SilentlyContinue }
    }
    Write-Host ("Edited story: " + $outPath)
    return
}

if ($Command -eq "render") {
    if (!$Story) { throw "Specify -Story." }
    $storyPath = Resolve-InputPath $Story
    $renderArgs = @("-Story", $storyPath, "-Godot", $Godot, "-Preset", $Preset)
    if ($Style) { $renderArgs += @("-VisualStyle", $Style) }
    if ($JobDir) { $renderArgs += @("-JobDir", (Resolve-UserPath $JobDir)) }
    if ($Resume) { $renderArgs += "-Resume" }
    if ($SkipBuild) { $renderArgs += "-SkipBuild" }
    if ($Resolver) { $renderArgs += @("-Resolver", (Resolve-InputPath $Resolver)) }
    Run-Captured "powershell" (@("-ExecutionPolicy", "Bypass", "-File", (Join-Path $PSScriptRoot "render-story.ps1")) + $renderArgs)
    $movie = Join-Path $root "build/story/movie.mp4"
    if ($Output) {
        $target = Resolve-UserPath $Output
        if ([IO.Path]::GetExtension($target) -ine ".mp4") { throw "Output must have an .mp4 extension." }
        New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null
        if ([IO.Path]::GetFullPath($movie) -ine [IO.Path]::GetFullPath($target)) { Copy-Item -LiteralPath $movie -Destination $target -Force }
        $movie = $target
    }
    Write-Host ("Movie: " + $movie)
    return
}
