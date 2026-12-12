param([string]$Disc,[switch]$Quick,[switch]$CheckOnly,[int]$TestFrames=0)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms
$data=Join-Path $PSScriptRoot 'data'
[IO.Directory]::CreateDirectory($data)|Out-Null
$saved=Join-Path $data 'disc-path.txt'
if(-not $Disc -and (Test-Path -LiteralPath $saved)){$Disc=[IO.File]::ReadAllText($saved).Trim()}
if(-not $Disc -or -not(Test-Path -LiteralPath $Disc -PathType Leaf)){
 $dialog=New-Object Windows.Forms.OpenFileDialog
 $dialog.Title='Select your own MSR Europe PAL V1.009 CHD or GDI'
 $dialog.Filter='Dreamcast disc image (*.chd;*.gdi)|*.chd;*.gdi'
 if($dialog.ShowDialog() -ne 'OK'){exit 1}
 $Disc=$dialog.FileName;$dialog.Dispose()
}
if([IO.Path]::GetExtension($Disc).ToLowerInvariant() -notin '.chd','.gdi'){throw 'Select a CHD or GDI image.'}
$Disc=(Resolve-Path -LiteralPath $Disc).Path
[IO.File]::WriteAllText($saved,$Disc+[Environment]::NewLine)
$arguments=@{DiscPath=$Disc;Quick=$Quick;CheckOnly=$CheckOnly;TestFrames=$TestFrames}
& (Join-Path $PSScriptRoot 'Graphics-Start.ps1') @arguments
exit $LASTEXITCODE
