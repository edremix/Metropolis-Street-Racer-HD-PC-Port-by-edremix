#requires -Version 7.0
param(
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [Parameter(Mandatory=$true)][string]$Disc,
    [Parameter(Mandatory=$true)][string]$TestDirectory
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$discFile = (Resolve-Path -LiteralPath $Disc).Path
$root = [IO.Path]::GetFullPath($TestDirectory)
if (Test-Path -LiteralPath $root) { throw 'Use a fresh test directory.' }
New-Item -ItemType Directory -Path $root | Out-Null
$fixture = Join-Path $root 'synthetic-rules.json'
Set-Content -LiteralPath $fixture -Encoding ascii -Value '{"ID":343,"ConsoleID":40,"Achievements":[{"ID":10001,"Title":"Synthetic diagnostic only","MemAddr":"0xH001234=1","Flags":3}]}'
foreach ($kind in @('baseline','probe','cheats')) {
    $run = Join-Path $root $kind
    New-Item -ItemType Directory -Path $run | Out-Null
    $start = [Diagnostics.ProcessStartInfo]::new((Join-Path $build 'msr-recomp.exe'))
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.WorkingDirectory = $run
    foreach ($key in @('RECOMPLAUNCHER','RECOMPLAUNCHER_DATA','RECOMPLAUNCHER_MODE','DREAMCOMP_SETTINGS',
        'MSR_REWIND_TEST','MSR_REWIND_MACHINE_TEST','MSR_REWIND_RESUME_PROBE','MSR_REWIND')) {
        [void]$start.Environment.Remove($key)
    }
    $arguments = @('--config',(Join-Path $build 'game/msr.toml'),'--disc',$discFile,'--no-launcher',
        '--no-audio','--unthrottled','--script-only','--press','start@300','--max-frames','1000',
        '--settings',(Join-Path $run 'settings.ini'),'--vmu',(Join-Path $run 'test-vmu.bin'),
        '--rtc-seed','1796000000','--report',(Join-Path $run 'report.txt'))
    if ($kind -ne 'baseline') { $arguments += @('--ra-compat-rules',$fixture) }
    if ($kind -eq 'probe') { $arguments += @('--ra-compat-ram-snapshot',(Join-Path $run 'private-ram.bin')) }
    if ($kind -eq 'probe') { $arguments += @('--ra-compat-state-trace',(Join-Path $run 'state-trace.csv')) }
    if ($kind -eq 'cheats') { $arguments += @('--set','cheat_cars=true') }
    foreach ($a in $arguments) { $start.ArgumentList.Add($a) }
    $process = [Diagnostics.Process]::Start($start)
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    if (-not $process.WaitForExit(45000)) { $process.Kill(); throw "$kind timed out" }
    Set-Content -LiteralPath (Join-Path $run 'run.log') -Value ($stdout.Result + $stderr.Result)
    if ($process.ExitCode -ne 0) { throw "$kind failed with code $($process.ExitCode)" }
    if ($kind -ne 'baseline') {
        $report = Get-Content -LiteralPath (Join-Path $run 'achievement-compatibility.json') -Raw | ConvertFrom-Json
        if ($report.invalid_memory_reads -ne 0 -or $null -ne $report.pal_compatibility_verified -or -not $report.offline_only) {
            throw 'Invalid diagnostic report'
        }
        if ($kind -eq 'cheats' -and $report.frames_evaluated -ne 0) { throw 'Configured cheats did not hold all evaluation' }
        if ($kind -eq 'probe' -and $report.frames_evaluated -le 0) { throw 'Probe did not see live PAL RAM' }
        if ($kind -eq 'probe') {
            $trace = @(Import-Csv -LiteralPath (Join-Path $run 'state-trace.csv'))
            if ($trace.Count -lt 1 -or $trace.Count -gt 653 -or [int]$trace[0].guest_frame -lt 347) {
                throw 'State trace was not bounded to loaded PAL frames.'
            }
            $snapshot = [IO.File]::ReadAllBytes((Join-Path $run 'private-ram.bin'))
            if ($snapshot.Length -ne 16MB -or [BitConverter]::ToUInt32($snapshot,0x1002c) -ne 0x8c115fc0L) {
                throw 'Snapshot is not the expected 16 MiB Dreamcast RAM layout.'
            }
        }
        "$kind : $($report.frames_evaluated) frames evaluated, zero invalid reads"
    }
}
$baseline = Get-Content -LiteralPath (Join-Path $root 'baseline/report.txt') -Raw
$observed = Get-Content -LiteralPath (Join-Path $root 'probe/report.txt') -Raw
if ([regex]::Match($baseline, 'guest:.*').Value -ne [regex]::Match($observed, 'guest:.*').Value) {
    throw 'Observer changed guest execution'
}
'PASS: live PAL observer, configured-cheat hold, correct report paths and unchanged baseline guest state.'
