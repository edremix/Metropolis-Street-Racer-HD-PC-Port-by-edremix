#requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [Parameter(Mandatory=$true)][string]$Disc,
    [Parameter(Mandatory=$true)][string]$TestDirectory,
    [string]$SchemaFile,
    [string]$Gdi,
    [string]$PortableZip,
    [switch]$AchievementDiagnostics,
    [switch]$ReferenceFreeHD,
    [switch]$ArchiveOnly
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$discFile = (Resolve-Path -LiteralPath $Disc).Path
$testRoot = [IO.Path]::GetFullPath($TestDirectory)
if (Test-Path -LiteralPath $testRoot) { throw 'Use a fresh test directory.' }
New-Item -ItemType Directory -Path $testRoot | Out-Null
$manifestFile = Join-Path $build 'recomplauncher.json'
$manifest = Get-Content -LiteralPath $manifestFile -Raw | ConvertFrom-Json
if ($SchemaFile -and -not (Test-Json -LiteralPath $manifestFile -SchemaFile $SchemaFile)) {
    throw 'Manifest failed schema validation.'
}
function Assert($condition, [string]$message) { if (-not $condition) { throw $message } }
if ($PortableZip) {
    $archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $PortableZip).Path)
    try {
        $allowed = @('msr-recomp.exe','SDL3.dll','msr-controller-service.exe','recomplauncher.json','game/msr.toml',
            'LICENSE','THIRD_PARTY_NOTICES.md','README.md','VERSION.txt',
            'LICENSE-RecompAchievements.txt','LICENSE-rcheevos.txt','LICENSE-cJSON.txt',
            'portable.txt','Start-Portable.cmd','Start-Portable.ps1','Graphics-Start.ps1','Controller-Settings.ps1','PREVIEW.md','assets/msr-hd.ico',
            'frontend/fonts/Inter-Regular.ttf','frontend/fonts/Inter-SemiBold.ttf',
            'frontend/fonts/Inter-Bold.ttf','frontend/fonts/promptfont.ttf',
            'frontend/fonts/Inter-LICENSE.txt','frontend/fonts/PromptFont-LICENSE.txt')
        if ($AchievementDiagnostics) {
            $allowed += @('msr-achievement-check.exe','Export-MsrAchievementRules.ps1',
                'Export-MSR-Achievement-Rules.cmd','Compare-MsrPalAnchors.ps1','PAL-ANCHOR-COMPARISON.json',
                'PAL-ORIGINAL-RULES-AUDIT.md','PAL-ORIGINAL-RULES-AUDIT.json',
                'PAL-ACHIEVEMENTS.md','PAL-ACHIEVEMENTS-REQUEST.md')
        }
        $entries = @($archive.Entries | Where-Object { $_.Length -gt 0 })
        foreach ($entry in $entries) {
            $name=$entry.FullName.Replace('\','/')
            $hdAllowed=$ReferenceFreeHD -and ($name -match '^textures/(HD-Starter|Menu-HD)/([0-9]+x[0-9]+_[A-Za-z0-9]+_[a-f0-9]{16}\.png|[^/]+\.md|[^/]*LICENSE[^/]*)$' -or
                $name -match '^textures/Vehicle-HD/(hd/[a-f0-9]{16}\.png|manifest\.tsv|format\.txt|[^/]+\.md|[^/]*LICENSE[^/]*)$' -or $name -eq 'textures/PACK-INFO.json')
            Assert (($name -cin $allowed) -or $hdAllowed) "Unexpected packaged file: $name"
        }
        if($ReferenceFreeHD){
            Assert (-not @($entries|Where-Object FullName -Match '(^|/)originals/').Count) 'Original references found in package.'
            Assert (@($entries|Where-Object FullName -Match '^textures/Vehicle-HD/hd/[a-f0-9]{16}\.png$').Count -eq 1093) 'Incomplete vehicle HD pack.'
        }
        foreach ($required in @('msr-recomp.exe','SDL3.dll','game/msr.toml','recomplauncher.json')) {
            Assert ($entries.FullName.Replace('\','/') -ccontains $required) "Missing packaged file: $required"
        }
    } finally { $archive.Dispose() }
}
if($ArchiveOnly){'PASS: manifest schema and portable archive allowlist.';return}
function Run-Game([string]$Data, [string]$Mode, [string[]]$Extra = @(), [string]$Image = $discFile) {
    $start = [Diagnostics.ProcessStartInfo]::new((Join-Path $build $manifest.start.program[0]))
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    # Deliberately unrelated to install/config folders, and containing spaces.
    $start.WorkingDirectory = $testRoot
    foreach ($key in @('RECOMPLAUNCHER','RECOMPLAUNCHER_DATA','RECOMPLAUNCHER_MODE','DREAMCOMP_SETTINGS','DREAM_CRASH_DIR')) {
        [void]$start.Environment.Remove($key)
    }
    if ($Data) {
        $start.Environment['RECOMPLAUNCHER'] = '1'
        $start.Environment['RECOMPLAUNCHER_DATA'] = $Data
        $start.Environment['RECOMPLAUNCHER_MODE'] = $Mode
        # A stale standalone env override must not escape the managed data root.
        $start.Environment['DREAMCOMP_SETTINGS'] = (Join-Path $testRoot 'must not be written.ini')
    }
    $arguments = foreach ($a in $manifest.start.args) {
        # The legacy test has explicit save paths and no managed mod root.
        $a.Replace('{install}', $build).Replace('{input:game}', $Image).Replace('{data}', $Data)
    }
    if (-not $Data) {
        $arguments = @('--config', (Join-Path $build 'game/msr.toml'), '--disc', $Image,
            '--window','--no-launcher','--set','fps=60','--set','hud_layout=center','--fit','letterbox')
    }
    foreach ($a in ($arguments + @('--max-frames','120','--save-settings') + $Extra)) {
        $start.ArgumentList.Add($a)
    }
    $process = [Diagnostics.Process]::Start($start)
    if (-not $process.WaitForExit(45000)) { $process.Kill(); throw 'Game launch timed out.' }
    return $process.ExitCode
}
$data = Join-Path $testRoot 'managed data with spaces'
Assert ((Run-Game $data 'desktop' @('--report',(Join-Path $data 'report.txt'),'--screenshot-at','10','--capture-at','11')) -eq 0) 'Managed desktop failed.'
$settings = Get-Content -LiteralPath (Join-Path $data 'settings.ini') -Raw
Assert ($settings -match 'fullscreen\s*=\s*false') 'Desktop should be windowed.'
Assert (Test-Path -LiteralPath (Join-Path $data 'vmu_a1.bin')) 'VMU not in managed root.'
Assert (Test-Path -LiteralPath (Join-Path $data 'logs/run.log')) 'Missing managed log.'
Assert (Test-Path -LiteralPath (Join-Path $data 'mods')) 'Missing mods folder.'
Assert (Test-Path -LiteralPath (Join-Path $data 'pipeline_cache.bin')) 'Pipeline cache escaped managed root.'
Assert (Test-Path -LiteralPath (Join-Path $data 'captures/screenshot-000.ppm')) 'Screenshot escaped managed root.'
Assert (Test-Path -LiteralPath (Join-Path $data 'captures/capture-000.vram')) 'Debug capture escaped managed root.'
Assert (-not (Test-Path -LiteralPath (Join-Path $testRoot 'screenshot-000.ppm'))) 'Screenshot written to working directory.'
$cardHash = (Get-FileHash -LiteralPath (Join-Path $data 'vmu_a1.bin')).Hash
Assert ((Run-Game $data 'bigpicture' @('--resolution','1280x720','--anisotropy','16','--supersample','1')) -eq 0) 'Big Picture failed.'
$settings = Get-Content -LiteralPath (Join-Path $data 'settings.ini') -Raw
Assert ($settings -match 'fullscreen\s*=\s*true') 'Big Picture should be fullscreen.'
Assert ((Run-Game $data 'bigpicture' @('--set','fullscreen=false','--resolution','3840x1080','--rewind')) -eq 0) 'Explicit windowed/ultrawide/rewind failed.'
Assert ((Get-Content -LiteralPath (Join-Path $data 'settings.ini') -Raw) -match 'fullscreen\s*=\s*false') 'Explicit window setting lost.'
Assert (Test-Path -LiteralPath (Join-Path $data 'logs/run-2.log')) 'Previous two logs not retained.'
Assert ((Get-FileHash -LiteralPath (Join-Path $data 'vmu_a1.bin')).Hash -eq $cardHash) 'Startup changed an existing VMU.'
Assert (-not (Test-Path -LiteralPath (Join-Path $testRoot 'must not be written.ini'))) 'Managed settings escaped data root.'
Assert ((Run-Game $data 'desktop' @() (Join-Path $testRoot 'missing.chd')) -eq 2) 'Missing disc should report code 2.'
Assert ((Get-ChildItem -LiteralPath (Join-Path $data 'logs') -Filter '*.log').Count -eq 3) 'Log retention exceeded three runs.'
Assert ((Get-Content -LiteralPath (Join-Path $data 'logs/run.log') -Raw) -match 'disc|CHD|chd') 'Failure diagnostic missing.'
$legacy = Join-Path $testRoot 'legacy explicit paths'
New-Item -ItemType Directory -Path $legacy | Out-Null
Assert ((Run-Game '' '' @('--settings',(Join-Path $legacy 'settings.ini'),'--vmu',(Join-Path $legacy 'card.bin'),
    '--bindings',(Join-Path $legacy 'bindings.ini'),'--report',(Join-Path $legacy 'report.txt'))) -eq 0) 'Standalone launch without launcher environment failed.'
Assert (Test-Path -LiteralPath (Join-Path $legacy 'card.bin')) 'Standalone explicit VMU path changed.'
$managedReport = Get-Content -LiteralPath (Join-Path $data 'report.txt') -Raw
$legacyReport = Get-Content -LiteralPath (Join-Path $legacy 'report.txt') -Raw
Assert ([regex]::Match($managedReport, 'guest:.*').Value -eq [regex]::Match($legacyReport, 'guest:.*').Value) 'Managed and standalone guest execution differs.'
if ($Gdi) {
    $gdiFile = (Resolve-Path -LiteralPath $Gdi).Path
    Assert ((Run-Game $data 'desktop' @() $gdiFile) -eq 0) 'GDI direct launch failed.'
}
Write-Output "PASS: managed Desktop/Big Picture, explicit overrides, ultrawide/rewind, VMU preservation, cache/capture paths, log rotation, failure diagnostics and matching standalone guest execution. GDI tested: $([bool]$Gdi); ZIP audited: $([bool]$PortableZip)"
