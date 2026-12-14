param([string]$BaselineArchive)
$ErrorActionPreference = 'Stop'
$benchRoot = $PSScriptRoot
$work = Join-Path $benchRoot ('build\benchmark-' + [guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $work -Force | Out-Null
$savedTemp = $env:TEMP
$savedTmp = $env:TMP
$rows = @()
try {
    $env:TEMP = $work
    $env:TMP = $work
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'MSVC C++ tools were not found.' }
    $variants = @(@{Root=$benchRoot;Define='';Name='current'})
    if ($BaselineArchive) {
        $baseline = Join-Path $work 'baseline'
        Expand-Archive -LiteralPath $BaselineArchive -DestinationPath $baseline
        if (!(Test-Path (Join-Path $baseline 'src\core.cpp'))) { throw 'Expected the 0.6.0 source archive with src/core.cpp at its root.' }
        $variants = @(@{Root=$baseline;Define='/DBASELINE';Name='baseline'}) + $variants
    }
    foreach ($variant in $variants) {
        $source = $variant.Root
        $accelObject = ''
        $accelCompile = ''
        if (Test-Path (Join-Path $source 'src\downsample_accel.cpp')) {
            $accelObject = 'downsample_accel.obj'
            $accelCompile = "cl /nologo /std:c++17 /EHsc /O2 /fp:strict /arch:AVX2 /MT /DNOMINMAX /c `"$source\src\downsample_accel.cpp`"`r`nif errorlevel 1 exit /b 1"
        }
        $define = $variant.Define
        if ($variant.Name -eq 'baseline' -and (Select-String -LiteralPath (Join-Path $source 'src\core.h') -SimpleMatch 'struct CompositeCache' -Quiet)) { $define += ' /DBASELINE_CACHE' }
        $groupSource = if (Test-Path (Join-Path $source 'src\layer_groups.cpp')) { '"' + (Join-Path $source 'src\layer_groups.cpp') + '"' } else { '' }
        $name = $variant.Name
        $exe = Join-Path $work ($name + '.exe')
        $cmd = Join-Path $work 'compile.cmd'
        $commands = @"
@echo off
call "$vs\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$work"
$accelCompile
cl /nologo /c /O2 /MT /TC "$source\vendor\LevelsPixels.c"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DNOMINMAX $define /I"$source\src" "$benchRoot\tests\mask_drag_bench.cpp" "$source\src\core.cpp" $groupSource $accelObject LevelsPixels.obj /Fe:"$exe" /link ole32.lib uuid.lib
exit /b %errorlevel%
"@
        Set-Content -LiteralPath $cmd -Value $commands -Encoding Default
        & cmd.exe /d /c $cmd
        if ($LASTEXITCODE -ne 0) { throw 'Benchmark compilation failed.' }
        $csv = & $exe
        if ($LASTEXITCODE -ne 0) { throw 'Benchmark execution failed.' }
        $csv | Write-Output
        $rows += $csv | ConvertFrom-Csv
    }
    if ($BaselineArchive) {
        foreach ($group in ($rows | Group-Object operation,width,height,round)) {
            if ($group.Count -ne 2 -or $group.Group[0].checksum -ne $group.Group[1].checksum) { throw ('Pixel checksum mismatch: ' + $group.Name) }
        }
        Write-Output 'PASS all baseline/current output pixel checksums match.'
    }
    $results = Join-Path $benchRoot 'test-results'
    New-Item -ItemType Directory -Path $results -Force | Out-Null
    $rows | Export-Csv -LiteralPath (Join-Path $results 'mask-drag-benchmark.csv') -NoTypeInformation -Encoding UTF8
} finally {
    $env:TEMP = $savedTemp
    $env:TMP = $savedTmp
    $resolved = (Resolve-Path -LiteralPath $work).Path
    $build = [IO.Path]::GetFullPath((Join-Path $benchRoot 'build'))
    if (!$resolved.StartsWith($build + '\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe benchmark cleanup path.' }
    Remove-Item -LiteralPath $resolved -Recurse -Force
}

