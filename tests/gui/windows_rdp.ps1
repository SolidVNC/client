# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Connect to the RDP server of this computer, which must be Windows Server.
# The script adds a user and starts the server, thus use it only on a computer
# that you do not need.
#
# Parameters:
#   Viewer      The path of solidvnc-cli.exe.
#   Screenshot  The path for the picture of the remote screen.
param([Parameter(Mandatory)][string]$Viewer, [Parameter(Mandatory)][string]$Screenshot)
$ErrorActionPreference = 'Stop'

# Connect, and tell if the viewer had no error.
#
# Parameters:
#   Password  The password for the sign-in.
#   Steps     The steps of the command-line viewer.
function Connect-Server([string]$Password, [string[]]$Steps) {
    $env:VNC_USERNAME = $user
    $env:VNC_PASSWORD = $Password
    & $Viewer --accept-new --timeout 60 @Steps rdp://127.0.0.1 2>&1 | Out-Host
    $LASTEXITCODE -eq 0
}

$user = 'solidvnc-test'
$password = "Aa1-$([guid]::NewGuid())"
New-LocalUser $user -Password (ConvertTo-SecureString $password -AsPlainText -Force) | Out-Null
Add-LocalGroupMember 'Remote Desktop Users' $user

# Permit connections, but only with Network Level Authentication.
$server = 'HKLM:\SYSTEM\CurrentControlSet\Control\Terminal Server'
Set-ItemProperty $server fDenyTSConnections 0
Set-ItemProperty "$server\WinStations\RDP-Tcp" UserAuthentication 1
Start-Service TermService
foreach ($try in 1..30) {
    if (Get-NetTCPConnection -LocalPort 3389 -State Listen -ErrorAction SilentlyContinue) { break }
    Start-Sleep 1
}

if (Connect-Server 'incorrect' @('--wait', '100')) { throw 'FAIL: the server accepts an incorrect password' }
Write-Host 'pass: the server refuses an incorrect password'
# The first sign-in of a user makes the profile, which needs some time.
if (-not (Connect-Server $password @('--wait', '30000', '--screenshot', $Screenshot))) { throw 'FAIL: the sign-in' }
Write-Host 'pass: the sign-in'
python -c "import sys; from PIL import Image; sys.exit(len(set(Image.open(sys.argv[1]).convert('RGB').getdata())) < 50)" $Screenshot
if ($LASTEXITCODE -ne 0) { throw 'FAIL: the picture is empty' }
Write-Host 'pass: the picture shows the remote screen'
