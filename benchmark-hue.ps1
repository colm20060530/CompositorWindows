param([string]$Report = 'test-results/hue-benchmark.csv')
$ErrorActionPreference = 'Stop'
$benchRoot = $PSScriptRoot
$work = Join-Path $benchRoot ('build\hue-benchmark-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
$priorTemp = $env:TEMP
$priorTmp = $env:TMP
try {
    $env:TEMP = $work
    $env:TMP = $work
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'MSVC tools not found.' }
    $commands = @"
@echo off
call "$vs\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$work"
cl /nologo /std:c++17 /EHsc /O2 /fp:strict /arch:AVX2 /MT /DNOMINMAX /c "$benchRoot\src\downsample_accel.cpp"
if errorlevel 1 exit /b 1
cl /nologo /c /O2 /MT /TC "$benchRoot\vendor\LevelsPixels.c"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DNOMINMAX "$benchRoot\tests\hue_bench.cpp" "$benchRoot\src\core.cpp" "$benchRoot\src\layer_groups.cpp" downsample_accel.obj LevelsPixels.obj /Fe:"$work\hue-bench.exe" /link ole32.lib uuid.lib
if errorlevel 1 exit /b 1
"@
    Set-Content -LiteralPath (Join-Path $work 'compile.cmd') -Value $commands -Encoding Default
    & cmd.exe /d /c (Join-Path $work 'compile.cmd')
    if ($LASTEXITCODE -ne 0) { throw 'Hue benchmark compile failed.' }
    $rows = & (Join-Path $work 'hue-bench.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Hue benchmark failed.' }
    $targetReport = [IO.Path]::GetFullPath((Join-Path $benchRoot $Report))
    if (!$targetReport.StartsWith($benchRoot + '\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Report must stay inside this project.' }
    $rows | Set-Content -LiteralPath $targetReport -Encoding UTF8
    $rows | Write-Output
} finally {
    $env:TEMP = $priorTemp
    $env:TMP = $priorTmp
    $resolvedWork = (Resolve-Path -LiteralPath $work).Path
    $expectedBuild = Join-Path $benchRoot 'build'
    if ([IO.Path]::GetDirectoryName($resolvedWork) -ne $expectedBuild -or [IO.Path]::GetFileName($resolvedWork) -notlike 'hue-benchmark-*') { throw 'Unexpected benchmark directory.' }
    Remove-Item -LiteralPath $resolvedWork -Recurse -Force
}
