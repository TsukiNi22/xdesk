<#
Edition:
##  24/12/2026 by Tsukini

File Name:
##  smoke_windows.ps1

File Description:
##  Test of the setup on a real Windows (CI): silent install, --version, --help, paths, the window opens and closes,
##  silent uninstall, nothing left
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

$install = Start-Process -FilePath $Setup -ArgumentList "/S" -Wait -PassThru
if ($install.ExitCode -ne 0) { throw "the setup failed ($($install.ExitCode))" }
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

# The uninstaller runs from a copy of itself and returns at once: the folder is waited for
Start-Process -FilePath (Join-Path $folder "uninstall.exe") -ArgumentList "/S" -Wait
for ($i = 0; $i -lt 60 -and (Test-Path $folder); ++$i) { Start-Sleep -Seconds 1 }
$left = @($folder) + $keys | Where-Object { Test-Path $_ }
if ($left) { throw "left after the uninstall: $($left -join ', ')" }
Write-Host "setup ok: install, run, uninstall"
