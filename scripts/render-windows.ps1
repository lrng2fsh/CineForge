param(
    [string]$Godot = "godot",
    [switch]$Mp4,
    [switch]$Build,
    [string]$MoviePath = "",
    [string]$Resolution = "",
    [string[]]$UserArgs = @(),
    [string]$MovieOut = "",
    [string]$LogPath = "",
    [switch]$SkipImport,
    [string]$ImportLogPath = "",
    [string]$MetricsPath = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root "integrations/godot/demo"
if (-not ('CineForgeProcessRunner' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.IO;
using System.Threading;
public static class CineForgeProcessRunner {
    public static long[] Run(string fileName, string arguments, string stdoutPath, string stderrPath) {
        var start = new ProcessStartInfo(fileName, arguments) {
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true
        };
        var watch = Stopwatch.StartNew();
        using (var process = Process.Start(start)) {
            var stdoutTask = process.StandardOutput.ReadToEndAsync();
            var stderrTask = process.StandardError.ReadToEndAsync();
            long peak = 0;
            string baseName = Path.GetFileNameWithoutExtension(fileName);
            string childName = "";
            if (baseName.EndsWith("_console", StringComparison.OrdinalIgnoreCase)) {
                childName = baseName.Substring(0, baseName.Length - "_console".Length);
            }
            while (!process.HasExited) {
                try {
                    process.Refresh();
                    if (process.PeakWorkingSet64 > peak) peak = process.PeakWorkingSet64;
                } catch {}
                if (childName.Length > 0) {
                    try {
                        foreach (var child in Process.GetProcessesByName(childName)) {
                            try {
                                child.Refresh();
                                if (child.PeakWorkingSet64 > peak) peak = child.PeakWorkingSet64;
                            } catch {} finally { child.Dispose(); }
                        }
                    } catch {}
                }
                Thread.Sleep(50);
            }
            process.WaitForExit();
            string stdout = stdoutTask.Result;
            string stderr = stderrTask.Result;
            File.WriteAllText(stdoutPath, stdout);
            File.WriteAllText(stderrPath, stderr);
            watch.Stop();
            return new long[] { process.ExitCode, (long)(watch.Elapsed.TotalSeconds * 1000.0), peak };
        }
    }
}
'@
}
function Invoke-Captured([string]$Exe, [string[]]$Arguments, [string]$LogFile) {
    $quoted = @()
    foreach ($arg in $Arguments) {
        if ($arg -match '\s') { $quoted += ('"' + $arg.Replace('"', '\"') + '"') } else { $quoted += $arg }
    }
    $stdout = $LogFile + ".stdout.tmp"
    $stderr = $LogFile + ".stderr.tmp"
    $parent = Split-Path -Parent $LogFile
    if ($parent) { New-Item -ItemType Directory -Force -Path $parent | Out-Null }
    $result = [CineForgeProcessRunner]::Run($Exe, ($quoted -join ' '), $stdout, $stderr)
    $lines = @()
    if (Test-Path -LiteralPath $stdout) { $lines += Get-Content -LiteralPath $stdout -ErrorAction SilentlyContinue }
    if (Test-Path -LiteralPath $stderr) { $lines += Get-Content -LiteralPath $stderr -ErrorAction SilentlyContinue }
    [IO.File]::WriteAllLines($LogFile, [string[]]$lines, (New-Object System.Text.UTF8Encoding($false)))
    Remove-Item -LiteralPath $stdout, $stderr -Force -ErrorAction SilentlyContinue
    return @{ ExitCode = [int]$result[0]; Seconds = [double]$result[1] / 1000.0; PeakWorkingSet = [int64]$result[2]; Log = $LogFile }
}
if ($Build) {
    & (Join-Path $PSScriptRoot "build-windows.ps1")
}
$dll = Join-Path $project "bin/cineforge.dll"
if (!(Test-Path -LiteralPath $dll -PathType Leaf) -or (Get-Item -LiteralPath $dll).Length -eq 0) {
    throw "Missing CineForge extension. Run scripts/build-windows.ps1 first, or pass -Build."
}
$godotExe = (Get-Command $Godot -ErrorAction Stop).Source
$tempLog = Join-Path $root "build/cineforge-godot.log"
if (!$LogPath) { $LogPath = $tempLog }
$importLog = if ($ImportLogPath) { $ImportLogPath } else { Join-Path $root "build/cineforge-import.log" }
if (!$SkipImport) {
    $importResult = Invoke-Captured $godotExe @("--headless","--path",$project,"--editor","--import") $importLog
    if ($importResult.ExitCode -ne 0) { throw "Godot import failed with exit code $($importResult.ExitCode)" }
}
$out = if ($MovieOut) { $MovieOut } else { Join-Path $root "build/cineforge-demo.avi" }
$outParent = Split-Path -Parent $out
if ($outParent) { New-Item -ItemType Directory -Force -Path $outParent | Out-Null }
# Do not mistake a previous successful render for a new one.
if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Force }
$argsList = @()
if ($Resolution) { $argsList += @("--resolution",$Resolution) }
$argsList += @("--path",$project,"--fixed-fps","30","--write-movie",$out)
$userList = @()
if ($MoviePath) { $userList += ("--movie=" + $MoviePath) }
$userList += $UserArgs
if ($userList.Count -gt 0) { $argsList += "--"; $argsList += $userList }
$result = Invoke-Captured $godotExe $argsList $LogPath
if ($result.ExitCode -ne 0) {
    throw "Godot render failed with exit code $($result.ExitCode); see $LogPath"
}
if (!(Test-Path -LiteralPath $out) -or (Get-Item -LiteralPath $out).Length -eq 0) { throw "Movie output missing or empty" }
if ($MetricsPath) {
    $metrics = @{
        exit_code = $result.ExitCode
        seconds = $result.Seconds
        peak_working_set_bytes = $result.PeakWorkingSet
        avi_bytes = (Get-Item -LiteralPath $out).Length
        log = $LogPath
    }
    $metricsParent = Split-Path -Parent $MetricsPath
    if ($metricsParent) { New-Item -ItemType Directory -Force -Path $metricsParent | Out-Null }
    [IO.File]::WriteAllText($MetricsPath, ($metrics | ConvertTo-Json -Depth 4), (New-Object System.Text.UTF8Encoding($false)))
}
if ($Mp4) {
    $mp4Path = Join-Path $root "build/cineforge-demo.mp4"
    & ffmpeg -y -i $out -c:v libx264 -pix_fmt yuv420p $mp4Path
    if ($LASTEXITCODE -ne 0) { throw "ffmpeg failed with exit code $LASTEXITCODE" }
    Write-Host "MP4: $mp4Path"
}
Write-Host "AVI: $out"
