# Read-only Connect API export for PAL compatibility work. No unlock/session requests.
[CmdletBinding()]
param(
    [string]$OutputFile,
    [System.Management.Automation.PSCredential]$Credential,
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSVersion.Major -lt 6) {
    # Do not import PowerShell 7 modules inherited from a parent application's host.
    # This change is local to this helper process, never the system/user environment.
    $env:PSModulePath = [IO.Path]::Combine($PSHOME, 'Modules')
}
function New-MsrSignInDialog {
    [void][Reflection.Assembly]::LoadWithPartialName('System.Windows.Forms')
    [void][Reflection.Assembly]::LoadWithPartialName('System.Drawing')
    [Windows.Forms.Application]::EnableVisualStyles()
    $form = [Windows.Forms.Form]::new()
    $form.Text = 'MSR - RetroAchievements sign-in'
    $form.ClientSize = [Drawing.Size]::new(480,310)
    $form.StartPosition = 'CenterScreen'
    $form.FormBorderStyle = 'FixedDialog'
    $form.MaximizeBox = $false
    $form.MinimizeBox = $false
    $form.TopMost = $true
    $intro = [Windows.Forms.Label]::new()
    $intro.SetBounds(18,15,440,40)
    $intro.Text = "Download Game 343 rules for offline PAL testing.`r`nNo achievements are unlocked. Credentials are not saved."
    $userLabel = [Windows.Forms.Label]::new()
    $userLabel.SetBounds(18,65,440,20)
    $userLabel.Text = 'RetroAchievements username'
    $userField = [Windows.Forms.TextBox]::new()
    $userField.SetBounds(18,88,440,25)
    $passwordLabel = [Windows.Forms.Label]::new()
    $passwordLabel.SetBounds(18,122,440,20)
    $passwordLabel.Text = 'RetroAchievements password'
    $passwordField = [Windows.Forms.TextBox]::new()
    $passwordField.SetBounds(18,145,440,25)
    $passwordField.UseSystemPasswordChar = $true
    $message = [Windows.Forms.Label]::new()
    $message.SetBounds(18,180,440,30)
    $message.ForeColor = [Drawing.Color]::DarkRed
    $signIn = [Windows.Forms.Button]::new()
    $signIn.SetBounds(245,215,100,30)
    $signIn.Text = 'Sign in'
    $cancel = [Windows.Forms.Button]::new()
    $cancel.SetBounds(358,215,100,30)
    $cancel.Text = 'Cancel'
    $cancel.DialogResult = [Windows.Forms.DialogResult]::Cancel
    $credit = [Windows.Forms.Label]::new()
    $credit.SetBounds(18,265,440,30)
    $credit.Text = 'Powered by RetroAchievements (retroachievements.org)'
    $signIn.Add_Click({
        if ([string]::IsNullOrWhiteSpace($userField.Text) -or -not $passwordField.Text.Length) {
            $message.Text = 'Enter your RetroAchievements username and password.'
        } else { $form.DialogResult = [Windows.Forms.DialogResult]::OK; $form.Close() }
    }.GetNewClosure())
    $form.Controls.AddRange(@($intro,$userLabel,$userField,$passwordLabel,$passwordField,$message,$signIn,$cancel,$credit))
    $form.AcceptButton = $signIn
    $form.CancelButton = $cancel
    return @{ Form=$form; User=$userField; Password=$passwordField }
}
if ([string]::IsNullOrWhiteSpace($OutputFile)) {
    # Windows PowerShell may evaluate parameter defaults before PSScriptRoot is
    # populated. Resolve the file here, after binding, without depending on cwd.
    $scriptFile = $PSCommandPath
    if ([string]::IsNullOrWhiteSpace($scriptFile)) { $scriptFile = $MyInvocation.MyCommand.Path }
    if ([string]::IsNullOrWhiteSpace($scriptFile)) { throw 'Cannot locate the export script. Pass -OutputFile explicitly.' }
    $OutputFile = [IO.Path]::Combine([IO.Path]::GetDirectoryName($scriptFile), 'private', 'MSR-343-rules.json')
}
$output = [IO.Path]::GetFullPath($OutputFile)
if ($CheckOnly) {
    Import-Module Microsoft.PowerShell.Utility -ErrorAction Stop
    [void](Get-Command Invoke-RestMethod -ErrorAction Stop)
    $dialog = New-MsrSignInDialog
    try {
        if (-not $dialog.Password.UseSystemPasswordChar -or
            $dialog.Form.CancelButton.DialogResult -ne [Windows.Forms.DialogResult]::Cancel) {
            throw 'Sign-in dialog safety controls unavailable.'
        }
        # Exercise the actual click handler while the form remains invisible.
        $click = [Windows.Forms.Button].GetMethod('OnClick', [Reflection.BindingFlags]'Instance,NonPublic')
        [void]$click.Invoke($dialog.Form.AcceptButton, @([EventArgs]::Empty))
        if ($dialog.Form.DialogResult -ne [Windows.Forms.DialogResult]::None) { throw 'Empty sign-in was accepted.' }
        $dialog.User.Text = 'local-dialog-self-test'
        $dialog.Password.Text = 'synthetic-not-an-account-password'
        [void]$click.Invoke($dialog.Form.AcceptButton, @([EventArgs]::Empty))
        if ($dialog.Form.DialogResult -ne [Windows.Forms.DialogResult]::OK) { throw 'Sign-in click handler failed.' }
    }
    finally { $dialog.Form.Dispose() }
    Write-Output $output
    return
}
if (Test-Path -LiteralPath $output) { throw 'Output exists; choose a fresh export path.' }
if (-not $Credential) {
    Write-Host 'Download MSR Game 343 rules for offline PAL compatibility testing.'
    Write-Host 'No achievements are unlocked. Your password/token will not be saved.'
    $dialog = New-MsrSignInDialog
    try {
        if ($dialog.Form.ShowDialog() -eq [Windows.Forms.DialogResult]::OK) {
            $securePassword = [Security.SecureString]::new()
            foreach ($character in $dialog.Password.Text.ToCharArray()) { $securePassword.AppendChar($character) }
            $securePassword.MakeReadOnly()
            $Credential = [Management.Automation.PSCredential]::new($dialog.User.Text.Trim(), $securePassword)
        }
    } finally { $dialog.Password.Clear(); $dialog.Form.Dispose() }
}
if (-not $Credential -or -not $Credential.UserName) { throw 'Sign-in cancelled.' }
$uri = 'https://retroachievements.org/dorequest.php'
$agent = 'MSRHD-PAL-Compatibility/1.1.0'
$ptr = [IntPtr]::Zero
$login = $null
$loginBody = $null
$patchBody = $null
$oldProtocol = [Net.ServicePointManager]::SecurityProtocol
try {
    [Net.ServicePointManager]::SecurityProtocol = $oldProtocol -bor [Net.SecurityProtocolType]::Tls12
    $ptr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($Credential.Password)
    $loginBody = @{ r='login2'; u=$Credential.UserName; p=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($ptr) }
    try {
        $login = Invoke-RestMethod -Uri $uri -Method Post -Body $loginBody -UserAgent $agent `
            -ContentType 'application/x-www-form-urlencoded' -TimeoutSec 45 -Verbose:$false -Debug:$false
    } catch { throw 'RetroAchievements sign-in request failed. Check your connection/account. No credentials were saved.' }
    finally {
        if ($loginBody) { $loginBody.p = $null }
        if ($ptr -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr); $ptr = [IntPtr]::Zero }
    }
    if (-not $login.Success -or -not $login.Token -or -not $login.User) {
        throw 'RetroAchievements sign-in was not accepted. No credentials were saved.'
    }
    $patchBody = @{ r='patch'; u=[string]$login.User; t=[string]$login.Token; g='343' }
    try {
        $patch = Invoke-RestMethod -Uri $uri -Method Post -Body $patchBody -UserAgent $agent `
            -ContentType 'application/x-www-form-urlencoded' -TimeoutSec 45 -Verbose:$false -Debug:$false
    } catch { throw 'MSR rule download failed. No credentials were saved.' }
    if (-not $patch.Success -or $patch.PatchData.ID -ne 343 -or $patch.PatchData.ConsoleID -ne 40) {
        throw 'The server did not return the MSR Dreamcast rule set.'
    }
    $rows = @($patch.PatchData.Achievements | Where-Object { $_.Flags -eq 3 })
    if (-not $rows.Count) { throw 'No official MSR rules were returned.' }
    foreach ($row in $rows) {
        if (-not $row.MemAddr -or $row.MemAddr -match '^[0-9a-fA-F]{32}$') {
            throw 'The response has checksums instead of achievement logic; no usable export was saved.'
        }
    }
    # Allowlist the exported fields: no login response, token or account metadata.
    $result = [ordered]@{ PatchData = [ordered]@{
        ID=343; ConsoleID=40; Title=[string]$patch.PatchData.Title
        Achievements=@($rows | Select-Object ID,Title,Description,Points,Flags,MemAddr,BadgeName)
    }}
    [IO.Directory]::CreateDirectory((Split-Path $output -Parent)) | Out-Null
    [IO.File]::WriteAllText($output, ($result | ConvertTo-Json -Depth 20), [Text.UTF8Encoding]::new($false))
    Write-Host "Saved $($rows.Count) unchanged MSR rules to: $output"
} finally {
    if ($loginBody) { $loginBody.p = $null }
    if ($patchBody) { $patchBody.t = $null }
    if ($ptr -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr) }
    $login = $null; $Credential = $null
    [Net.ServicePointManager]::SecurityProtocol = $oldProtocol
}
