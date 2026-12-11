param(
    [Parameter(Mandatory=$true)][string]$TestDirectory
)
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $TestDirectory) { throw 'Use a fresh test directory.' }
New-Item -ItemType Directory -Path $TestDirectory -Force | Out-Null
$exporter = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'tools/Export-MsrAchievementRules.ps1'
$helperDirectory = [IO.Path]::GetFullPath((Join-Path $TestDirectory 'helper folder with spaces [checks]'))
[IO.Directory]::CreateDirectory($helperDirectory) | Out-Null
$helperScript = Join-Path $helperDirectory 'Export-MsrAchievementRules.ps1'
$helperCmd = Join-Path $helperDirectory 'Export-MSR-Achievement-Rules.cmd'
Copy-Item -LiteralPath $exporter -Destination $helperScript
Copy-Item -LiteralPath (Join-Path (Split-Path $exporter -Parent) 'Export-MSR-Achievement-Rules.cmd') -Destination $helperCmd
$expectedDefault = Join-Path $helperDirectory 'private\MSR-343-rules.json'
function Invoke-PathCheck([string]$Program, [string]$Arguments) {
    $start = [Diagnostics.ProcessStartInfo]::new($Program, $Arguments)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($start)
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    if (-not $process.WaitForExit(15000)) { $process.Kill(); throw 'Path check timed out.' }
    if ($process.ExitCode -ne 0) { throw 'Path check process failed.' }
    return ($stdout.Result.TrimEnd() -split '\r?\n')[-1]
}
$directCheck = Invoke-PathCheck 'powershell.exe' ('-NoProfile -ExecutionPolicy Bypass -File "' + $helperScript + '" -CheckOnly')
if ($directCheck -ne $expectedDefault) { throw 'Windows PowerShell default export path failed.' }
$cmdCheck = Invoke-PathCheck 'cmd.exe' ('/d /s /c ""' + $helperCmd + '" -CheckOnly"')
if ($cmdCheck -ne $expectedDefault) { throw 'Actual CMD launch did not resolve its own export path.' }
if (Test-Path -LiteralPath (Split-Path $expectedDefault -Parent)) { throw 'Path checks must not create data or request sign-in.' }
$global:msrExportTestRequests = [Collections.Generic.List[string]]::new()
$global:msrExportTestFail = $false
function Invoke-RestMethod {
    param($Uri,$Method,$Body,$UserAgent,$ContentType,$TimeoutSec,$Verbose,$Debug)
    if ($Uri -ne 'https://retroachievements.org/dorequest.php' -or $Method -ne 'Post') { throw 'Unexpected endpoint' }
    $global:msrExportTestRequests.Add($Body.r)
    if ($global:msrExportTestFail) { throw 'FAKE-SENSITIVE-PASSWORD error detail must be hidden' }
    if ($Body.r -eq 'login2') { return [pscustomobject]@{ Success=$true; User='fake-user'; Token='FAKE-SENSITIVE-TOKEN' } }
    if ($Body.r -ne 'patch' -or $Body.g -ne '343') { throw 'Unexpected mutating request' }
    return [pscustomobject]@{ Success=$true; PatchData=[pscustomobject]@{
        ID=343; ConsoleID=40; Title='Synthetic offline fixture'; Achievements=@([pscustomobject]@{
            ID=1; Title='Synthetic'; Description='Test'; Points=1; Flags=3; MemAddr='0xH001234=1'; BadgeName='1'
        })
    }}
}
try {
    $securePassword = [Security.SecureString]::new()
    foreach ($character in 'FAKE-SENSITIVE-PASSWORD'.ToCharArray()) { $securePassword.AppendChar($character) }
    $securePassword.MakeReadOnly()
    $credential = [Management.Automation.PSCredential]::new('fake-user', $securePassword)
    $output = Join-Path $TestDirectory 'mock-export.json'
    & $exporter -OutputFile $output -Credential $credential
    $text = Get-Content -LiteralPath $output -Raw
    if ($text -match 'FAKE-SENSITIVE|fake-user|Token|Password') { throw 'Account details leaked' }
    if (($global:msrExportTestRequests -join ',') -ne 'login2,patch') { throw 'Wrong request sequence' }
    $result = $text | ConvertFrom-Json
    if ($result.PatchData.Achievements[0].MemAddr -ne '0xH001234=1') { throw 'Rules changed' }
    & $helperScript -Credential $credential
    if (-not (Test-Path -LiteralPath $expectedDefault)) { throw 'Default-path export failed.' }
    if ((Get-Content -LiteralPath $expectedDefault -Raw) -match 'FAKE-SENSITIVE|fake-user|Token|Password') { throw 'Default export leaked account details.' }
    $global:msrExportTestFail = $true
    $failed = $false
    try { & $exporter -OutputFile (Join-Path $TestDirectory 'failed.json') -Credential $credential }
    catch {
        $failed = $true
        if ($_.Exception.Message -match 'FAKE-SENSITIVE') { throw 'Sensitive upstream error was exposed' }
    }
    if (-not $failed -or (Test-Path -LiteralPath (Join-Path $TestDirectory 'failed.json'))) { throw 'Failed request exported data' }
    'PASS: Windows PowerShell/CMD default paths (spaces/brackets), default export, read-only login/patch, unchanged rules, no account fields saved, sanitized failure diagnostics.'
} finally {
    Remove-Variable msrExportTestRequests,msrExportTestFail -Scope Global -ErrorAction SilentlyContinue
}
