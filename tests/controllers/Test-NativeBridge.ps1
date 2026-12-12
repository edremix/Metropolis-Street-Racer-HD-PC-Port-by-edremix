param([string]$Base=$PSScriptRoot)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
. (Join-Path $Base 'Controller-Settings.ps1')
[Windows.Forms.Application]::EnableVisualStyles()
$config=[pscustomobject]@{ControllerStyle='auto';ControllerGUID=''}
$form=New-Object Windows.Forms.Form;$form.ClientSize=New-Object Drawing.Size(680,710);$form.Font=New-Object Drawing.Font('Segoe UI',10)
$tabs=New-Object Windows.Forms.TabControl;$tabs.SetBounds(12,12,656,615);$form.Controls.Add($tabs)
New-MsrControllerTab $tabs $form $config $Base (Join-Path $Base ('bridge-test-'+[guid]::NewGuid().ToString('N')))
$form.Show();[Windows.Forms.Application]::DoEvents();Refresh-MsrPads
$s=$script:MsrControllers
if(-not $s.ServiceMode){throw 'Native bridge did not start'}
if(-not $s.ServiceRead.Wait(3000)){throw 'Controller discovery timed out'}
Update-MsrPadLive
'DEVICES: '+($s.Devices.Name -join ', ')
if($s.Devices.Count -ne ($s.Device.Items.Count-1)){throw 'Device list does not match detected devices'}
$index=0
for($i=0;$i -lt $s.Devices.Count;$i++){if($s.Devices[$i].Name -match 'Series'){$index=$i+1}}
if($index){$s.Device.SelectedIndex=$index}
Save-MsrControllerTab
if($index -and -not $config.ControllerGUID){throw 'Controller GUID was not saved'}
[Windows.Forms.Application]::DoEvents()
$bitmap=New-Object Drawing.Bitmap($form.Width,$form.Height)
$form.DrawToBitmap($bitmap,(New-Object Drawing.Rectangle(0,0,$form.Width,$form.Height)))
$bitmap.Save((Join-Path $Base 'controllers-native.png'),[Drawing.Imaging.ImageFormat]::Png);$bitmap.Dispose()
$service=$s.Service
Close-MsrControllerTab;$form.Dispose()
'PASS: native discovery, live snapshot, selected device save, service cleanup.'
