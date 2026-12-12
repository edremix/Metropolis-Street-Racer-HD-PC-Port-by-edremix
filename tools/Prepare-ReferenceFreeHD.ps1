[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$SourceDirectory,
      [Parameter(Mandatory=$true)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
$source=(Resolve-Path -LiteralPath $SourceDirectory).Path
$output=[IO.Path]::GetFullPath($OutputDirectory)
if(Test-Path -LiteralPath $output){throw 'Use a fresh destination.'}
New-Item -ItemType Directory $output|Out-Null
# World and menu replacements are already stand-alone HD art. Copy only their
# indexed replacement images and attribution, never extracted reference folders.
foreach($pack in @('HD-Starter','Menu-HD')){
 $dir=Join-Path $output $pack;New-Item -ItemType Directory $dir|Out-Null
 foreach($file in Get-ChildItem (Join-Path $source $pack) -File){
  if($file.Name -match '^\d+x\d+_[A-Za-z0-9]+_[a-f0-9]{16}\.png$' -or $file.Extension -in '.md' -or $file.Name -like '*LICENSE*'){
   Copy-Item -LiteralPath $file.FullName -Destination $dir
  }
 }
}
$cars=Join-Path $output 'Vehicle-HD'
New-Item -ItemType Directory (Join-Path $cars 'hd') -Force|Out-Null
$manifest=Get-Content -LiteralPath (Join-Path $source 'Vehicle-HD/manifest.tsv')
foreach($line in $manifest){
 if($line -notmatch '^[SD] ([a-f0-9]{16}) (\d+) (\d+)$'){throw 'Invalid vehicle manifest.'}
 Copy-Item -LiteralPath (Join-Path $source "Vehicle-HD/hd/$($Matches[1]).png") -Destination (Join-Path $cars 'hd')
}
$manifest|Set-Content (Join-Path $cars 'manifest.tsv') -Encoding ascii
Set-Content (Join-Path $cars 'format.txt') -Value 'MSR-VEHICLE-HD 2' -Encoding ascii
foreach($file in Get-ChildItem (Join-Path $source 'Vehicle-HD') -File | Where-Object {$_.Extension -eq '.md' -or $_.Name -like '*LICENSE*'}){
 Copy-Item -LiteralPath $file.FullName -Destination $cars
}
@'
# Reference-free vehicle HD format 2

This distribution contains HD restoration artwork and identity/dimension metadata
only. No original/reference PNG images, executable game BINs or disc files.
Dynamic paint uses a low-frequency colour basis downsampled from the HD image in
memory, combined with the player's currently decoded native colours. No original
image extraction or first-run preprocessing is required. Fine detail may differ
slightly from legacy packs that use a separately extracted colour reference.
Existing legacy packs remain supported by the runtime. Never add format.txt to
an old runtime: format 2 requires the updated vehicle material loader.
The original restoration artwork's existing attribution and licenses still apply.
'@|Set-Content (Join-Path $cars 'REFERENCE-FREE.md') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $cars 'REFERENCE-FREE.md') -Destination (Join-Path $cars 'README.md') -Force
$images=@(Get-ChildItem $output -Recurse -Filter '*.png')
if(@(Get-ChildItem $output -Recurse -File|Where-Object {$_.Extension -in '.bin','.chd','.gdi','.vmu' -or $_.FullName -match '\\originals\\'}).Count){throw 'Forbidden reference or game file.'}
[ordered]@{format=2;vehicle_identities=$manifest.Count;png_images=$images.Count;original_reference_images=0;disc_files=0}|ConvertTo-Json|Set-Content (Join-Path $output 'PACK-INFO.json') -Encoding utf8
"Prepared $($manifest.Count) vehicle identities without original reference images."
