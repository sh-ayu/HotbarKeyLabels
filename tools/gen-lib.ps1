param(
    [Parameter(Mandatory = $true)]
    [string] $DllPath
)

$ErrorActionPreference = 'Stop'
$dll = Get-Item -LiteralPath $DllPath
if ($dll.PSIsContainer -or $dll.Name -ine 'LeviLamina.dll') {
    throw 'DllPath must point to the client LeviLamina.dll.'
}

$dumpbin = Get-Command dumpbin.exe -CommandType Application -ErrorAction SilentlyContinue
$lib = Get-Command lib.exe -CommandType Application -ErrorAction SilentlyContinue
if (-not $dumpbin -or -not $lib) {
    throw 'Run this script in an x64 Visual Studio Developer PowerShell.'
}

$headers = & $dumpbin.Source /nologo /headers $dll.FullName
if ($LASTEXITCODE -ne 0 -or -not ($headers -match '^\s*8664 machine \(x64\)')) {
    throw 'Expected an x64 LeviLamina.dll.'
}
$exports = & $dumpbin.Source /nologo /exports $dll.FullName
if ($LASTEXITCODE -ne 0) { throw 'dumpbin.exe /exports failed.' }
$names = @(foreach ($line in $exports) {
    if ($line -match '^\s*\d+\s+[0-9A-F]+\s+(?:[0-9A-F]{8}\s+)?(?!\[NONAME\])(\S+)') {
        $Matches[1]
    }
})
if ($names.Count -eq 0) { throw 'No named exports found in LeviLamina.dll.' }

$sdk = Join-Path (Split-Path -Parent $PSScriptRoot) 'sdk'
$out = Join-Path $sdk 'LeviLamina.lib'
$scratch = Join-Path ([System.IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $scratch | Out-Null
try {
    $def = Join-Path $scratch 'LeviLamina.def'
    $generated = Join-Path $scratch 'LeviLamina.lib'
    Set-Content -LiteralPath $def -Encoding Ascii -Value (@('LIBRARY LeviLamina.dll', 'EXPORTS') + $names)
    & $lib.Source /nologo /machine:x64 /Brepro "/def:$def" "/out:$generated"
    if ($LASTEXITCODE -ne 0) { throw 'lib.exe failed to generate LeviLamina.lib.' }
    New-Item -ItemType Directory -Force -Path $sdk | Out-Null
    Copy-Item -LiteralPath $generated -Destination $out -Force
    Write-Output "Generated sdk/LeviLamina.lib from $($names.Count) named exports."
} finally {
    Remove-Item -LiteralPath $scratch -Recurse -Force
}
