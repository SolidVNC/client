# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Install SolidVNC, operate the installed programs, and remove them.
#
# Parameters:
#   Setup  The path of the installer.
param([Parameter(Mandatory)][string]$Setup)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true

# Stop the test when a condition is false.
#
# Parameters:
#   Name  What the test examines.
#   Good  The condition.
function Check([string]$Name, [bool]$Good) {
    if (-not $Good) { throw "FAIL: $Name" }
    Write-Host "pass: $Name"
}

$directory = Join-Path $env:ProgramFiles 'SolidVNC'
$menu = Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\SolidVNC'

$process = Start-Process $Setup '/S' -Wait -PassThru
Check 'the installer has no error' ($process.ExitCode -eq 0)
Check 'the menu has the two programs' ((Get-ChildItem $menu -Filter *.lnk).Count -eq 2)
& "$directory\solidvnc-cli.exe" --version
python tests/gui/smoke.py "$directory\solidvnc.exe" screenshot.png
python tests/gui/smoke.py "$directory\solidvnc-manager.exe" screenshot-manager.png
python tests/gui/link.py screenshot-link.png

# The uninstaller starts a copy of itself. This option makes it wait.
Start-Process "$directory\uninstall.exe" "/S _?=$directory" -Wait
Check 'the programs go away' (-not (Test-Path "$directory\solidvnc*.exe"))
Check 'the menu goes away' (-not (Test-Path $menu))
Check 'the links go away' (-not (Test-Path 'HKLM:\Software\Classes\vnc'))
