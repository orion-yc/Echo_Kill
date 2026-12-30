$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
function Get-LocalFolder([string]$relative) {
    $base = $root
    foreach ($part in @('.') + ($relative -split '[/\\]')) {
        if ($part -eq '..' -or $part.Contains(':')) { throw "Invalid local path $relative" }
        $base = [IO.Path]::GetFullPath((Join-Path $base $part))
        $entry = [IO.Directory]::CreateDirectory($base)
        if (($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Refuse redirected folder: $base"
        }
    }
    return $base
}
$localTemp = Get-LocalFolder 'Cache/tmp'
$env:TEMP = $env:TMP = $env:TMPDIR = $localTemp
$env:CLANG_MODULE_CACHE_PATH = Get-LocalFolder 'Cache/modules'
$env:CCACHE_DIR = Get-LocalFolder 'Cache/ccache'
$env:__GL_SHADER_DISK_CACHE = '0'
$env:__GL_SHADER_DISK_CACHE_PATH = Get-LocalFolder 'Cache/gl'
$toolRoot = Join-Path (Get-LocalFolder 'Tools') 'llvm-mingw-20251216-ucrt-x86_64'
$engineRoot = Join-Path (Get-LocalFolder 'Engine') 'raylib-5.5_win64_mingw-w64'
$compiler = Join-Path $toolRoot 'bin/clang++.exe'
$downloads = Get-LocalFolder 'Downloads'
$buildRoot = Get-LocalFolder 'Builds'
