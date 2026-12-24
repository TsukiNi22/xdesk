<#
Edition:
##  24/12/2026 by Tsukini

File Name:
##  smoke_windows.ps1

File Description:
##  Test of the setup on a real Windows (CI): silent install, --version, --help, paths, the window opens and closes,
##  silent uninstall, nothing left. Files of the user in the
##  install folder are never deleted (setup and zip), and a folder in use is refused
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Setup)
$ErrorActionPreference = "Stop"

$folder = Join-Path $env:ProgramFiles "xdesk"
$exe = Join-Path $folder "xdesk.exe"
$keys = "HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\xdesk", "HKLM:\Software\xdesk"

function Run([string[]]$Arguments) {
    & $exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "xdesk $Arguments failed ($LASTEXITCODE)" }
}

function Install([string]$File = $Setup) {
    $install = Start-Process -FilePath $File -ArgumentList "/S" -Wait -PassThru
    if ($install.ExitCode -ne 0) { throw "the setup failed ($($install.ExitCode))" }
}

# The uninstaller runs from a copy of itself and returns at once: its last registry key is waited for
function Uninstall() {
    Start-Process -FilePath (Join-Path $folder "uninstall.exe") -ArgumentList "/S" -Wait
    for ($i = 0; $i -lt 60 -and (Test-Path "HKLM:\Software\xdesk"); ++$i) { Start-Sleep -Seconds 1 }
}

# A file of someone else in a folder, and a check that it is still there
function Foreign([string]$Path) {
    New-Item -ItemType Directory -Force (Split-Path -Parent $Path) | Out-Null
    Set-Content -LiteralPath $Path -Value "not of xdesk"
}

function Kept([string]$Root, [string[]]$Files) {
    foreach ($file in $Files) { if (-not (Test-Path -LiteralPath (Join-Path $Root $file))) { throw "deleted: $file in $Root" } }
    $found = @(Get-ChildItem -LiteralPath $Root -Recurse -File -Force)
    if ($found.Count -ne $Files.Count) { throw "in $Root after the removal: $(Get-ChildItem -LiteralPath $Root -Recurse -Name)" }
}

# A folder in use is refused by the setup and by install.ps1
$other = Join-Path $env:TEMP "xdesk-other"
Foreign (Join-Path $other "keep.txt")
$refused = Start-Process -FilePath $Setup -ArgumentList "/S", "/D=$other" -Wait -PassThru
if ($refused.ExitCode -ne 2) { throw "setup over a folder in use: exit $($refused.ExitCode)" }
Kept $other "keep.txt"
if (Test-Path "HKLM:\Software\xdesk") { throw "the refused setup wrote in the registry" }
$zip = Join-Path (Split-Path -Parent $Setup) "xdesk-windows-x64.zip"
$script = Join-Path $PSScriptRoot "install.ps1"
& $script -Zip $zip -Prefix $other -NoFirewall
if ($LASTEXITCODE -ne 2) { throw "install.ps1 over a folder in use: exit $LASTEXITCODE" }
Kept $other "keep.txt"

# The zip: installed, a file added, removed: only that file stays
$prefix = Join-Path $env:TEMP "xdesk zip é"
& $script -Zip $zip -Prefix $prefix -NoFirewall
& (Join-Path $prefix "xdesk.exe") "--version"
if ($LASTEXITCODE -ne 0) { throw "the program of the zip failed ($LASTEXITCODE)" }
Foreign (Join-Path $prefix "keep.txt")
& $script -Prefix $prefix -Uninstall
Kept $prefix "keep.txt"
Remove-Item -Recurse -Force $prefix
Remove-Item -Recurse -Force $other

# An update of the 1.9.5 (its uninstaller removed the whole folder): replaced by the new one, never run
$old = Join-Path $env:TEMP "xdesk-1.9.5-setup.exe"
Invoke-WebRequest "https://github.com/TsukiNi22/xdesk/releases/download/v1.9.5/xdesk-windows-x64-setup.exe" -OutFile $old
Install $old
Foreign (Join-Path $folder "keep.txt")
Install
Uninstall
if (-not (Test-Path -LiteralPath (Join-Path $folder "keep.txt"))) { throw "deleted by the update of an old copy" }
Remove-Item -Recurse -Force $folder

Install
if (-not (Test-Path $exe)) { throw "not installed: $exe" }
Run "--version"
Run "--help"
Run "paths"

# The window: still there after a few seconds (a missing dll or plugin ends it at once)
$window = Start-Process -FilePath $exe -ArgumentList "host", "--gui" -PassThru
Start-Sleep -Seconds 8
if ($window.HasExited) { throw "the window closed by itself ($($window.ExitCode))" }
Stop-Process -Id $window.Id -Force
$window.WaitForExit()

Uninstall
$left = @($folder) + $keys | Where-Object { Test-Path $_ }
if ($left) { throw "left after the uninstall: $($left -join ', ')" }

# An update over the installed copy is accepted; files added there stay after the uninstall
Install
Install
$added = "keep.txt", "licenses\keep.txt"
foreach ($file in $added) { Foreign (Join-Path $folder $file) }
Uninstall
Kept $folder $added
Remove-Item -Recurse -Force $folder

Write-Host "setup ok: install, run, uninstall"
exit 0 # else the step takes the code of the last program run
