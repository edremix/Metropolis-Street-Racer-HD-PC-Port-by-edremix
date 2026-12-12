# ROM-free HD setup packaging from an explicitly supplied, previously curated art base.
[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$HdBaseDirectory,
 [Parameter(Mandatory=$true)][string]$BinaryDirectory,
 [Parameter(Mandatory=$true)][string]$OutputDirectory,
 [Parameter(Mandatory=$true)][ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+$')][string]$Version,
 [ValidateSet('Original','Balanced')][string]$DefaultProfile='Original'
)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$art=(Resolve-Path -LiteralPath $HdBaseDirectory).Path
$bin=(Resolve-Path -LiteralPath $BinaryDirectory).Path
$output=[IO.Path]::GetFullPath($OutputDirectory)
$name="MSR-HD-$Version-NO-ROM-Setup"
$stage=Join-Path $output $name
if(Test-Path -LiteralPath $stage){throw 'Use a fresh staging directory.'}
$payload=Join-Path $stage 'payload'
New-Item -ItemType Directory -Force $payload | Out-Null
foreach($directory in @('assets','textures')){
 Copy-Item -LiteralPath (Join-Path $art $directory) -Destination $payload -Recurse
}
foreach($file in @('Start-MSR.cmd')){
 Copy-Item -LiteralPath (Join-Path $art $file) -Destination $payload
}
foreach($script in @('Graphics-Start.ps1','Controller-Settings.ps1')) {
 Copy-Item -LiteralPath (Join-Path $repo "tools/$script") -Destination $payload
}
foreach($file in @('msr-recomp.exe','SDL3.dll','msr-controller-service.exe')){
 Copy-Item -LiteralPath (Join-Path $bin $file) -Destination $payload
}
foreach($directory in @('game','data','rom')){New-Item -ItemType Directory -Force (Join-Path $payload $directory)|Out-Null}
Copy-Item -LiteralPath (Join-Path $repo 'port/game/msr.toml') -Destination (Join-Path $payload 'game/msr.toml')
$enhanced=$DefaultProfile -eq 'Balanced'
[ordered]@{Profile=$DefaultProfile;Aspect=$(if($enhanced){'16:9'}else{'4:3'});Resolution=$(if($enhanced){'1920x1080'}else{'640x480'});GPU='auto';FullScreen=$false;
 AF16=$enhanced;SSAA=$false;HD=$enhanced;MenuHD=$enhanced;CarHD=$enhanced;TexturePath='';
 CheatCars=$false;CheatOpenAll=$false;CheatMenu=$false;Rewind=$enhanced}|ConvertTo-Json|Set-Content (Join-Path $payload 'data/graphics.json') -Encoding utf8
foreach($file in @('LICENSE','THIRD_PARTY_NOTICES.md')){Copy-Item -LiteralPath (Join-Path $repo $file) -Destination $payload}
$sdk=Join-Path $repo 'port/third_party/recomp-achievements'
foreach($pair in @(@('LICENSE','LICENSE-RecompAchievements.txt'),@('sdk/third_party/rcheevos/LICENSE','LICENSE-rcheevos.txt'),@('sdk/third_party/cjson/LICENSE','LICENSE-cJSON.txt'))){Copy-Item -LiteralPath (Join-Path $sdk $pair[0]) -Destination (Join-Path $payload $pair[1])}
foreach($doc in @('INSTALLATION-NO-ROM.md','SETUP.md',"RELEASE-$Version.md")){
 $destination=if($doc.StartsWith('RELEASE-')){'RELEASE-NOTES.md'}else{$doc}
 Copy-Item -LiteralPath (Join-Path $repo "docs/$doc") -Destination (Join-Path $stage $destination)
 Copy-Item -LiteralPath (Join-Path $repo "docs/$doc") -Destination (Join-Path $payload $destination)
}
Set-Content -LiteralPath (Join-Path $payload 'VERSION.txt') -Value "MSR HD $Version - no ROM included" -Encoding ascii
Copy-Item -LiteralPath (Join-Path $repo 'tools/Install-NoROM.ps1') -Destination (Join-Path $stage 'Install.ps1')
Copy-Item -LiteralPath (Join-Path $repo 'tools/Install-NoROM.cmd') -Destination (Join-Path $stage 'Install.cmd')
# Source is distributed separately via git archive, never copied from a working directory.
$forbidden=@('.chd','.gdi','.iso','.cdi','.bin','.vmu','.log','.ppm','.ta','.vram','.cache','.wav','.dmp')
$all=@(Get-ChildItem -LiteralPath $stage -Recurse -File)
foreach($file in $all){
 if($forbidden -contains $file.Extension.ToLowerInvariant() -or $file.Name -like '*-rules.json' -or $file.FullName -match '\\private\\') {throw "Forbidden setup member: $($file.Name)"}
}
$manifest=foreach($file in $all){(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()+'  '+$file.FullName.Substring($stage.Length+1).Replace('\','/')}
$manifest|Set-Content -LiteralPath (Join-Path $stage 'SHA256SUMS.txt') -Encoding ascii
$zip=Join-Path $output "$name.zip"
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -CompressionLevel Optimal
$hash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -LiteralPath "$zip.sha256" -Value "$hash  $name.zip" -Encoding ascii
Write-Output $zip
