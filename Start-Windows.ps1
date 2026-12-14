$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$src = wsl.exe -d Ubuntu -- wslpath -a ($PSScriptRoot.Replace('\','/'))
if ($LASTEXITCODE -ne 0 -or !$src) { throw 'Ubuntu WSL path conversion failed' }
$src = $src.Trim()
wsl.exe -d Ubuntu --cd '~' -- mkdir Tempest2500VR
if ($LASTEXITCODE -ne 0) { throw 'Cannot create ~/Tempest2500VR. If it exists, inspect and resume there.' }
wsl.exe -d Ubuntu --cd '~' -- rsync -a --exclude=.git --exclude=/build*/ "$src/" Tempest2500VR/
if ($LASTEXITCODE -ne 0) { throw 'WSL copy failed' }
wsl.exe -d Ubuntu --cd '~' -- bash -ec 'cd Tempest2500VR && bash tools/build-wsl.sh'
if ($LASTEXITCODE -ne 0) { throw 'Check WSL output. Resume inside ~/Tempest2500VR.' }
