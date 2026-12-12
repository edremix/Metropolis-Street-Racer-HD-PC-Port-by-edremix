param([string]$Base=$PSScriptRoot)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
. (Join-Path $Base 'Controller-Settings.ps1')
[Windows.Forms.Application]::EnableVisualStyles()
$config=[pscustomobject]@{ControllerStyle='auto';ControllerGUID=''}
$form=New-Object Windows.Forms.Form;$form.ClientSize=New-Object Drawing.Size(680,710);$form.Font=New-Object Drawing.Font('Segoe UI',10)
$tabs=New-Object Windows.Forms.TabControl;$tabs.SetBounds(12,12,656,615);$form.Controls.Add($tabs)
New-MsrControllerTab $tabs $form $config $Base (Join-Path $Base ('testdata-'+[guid]::NewGuid().ToString('N')))
$script:MsrControllers.EmbeddedTest=$true
$form.Show();[Windows.Forms.Application]::DoEvents();Refresh-MsrPads
$s=$script:MsrControllers
if(-not $s.NativeReady){throw $s.Status.Text}
Add-Type -Path (Join-Path $PSScriptRoot 'VirtualPad.cs')
$virtual=[MsrVirtualPad]::Attach()
if(-not $virtual){throw 'Virtual controller failed to attach'}
Refresh-MsrPads
if(-not $s.Devices.Count){throw 'Virtual controller was not detected'}
'PAD DEVICES: '+($s.Devices.Name -join ', ')
$j=[MsrVirtualPad]::SDL_OpenJoystick($virtual)
$s.Grid.CurrentCell=$s.Grid.Rows[0].Cells[1];Start-MsrBindingCapture
Update-MsrPadLive
[void][MsrVirtualPad]::SDL_SetJoystickVirtualButton($j,10,$true);Update-MsrPadLive
if($s.CaptureRow -ge 0 -or $s.Grid.Rows[0].Cells[1].Value -ne 'RB'){throw 'Live gamepad recording failed'}
[void][MsrVirtualPad]::SDL_SetJoystickVirtualButton($j,10,$false)
$s.Grid.Rows[0].Cells[1].Value='A'

$s.Style.SelectedIndex=2
if($s.Grid.Rows[0].Cells[1].Value -ne 'Cross'){throw ("PlayStation names failed: label="+$s.Grid.Rows[0].Cells[1].Value+" style="+$s.Style.SelectedIndex+" binding="+$s.Model.gamepad.a+" keys="+($s.Keys -join ','))}
$s.Style.SelectedIndex=3
if($s.Grid.Rows[0].Cells[1].Value -ne 'B'){throw 'Switch names failed'}
$s.Style.SelectedIndex=1
if($s.Grid.Rows[0].Cells[1].Value -ne 'A'){throw 'Xbox names failed'}
$s.Grid.Rows[0].Cells[1].Value='RB';$s.Grid.Rows[0].Cells[2].Value='Space';$s.Dead.Value=20
if($s.Devices.Count){$s.Device.SelectedIndex=$s.Devices.Count}
Save-MsrControllerTab
$model=Read-MsrBindings $s.Path
if($model.gamepad.a -ne 'button:rightshoulder' -or $model.keyboard.a -ne 'key:Space' -or $model.root.deadzone -ne '20'){throw 'Bindings did not round-trip'}
if($s.Devices.Count -and -not $config.ControllerGUID){throw 'Device selection was not saved'}
# Preserve pre-existing custom and alternate bindings when saving.
Add-Content $s.Path "`r`n[gamepad]`r`na.2 = button:leftshoulder`r`n# Keep this note`r`n[future]`r`ncustom = keep"
$model=Read-MsrBindings $s.Path;Save-MsrBindings $s.Path $model
$text=[IO.File]::ReadAllText($s.Path)
if($text -notmatch 'a\.2 = button:leftshoulder' -or $text -notmatch 'custom = keep' -or $text -notmatch '# Keep this note'){throw 'Existing custom settings were lost'}
# Use a clean display for the preview.
$s.Grid.Rows[0].Cells[1].Value='A';$s.Grid.Rows[0].Cells[2].Value='Z'
[Windows.Forms.Application]::DoEvents()
$bitmap=New-Object Drawing.Bitmap($form.Width,$form.Height)
$form.DrawToBitmap($bitmap,(New-Object Drawing.Rectangle(0,0,$form.Width,$form.Height)))
$bitmap.Save((Join-Path $Base 'controllers.png'),[Drawing.Imaging.ImageFormat]::Png);$bitmap.Dispose()
[MsrVirtualPad]::SDL_CloseJoystick($j);[void][MsrVirtualPad]::SDL_DetachVirtualJoystick($virtual);Close-MsrControllerTab;$form.Dispose()
'PASS: controller tab, detected devices, three button styles, bindings round-trip, selected device, preserved alternate/custom settings.'
