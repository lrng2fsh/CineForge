[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Prompt,
    [ValidateRange(2,300)][int]$Duration = 12,
    [string]$Godot = "godot",
    [string]$Output,
    [switch]$PlanOnly,
    [switch]$SkipNativeBuild,
    [ValidateSet("Local","ChatCompletions")][string]$Director = "Local",
    [string]$DirectorEndpoint,
    [string]$DirectorModel
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build/director"
$utf8 = New-Object System.Text.UTF8Encoding($false)
New-Item -ItemType Directory -Force $build | Out-Null
if ([string]::IsNullOrWhiteSpace($Prompt) -or $Prompt.Length -gt 16000) {
    throw "Prompt must contain 1-16000 characters."
}
$scriptText = $Prompt
if ($Director -eq "ChatCompletions") {
    if (!$DirectorModel -or !$DirectorEndpoint) { throw "Specify -DirectorModel and -DirectorEndpoint." }
    $uri = [Uri]$DirectorEndpoint
    if (!$uri.IsAbsoluteUri -or ($uri.Scheme -ne "https" -and !($uri.Scheme -eq "http" -and $uri.IsLoopback))) {
        throw "Director endpoint must use HTTPS or loopback HTTP."
    }
    $instructions = @'
Translate the user's cinematic prompt into a constrained CineForge action script, not JSON or code.
The engine supports voxel forest, village, mountain, river, desert and interior stages, at most eight actors.
Use Scene in village named haven at dusk. (or forest, mountain, river, desert, interior; name optional; day, dawn, dusk, night; optional with fog). A new location resets stage positions. Repeat the same name and biome to revisit its deterministic geometry and restore that location's previous actor positions, facing and dropped objects. Next scene inherits the current location and lighting.
Declare named actors first, e.g. A zombie named Zed. A villager named Ada. Then declare at most one object per sentence before scene actions, e.g. An object named parcel near Ada. (near is optional).
Use only these sentence forms (A/B are single-word actor names or roles):
A meets B. A approaches B. A faces B. A walks left. A walks right. A runs left. A runs right.
A jumps. A falls. A recovers. A waves. A nods. A shakes head. A waits. A says "dialogue". Next scene.
A draws a sword. A strikes B. A blocks B. A dodges B.
A enters left. A enters right. A leaves left. A leaves right.
An object named X near A. A picks up X. A drops X. A gives X to B.
An actor whose first enter/leave sentence is enters starts offstage and must enter before acting; other declared actors start present. An absent actor must enter before acting or being targeted. Slides cross the stage from the named edge and must not cross another present actor. Re-entering restores saved location position and equipment.
Objects stay where they are dropped when the story changes location, are omitted from scenes at other locations, and are restored on revisit. Only pickup/drop/give move ownership; held objects travel with their owner.
After A falls the actor stays non-graphically downed and cannot move, jump, gesture or fight until a later A recovers.
For combat, first arrange A meets B so they are close. A blocks B or A dodges B means B attacks and A defends in the same beat.
Actions run sequentially; movement is along a short horizontal stage; never cross another actor.
One sentence per action, separate by periods or newlines. Use double quotes for dialogue.
No markdown, commentary, additional prose or unlisted actions. Use character names consistently.
Do not pretend to implement unavailable features. If a material part of the request requires other weapons, unsupported environments, special effects or other unavailable actions, return UNSUPPORTED followed by a plain reason.
'@
    $headers = @{}
    if ($env:CINEFORGE_DIRECTOR_API_KEY) { $headers.Authorization = "Bearer $env:CINEFORGE_DIRECTOR_API_KEY" }
    $body = @{
        model = $DirectorModel
        messages = @(
            @{role="system";content=$instructions}
            @{role="user";content="Duration: $Duration seconds. Story: $Prompt"}
        )
        temperature = 0
    } | ConvertTo-Json -Depth 8
    $response = Invoke-RestMethod -Uri $uri -Method Post -Headers $headers -ContentType "application/json; charset=utf-8" -Body ($utf8.GetBytes($body)) -TimeoutSec 120
    $scriptText = [string]$response.choices[0].message.content
    if ([string]::IsNullOrWhiteSpace($scriptText)) { throw "Director returned no action script." }
    if ($scriptText.TrimStart().StartsWith("UNSUPPORTED", [StringComparison]::OrdinalIgnoreCase)) { throw $scriptText }
}
function Run([string]$Exe,[string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed ($LASTEXITCODE)" }
}
$promptFile = Join-Path $build "prompt.txt"
$storyFile = Join-Path $build "story.json"
[IO.File]::WriteAllText($promptFile,$scriptText,$utf8)
# Build the small standalone planner independently of godot-cpp.
Run "cmake" @("-S",$root,"-B",$build,"-G","Visual Studio 17 2022","-A","x64")
Run "cmake" @("--build",$build,"--config","Release","--target","cineforge")
$planner = Join-Path $build "Release/cineforge.exe"
Run $planner @("plan","--prompt-file",$promptFile,"--duration","$Duration","--output",$storyFile)
if ($Director -eq "ChatCompletions") { Write-Host "Director action script: $promptFile" }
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
