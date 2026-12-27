# Forward commands from Windows PowerShell into WSL.
#
#   ./one.ps1                      -> make help
#   ./one.ps1 make test LAB=emu-02
#   ./one.ps1 setup                -> install dependencies (system part runs as root, no password)
#   ./one.ps1 doctor               -> environment self-check
#   ./one.ps1 shell                -> interactive WSL shell in the repo
#
# Set $env:ONE_WSL_DISTRO to use a distro other than Ubuntu-22.04.

$ErrorActionPreference = 'Stop'
$Distro = if ($env:ONE_WSL_DISTRO) { $env:ONE_WSL_DISTRO } else { 'Ubuntu-22.04' }
$Root = $PSScriptRoot

$cmd = @($args)
if ($cmd.Count -eq 0) { $cmd = @('make', 'help') }
$rest = @($cmd | Select-Object -Skip 1)

switch ($cmd[0]) {
    'setup' {
        wsl -d $Distro -u root --cd $Root -- bash scripts/setup.sh --system @rest
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        wsl -d $Distro --cd $Root -- bash scripts/setup.sh --user @rest
        exit $LASTEXITCODE
    }
    'doctor' {
        wsl -d $Distro --cd $Root -- bash scripts/doctor.sh @rest
        exit $LASTEXITCODE
    }
    'shell' {
        wsl -d $Distro --cd $Root
        exit $LASTEXITCODE
    }
    default {
        wsl -d $Distro --cd $Root -- @cmd
        exit $LASTEXITCODE
    }
}
