# Run after building with the same DRAWDREY_BUILD value and passing test.ps1.
param([switch]$LocalKey)
$ErrorActionPreference = 'Stop'
$build = [uint32]$env:DRAWDREY_BUILD
if (!$build) { throw 'A positive build number is required.' }
$exe = Join-Path $PSScriptRoot 'Drawdrey.exe'
$out = Join-Path $PSScriptRoot '.build'
$manifest = Join-Path $out 'Drawdrey.update'
$zip = Join-Path $out 'Drawdrey-Windows.zip'
$hash = [Security.Cryptography.SHA256]::HashData([IO.File]::ReadAllBytes($exe))
[byte[]]$message = [Text.Encoding]::ASCII.GetBytes('DDUP') + [BitConverter]::GetBytes($build) + $hash
if ($LocalKey) {
    $encrypted = [IO.File]::ReadAllBytes((Join-Path $out 'drawdrey-sign.dpapi'))
    $private = [Security.Cryptography.ProtectedData]::Unprotect($encrypted,$null,[Security.Cryptography.DataProtectionScope]::CurrentUser)
} else {
    $private = [Convert]::FromBase64String($env:DRAWDREY_RELEASE_KEY)
    $env:DRAWDREY_RELEASE_KEY = $null
}
try {
    $key = [Security.Cryptography.CngKey]::Import($private,[Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
    $signer = [Security.Cryptography.ECDsaCng]::new($key)
    $signature = $signer.SignData($message,[Security.Cryptography.HashAlgorithmName]::SHA256)
    [IO.File]::WriteAllBytes($manifest,[byte[]]($message + $signature))
} finally {
    [Array]::Clear($private,0,$private.Length)
    if ($signer) { $signer.Dispose() }
    if ($key) { $key.Dispose() }
}
$verify = Start-Process -FilePath $exe -WorkingDirectory $PSScriptRoot -ArgumentList '--verify-release .build\Drawdrey.update Drawdrey.exe' -WindowStyle Hidden -Wait -PassThru
if ($verify.ExitCode) { throw 'The app rejected its signed manifest.' }
Compress-Archive -LiteralPath $exe,(Join-Path $PSScriptRoot 'Start here.txt') -DestinationPath $zip -Force
Write-Output "Verified Windows release build $build."
