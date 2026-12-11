# Compare independently extracted PAL names with three documented US code notes.
# No network, account access, game writes or universal address relocation.
param(
    [Parameter(Mandatory=$true)][string]$FingerprintReport,
    [Parameter(Mandatory=$true)][string]$CodeNotes,
    [Parameter(Mandatory=$true)][string]$OutputFile
)
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $OutputFile) { throw 'Output exists; choose a fresh report path.' }
$pal = Get-Content -LiteralPath $FingerprintReport -Raw | ConvertFrom-Json
$notes = Get-Content -LiteralPath $CodeNotes -Raw | ConvertFrom-Json
if ($pal.game_id -ne 343 -or $pal.retroachievements_md5 -ne '4c91d52e40c5eb0aab5897e2c392eac2' -or
    $pal.main_module_sha1 -ne 'f2719ea2a53f72720225e7ddd5b4bf35d83e232a') {
    throw 'Report does not identify the measured original MSR PAL V1.009 module.'
}
if (-not $notes.Success) { throw 'Code notes request was not successful.' }
$specifications = @(
    @{Name='AutoCheat'; US='0x1ac1f4'; Description='Cheat - open all'},
    @{Name='CarCheat'; US='0x1ac1f8'; Description='Cheat - skip car challenge'},
    @{Name='ForceTimeOfDay'; US='0x1ac1fc'; Description='Cheat - time of day'}
)
$anchors = foreach ($spec in $specifications) {
    $named = @($pal.pal_debug_registrations | Where-Object { $_.name -ceq $spec.Name })
    $documented = @($notes.CodeNotes | Where-Object { $_.Address -eq $spec.US })
    if ($named.Count -ne 1 -or $documented.Count -ne 1 -or
        -not $documented[0].Note.StartsWith($spec.Description, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Missing or ambiguous regional evidence for $($spec.Name)."
    }
    $usOffset = [Convert]::ToUInt32($spec.US.Substring(2),16)
    [ordered]@{
        name=$spec.Name
        us_ram_offset=('0x{0:X6}' -f $usOffset)
        pal_ram_offset=('0x{0:X6}' -f [uint32]$named[0].ram_offset)
        pal_registration_instruction=('0x{0:X8}' -f [uint32]$named[0].instruction)
        observed_difference=('0x{0:X}' -f ($usOffset - [uint32]$named[0].ram_offset))
        status='Named variable correspondence only; not an achievement-rule certification'
    }
}
$report = [ordered]@{
    game_id=343
    edition='Europe PAL V1.009'
    pal_retroachievements_md5=$pal.retroachievements_md5
    original_main_module_sha1=$pal.main_module_sha1
    public_code_note_count=@($notes.CodeNotes).Count
    named_pal_registrations=@($pal.pal_debug_registrations).Count
    anchors=@($anchors)
    universal_relocation_applied=$false
    original_achievement_rules_examined=0
    pal_set_compatibility_verified=$null
}
$output = [IO.Path]::GetFullPath($OutputFile)
[IO.Directory]::CreateDirectory((Split-Path $output -Parent)) | Out-Null
[IO.File]::WriteAllText($output, ($report | ConvertTo-Json -Depth 10), [Text.UTF8Encoding]::new($false))
Write-Output "Verified $($anchors.Count) named regional anchors. Full-set compatibility remains unverified. Report: $output"
