# Controller setup runs on the launcher's UI thread, independently of game rendering.
function Read-MsrBindings([string]$Path) {
    $keys=@('a','b','x','y','start','dpad_up','dpad_down','dpad_left','dpad_right','ltrigger','rtrigger','stick_up','stick_down','stick_left','stick_right')
    $pad=@('button:a','button:b','button:x','button:y','button:start','button:dpup','button:dpdown','button:dpleft','button:dpright','axis:lefttrigger+','axis:righttrigger+','axis:lefty-','axis:lefty+','axis:leftx-','axis:leftx+')
    $keyboard=@('Z','X','A','S','Return','Up','Down','Left','Right','Q','W','Up','Down','Left','Right')
    $model=@{keyboard=[ordered]@{};gamepad=[ordered]@{};root=[ordered]@{version='1';deadzone='20';trigger_ramp='1'};Lines=@()}
    for($i=0;$i -lt $keys.Count;$i++) { $model.gamepad[$keys[$i]]=$pad[$i];$model.keyboard[$keys[$i]]='key:'+$keyboard[$i] }
    if($Path -and (Test-Path -LiteralPath $Path)){
        $model.Lines=@(Get-Content -LiteralPath $Path);$section='root'
        foreach($line in $model.Lines){
            if($line -match '^\s*\[([^]]+)\]\s*$'){$section=$Matches[1];continue}
            if($line -match '^\s*([^#=]+?)\s*=\s*(.*?)\s*$'){
                $key=$Matches[1];$value=$Matches[2]
                if($model.ContainsKey($section) -and $model[$section].Contains($key)){$model[$section][$key]=$value}
            }
        }
    }
    return $model
}
function Save-MsrBindings([string]$Path,$Model) {
    # Patch primary slots only. Preserve comments, alternate slots, and unknown sections.
    $output=New-Object 'System.Collections.Generic.List[string]'
    $seen=@{};$section='root'
    foreach($line in $Model.Lines){
        if($line -match '^\s*\[([^]]+)\]\s*$'){
            $nextSection=$Matches[1]
            if($Model.ContainsKey($section)) {foreach($key in $Model[$section].Keys){if(-not $seen.ContainsKey("$section/$key")){$output.Add("$key = $($Model[$section][$key])");$seen["$section/$key"]=$true}}}
            $section=$nextSection
        }
        if($line -match '^\s*([^#=]+?)\s*=\s*(.*?)\s*$'){
            $key=$Matches[1]
            if($Model.ContainsKey($section) -and $Model[$section].Contains($key)){
                $output.Add("$key = $($Model[$section][$key])");$seen["$section/$key"]=$true;continue
            }
        }
        $output.Add($line)
    }
    if($Model.ContainsKey($section)){foreach($key in $Model[$section].Keys){if(-not $seen.ContainsKey("$section/$key")){$output.Add("$key = $($Model[$section][$key])");$seen["$section/$key"]=$true}}}
    foreach($section in @('root','keyboard','gamepad')){
        $missing=@($Model[$section].Keys | Where-Object {-not $seen.ContainsKey("$section/$_")})
        if($missing.Count){
            if($section -ne 'root'){$output.Add("`r`n[$section]")}
            foreach($key in $missing){$output.Add("$key = $($Model[$section][$key])")}
        }
    }
    [IO.Directory]::CreateDirectory((Split-Path $Path -Parent))|Out-Null
    $temp=$Path+'.tmp';[IO.File]::WriteAllText($temp,($output -join "`r`n")+"`r`n",(New-Object Text.UTF8Encoding($false)))
    Move-Item -LiteralPath $temp -Destination $Path -Force
}
function Initialize-MsrPadNative {
    if(-not ('MsrPadNative' -as [type])){
        $env:PATH=$script:MsrControllers.Base+';'+$env:PATH
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class MsrPadNative {
 [StructLayout(LayoutKind.Sequential)] public struct Guid { public uint a,b,c,d; }
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] [return:MarshalAs(UnmanagedType.I1)] public static extern bool SDL_InitSubSystem(uint f);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void SDL_QuitSubSystem(uint f);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr SDL_GetGamepads(out int n);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void SDL_free(IntPtr p);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr SDL_OpenGamepad(uint id);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void SDL_CloseGamepad(IntPtr p);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr SDL_GetGamepadName(IntPtr p);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int SDL_GetGamepadType(IntPtr p);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern Guid SDL_GetGamepadGUIDForID(uint id);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void SDL_GUIDToString(Guid g,StringBuilder s,int n);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] [return:MarshalAs(UnmanagedType.I1)] public static extern bool SDL_GetGamepadButton(IntPtr p,int button);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern short SDL_GetGamepadAxis(IntPtr p,int axis);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void SDL_UpdateGamepads();
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern void SDL_PumpEvents();
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] public static extern int SDL_GetScancodeFromName([MarshalAs(UnmanagedType.LPStr)] string name);
 [DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)] [return:MarshalAs(UnmanagedType.I1)] public static extern bool SDL_SetHint(string key,string value);
 public static string Text(IntPtr p){if(p==IntPtr.Zero)return "";int n=0;while(Marshal.ReadByte(p,n)!=0)n++;byte[] b=new byte[n];Marshal.Copy(p,b,0,n);return Encoding.UTF8.GetString(b);}
 public static string GUID(uint id){var s=new StringBuilder(33);SDL_GUIDToString(SDL_GetGamepadGUIDForID(id),s,33);return s.ToString();}
}
'@
    }
    [void][MsrPadNative]::SDL_SetHint('SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS','1')
    if(-not [MsrPadNative]::SDL_InitSubSystem(0x2020)){throw 'Windows could not initialize the controller driver.'}
    $script:MsrControllers.NativeReady=$true
}
function Get-MsrPadChoices([string]$Style) {
    $buttons=@('a','b','x','y','back','guide','start','leftstick','rightstick','leftshoulder','rightshoulder','dpup','dpdown','dpleft','dpright')
    $labels=@('A','B','X','Y','View','Xbox','Menu','Left stick click','Right stick click','LB','RB','D-pad up','D-pad down','D-pad left','D-pad right')
    if($Style -eq 'playstation'){$labels=@('Cross','Circle','Square','Triangle','Share / Create','PS','Options','L3','R3','L1','R1','D-pad up','D-pad down','D-pad left','D-pad right')}
    if($Style -eq 'switch'){$labels=@('B','A','Y','X','Minus','Home','Plus','Left stick click','Right stick click','L','R','D-pad up','D-pad down','D-pad left','D-pad right')}
    $choices=[ordered]@{''='Unbound'}
    for($i=0;$i -lt $buttons.Count;$i++){$choices['button:'+$buttons[$i]]=$labels[$i]}
    foreach($a in @(@('leftx-','Left stick left'),@('leftx+','Left stick right'),@('lefty-','Left stick up'),@('lefty+','Left stick down'),@('rightx-','Right stick left'),@('rightx+','Right stick right'),@('righty-','Right stick up'),@('righty+','Right stick down'))){$choices['axis:'+$a[0]]=$a[1]}
    $choices['axis:lefttrigger+']=if($Style -eq 'playstation'){'L2'}elseif($Style -eq 'switch'){'ZL'}else{'LT'}
    $choices['axis:righttrigger+']=if($Style -eq 'playstation'){'R2'}elseif($Style -eq 'switch'){'ZR'}else{'RT'}
    return $choices
}
function Update-MsrPadLabels {
    $s=$script:MsrControllers
    if($s.Updating){return};$s.Updating=$true
    try{
        [void]$s.Grid.EndEdit()
        if($s.Choices){for($i=0;$i -lt $s.Keys.Count;$i++){$label=[string]$s.Grid.Rows[$i].Cells[1].Value;if($s.Reverse.ContainsKey($label)){$s.Model.gamepad[$s.Keys[$i]]=$s.Reverse[$label]}}}
        $style=@('auto','xbox','playstation','switch')[$s.Style.SelectedIndex]
        if($style -eq 'auto'){
            $device=$s.Devices|Where-Object {$_.Id -eq $s.SelectedId}|Select-Object -First 1
            if(-not $device){$device=$s.Devices|Select-Object -First 1}
            $type=if($device){$device.Type}else{0}
            $style=if($type -in @(4,5,6)){'playstation'}elseif($type -in @(7,8,9,10)){'switch'}else{'xbox'}
        }
        $s.Choices=Get-MsrPadChoices $style;$s.Reverse=@{}
        foreach($key in @($s.Model.gamepad.Keys)){if(-not $s.Choices.Contains([string]$s.Model.gamepad[$key])){$s.Choices[[string]$s.Model.gamepad[$key]]=[string]$s.Model.gamepad[$key]}}
        foreach($row in $s.Grid.Rows){$row.Cells[1].Value=$null}
        $s.Grid.Columns[1].Items.Clear()
        foreach($value in $s.Choices.Values){[void]$s.Grid.Columns[1].Items.Add($value)}
        foreach($key in $s.Choices.Keys){$s.Reverse[[string]$s.Choices[$key]]=[string]$key}
        for($i=0;$i -lt $s.Keys.Count;$i++){$s.Grid.Rows[$i].Cells[1].Value=$s.Choices[[string]$s.Model.gamepad[$s.Keys[$i]]]}
    }finally{$s.Updating=$false}
}
function Refresh-MsrPads {
    $s=$script:MsrControllers
    $bridge=Join-Path $s.Base 'msr-controller-service.exe'
    if((Test-Path -LiteralPath $bridge) -and -not $s.EmbeddedTest){
        try {
            if(-not $s.NativeReady){Initialize-MsrPadNative}
            if(-not $s.Service -or $s.Service.HasExited){
                $start=New-Object Diagnostics.ProcessStartInfo
                $start.FileName=$bridge;$start.WorkingDirectory=$s.Base
                $start.UseShellExecute=$false;$start.CreateNoWindow=$true
                $start.RedirectStandardInput=$true;$start.RedirectStandardOutput=$true
                $start.StandardOutputEncoding=New-Object Text.UTF8Encoding($false)
                $s.Service=[Diagnostics.Process]::Start($start)
                $s.ServiceRead=$s.Service.StandardOutput.ReadLineAsync()
            }
            $s.ServiceMode=$true;$s.ServiceTopology=$null
            $s.Status.Text='Detecting controllers...'
        }catch{$s.Status.Text='Controller detection failed: '+$_.Exception.Message}
        return
    }
    try{
        if(-not $s.NativeReady){Initialize-MsrPadNative}
        foreach($device in $s.Devices){[MsrPadNative]::SDL_CloseGamepad($device.Handle)}
        $s.Devices=@();$s.Device.Items.Clear();[void]$s.Device.Items.Add('Automatic - first button selects player 1')
        [MsrPadNative]::SDL_PumpEvents();[MsrPadNative]::SDL_UpdateGamepads();$count=0;$ids=[MsrPadNative]::SDL_GetGamepads([ref]$count)
        try{for($i=0;$i -lt $count;$i++){
            $id=[uint32][Runtime.InteropServices.Marshal]::ReadInt32($ids,4*$i);$handle=[MsrPadNative]::SDL_OpenGamepad($id)
            if($handle -eq [IntPtr]::Zero){continue}
            $device=[pscustomobject]@{Id=$id;Handle=$handle;Name=[MsrPadNative]::Text([MsrPadNative]::SDL_GetGamepadName($handle));Guid=[MsrPadNative]::GUID($id);Type=[MsrPadNative]::SDL_GetGamepadType($handle)}
            $s.Devices+= $device;[void]$s.Device.Items.Add($device.Name)
        }}finally{if($ids -ne [IntPtr]::Zero){[MsrPadNative]::SDL_free($ids)}}
        $selected=0
        for($i=0;$i -lt $s.Devices.Count;$i++){if($s.Devices[$i].Guid -eq $s.Config.ControllerGUID){$selected=$i+1;break}}
        if($s.Config.ControllerGUID -and $selected -eq 0){[void]$s.Device.Items.Add('Saved controller (not connected)');$selected=$s.Device.Items.Count-1}
        $s.Device.SelectedIndex=$selected
        $s.Status.Text=if($s.Devices.Count){'Ready. Select an action, then choose a binding or click Record input.'}else{'No controller detected. Connect it, then click Refresh. Keyboard setup is available.'}
    }catch{$s.Status.Text='Controller detection unavailable. Keyboard and manual bindings still work. '+$_.Exception.Message}
    Update-MsrPadLabels
}
function Receive-MsrPadService {
    $s=$script:MsrControllers
    if(-not $s.ServiceRead -or -not $s.ServiceRead.IsCompleted){return}
    $line=$s.ServiceRead.GetAwaiter().GetResult()
    if(-not $line){$s.Status.Text='Controller service stopped. Click Refresh to reconnect.';return}
    $s.ServiceRead=$s.Service.StandardOutput.ReadLineAsync()
    $packet=$line|ConvertFrom-Json
    $devices=@($packet.devices)
    $topology=($devices.Id -join ',')
    if($null -eq $s.ServiceTopology -or $s.ServiceTopology -ne $topology){
        $guid=[string]$s.PreferredGuid
        $s.Devices=$devices
        $s.Device.Items.Clear();[void]$s.Device.Items.Add('Automatic - first button selects player 1')
        $selected=0
        for($i=0;$i -lt $devices.Count;$i++){
            [void]$s.Device.Items.Add($devices[$i].Name)
            if($devices[$i].Guid -eq $guid){$selected=$i+1}
        }
        if($guid -and $selected -eq 0){[void]$s.Device.Items.Add('Saved controller (not connected)');$selected=$s.Device.Items.Count-1}
        $s.Device.SelectedIndex=$selected;$s.ServiceTopology=$topology
        $s.Status.Text=if($devices.Count){'Ready. Select an action, then choose a binding or click Record input.'}else{'No controller detected. Connect it; the list updates automatically.'}
    }else{$s.Devices=$devices}
}
function Start-MsrBindingCapture {
    $s=$script:MsrControllers;$cell=$s.Grid.CurrentCell
    if(-not $cell){return};$s.Grid.EndEdit()|Out-Null
    $s.CaptureRow=$cell.RowIndex;$s.CaptureColumn=if($cell.ColumnIndex -eq 2){2}else{1};$s.CaptureReady=$false
    $s.Status.Text=if($s.CaptureColumn -eq 2){'Press a keyboard key. Escape cancels.'}else{'Release controls, then press a gamepad button or move an axis. Escape cancels.'}
    $s.Form.ActiveControl=$s.Record
}
function Update-MsrPadLive {
    $s=$script:MsrControllers
    if(-not $s.NativeReady){return}
    if($s.ServiceMode){Receive-MsrPadService}else{[MsrPadNative]::SDL_PumpEvents();[MsrPadNative]::SDL_UpdateGamepads()}
    $activity=@();$buttons=@('a','b','x','y','back','guide','start','leftstick','rightstick','leftshoulder','rightshoulder','dpup','dpdown','dpleft','dpright')
    $axes=@('leftx','lefty','rightx','righty','lefttrigger','righttrigger')
    foreach($device in $s.Devices){
        if($s.Device.SelectedIndex -gt 0 -and $device.Id -ne $s.SelectedId){continue}
        for($i=0;$i -lt 15;$i++){
            $pressed=if($s.ServiceMode){$device.Buttons -contains $i}else{[MsrPadNative]::SDL_GetGamepadButton($device.Handle,$i)}
            if($pressed){$activity+= [pscustomobject]@{Device=$device;Value='button:'+$buttons[$i]}}
        }
        for($i=0;$i -lt 6;$i++){$v=if($s.ServiceMode){[int]$device.Axes[$i]}else{[int][MsrPadNative]::SDL_GetGamepadAxis($device.Handle,$i)};if([Math]::Abs($v) -gt 22000){$sign=if($v -lt 0){'-'}else{'+'};$activity+=[pscustomobject]@{Device=$device;Value='axis:'+$axes[$i]+$sign}}}
    }
    if($s.CaptureRow -ge 0 -and $s.CaptureColumn -eq 1){
        if(-not $activity.Count){$s.CaptureReady=$true}
        elseif($s.CaptureReady){
            $value=$activity[0].Value
            if($s.Choices.Contains($value)){$s.Grid.Rows[$s.CaptureRow].Cells[1].Value=$s.Choices[$value];$s.CaptureRow=-1;$s.Status.Text='Binding recorded. Save and play applies your changes.'}
        }
    }elseif($s.CaptureRow -lt 0){
        if($activity.Count -and $s.Style.SelectedIndex -eq 0 -and $s.Device.SelectedIndex -eq 0 -and $s.SelectedId -ne $activity[0].Device.Id){$s.SelectedId=$activity[0].Device.Id;Update-MsrPadLabels}
        if($activity.Count){$value=$activity[0].Value;$label=if($s.Choices.Contains($value)){$s.Choices[$value]}else{$value};$s.Live.Text=$activity[0].Device.Name+'  /  '+$label}
        else{$s.Live.Text='Input monitor: waiting for a button or stick'}
    }
}
function New-MsrControllerTab($Tabs,$Form,$Config,[string]$Base,[string]$Data) {
    $s=@{Base=$Base;Config=$Config;PreferredGuid=[string]$Config.ControllerGUID;Form=$Form;Model=(Read-MsrBindings (Join-Path $Data 'bindings.ini'));Path=(Join-Path $Data 'bindings.ini');NativeReady=$false;Devices=@();SelectedId=0;Updating=$false;Choices=$null;Reverse=@{};CaptureRow=-1;CaptureColumn=1;CaptureReady=$false}
    $script:MsrControllers=$s
    $tab=New-Object Windows.Forms.TabPage;$tab.Text='Controllers';$tab.BackColor=[Drawing.Color]::FromArgb(245,247,250);$s.Tab=$tab;$Tabs.TabPages.Add($tab)
    function ControllerLabel($text,$x,$y,$w,$h){$l=New-Object Windows.Forms.Label;$l.Text=$text;$l.SetBounds($x,$y,$w,$h);$tab.Controls.Add($l);return $l}
    $title=ControllerLabel 'Controller & keyboard' 18 14 600 28;$title.Font=New-Object Drawing.Font('Segoe UI',13,[Drawing.FontStyle]::Bold)
    $s.Device=New-Object Windows.Forms.ComboBox;$s.Device.DropDownStyle='DropDownList';$s.Device.SetBounds(18,50,495,28);$tab.Controls.Add($s.Device)
    [void]$s.Device.Items.Add('Automatic - first button selects player 1');$s.Device.SelectedIndex=0
    if($Config.ControllerGUID){[void]$s.Device.Items.Add('Saved controller - open tab to detect');$s.Device.SelectedIndex=1}
    $refresh=New-Object Windows.Forms.Button;$refresh.Text='Refresh';$refresh.SetBounds(522,49,105,30);$tab.Controls.Add($refresh)
    $null=ControllerLabel 'Button names' 18 92 110 26
    $s.Style=New-Object Windows.Forms.ComboBox;$s.Style.DropDownStyle='DropDownList';$s.Style.SetBounds(132,88,235,28);$s.Style.Items.AddRange(@('Automatic','Xbox','PlayStation','Nintendo Switch'));$tab.Controls.Add($s.Style)
    $s.Style.SelectedIndex=[Math]::Max(0,[Array]::IndexOf(@('auto','xbox','playstation','switch'),[string]$Config.ControllerStyle))
    $null=ControllerLabel 'Dead zone' 390 92 100 26
    $s.Dead=New-Object Windows.Forms.NumericUpDown;$s.Dead.SetBounds(485,89,65,28);$s.Dead.Minimum=0;$s.Dead.Maximum=90;$s.Dead.Increment=5;$s.Dead.Value=[Math]::Min(90,[Math]::Max(0,[int]$s.Model.root.deadzone));$tab.Controls.Add($s.Dead)
    $null=ControllerLabel '%' 555 92 25 25
    $s.Live=ControllerLabel 'Input monitor: open this tab to detect controllers' 18 126 610 26;$s.Live.ForeColor=[Drawing.Color]::FromArgb(44,91,135)
    $grid=New-Object Windows.Forms.DataGridView;$s.Grid=$grid;$grid.SetBounds(18,158,610,324)
    $grid.BackgroundColor=[Drawing.Color]::White;$grid.BorderStyle='FixedSingle';$grid.RowHeadersVisible=$false;$grid.AllowUserToAddRows=$false;$grid.AllowUserToDeleteRows=$false;$grid.AllowUserToResizeRows=$false
    $grid.AutoGenerateColumns=$false;$grid.SelectionMode='CellSelect';$grid.MultiSelect=$false;$grid.ColumnHeadersHeightSizeMode='DisableResizing';$grid.ColumnHeadersHeight=32;$grid.RowTemplate.Height=28
    $grid.EnableHeadersVisualStyles=$false;$grid.ColumnHeadersDefaultCellStyle.BackColor=[Drawing.Color]::FromArgb(32,42,55);$grid.ColumnHeadersDefaultCellStyle.ForeColor=[Drawing.Color]::White
    $grid.DefaultCellStyle.SelectionBackColor=[Drawing.Color]::FromArgb(224,238,250);$grid.DefaultCellStyle.SelectionForeColor=[Drawing.Color]::Black;$grid.AlternatingRowsDefaultCellStyle.BackColor=[Drawing.Color]::FromArgb(246,248,251)
    $action=New-Object Windows.Forms.DataGridViewTextBoxColumn;$action.HeaderText='Dreamcast action';$action.Width=164;$action.ReadOnly=$true
    $pad=New-Object Windows.Forms.DataGridViewComboBoxColumn;$pad.HeaderText='Controller';$pad.Width=236;$pad.FlatStyle='Flat';$pad.DisplayStyle='DropDownButton'
    $keyboard=New-Object Windows.Forms.DataGridViewTextBoxColumn;$keyboard.HeaderText='Keyboard';$keyboard.AutoSizeMode='Fill'
    [void]$grid.Columns.Add($action);[void]$grid.Columns.Add($pad);[void]$grid.Columns.Add($keyboard);$tab.Controls.Add($grid)
    $s.Keys=@($s.Model.gamepad.Keys);$names=@('A / Confirm','B / Back','X','Y','Start / Pause','D-pad up','D-pad down','D-pad left','D-pad right','Brake / L trigger','Accelerate / R trigger','Steer stick up','Steer stick down','Steer left','Steer right')
    for($i=0;$i -lt $s.Keys.Count;$i++){[void]$grid.Rows.Add($names[$i],$null,([string]$s.Model.keyboard[$s.Keys[$i]] -replace '^key:',''))}
    $s.Record=New-Object Windows.Forms.Button;$s.Record.Text='Record input';$s.Record.SetBounds(18,493,150,33);$tab.Controls.Add($s.Record)
    $reset=New-Object Windows.Forms.Button;$reset.Text='Restore defaults';$reset.SetBounds(180,493,150,33);$tab.Controls.Add($reset)
    $s.Ramp=New-Object Windows.Forms.CheckBox;$s.Ramp.Text='Smooth keyboard triggers';$s.Ramp.Checked=$s.Model.root.trigger_ramp -ne '0';$s.Ramp.SetBounds(348,497,280,26);$tab.Controls.Add($s.Ramp)
    $s.Status=ControllerLabel 'Changes are saved with Save and play. Select a row to rebind it.' 18 538 610 50
    $s.Status.Font=New-Object Drawing.Font('Segoe UI',9)
    $refresh.Add_Click({Refresh-MsrPads})
    $s.Style.Add_SelectedIndexChanged({Update-MsrPadLabels})
    $s.Device.Add_SelectedIndexChanged({$st=$script:MsrControllers;$i=$st.Device.SelectedIndex-1;$st.SelectedId=if($i -ge 0 -and $i -lt $st.Devices.Count){$st.Devices[$i].Id}else{0};if($st.Device.SelectedIndex -eq 0){$st.PreferredGuid=''}elseif($i -ge 0 -and $i -lt $st.Devices.Count){$st.PreferredGuid=$st.Devices[$i].Guid};Update-MsrPadLabels})
    $s.Record.Add_Click({Start-MsrBindingCapture})
    $reset.Add_Click({$st=$script:MsrControllers;$defaults=Read-MsrBindings '';foreach($k in $st.Keys){$st.Model.gamepad[$k]=$defaults.gamepad[$k]};$st.Choices=$null;for($i=0;$i -lt $st.Keys.Count;$i++){$st.Grid.Rows[$i].Cells[2].Value=$defaults.keyboard[$st.Keys[$i]] -replace '^key:',''};$st.Dead.Value=20;$st.Ramp.Checked=$true;Update-MsrPadLabels})
    $s.Timer=New-Object Windows.Forms.Timer;$s.Timer.Interval=33;$s.Timer.Add_Tick({if($script:MsrControllers.Tab.Visible){Update-MsrPadLive}elseif($script:MsrControllers.ServiceMode){Receive-MsrPadService}});$s.Timer.Start()
    $tab.Add_Enter({if(-not $script:MsrControllers.NativeReady){Refresh-MsrPads}})
    $Form.KeyPreview=$true
    $Form.Add_KeyDown({param($sender,$e)
        $st=$script:MsrControllers;if($st.CaptureRow -lt 0){return}
        $e.Handled=$true;$e.SuppressKeyPress=$true
        if($e.KeyCode -eq 'Escape'){$st.CaptureRow=-1;$st.Status.Text='Recording cancelled.';return}
        if($st.CaptureColumn -ne 2){return}
        $key=[string]$e.KeyCode;$aliases=@{Enter='Return';Space='Space';Back='Backspace';ControlKey='Left Ctrl';ShiftKey='Left Shift';Menu='Left Alt';Capital='CapsLock';Next='PageDown';Prior='PageUp';OemMinus='-';Oemplus='=';Oemcomma=',';OemPeriod='.';OemQuestion='/';OemOpenBrackets='[';OemCloseBrackets=']';OemPipe='\';OemSemicolon=';';OemQuotes="'";Oemtilde='`'}
        if($aliases.ContainsKey($key)){$key=$aliases[$key]};if($key -match '^D([0-9])$'){$key=$Matches[1]};if($key -match '^NumPad([0-9])$'){$key='Keypad '+$Matches[1]}
        if($st.NativeReady -and [MsrPadNative]::SDL_GetScancodeFromName($key) -eq 0){$st.Status.Text='This key is not supported. Choose another key or Escape.';return}
        $st.Grid.Rows[$st.CaptureRow].Cells[2].Value=$key;$st.CaptureRow=-1;$st.Status.Text='Keyboard binding recorded.'
    })
    $Form.Add_FormClosed({Close-MsrControllerTab})
    Update-MsrPadLabels
}
function Save-MsrControllerTab {
    $s=$script:MsrControllers;$s.Grid.EndEdit()|Out-Null
    for($i=0;$i -lt $s.Keys.Count;$i++){
        $label=[string]$s.Grid.Rows[$i].Cells[1].Value;if($s.Reverse.ContainsKey($label)){$s.Model.gamepad[$s.Keys[$i]]=$s.Reverse[$label]}
        $key=[string]$s.Grid.Rows[$i].Cells[2].Value
        if($key -and $s.NativeReady -and [MsrPadNative]::SDL_GetScancodeFromName($key) -eq 0){throw "Unknown keyboard key: $key. Use Record input to choose a key."}
        $s.Model.keyboard[$s.Keys[$i]]=if($key){'key:'+$key}else{''}
    }
    $s.Model.root.deadzone=[string]$s.Dead.Value;$s.Model.root.trigger_ramp=if($s.Ramp.Checked){'1'}else{'0'}
    Save-MsrBindings $s.Path $s.Model
    $s.Config.ControllerStyle=@('auto','xbox','playstation','switch')[$s.Style.SelectedIndex]
    $s.Config.ControllerGUID=[string]$s.PreferredGuid
}
function Close-MsrControllerTab {
    $s=$script:MsrControllers;if(-not $s){return}
    if($s.Closed){return};$s.Closed=$true
    $s.Timer.Stop();$s.Timer.Dispose()
    if($s.Service){
        if(-not $s.Service.HasExited){$s.Service.StandardInput.WriteLine('quit');$s.Service.StandardInput.Close();[void]$s.Service.WaitForExit(1500)}
        $s.Service.Dispose();$s.Service=$null
    }
    if($s.NativeReady){if(-not $s.ServiceMode){foreach($device in $s.Devices){[MsrPadNative]::SDL_CloseGamepad($device.Handle)}};[MsrPadNative]::SDL_QuitSubSystem(0x2020);$s.NativeReady=$false}
}
