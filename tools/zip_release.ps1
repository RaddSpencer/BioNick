# Zips a release folder with forward-slash entry names (Windows PowerShell 5.1's Compress-Archive writes backslashes, which other unzip tools
# mishandle). The folder itself is the top entry: zip_release.ps1 -Folder release\BioNick -Zip release\BioNick-1.0.zip
param([Parameter(Mandatory)][string]$Folder, [Parameter(Mandatory)][string]$Zip)
$ErrorActionPreference = 'Stop'
$Folder = (Resolve-Path $Folder).Path
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
if (Test-Path $Zip) { Remove-Item $Zip }
$z = [System.IO.Compression.ZipFile]::Open($Zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    $base = Split-Path -Parent $Folder
    foreach ($f in Get-ChildItem $Folder -Recurse -File | Sort-Object FullName) {
        $name = $f.FullName.Substring($base.Length + 1).Replace('\', '/')
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, $f.FullName, $name, [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
} finally { $z.Dispose() }
