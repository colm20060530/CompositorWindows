$ErrorActionPreference = 'Stop'
$benchRoot = $PSScriptRoot
$work = Join-Path $benchRoot ('build\clipping-benchmark-' + [guid]::NewGuid().ToString())
New-Item -ItemType Directory -Force $work | Out-Null
$savedTemp=$env:TEMP
$savedTmp=$env:TMP
try {
    $env:TEMP=$work
    $env:TMP=$work
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$vs){throw 'MSVC C++ tools were not found.'}
    $exe=Join-Path $work 'clipping-benchmark.exe'
    $commands=@"
@echo off
call "$vs\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$work"
cl /nologo /std:c++17 /EHsc /O2 /fp:strict /arch:AVX2 /MT /DNOMINMAX /c "$benchRoot\src\downsample_accel.cpp"
if errorlevel 1 exit /b 1
cl /nologo /c /O2 /MT /TC "$benchRoot\vendor\LevelsPixels.c"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DNOMINMAX /I"$benchRoot\src" "$benchRoot\tests\clipping_bench.cpp" "$benchRoot\src\core.cpp" "$benchRoot\src\layer_groups.cpp" downsample_accel.obj LevelsPixels.obj /Fe:"$exe" /link ole32.lib uuid.lib
exit /b %errorlevel%
"@
    $commandPath=Join-Path $work 'compile.cmd'
    Set-Content -LiteralPath $commandPath -Value $commands -Encoding Default
    & cmd.exe /d /c $commandPath
    if($LASTEXITCODE -ne 0){throw 'Clipping benchmark compilation failed.'}
    $csv=& $exe
    if($LASTEXITCODE -ne 0){throw 'Clipping benchmark execution failed.'}
    $csv | Write-Output
    $rows=$csv | ConvertFrom-Csv
    foreach($group in ($rows | Group-Object operation,width,height,round)) {
        if($group.Count -ne 2 -or $group.Group[0].checksum -ne $group.Group[1].checksum){throw ('Cached/uncached pixel checksum mismatch: '+$group.Name)}
    }
    Write-Output 'PASS cached/uncached sequence pixel checksums match.'
    $results=Join-Path $benchRoot 'test-results'
    New-Item -ItemType Directory -Force $results | Out-Null
    $rows | Export-Csv -LiteralPath (Join-Path $results 'clipping-benchmark.csv') -NoTypeInformation -Encoding UTF8
} finally {
    $env:TEMP=$savedTemp
    $env:TMP=$savedTmp
    $resolved=(Resolve-Path -LiteralPath $work).Path
    $build=[IO.Path]::GetFullPath((Join-Path $benchRoot 'build'))
    if(!$resolved.StartsWith($build+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Unsafe benchmark cleanup path.'}
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
