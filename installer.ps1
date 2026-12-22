# Package a tested x64 Drawdrey.exe without installing a compiler system-wide.
param([switch]$Stage)
$ErrorActionPreference = 'Stop'
$out = Join-Path $PSScriptRoot '.build'
$exe = Join-Path $PSScriptRoot 'Drawdrey.exe'
if ($Stage) { $exe = Join-Path $out 'Drawdrey.exe' }
$info = (Get-Item -LiteralPath $exe).VersionInfo
if (!$info.ProductVersion -or !$info.CompanyName -or $info.ProductName -ne 'Drawdrey') {
    throw 'Build the current Drawdrey sources before packaging.'
}
if ($env:DRAWDREY_BUILD -and $info.FilePrivatePart -ne [int]$env:DRAWDREY_BUILD) {
    throw 'Executable build number differs from DRAWDREY_BUILD.'
}
$version = '7.1.1'
$hash = '116CC1548C861F2F9BB9AEF9B3017ED834E49804B6435853A8B6BA2E8F76BA67'
$name = "tools.innosetup.$version.nupkg"
$archive = Join-Path $out $name
$dir = Join-Path $out "inno-$version"
New-Item -ItemType Directory -Path $dir -Force | Out-Null
if (!(Test-Path -LiteralPath $archive)) {
    curl.exe -fsSL --retry 3 -o "$archive.partial" "https://api.nuget.org/v3-flatcontainer/tools.innosetup/$version/$name"
    if ($LASTEXITCODE) { throw 'Could not download Inno Setup.' }
    Move-Item -LiteralPath "$archive.partial" -Destination $archive
}
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $hash) {
    throw 'Unexpected Inno Setup package checksum.'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead($archive)
try {
    foreach ($file in $zip.Entries) {
        if ($file.FullName -match '^tools/[\w.-]+$' -and $file.Name -notmatch '^\.\.?$') {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($file,(Join-Path $dir $file.Name),$true)
        }
    }
} finally { $zip.Dispose() }
& (Join-Path $dir 'ISCC.exe') --quiet --no-ide-signtools "--define=AppExe=$exe" (Join-Path $PSScriptRoot 'Drawdrey.iss')
if ($LASTEXITCODE) { throw "Inno Setup failed with exit code $LASTEXITCODE." }
$setup = Get-Item -LiteralPath (Join-Path $out 'Drawdrey-Setup.exe')
if ($setup.VersionInfo.ProductVersion.Trim() -ne $info.ProductVersion -or
    $setup.VersionInfo.FilePrivatePart -ne $info.FilePrivatePart) {
    throw 'Installer version does not match the app.'
}
Write-Output "Built $($setup.FullName) for Drawdrey $($info.ProductVersion) build $($info.FilePrivatePart)."
