$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$out=Join-Path $root 'build\raw-output'
New-Item -ItemType Directory -Force $out | Out-Null
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vsRoot){throw 'MSVC was not found.'}
$vcvars=Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
$script=Join-Path $out 'compile.cmd'
@"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$out"
cl /nologo /std:c++17 /EHsc /MT /O2 /W4 /utf-8 "$root\tests\raw_output_tests.cpp" "$root\vendor\DitherPixels.cpp" /Fe:raw_output_tests.exe
if errorlevel 1 exit /b 1
raw_output_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /O2 /W4 /utf-8 "$root\tests\latest_preview_tests.cpp" /Fe:latest_preview_tests.exe
if errorlevel 1 exit /b 1
latest_preview_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /O2 /W4 /utf-8 "$root\tests\raw_white_balance_tests.cpp" /Fe:raw_white_balance_tests.exe
if errorlevel 1 exit /b 1
raw_white_balance_tests.exe
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $script -Encoding Default
$oldTemp=$env:TEMP;$oldTmp=$env:TMP
try {
 $env:TEMP=$out;$env:TMP=$out
 & cmd.exe /d /c $script
 if($LASTEXITCODE -ne 0){throw 'RAW output tests failed.'}
} finally {
 $env:TEMP=$oldTemp;$env:TMP=$oldTmp
 Remove-Item -LiteralPath $script -ErrorAction SilentlyContinue
}
