# Zips a release folder with forward-slash entry names (Windows PowerShell 5.1's Compress-Archive writes backslashes, which other unzip tools
# mishandle). The folder itself is the top entry: zip_release.ps1 -Folder release\BioNick -Zip release\BioNick-1.0.zip
# Before that it signs bcr1.exe if -SignThumbprint names a code-signing certificate in the user's certificate store (what antivirus programs and SmartScreen
# trust most), and writes SHA256SUMS.txt. The zip's own checksum goes in <zip>.sha256.txt.
param([Parameter(Mandatory)][string]$Folder, [Parameter(Mandatory)][string]$Zip, [string]$SignThumbprint = '', [string]$TimestampUrl = 'http://timestamp.digicert.com')
$ErrorActionPreference = 'Stop'
$Folder = (Resolve-Path $Folder).Path
if ($SignThumbprint) {
    $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue | Sort-Object FullName | Select-Object -Last 1
    if (-not $signtool) { throw 'signtool.exe not found (Windows SDK)' }
    & $signtool.FullName sign /sha1 $SignThumbprint /fd SHA256 /tr $TimestampUrl /td SHA256 /d 'Bio Nick' (Join-Path $Folder 'bcr1.exe')
    if ($LASTEXITCODE -ne 0) { throw 'signing failed' }
}
$lines = foreach ($f in Get-ChildItem $Folder -Recurse -File | Sort-Object FullName) { (Get-FileHash $f.FullName -Algorithm SHA256).Hash.ToLower() + '  ' + $f.FullName.Substring($Folder.Length + 1).Replace('\', '/') }
[System.IO.File]::WriteAllLines((Join-Path $Folder 'SHA256SUMS.txt'), [string[]]$lines)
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
(Get-FileHash $Zip -Algorithm SHA256).Hash.ToLower() + '  ' + (Split-Path -Leaf $Zip) | Set-Content -Encoding ascii "$Zip.sha256.txt"
