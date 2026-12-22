# Exercise the actual installer and uninstaller, never an existing installation.
param([switch]$Stage)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root '.build'
$exe = Join-Path $root 'Drawdrey.exe'
if ($Stage) { $exe = Join-Path $out 'Drawdrey.exe' }
$setup = Join-Path $out 'Drawdrey-Setup.exe'
$location = Join-Path $out ("Setup test " + [guid]::NewGuid().ToString('N'))
$installed = Join-Path $location 'Drawdrey.exe'
$uninstaller = Join-Path $location 'unins000.exe'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'Drawdrey.lnk'
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\CostaYannakis.Drawdrey_is1'
$fixture = Join-Path $location 'Keep this drawing.drawdrey'
if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $shortcut) -or (Test-Path -LiteralPath $location)) {
    throw 'This account has an existing Drawdrey installation or shortcut. Run the installer test on a clean account.'
}
$opts = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-'
function Invoke-DrawdreySetup([string]$program,[string]$arguments) {
    $p = Start-Process -FilePath $program -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -PassThru -Wait
    if ($p.ExitCode) { throw "$program failed with exit code $($p.ExitCode)." }
}
function Assert-DrawdreyRegistration {
    $reg = Get-ItemProperty -LiteralPath $key
    $info = (Get-Item -LiteralPath $exe).VersionInfo
    if ($reg.InstallLocation.TrimEnd('\') -ne $location -or $reg.DisplayName -ne 'Drawdrey' -or
        $reg.DisplayVersion -ne $info.ProductVersion -or $reg.Publisher -ne $info.CompanyName -or
        !$reg.UninstallString.Contains($uninstaller)) { throw 'Incorrect Installed apps registration.' }
    if (!(Test-Path -LiteralPath $shortcut)) { throw 'Missing Start menu shortcut.' }
    $shell = New-Object -ComObject WScript.Shell
    if ($shell.CreateShortcut($shortcut).TargetPath -ne $installed) { throw 'Incorrect Start menu shortcut.' }
    if ((Get-FileHash -LiteralPath $installed).Hash -ne (Get-FileHash -LiteralPath $exe).Hash) { throw 'Incorrect installed binary.' }
    if (!(Test-Path -LiteralPath (Join-Path $location 'Start here.txt'))) { throw 'Missing quick guide.' }
}
function Assert-DrawdreyVersion([string]$program,[string]$kind) {
    $capture = Join-Path $location 'version.txt'
    $info = (Get-Item -LiteralPath $program).VersionInfo
    $expected = "Drawdrey $($info.ProductVersion) (build $($info.FilePrivatePart), $kind)"
    $p = Start-Process -FilePath $program -ArgumentList '--version' -WindowStyle Hidden -RedirectStandardOutput $capture -PassThru -Wait
    if ($p.ExitCode -or (Get-Content -LiteralPath $capture -Raw).Trim() -ne $expected) { throw "Expected $expected." }
    Remove-Item -LiteralPath $capture
}
try {
    Invoke-DrawdreySetup $setup "$opts /DIR=""$location"""
    Assert-DrawdreyRegistration
    Set-Content -LiteralPath $fixture -Value 'preserve me' -NoNewline
    Write-Output 'Silent install, Windows registration, shortcut, executable and quick guide passed.'
    # Simulate the stale DisplayVersion after an in-app executable replacement.
    Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value '0.0.1'
    Assert-DrawdreyVersion $exe 'portable'
    if ((Get-ItemProperty -LiteralPath $key).DisplayVersion -ne '0.0.1') { throw 'Portable app changed the installed version.' }
    Assert-DrawdreyVersion $installed 'installed'
    Assert-DrawdreyRegistration
    Write-Output 'Portable and installed versions, including Installed apps refresh, passed.'
    Invoke-DrawdreySetup $setup "$opts /DIR=""$location"""
    Assert-DrawdreyRegistration
    Write-Output 'Reinstall passed.'
} finally {
    if ((Test-Path -LiteralPath $uninstaller) -and (Test-Path -LiteralPath $key) -and
        (Get-ItemProperty -LiteralPath $key).InstallLocation.TrimEnd('\') -eq $location) {
        Invoke-DrawdreySetup $uninstaller $opts
    }
}
if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $installed) -or (Test-Path -LiteralPath $shortcut)) {
    throw 'Uninstall left app registration, executable or shortcut.'
}
if ((Get-Content -LiteralPath $fixture -Raw) -ne 'preserve me') { throw 'Uninstall did not preserve the drawing.' }
Remove-Item -LiteralPath $fixture
if (!(Get-ChildItem -LiteralPath $location -Force)) { Remove-Item -LiteralPath $location }
Write-Output 'Silent uninstall removed the program and preserved the drawing.'
