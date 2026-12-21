$ErrorActionPreference = 'Stop'
$root = Join-Path $PSScriptRoot '.build'
$version = '10.0.22621.3233'
$hashes = @{
    'microsoft.windows.sdk.cpp' = 'E4EFE1768EA61F4F999DBEF61B09895320629F975F9CEED8290A9633E0C31623'
    'microsoft.windows.sdk.cpp.x64' = 'F8475CF8654763DD5D5DB050B99788EF3CEAE4436A2FBA8FE4EA3B022C656E19'
}
New-Item -Path $root -ItemType Directory -Force | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
foreach ($pkg in 'microsoft.windows.sdk.cpp','microsoft.windows.sdk.cpp.x64') {
    $archive = Join-Path $root "$pkg.$version.nupkg"
    if (!(Test-Path -LiteralPath $archive)) {
        curl.exe -fsSL --retry 3 -o "$archive.partial" "https://api.nuget.org/v3-flatcontainer/$pkg/$version/$pkg.$version.nupkg"
        if ($LASTEXITCODE) { throw "Could not download $pkg" }
        Move-Item -LiteralPath "$archive.partial" -Destination $archive
    }
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash -ne $hashes[$pkg]) {
        throw "Unexpected package checksum for $pkg"
    }
    $zip = [IO.Compression.ZipFile]::OpenRead($archive)
    try {
        foreach ($file in $zip.Entries) {
            if ($file.FullName -match '^c/(Include/[^/]+/(ucrt|shared|um|winrt)/|(ucrt|um)/x64/|bin/[^/]+/x64/(rc.exe|rcdll.dll|mt.exe)$)' -and $file.Name -and !$file.FullName.Contains('..')) {
                $path = Join-Path $root $file.FullName
                if (!(Test-Path -LiteralPath $path)) {
                    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path)) | Out-Null
                    [IO.Compression.ZipFileExtensions]::ExtractToFile($file,$path)
                }
            }
        }
    } finally { $zip.Dispose() }
}
