$ErrorActionPreference = 'Stop'
$taskRoot = $PSScriptRoot
$work = Join-Path $taskRoot ('build\appearance-benchmark-' + [guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $work | Out-Null
$savedTemp = $env:TEMP
$savedTmp = $env:TMP
try {
    $env:TEMP = $work
    $env:TMP = $work
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $batch = @"
@echo off
call "$vs\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$work"
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX "$taskRoot\tests\appearance_bench.cpp" "$taskRoot\build\core.obj" "$taskRoot\build\downsample_accel.obj" "$taskRoot\build\layer_groups.obj" "$taskRoot\build\io.obj" "$taskRoot\build\BrushPixels.obj" "$taskRoot\build\LevelsPixels.obj" /Fe:"$work\bench.exe" /link ole32.lib windowscodecs.lib uuid.lib
exit /b %errorlevel%
"@
    $batchPath = Join-Path $work 'compile.cmd'
    Set-Content -LiteralPath $batchPath -Value $batch -Encoding Default
    & cmd.exe /d /c $batchPath
    if ($LASTEXITCODE -ne 0) { throw 'Appearance benchmark compilation failed; run build.ps1 first.' }
    $rows = & (Join-Path $work 'bench.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Appearance benchmark regional pixels differ from full rendering.' }
    $result = Join-Path $taskRoot 'docs\appearance-benchmark-0.13.0.csv'
    Set-Content -LiteralPath $result -Value $rows -Encoding UTF8
    Write-Output $rows
} finally {
    $env:TEMP = $savedTemp
    $env:TMP = $savedTmp
    $resolved = (Resolve-Path -LiteralPath $work).Path
    $allowed = (Resolve-Path -LiteralPath (Join-Path $taskRoot 'build')).Path
    if (!$resolved.StartsWith($allowed + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe benchmark cleanup path.' }
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
