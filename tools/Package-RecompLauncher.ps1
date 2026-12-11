# Portable release packaging: deliberately allowlisted; never copy an installation tree.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$BinaryDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [Parameter(Mandatory=$true)][ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?$')][string]$Version,
    [switch]$AchievementDiagnostics
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$binaries = (Resolve-Path -LiteralPath $BinaryDirectory).Path
$output = [IO.Path]::GetFullPath($OutputDirectory)
$name = "MSR-HD-$Version-Windows-x64"
$stage = Join-Path $output $name
$zip = Join-Path $output "$name.zip"
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $zip)) {
    throw "Output already exists. Choose a fresh output directory or version: $stage"
}
foreach ($file in @('msr-recomp.exe','SDL3.dll')) {
    if (-not (Test-Path -LiteralPath (Join-Path $binaries $file) -PathType Leaf)) {
        throw "Missing build output: $file"
    }
}
New-Item -ItemType Directory -Path (Join-Path $stage 'game') -Force | Out-Null
foreach ($file in @('msr-recomp.exe','SDL3.dll')) {
    Copy-Item -LiteralPath (Join-Path $binaries $file) -Destination $stage
}
# Frontend builds need their redistributable fonts and licences; non-frontend builds do not.
if (Test-Path -LiteralPath (Join-Path $binaries 'frontend') -PathType Container) {
    $fontOutput = Join-Path $stage 'frontend/fonts'
    New-Item -ItemType Directory -Path $fontOutput -Force | Out-Null
    foreach ($font in @('Inter-Regular.ttf','Inter-SemiBold.ttf','Inter-Bold.ttf',
        'promptfont.ttf','Inter-LICENSE.txt','PromptFont-LICENSE.txt')) {
        Copy-Item -LiteralPath (Join-Path $binaries "frontend/fonts/$font") -Destination $fontOutput
    }
}
Copy-Item -LiteralPath (Join-Path $repo 'port/game/msr.toml') -Destination (Join-Path $stage 'game/msr.toml')
foreach ($file in @('recomplauncher.json','LICENSE','THIRD_PARTY_NOTICES.md')) {
    Copy-Item -LiteralPath (Join-Path $repo $file) -Destination $stage
}
Copy-Item -LiteralPath (Join-Path $repo 'docs/RECOMPLAUNCHER.md') -Destination (Join-Path $stage 'README.md')
$sdk = Join-Path $repo 'port/third_party/recomp-achievements'
foreach ($license in @(
    @('LICENSE','LICENSE-RecompAchievements.txt'),
    @('sdk/third_party/rcheevos/LICENSE','LICENSE-rcheevos.txt'),
    @('sdk/third_party/cjson/LICENSE','LICENSE-cJSON.txt')
)) {
    Copy-Item -LiteralPath (Join-Path $sdk $license[0]) -Destination (Join-Path $stage $license[1])
}
if ($AchievementDiagnostics) {
    Copy-Item -LiteralPath (Join-Path $binaries 'msr-achievement-check.exe') -Destination $stage
    foreach ($file in @('Export-MsrAchievementRules.ps1','Export-MSR-Achievement-Rules.cmd','Compare-MsrPalAnchors.ps1')) {
        Copy-Item -LiteralPath (Join-Path $repo "tools/$file") -Destination $stage
    }
    foreach ($file in @('PAL-ACHIEVEMENTS.md','PAL-ACHIEVEMENTS-REQUEST.md','PAL-ANCHOR-COMPARISON.json',
        'PAL-ORIGINAL-RULES-AUDIT.md','PAL-ORIGINAL-RULES-AUDIT.json')) {
        Copy-Item -LiteralPath (Join-Path $repo "docs/$file") -Destination $stage
    }
}
Set-Content -LiteralPath (Join-Path $stage 'VERSION.txt') -Value $Version -Encoding ascii
# No ROMs, extracted BINs, reference texture packs, data, recompdata or live settings.
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -CompressionLevel Optimal
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -LiteralPath "$zip.sha256" -Value "$hash  $name.zip" -Encoding ascii
Write-Output $zip
