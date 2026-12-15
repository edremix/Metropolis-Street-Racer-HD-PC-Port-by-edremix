param([string]$Destination,[string]$RomFile,[switch]$Unattended,[switch]$NoShortcuts,[string]$Preview)
$ErrorActionPreference='Stop'
$Title='MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix'
$ExpectedRom='6a2fd8a386029314236a6407a674a1f886b832458d93de2b3bd62177a7217173'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$Payload=Join-Path $PSScriptRoot 'payload'
if (-not $Destination) {$Destination=Join-Path $env:LOCALAPPDATA 'Programs\MSR-HD'}
if (-not $Unattended) {
 [System.Windows.Forms.Application]::EnableVisualStyles()
 $form=New-Object System.Windows.Forms.Form;$form.Text=$Title
 $setupIcon=Join-Path $Payload 'assets\msr-hd.ico';if(Test-Path -LiteralPath $setupIcon){$form.Icon=New-Object System.Drawing.Icon($setupIcon)}
 $form.ClientSize=New-Object System.Drawing.Size(700,285);$form.StartPosition='CenterScreen';$form.FormBorderStyle='FixedDialog';$form.MaximizeBox=$false
 $form.Font=New-Object System.Drawing.Font('Segoe UI',10)
 $intro=New-Object System.Windows.Forms.Label;$intro.Text='Release 1.5.0 - No-ROM installation. Select the installation folder and your supported PAL V1.009 CHD.';$intro.SetBounds(18,16,660,50);$form.Controls.Add($intro)
 $l=New-Object System.Windows.Forms.Label;$l.Text='Installation folder';$l.SetBounds(18,75,150,25);$form.Controls.Add($l)
 $destBox=New-Object System.Windows.Forms.TextBox;$destBox.Text=$Destination;$destBox.SetBounds(18,103,540,28);$form.Controls.Add($destBox)
 $browse=New-Object System.Windows.Forms.Button;$browse.Text='Browse...';$browse.SetBounds(570,101,110,30);$form.Controls.Add($browse)
 $browse.Add_Click({$d=New-Object System.Windows.Forms.FolderBrowserDialog;$d.Description='Select the MSR HD installation folder';$d.SelectedPath=$destBox.Text;if($d.ShowDialog() -eq 'OK'){$destBox.Text=$d.SelectedPath};$d.Dispose()})
 $l=New-Object System.Windows.Forms.Label;$l.Text='Game ROM (.chd)';$l.SetBounds(18,142,160,25);$form.Controls.Add($l)
 $romBox=New-Object System.Windows.Forms.TextBox;$romBox.Text=$RomFile;$romBox.SetBounds(18,170,540,28);$form.Controls.Add($romBox)
 $browseRom=New-Object System.Windows.Forms.Button;$browseRom.Text='Browse...';$browseRom.SetBounds(570,168,110,30);$form.Controls.Add($browseRom)
 $browseRom.Add_Click({$d=New-Object System.Windows.Forms.OpenFileDialog;$d.Title='Select MSR PAL V1.009 CHD';$d.Filter='Dreamcast CHD (*.chd)|*.chd';if($d.ShowDialog() -eq 'OK'){$romBox.Text=$d.FileName};$d.Dispose()})
 $install=New-Object System.Windows.Forms.Button;$install.Text='Install';$install.SetBounds(520,230,160,36);$install.DialogResult='OK';$form.Controls.Add($install);$form.AcceptButton=$install
 if($Preview){$form.ShowInTaskbar=$false;$form.Opacity=0;$form.Show();[System.Windows.Forms.Application]::DoEvents();$bitmap=New-Object System.Drawing.Bitmap($form.Width,$form.Height);$form.DrawToBitmap($bitmap,(New-Object System.Drawing.Rectangle(0,0,$form.Width,$form.Height)));$bitmap.Save($Preview,[System.Drawing.Imaging.ImageFormat]::Png);$bitmap.Dispose();$form.Dispose();exit 0}
 if($form.ShowDialog() -ne 'OK'){$form.Dispose();exit 1}
 $Destination=$destBox.Text;$RomFile=$romBox.Text;$form.Dispose()
}
try {
 if(-not(Test-Path -LiteralPath $Payload -PathType Container)){throw 'The payload folder is missing. Extract the entire setup ZIP before running Install.cmd.'}
 if(-not $RomFile -or -not(Test-Path -LiteralPath $RomFile -PathType Leaf)){throw 'Select the supported MSR PAL V1.009 game ROM (.chd). The file was not found.'}
 if([System.IO.Path]::GetExtension($RomFile) -ne '.chd'){throw 'A Dreamcast CHD (.chd) is required.'}
 Write-Host 'Verifying the game ROM...'
 if((Get-FileHash -LiteralPath $RomFile -Algorithm SHA256).Hash.ToLowerInvariant() -ne $ExpectedRom){throw 'The ROM does not match the supported PAL V1.009 CHD. Other regions, revisions and recompressed CHDs are not accepted.'}
 $target=[System.IO.Path]::GetFullPath($Destination).TrimEnd('\');$source=[System.IO.Path]::GetFullPath($Payload).TrimEnd('\')
 $driveRoot=[System.IO.Path]::GetPathRoot($target).TrimEnd('\')
 if($target -eq $driveRoot -or $target -eq $source -or $source.StartsWith($target+'\',[System.StringComparison]::OrdinalIgnoreCase)){throw 'Choose a dedicated installation folder, not a drive root or the setup folder.'}
 [System.IO.Directory]::CreateDirectory($target)|Out-Null
 foreach($f in Get-ChildItem -LiteralPath $source -Recurse -File){
  $relative=$f.FullName.Substring($source.Length+1);$to=Join-Path $target $relative
  if($relative.StartsWith('data\') -and (Test-Path -LiteralPath $to)){continue}
  [System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($to))|Out-Null
  [System.IO.File]::Copy($f.FullName,$to,$true)
 }
 $romDest=Join-Path $target 'rom\MSR.chd';[System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($romDest))|Out-Null
 $hasValidInstalledRom=(Test-Path -LiteralPath $romDest) -and ((Get-FileHash -LiteralPath $romDest -Algorithm SHA256).Hash.ToLowerInvariant() -eq $ExpectedRom)
 if(-not $hasValidInstalledRom -and [System.IO.Path]::GetFullPath($RomFile) -ne $romDest){[System.IO.File]::Copy($RomFile,$romDest,$true)}
 if((Get-FileHash -LiteralPath $romDest -Algorithm SHA256).Hash.ToLowerInvariant() -ne $ExpectedRom){throw 'The installed ROM failed verification.'}
 if(-not $NoShortcuts){
  $shell=New-Object -ComObject WScript.Shell;$shortcut=$shell.CreateShortcut((Join-Path ([Environment]::GetFolderPath('Desktop')) 'MSR HD.lnk'))
  $shortcut.TargetPath=Join-Path $env:WINDIR 'System32\WindowsPowerShell\v1.0\powershell.exe'
  $shortcut.Arguments='-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "'+(Join-Path $target 'Graphics-Start.ps1')+'"';$shortcut.IconLocation=(Join-Path $target 'assets\msr-hd.ico')+',0';$shortcut.WorkingDirectory=$target;$shortcut.Save()
 }
 Write-Host ('Installed: '+$target)
 if(-not $Unattended){[void][System.Windows.Forms.MessageBox]::Show(('Installation complete.'+[Environment]::NewLine+'Start with Start-MSR.cmd in:'+[Environment]::NewLine+$target),$Title)}
 exit 0
}catch{
 Write-Error -Message $_.Exception.Message -ErrorAction Continue
 if(-not $Unattended){[void][System.Windows.Forms.MessageBox]::Show($_.Exception.Message,$Title,'OK','Error')}
 exit 2
}
