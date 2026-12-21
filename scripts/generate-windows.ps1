[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Prompt,
    [ValidateRange(2,300)][int]$Duration = 12,
    [string]$Godot = "godot",
    [string]$Output,
    [switch]$PlanOnly,
    [switch]$SkipNativeBuild,
    [ValidateSet("Local","ChatCompletions","ActionFile")][string]$Director = "Local",
    [string]$DirectorEndpoint,
    [string]$DirectorModel,
    [string]$DirectorFile
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build/director"
$utf8 = New-Object System.Text.UTF8Encoding($false)
New-Item -ItemType Directory -Force $build | Out-Null
if ([string]::IsNullOrWhiteSpace($Prompt) -or $Prompt.Length -gt 16000) {
    throw "Prompt must contain 1-16000 characters."
}
function Run([string]$Exe,[string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed ($LASTEXITCODE)" }
}
$planner = Join-Path $build "Release/cineforge.exe"
# Build and query the small native planner independently of godot-cpp.
Run "cmake" @("-S",$root,"-B",$build,"-G","Visual Studio 17 2022","-A","x64")
Run "cmake" @("--build",$build,"--config","Release","--target","cineforge")
$capabilityFile = Join-Path $build "capabilities.json"
Run $planner @("capabilities","--output",$capabilityFile)
$capabilities = Get-Content -Raw $capabilityFile | ConvertFrom-Json
if (!$capabilities.actions -or !$capabilities.biomes -or !$capabilities.grammar_examples) {
    throw "Capability manifest is incomplete."
}
$promptFile = Join-Path $build "prompt.txt"
$storyFile = Join-Path $build "story.json"
$scriptText = $Prompt
if ($Director -eq "ActionFile") {
    if (!$DirectorFile) { throw "Specify -DirectorFile for the ActionFile planner." }
    $directorPath = (Resolve-Path -LiteralPath $DirectorFile).Path
    $scriptText = [IO.File]::ReadAllText($directorPath, $utf8)
    if ($scriptText.Length -gt 0 -and $scriptText[0] -eq [char]0xFEFF) { $scriptText = $scriptText.Substring(1) }
    if ([string]::IsNullOrWhiteSpace($scriptText) -or $scriptText.Length -gt 16000) {
        throw "DirectorFile must contain 1-16000 characters."
    }
}
if ($Director -eq "ChatCompletions" -or $Director -eq "ActionFile") {
    $headers = @{}
    if ($Director -eq "ChatCompletions") {
        if (!$DirectorModel -or !$DirectorEndpoint) { throw "Specify -DirectorModel and -DirectorEndpoint." }
        $uri = [Uri]$DirectorEndpoint
        if (!$uri.IsAbsoluteUri -or ($uri.Scheme -ne "https" -and !($uri.Scheme -eq "http" -and $uri.IsLoopback))) {
            throw "Director endpoint must use HTTPS or loopback HTTP."
        }
        $grammarText = ($capabilities.grammar_examples -join "`n")
        $biomeText = ($capabilities.biomes -join ", ")
        $weatherText = ($capabilities.weather -join ", ")
        $instructions = @"
Translate the user's cinematic prompt into a constrained CineForge action script, not JSON or code.
The engine supports voxel $biomeText stages, at most $($capabilities.max_actors) actors.
Use Scene in village named haven at dusk. (or $biomeText; name optional; day, dawn, dusk, night; optional with $weatherText). A new location resets stage positions. Repeat the same name and biome to revisit its deterministic geometry and restore that location's previous actor positions, facing and dropped objects. Next scene inherits the current location and lighting.
Declare named actors first, e.g. A zombie named Zed. A villager named Ada. Then declare objects before scene actions, e.g. An object named parcel near Ada. (near is optional).
Use only sentence forms represented by these capability examples:
$grammarText
Compound clauses joined by commas, "and" or "then" are normalized into sequential beats. Common Markdown bullets/fences are stripped before validation.
An actor whose first enter/leave sentence is enters starts offstage and must enter before acting; other declared actors start present. An absent actor must enter before acting or being targeted. Slides cross the stage from the named edge and must not cross another present actor. Re-entering restores saved location position and equipment.
Objects stay where they are dropped when the story changes location, are omitted from scenes at other locations, and are restored on revisit. Only pickup/drop/give move ownership; held objects travel with their owner.
After A falls the actor stays non-graphically downed and cannot move, jump, gesture or fight until a later A recovers.
For combat, first arrange A meets B so they are close. A blocks B or A dodges B means B attacks and A defends in the same beat.
Actions run sequentially; movement is along a short horizontal stage; never cross another actor.
One sentence per action, separate by periods or newlines. Use double quotes for dialogue.
No markdown, commentary, additional prose or unlisted actions. Use character names consistently.
Do not pretend to implement unavailable features. If a material part of the request requires other weapons, unsupported environments, special effects or other unavailable actions, return UNSUPPORTED followed by a plain reason.
"@
        if ($env:CINEFORGE_DIRECTOR_API_KEY) { $headers.Authorization = "Bearer $env:CINEFORGE_DIRECTOR_API_KEY" }
        function Invoke-Director([array]$Messages) {
            $body = @{
                model = $DirectorModel
                messages = $Messages
                temperature = 0
            } | ConvertTo-Json -Depth 8
            $response = Invoke-RestMethod -Uri $uri -Method Post -Headers $headers -ContentType "application/json; charset=utf-8" -Body ($utf8.GetBytes($body)) -TimeoutSec 120
            $text = [string]$response.choices[0].message.content
            if ([string]::IsNullOrWhiteSpace($text)) { throw "Director returned no action script." }
            if ($text.Length -gt 16000) { throw "Director response exceeds 16000 characters." }
            return $text
        }
        $messages = @(
            @{role="system";content=$instructions}
            @{role="user";content="Duration: $Duration seconds. Story: $Prompt"}
        )
        $scriptText = Invoke-Director $messages
        if ($scriptText.TrimStart().StartsWith("UNSUPPORTED", [StringComparison]::OrdinalIgnoreCase)) { throw $scriptText }
    }
    [IO.File]::WriteAllText($promptFile,$scriptText,$utf8)
    $validationFile = Join-Path $build "validation.json"
    $valid = $false
    $report = $null
    for ($attempt = 0; $attempt -lt 2; $attempt++) {
        $previous = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        try {
            & $planner @("validate-script","--prompt-file",$promptFile,"--duration","$Duration","--output",$validationFile) | Out-Host
        } finally {
            $ErrorActionPreference = $previous
        }
        $validationExit = $LASTEXITCODE
        $report = Get-Content -Raw $validationFile | ConvertFrom-Json
        if ($validationExit -eq 0 -and $report.ok) { $valid = $true; break }
        if ($Director -eq "ChatCompletions" -and $attempt -eq 0) {
            $repairMessages = $messages + @(
                @{role="assistant";content=$scriptText}
                @{role="user";content="The native validator rejected that action script with: $($report.error). Return ONLY a corrected constrained action script using the supported sentence forms, or UNSUPPORTED followed by a plain reason. Do not return JSON, code or commentary."}
            )
            $scriptText = Invoke-Director $repairMessages
            if ($scriptText.TrimStart().StartsWith("UNSUPPORTED", [StringComparison]::OrdinalIgnoreCase)) { throw $scriptText }
            [IO.File]::WriteAllText($promptFile,$scriptText,$utf8)
        } else { break }
    }
    if (!$valid) { throw "Director script validation failed: $($report.error)" }
    $scriptText = [IO.File]::ReadAllText($promptFile,$utf8)
    if ($Director -eq "ChatCompletions") { Write-Host "Director action script: $promptFile" }
    else { Write-Host "Action script: $promptFile" }
} else {
    [IO.File]::WriteAllText($promptFile,$scriptText,$utf8)
}
Run $planner @("plan","--prompt-file",$promptFile,"--duration","$Duration","--output",$storyFile)
Write-Host "Story JSON: $storyFile"
if ($PlanOnly) { return }
& (Join-Path $PSScriptRoot "render-story.ps1") -Story $storyFile -Godot $Godot -SkipBuild:$SkipNativeBuild
$movie = Join-Path $root "build/story/movie.mp4"
if ($Output) {
    $target = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
    if ([IO.Path]::GetExtension($target) -ine ".mp4") { throw "Output must have an .mp4 extension." }
    if ([IO.Path]::GetFullPath($movie) -ine [IO.Path]::GetFullPath($target)) {
        Copy-Item -LiteralPath $movie -Destination $target -Force
    }
    $movie = $target
}
Write-Host "Movie: $movie"
