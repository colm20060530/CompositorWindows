param([string]$Sample)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$out=Join-Path $root 'build\raw-decode'
New-Item -ItemType Directory -Force $out | Out-Null
$generatedSample=$null
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vsRoot){throw 'MSVC was not found.'}
$vcvars=Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
$script=Join-Path $out 'compile.cmd'
@"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$root\vendor\libraw"
nmake /nologo /f Makefile.msvc lib\libraw_static.lib "COPT=/EHsc /MP /MT /I. /DWIN32 /O2 /W0 /nologo" > "$out\library.log" 2>&1
if errorlevel 1 exit /b 1
cd /d "$out"
cl /nologo /std:c++17 /EHsc /MT /O2 /W4 /utf-8 /DLIBRAW_NODLL "$root\tests\raw_decode_probe.cpp" "$root\src\raw_decode.cpp" "$root\vendor\libraw\lib\libraw_static.lib" /Fe:probe.exe
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $script -Encoding Default
$oldTemp=$env:TEMP;$oldTmp=$env:TMP
try {
    $env:TEMP=$out;$env:TMP=$out
    if(!$Sample){
        $generatedSample=Join-Path $out ('synthetic-' + [guid]::NewGuid().ToString('N') + '.dng')
        & python (Join-Path $root 'tests\make_raw_fixture.py') $generatedSample
        if($LASTEXITCODE -ne 0){throw 'Synthetic RAW fixture generation failed.'}
        $Sample=$generatedSample
    }
    $samplePath=(Resolve-Path -LiteralPath $Sample).Path
    $sourceHash=(Get-FileHash -LiteralPath $samplePath -Algorithm SHA256).Hash
    & cmd.exe /d /c $script
    if($LASTEXITCODE -ne 0){throw 'RAW backend build failed. See build/raw-decode/library.log.'}
    & (Join-Path $out 'probe.exe') $samplePath
    if($LASTEXITCODE -ne 0){throw "RAW backend validation failed, probe exit code $LASTEXITCODE."}
    if((Get-FileHash -LiteralPath $samplePath -Algorithm SHA256).Hash -ne $sourceHash){throw 'RAW source changed during validation.'}
    Write-Output 'RAW source SHA256 unchanged: PASS'
} finally {
    $env:TEMP=$oldTemp;$env:TMP=$oldTmp
    Remove-Item -LiteralPath $script -ErrorAction SilentlyContinue
    if($generatedSample){Remove-Item -LiteralPath $generatedSample -ErrorAction SilentlyContinue}
}
