. "$PSScriptRoot/Environment.ps1"
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Install-Portable([string]$destination, [string]$release, [string]$sha) {
    $folder = Split-Path -Leaf $destination
    $zip = Join-Path $downloads "$folder.zip"
    if (!(Test-Path -LiteralPath $zip)) {
        & curl.exe -q -fLSs --retry 2 --connect-timeout 15 "$release/$folder.zip" -o $zip
        if ($LASTEXITCODE) { throw "Cannot download $folder" }
    }
    if ((Get-Item -LiteralPath $zip).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Redirected archive' }
    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $sha) {
        throw "Integrity check failed; inspect $zip"
    }
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($e in $archive.Entries) {
            if (!$e.FullName.StartsWith("$folder/") -or $e.FullName -match '\.\.|[:\\]') {
                throw "Invalid archive member $($e.FullName)"
            }
        }
        $bytes = ($archive.Entries | Measure-Object -Property Length -Sum).Sum
    } finally { $archive.Dispose() }
    $parent = Split-Path -Parent $destination
    $dest = Get-LocalFolder "$((Split-Path -Leaf $parent))/$folder"
    $stamp = Join-Path $dest '.installed'
    if (!(Test-Path -LiteralPath $stamp)) {
        if (Get-ChildItem -Force -LiteralPath $dest) { throw "Incomplete or occupied: $dest" }
        [IO.Compression.ZipFile]::ExtractToDirectory($zip, $parent)
        Set-Content -LiteralPath $stamp -Value $sha -Encoding ASCII
    }
    if ((Get-Content -LiteralPath $stamp) -ne $sha) { throw "Local version differs: $dest" }
    Write-Output "$folder | $bytes bytes | $dest"
}

Install-Portable $toolRoot 'https://github.com/mstorsjo/llvm-mingw/releases/download/20251216' '2d96a4b758f7f8deaec5065833fe025aa53cfc5f704d0524002510984da0ccf4'
Install-Portable $engineRoot 'https://github.com/raysan5/raylib/releases/download/5.5' 'fe8feda1b92fc02826e2d19c631d648fd0563b93b144893fe18140e9fe4fb6fd'
& $compiler --version
if ($LASTEXITCODE -or !(Test-Path -LiteralPath "$engineRoot/lib/libraylib.a")) { throw 'Missing tool or engine' }
