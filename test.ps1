$ErrorActionPreference='Stop'
$exe=Join-Path $PSScriptRoot 'Drawdrey.exe'
$out=Join-Path $PSScriptRoot 'tests\output'
New-Item -ItemType Directory -Force -Path $out | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot '.build') | Out-Null
$process=Start-Process -FilePath $exe -ArgumentList '--self-test' -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru -Wait
if ($process.ExitCode) {
    $log=Join-Path $PSScriptRoot '.build\test-error.txt'
    if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log }
    throw "Drawdrey tests failed. Exit code $($process.ExitCode)"
}
Get-Content -LiteralPath (Join-Path $out 'results.txt')
