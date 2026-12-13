param([switch]$Quick, [string]$Preset, [switch]$FullScreen, [switch]$CheckOnly, [string]$Preview, [int]$TestFrames=0, [switch]$TestUI, [switch]$PreviewCheats, [switch]$PreviewGameplay, [switch]$PreviewControllers, [switch]$PreviewImageQuality, [string]$DiscPath)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$base = $PSScriptRoot
. (Join-Path $base 'Controller-Settings.ps1')
$exe = Join-Path $base 'msr-recomp.exe'
$data = Join-Path $base 'data'
[System.IO.Directory]::CreateDirectory($data) | Out-Null
$file = Join-Path $data 'graphics.json'
$disc = Join-Path $base 'rom\MSR.chd'
if($DiscPath){$disc=[IO.Path]::GetFullPath($DiscPath)}
$config = [pscustomobject]@{Profile='Custom'; Aspect='16:9'; Resolution='1920x1080'; GPU='auto'; FullScreen=$false; AF16=$false; SSAA=$false; HD=$false; MenuHD=$true; CarHD=$true; TexturePath=''; CheatCars=$false; CheatOpenAll=$false; CheatMenu=$false; Rewind=$false; ControllerStyle='auto'; ControllerGUID=''; StableFilter=$false; EdgeAA=$false; Sharpening=0.0}
if (Test-Path -LiteralPath (Join-Path $base 'portable.txt')) {
    $config.Profile='Original';$config.Aspect='4:3';$config.Resolution='640x480'
    $config.MenuHD=$false;$config.CarHD=$false
}
if (Test-Path -LiteralPath $file) {
    try {
        $saved = Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
        foreach ($key in @('Profile','Aspect','Resolution','GPU','FullScreen','AF16','SSAA','HD','MenuHD','CarHD','TexturePath','CheatCars','CheatOpenAll','CheatMenu','Rewind','ControllerStyle','ControllerGUID','StableFilter','EdgeAA','Sharpening')) {
            if ($null -ne $saved.$key) { $config.$key = $saved.$key }
        }
    } catch { Write-Warning 'Cannot read graphics settings. Using defaults.' }
}
$legacyProfiles = @{'Benutzerdefiniert'='Custom';'Ausgewogen'='Balanced';'Qualitaet'='Quality'}
if ($legacyProfiles.ContainsKey([string]$config.Profile)) { $config.Profile = $legacyProfiles[[string]$config.Profile] }
if (-not $config.TexturePath) { $config.TexturePath = Join-Path $base 'textures\HD-Starter' }
$profiles = [ordered]@{
    '4:3' = @('640x480','1280x960','1440x1080','1920x1440','2560x1920','2880x2160')
    '16:9' = @('1280x720','1920x1080','2560x1440','3840x2160')
    '21:9' = @('2560x1080','3440x1440','5120x2160')
    '32:9' = @('2560x720','3840x1080','5120x1440','7680x2160')
}
function Test-TexturePack([string]$path) {
    if (-not (Test-Path -LiteralPath $path -PathType Container)) { return $false }
    $hit=Get-ChildItem -LiteralPath $path -Filter '*.png' -File -Recurse |
        Where-Object { $_.Name -match '_[0-9a-fA-F]{16}\.png$' } | Select-Object -First 1
    return $null -ne $hit
}
if ($Preset) {
    $found = $false
    foreach ($aspect in $profiles.Keys) {
        if ($profiles[$aspect] -contains $Preset) {
            $config.Aspect = $aspect; $config.Resolution = $Preset; $found = $true; break
        }
    }
    if (-not $found) { throw "Unknown resolution preset: $Preset" }
    $Quick = $true
}
if ($FullScreen) { $config.FullScreen = $true }
if ($CheckOnly) {
    if (-not (Test-Path -LiteralPath $exe)) { throw 'Game executable is missing.' }
    if (-not (Test-Path -LiteralPath $disc)) { throw 'Game ROM (CHD) is missing.' }
    if (-not $profiles.Contains($config.Aspect) -or $profiles[$config.Aspect] -notcontains $config.Resolution) {
        throw 'Invalid graphics profile.'
    }
    Write-Output "OK: $($config.Resolution), $($config.Aspect), GPU $($config.GPU)"
    exit 0
}
if (-not $Quick) {
    [System.Windows.Forms.Application]::EnableVisualStyles()
    $form = New-Object System.Windows.Forms.Form
    $appIcon = Join-Path $base 'assets\msr-hd.ico'
    if (Test-Path -LiteralPath $appIcon) { $form.Icon = New-Object System.Drawing.Icon($appIcon) }
    $form.Text = 'MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix'
    $form.ClientSize = New-Object System.Drawing.Size(680,710)
    $form.StartPosition = 'CenterScreen'
    $form.FormBorderStyle = 'FixedDialog'; $form.MaximizeBox = $false
    $form.Font = New-Object System.Drawing.Font('Segoe UI',10)
    $tabs = New-Object System.Windows.Forms.TabControl
    $tabs.Location = New-Object System.Drawing.Point(12,12)
    $tabs.Size = New-Object System.Drawing.Size(656,615)
    $graphicsTab = New-Object System.Windows.Forms.TabPage; $graphicsTab.Text = 'Graphics'
    $cheatsTab = New-Object System.Windows.Forms.TabPage; $cheatsTab.Text = 'Cheats'
    $tabs.TabPages.Add($graphicsTab); $tabs.TabPages.Add($cheatsTab); $form.Controls.Add($tabs)
    function Label($text, $y) {
        $l = New-Object System.Windows.Forms.Label
        $l.Text = $text; $l.Location = New-Object System.Drawing.Point(24,$y)
        $width = if ($y -le 170) { 195 } else { 610 }
        $l.Size = New-Object System.Drawing.Size($width,30); $graphicsTab.Controls.Add($l)
    }
    function Combo($y) {
        $c = New-Object System.Windows.Forms.ComboBox
        $c.DropDownStyle = 'DropDownList'; $c.Location = New-Object System.Drawing.Point(235,$y)
        $c.Size = New-Object System.Drawing.Size(400,30); $graphicsTab.Controls.Add($c)
        $c.BringToFront()
        return $c
    }
    Label 'Quality preset' 20
    $qualityBox = Combo 16
    $qualityBox.Items.AddRange([object[]]@('Custom','Original','Balanced','Quality'))
    $qualityBox.SelectedItem=[string]$config.Profile
    if ($qualityBox.SelectedIndex -lt 0) { $qualityBox.SelectedIndex=0 }
    Label 'Aspect ratio' 72
    $aspectBox = Combo 68
    $aspectBox.Items.AddRange([object[]]@($profiles.Keys))
    Label 'Render resolution' 117
    $resolutionBox = Combo 113
    $updateResolutions = {
        $previous = [string]$resolutionBox.SelectedItem
        $resolutionBox.Items.Clear()
        $resolutionBox.Items.AddRange([object[]]$profiles[[string]$aspectBox.SelectedItem])
        if ($resolutionBox.Items.Contains($previous)) { $resolutionBox.SelectedItem = $previous }
        elseif ($resolutionBox.Items.Contains($config.Resolution)) { $resolutionBox.SelectedItem = $config.Resolution }
        else { $resolutionBox.SelectedIndex = [Math]::Min(1,$resolutionBox.Items.Count-1) }
    }
    $aspectBox.Add_SelectedIndexChanged($updateResolutions)
    if ($aspectBox.Items.Contains($config.Aspect)) { $aspectBox.SelectedItem = $config.Aspect }
    else { $aspectBox.SelectedItem = '16:9' }
    Label 'Graphics card (Vulkan)' 162
    $gpuBox = Combo 158
    $gpuValues = New-Object 'System.Collections.Generic.List[string]'
    $gpuValues.Add('auto'); [void]$gpuBox.Items.Add('Automatic (recommended)')
    try {
        $listing = & $exe --list-gpus 2>&1
        foreach ($line in $listing) {
            $match = [regex]::Match([string]$line,'^GPU (\d+): (.+)$')
            if ($match.Success -and -not $match.Groups[2].Value.EndsWith('[unsupported]')) {
                $name = $match.Groups[2].Value; $gpuValues.Add($name); [void]$gpuBox.Items.Add($name)
            }
        }
    } catch { Write-Warning 'Could not load the GPU list.' }
    $gpuBox.SelectedIndex = [Math]::Max(0,$gpuValues.IndexOf([string]$config.GPU))
    $full = New-Object System.Windows.Forms.CheckBox
    $full.Text = 'Fullscreen (Alt+Enter to toggle)'; $full.Location = New-Object System.Drawing.Point(235,208)
    $full.Size = New-Object System.Drawing.Size(400,30); $full.Checked = [bool]$config.FullScreen
    $graphicsTab.Controls.Add($full)
    function Check($parent,$text,$y,$value) {
        $c = New-Object System.Windows.Forms.CheckBox
        $c.Text=$text; $c.Location=New-Object System.Drawing.Point(24,$y)
        $c.Size=New-Object System.Drawing.Size(610,28);$c.Checked=[bool]$value
        $parent.Controls.Add($c);return $c
    }
    $gameplayTab=New-Object System.Windows.Forms.TabPage; $gameplayTab.Text='Gameplay'
    $tabs.TabPages.Add($gameplayTab)
    New-MsrControllerTab $tabs $form $config $base $data
    $rewind=Check $gameplayTab 'Enable rewind (experimental)' 24 $config.Rewind
    $rewindHelp=New-Object System.Windows.Forms.Label
    $rewindHelp.Location=New-Object System.Drawing.Point(24,70)
    $rewindHelp.Size=New-Object System.Drawing.Size(600,150)
    $rewindHelp.Text="Hold Backspace or press and hold the right stick to rewind.`r`nRelease to continue driving.`r`n`r`nHD rewind preview (quality adapts to your graphics card).`r`nAvailable history depends on memory, up to 15 seconds.`r`nHistory resets when the game writes to the memory card."
    $gameplayTab.Controls.Add($rewindHelp)
    $af = Check $graphicsTab '16x anisotropic filtering' 250 $config.AF16
    $ssaa = Check $graphicsTab '4x supersampling anti-aliasing (high GPU load)' 283 $config.SSAA
    $hd = Check $graphicsTab 'Enable HD world textures' 316 $config.HD
    $menuHD = Check $graphicsTab 'HD menus, logos and smooth fonts' 389 $config.MenuHD
    $carHD = Check $graphicsTab 'HD vehicle textures (entire fleet)' 421 $config.CarHD
    $imageTab=New-Object System.Windows.Forms.TabPage; $imageTab.Text='Image quality'
    $tabs.TabPages.Add($imageTab)
    $stable=Check $imageTab 'Stable texture filtering (reduces distant texture shimmer)' 24 $config.StableFilter
    $edgeAA=Check $imageTab 'Spatial edge anti-aliasing (FXAA-style)' 65 $config.EdgeAA
    $sharpLabel=New-Object System.Windows.Forms.Label
    $sharpLabel.Text='Image sharpening';$sharpLabel.Location=New-Object System.Drawing.Point(24,113)
    $sharpLabel.Size=New-Object System.Drawing.Size(190,28);$imageTab.Controls.Add($sharpLabel)
    $sharpBox=New-Object System.Windows.Forms.ComboBox
    $sharpBox.DropDownStyle='DropDownList';$sharpBox.Location=New-Object System.Drawing.Point(235,109)
    $sharpBox.Size=New-Object System.Drawing.Size(355,30);$sharpBox.Items.AddRange([object[]]@('Off','Low (recommended)','Moderate'))
    $sharpBox.SelectedIndex=if([double]$config.Sharpening -ge 0.225){2}elseif([double]$config.Sharpening -ge 0.075){1}else{0}
    $imageTab.Controls.Add($sharpBox)
    $imageHelp=New-Object System.Windows.Forms.Label
    $imageHelp.Location=New-Object System.Drawing.Point(24,178);$imageHelp.Size=New-Object System.Drawing.Size(598,280)
    $imageHelp.Text="Stable filtering improves repeated world textures and preserves sharp HD menu artwork.`r`n`r`nEdge anti-aliasing smooths native-size edges. It automatically bypasses images downsampled from a higher resolution. It can soften fine detail.`r`n`r`nSharpening adds restrained local contrast without bright halos. The separate HUD overlay bypasses both image effects.`r`n`r`nOriginal disables all three. Balanced and Quality enable stable filtering, edge anti-aliasing and Low sharpening.`r`n`r`nThese options work through Vulkan on AMD, NVIDIA and Intel. They do not change game or audio speed."
    $imageTab.Controls.Add($imageHelp)
    $packPath = New-Object System.Windows.Forms.TextBox
    $packPath.Location=New-Object System.Drawing.Point(24,351)
    $packPath.Size=New-Object System.Drawing.Size(475,28);$packPath.ReadOnly=$true
    $packPath.Text=[string]$config.TexturePath;$graphicsTab.Controls.Add($packPath)
    $browse=New-Object System.Windows.Forms.Button
    $browse.Text='Browse...';$browse.Location=New-Object System.Drawing.Point(510,348)
    $browse.Size=New-Object System.Drawing.Size(125,32);$graphicsTab.Controls.Add($browse)
    $browse.Add_Click({
        $dialog=New-Object System.Windows.Forms.FolderBrowserDialog
        $dialog.Description='Select an MSR texture pack containing hash-named PNG files'
        $dialog.SelectedPath=$packPath.Text
        if ($dialog.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) { $packPath.Text=$dialog.SelectedPath }
        $dialog.Dispose()
    })
    $updatePack={ $packPath.Enabled=$hd.Checked;$browse.Enabled=$hd.Checked }
    $hd.Add_CheckedChanged($updatePack); & $updatePack
    $script:applyingProfile=$false
    $qualityBox.Add_SelectedIndexChanged({
        if ($script:applyingProfile) { return }
        $name=[string]$qualityBox.SelectedItem
        if ($name -eq 'Custom') { return }
        $script:applyingProfile=$true
        try {
            if ($name -eq 'Original') {
                $aspectBox.SelectedItem='4:3';$resolutionBox.SelectedItem='640x480'
                $af.Checked=$false;$ssaa.Checked=$false;$hd.Checked=$false;$menuHD.Checked=$false;$carHD.Checked=$false
                $stable.Checked=$false;$edgeAA.Checked=$false;$sharpBox.SelectedIndex=0
            } else {
                $balanced=@{'4:3'='1280x960';'16:9'='1920x1080';'21:9'='2560x1080';'32:9'='3840x1080'}
                $quality=@{'4:3'='1920x1440';'16:9'='2560x1440';'21:9'='3440x1440';'32:9'='5120x1440'}
                $sizes=if ($name -eq 'Quality') { $quality } else { $balanced }
                $resolutionBox.SelectedItem=$sizes[[string]$aspectBox.SelectedItem]
                $af.Checked=$true;$hd.Checked=$true;$ssaa.Checked=$false;$menuHD.Checked=$true;$carHD.Checked=$true
                $stable.Checked=$true;$edgeAA.Checked=$true;$sharpBox.SelectedIndex=1
            }
        } finally { $script:applyingProfile=$false }
    })
    $custom={ if (-not $script:applyingProfile) { $qualityBox.SelectedItem='Custom' } }
    foreach ($c in @($aspectBox,$resolutionBox)) { $c.Add_SelectedIndexChanged($custom) }
    foreach ($c in @($af,$ssaa,$hd,$menuHD,$carHD)) { $c.Add_CheckedChanged($custom) }
    foreach ($c in @($stable,$edgeAA)) { $c.Add_CheckedChanged($custom) }
    $sharpBox.Add_SelectedIndexChanged($custom)
    Label 'World, menu and vehicle HD packs can be toggled separately.' 459
    Label 'W: Accelerate    Q: Brake    Arrows: Steer    Enter: Start/Pause' 497
    Label 'AMD, NVIDIA and Intel: Vulkan 1.1 drivers required.' 535
    $cars=Check $cheatsTab 'Skip vehicle challenges (original CarCheat)' 25 $config.CheatCars
    $openAll=Check $cheatsTab 'Open All (original cheat)'  65 $config.CheatOpenAll
    $menu=Check $cheatsTab 'Unlock the original cheat menu and cheat modes' 105 $config.CheatMenu
    $cheatNote=New-Object System.Windows.Forms.Label
    $cheatNote.Text='Cheats use a separate copy of your save (data/vmu_cheats.bin). With cheats disabled, your normal save is loaded.'
    $cheatNote.Location=New-Object System.Drawing.Point(24,165)
    $cheatNote.Size=New-Object System.Drawing.Size(590,85);$cheatsTab.Controls.Add($cheatNote)
    $start = New-Object System.Windows.Forms.Button
    $start.Text = 'Save and play'; $start.Location = New-Object System.Drawing.Point(395,650)
    $start.Size = New-Object System.Drawing.Size(260,42)
    $start.DialogResult = [System.Windows.Forms.DialogResult]::OK
    $form.AcceptButton = $start; $form.Controls.Add($start)
    $start.Add_Click({
        try { Save-MsrControllerTab } catch {
            $form.DialogResult=[System.Windows.Forms.DialogResult]::None
            [void][System.Windows.Forms.MessageBox]::Show($_.Exception.Message,'Controller settings')
            return
        }
        if ($hd.Checked -and (-not (Test-TexturePack $packPath.Text))) {
            $form.DialogResult=[System.Windows.Forms.DialogResult]::None
            [void][System.Windows.Forms.MessageBox]::Show('No compatible texture pack found. Select textures\HD-Starter or an MSR pack with hash-named PNG files.','MSR')
        }
    })
    if ($Preview) {
        if ($PreviewCheats) { $tabs.SelectedTab=$cheatsTab }
        if ($PreviewGameplay) { $tabs.SelectedTab=$gameplayTab }
        if ($PreviewControllers) { $tabs.SelectedTab=$script:MsrControllers.Tab }
        if ($PreviewImageQuality) { $tabs.SelectedTab=$imageTab }
        $form.ShowInTaskbar = $false
        $form.Opacity = 0
        $form.Show()
        [System.Windows.Forms.Application]::DoEvents()
        if ($PreviewControllers) {
            Refresh-MsrPads
            if ($script:MsrControllers.ServiceRead -and $script:MsrControllers.ServiceRead.Wait(3000)) { Update-MsrPadLive }
            [System.Windows.Forms.Application]::DoEvents()
        }
        $bitmap = New-Object System.Drawing.Bitmap($form.Width,$form.Height)
        $rect = New-Object System.Drawing.Rectangle(0,0,$form.Width,$form.Height)
        $form.DrawToBitmap($bitmap,$rect)
        $bitmap.Save($Preview,[System.Drawing.Imaging.ImageFormat]::Png)
        $bitmap.Dispose(); Close-MsrControllerTab; $form.Dispose(); exit 0
    }
    if ($TestUI) {
        $form.ShowInTaskbar = $false; $form.Opacity = 1; $form.Show()
        [System.Windows.Forms.Application]::DoEvents()
        foreach ($control in @($qualityBox,$aspectBox,$resolutionBox,$gpuBox)) {
            foreach ($fraction in @(.05,.5,.97)) {
                $point = New-Object System.Drawing.Point([int]($control.Left+$control.Width*$fraction),[int]($control.Top+$control.Height*.5))
                $hit = $graphicsTab.GetChildAtPoint($point)
                if ($hit -ne $control) { throw "Drop-down covered at $point; target $($control.Bounds), hit $hit" }
            }
        }
        $qualityBox.SelectedItem='Original'
        if ($resolutionBox.SelectedItem -ne '640x480' -or $hd.Checked -or $af.Checked -or $ssaa.Checked -or $menuHD.Checked -or $carHD.Checked) { throw 'Original profile failed' }
        if($stable.Checked -or $edgeAA.Checked -or $sharpBox.SelectedIndex -ne 0){throw 'Original image effects failed'}
        $aspectBox.SelectedItem='32:9';$qualityBox.SelectedItem='Balanced'
        if ($resolutionBox.SelectedItem -ne '3840x1080' -or -not $hd.Checked -or -not $af.Checked -or $ssaa.Checked -or -not $menuHD.Checked -or -not $carHD.Checked) { throw 'Balanced profile failed' }
        if(-not $stable.Checked -or -not $edgeAA.Checked -or $sharpBox.SelectedIndex -ne 1){throw 'Balanced image effects failed'}
        $qualityBox.SelectedItem='Quality'
        if ($resolutionBox.SelectedItem -ne '5120x1440') { throw 'Quality profile failed' }
        $ssaa.Checked=$true
        if ($qualityBox.SelectedItem -ne 'Custom') { throw 'Manual override profile failed' }
        foreach ($aspect in $profiles.Keys) {
            $aspectBox.SelectedItem = $aspect
            if ($resolutionBox.Items.Count -ne $profiles[$aspect].Count) { throw 'Resolution list was not updated.' }
        }
        $aspectBox.SelectedItem = '32:9'; $resolutionBox.SelectedItem = '2560x720'
        if ($gpuBox.Items.Count -gt 1) { $gpuBox.SelectedIndex = 1 }
        $full.Checked = $true
        $af.Checked=$true;$ssaa.Checked=$true;$hd.Checked=$true
        if (-not $packPath.Enabled -or -not $browse.Enabled) { throw 'HD controls did not enable' }
        foreach ($c in @($af,$ssaa,$hd,$menuHD,$carHD,$packPath,$browse)) {
            $point=New-Object System.Drawing.Point([int]($c.Left+$c.Width*.5),[int]($c.Top+$c.Height*.5))
            if ($graphicsTab.GetChildAtPoint($point) -ne $c) { throw 'Graphics toggle covered by another control' }
        }
        $tabs.SelectedTab=$imageTab;[System.Windows.Forms.Application]::DoEvents()
        foreach($c in @($stable,$edgeAA,$sharpBox)){
            $point=New-Object System.Drawing.Point([int]($c.Left+$c.Width*.5),[int]($c.Top+$c.Height*.5))
            if($imageTab.GetChildAtPoint($point) -ne $c){throw 'Image quality control covered'}
        }
        $stable.Checked=$false;$edgeAA.Checked=$false;$sharpBox.SelectedIndex=0
        if($qualityBox.SelectedItem -ne 'Custom'){throw 'Image quality manual override failed'}
        $stable.Checked=$true;$edgeAA.Checked=$true;$sharpBox.SelectedIndex=1
        $tabs.SelectedTab=$cheatsTab;[System.Windows.Forms.Application]::DoEvents()
        foreach ($c in @($cars,$openAll,$menu)) {
            $point=New-Object System.Drawing.Point([int]($c.Left+$c.Width*.5),[int]($c.Top+$c.Height*.5))
            if ($cheatsTab.GetChildAtPoint($point) -ne $c) { throw 'Cheat toggle covered by another control' }
        }
        $tabs.SelectedTab=$gameplayTab;[System.Windows.Forms.Application]::DoEvents()
        $point=New-Object System.Drawing.Point([int]($rewind.Left+100),[int]($rewind.Top+14))
        if($gameplayTab.GetChildAtPoint($point) -ne $rewind){throw 'Rewind toggle covered'}
        $rewind.Checked=$true
        if(-not $rewind.Checked){throw 'Rewind toggle failed'}
        $tabs.SelectedTab=$script:MsrControllers.Tab;[System.Windows.Forms.Application]::DoEvents()
        Refresh-MsrPads
        if ($script:MsrControllers.ServiceRead -and $script:MsrControllers.ServiceRead.Wait(3000)) { Update-MsrPadLive }
        if (-not $script:MsrControllers.NativeReady) { throw 'Controller settings failed to initialize' }
        foreach ($index in @(1,2,3)) {
            $script:MsrControllers.Style.SelectedIndex=$index
            $expected=@('','A','Cross','B')[$index]
            if ($script:MsrControllers.Grid.Rows[0].Cells[1].Value -ne $expected) { throw 'Controller family names failed' }
        }
        $script:MsrControllers.Style.SelectedIndex=0
        Write-Output 'PASS: profiles, graphics and cheat controls, gameplay rewind toggle, all format lists and save-and-start.'
    } elseif ($form.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { $form.Dispose(); exit 0 }
    $config.Profile=[string]$qualityBox.SelectedItem
    $config.Aspect = [string]$aspectBox.SelectedItem
    $config.Resolution = [string]$resolutionBox.SelectedItem
    $config.GPU = $gpuValues[$gpuBox.SelectedIndex]
    $config.FullScreen = $full.Checked
    $config.AF16=$af.Checked;$config.SSAA=$ssaa.Checked;$config.HD=$hd.Checked;$config.MenuHD=$menuHD.Checked;$config.CarHD=$carHD.Checked
    $config.StableFilter=$stable.Checked;$config.EdgeAA=$edgeAA.Checked;$config.Sharpening=@(0.0,0.15,0.3)[$sharpBox.SelectedIndex]
    $config.TexturePath=$packPath.Text
    $config.Rewind=$rewind.Checked
    $config.CheatCars=$cars.Checked;$config.CheatOpenAll=$openAll.Checked;$config.CheatMenu=$menu.Checked
    if ($TestUI) { Save-MsrControllerTab }
    Close-MsrControllerTab
    $form.Dispose()
    # The nonmodal smoke-test form installs a context without a message loop.
    # Drop it after disposal so asynchronous native log copies can complete.
    if ($TestUI) { [Threading.SynchronizationContext]::SetSynchronizationContext($null) }
    $temp = $file + '.tmp'
    $config | ConvertTo-Json | Set-Content -LiteralPath $temp -Encoding UTF8
    Move-Item -LiteralPath $temp -Destination $file -Force
}
if (-not (Test-Path -LiteralPath $disc)) {
    [void][System.Windows.Forms.MessageBox]::Show("Game ROM (CHD) not found:`n$disc",'MSR')
    exit 2
}
# Pixel dimensions set the exact view shape, including the slightly different 21:9 displays.
$gameArgs = @('--config',(Join-Path $base 'game\msr.toml'),'--disc',$disc,
    '--window','--resolution',[string]$config.Resolution,'--gpu',[string]$config.GPU,
    '--aspect',([string]$config.Resolution).Replace('x',':'),'--set','fps=60',
    '--set','hud_layout=center',
    '--fit','letterbox','--settings',(Join-Path $data 'settings.ini'),
    '--vmu',(Join-Path $data 'vmu_a1.bin'),'--bindings',(Join-Path $data 'bindings.ini'))
if ($config.AF16) { $gameArgs += @('--anisotropy','16') } else { $gameArgs += @('--anisotropy','1') }
if ($config.SSAA) { $gameArgs += @('--supersample','2') } else { $gameArgs += @('--supersample','1') }
$gameArgs+=@('--stable-filter',([int][bool]$config.StableFilter).ToString(),'--post-aa',([int][bool]$config.EdgeAA).ToString(),'--sharpen',([double]$config.Sharpening).ToString([Globalization.CultureInfo]::InvariantCulture))
if ($config.HD) {
    if (-not (Test-TexturePack $config.TexturePath)) { throw 'No compatible texture pack found.' }
    $gameArgs += @('--texture-pack',[string]$config.TexturePath,'--preload-textures')
} else { $gameArgs += @('--set','texture_pack=off') }
if ($config.MenuHD) {
    $menuPack=Join-Path $base 'textures\Menu-HD'
    if (-not (Test-TexturePack $menuPack)) { throw 'Menu HD pack is missing.' }
    $gameArgs += @('--ui-texture-pack',$menuPack,'--preload-textures')
}
if ($config.CarHD) {
    $vehiclePack=Join-Path $base 'textures\Vehicle-HD'
    if (-not (Test-Path -LiteralPath (Join-Path $vehiclePack 'manifest.tsv') -PathType Leaf)) { throw 'Vehicle HD pack is missing.' }
    $gameArgs += @('--vehicle-texture-pack',$vehiclePack)
}
foreach ($pair in @(@('cheat_cars',$config.CheatCars),@('cheat_open_all',$config.CheatOpenAll),@('cheat_menu',$config.CheatMenu))) {
    $value=if ($pair[1]) { 'true' } else { 'false' }; $gameArgs += @('--set',($pair[0]+'='+$value))
}
if ($config.CheatCars -or $config.CheatOpenAll -or $config.CheatMenu) {
    $normal=Join-Path $data 'vmu_a1.bin';$cheatCard=Join-Path $data 'vmu_cheats.bin'
    if (-not (Test-Path -LiteralPath $cheatCard) -and (Test-Path -LiteralPath $normal)) { Copy-Item -LiteralPath $normal -Destination $cheatCard }
    $gameArgs += @('--vmu',$cheatCard)
}
if ($config.FullScreen) { $gameArgs += '--fullscreen' }
if ($config.Rewind) { $gameArgs += '--rewind' }
if ($TestFrames -gt 0) {
    $gameArgs += @('--max-frames',[string]$TestFrames,'--no-audio','--unthrottled','--script-only','--set','fps=60')
}
# Quote each Windows argv element, including paths and device names containing spaces.
function Quote-Argument([string]$value) {
    $quoted = [regex]::Replace($value,'(\\*)"','$1$1\"')
    $quoted = [regex]::Replace($quoted,'(\\+)$','$1$1')
    return '"' + $quoted + '"'
}
$argumentLine = ($gameArgs | ForEach-Object { Quote-Argument ([string]$_) }) -join ' '
$launch = New-Object System.Diagnostics.ProcessStartInfo
$launch.FileName=$exe; $launch.Arguments=$argumentLine; $launch.WorkingDirectory=$base
$launch.UseShellExecute=$false; $launch.CreateNoWindow=$true
$launch.EnvironmentVariables['MSR_EXTERNAL_CONTROLLER_SETTINGS']='1'
$launch.EnvironmentVariables['MSR_GAMEPAD_GUID']=[string]$config.ControllerGUID
if ($config.ControllerStyle -ne 'auto') { $launch.EnvironmentVariables['RECOMPLAUNCHER_PAD']=[string]$config.ControllerStyle }
$launch.RedirectStandardOutput=$true; $launch.RedirectStandardError=$true
$outLog=[IO.File]::Open((Join-Path $data 'last-run.log'),[IO.FileMode]::Create,[IO.FileAccess]::Write,[IO.FileShare]::Read)
$errLog=[IO.File]::Open((Join-Path $data 'last-run-errors.log'),[IO.FileMode]::Create,[IO.FileAccess]::Write,[IO.FileShare]::Read)
try {
    $process=[Diagnostics.Process]::Start($launch)
    $stdoutCopy=$process.StandardOutput.BaseStream.CopyToAsync($outLog)
    $stderrCopy=$process.StandardError.BaseStream.CopyToAsync($errLog)
    $process.WaitForExit()
    $null=$stdoutCopy.GetAwaiter().GetResult(); $null=$stderrCopy.GetAwaiter().GetResult()
    $result=$process.ExitCode
} finally { $outLog.Dispose(); $errLog.Dispose() }
if ($result -ne 0) {
    $diagnostic=if(Test-Path -LiteralPath (Join-Path $data 'logs\run.log')){'data\logs\run.log'}else{'data\last-run.log and last-run-errors.log'}
    [void][System.Windows.Forms.MessageBox]::Show(('Game launch failed. See '+$diagnostic+'. If needed, select Automatic in the graphics launcher.'),'MSR')
}
exit $result

