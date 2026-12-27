# Fetch libsodium 1.0.23 (MSVC build) into third_party\libsodium-msvc for build_windows.bat.
# The SHA-256 is of the package whose minisign signature was checked against libsodium's published key
# (RWQf6LRCGA9i53mlYecO4IzT51TGPpvWucNSCh1CBM0QTaLn73Y7GFO3) with tests/minisign_verify.c.
$ErrorActionPreference = 'Stop'; Set-Location (Join-Path $PSScriptRoot '..')
$z = 'third_party\libsodium-1.0.23-msvc.zip'
if (-not (Test-Path $z)) { Invoke-WebRequest -UseBasicParsing -OutFile $z https://download.libsodium.org/libsodium/releases/libsodium-1.0.23-msvc.zip }
if ((Get-FileHash -Algorithm SHA256 $z).Hash -ne '99500269599821142EC2391EE5B455C3B2A376B22A8230A5BA7E0DA5443E5669') { throw 'libsodium package hash mismatch' }
if (Test-Path third_party\libsodium-msvc) { Remove-Item -Recurse -Force third_party\libsodium-msvc }
Expand-Archive $z third_party\libsodium-msvc; 'libsodium-msvc ready'
