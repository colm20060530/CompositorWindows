param([string]$Sample)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$out=Join-Path $root 'build\raw-develop-tests'
New-Item -ItemType Directory -Force $out | Out-Null
$generated=$null
if(!$Sample){$generated=Join-Path $out 'synthetic.dng'; & python (Join-Path $root 'tests\make_raw_fixture.py') $generated 1600 1000; if($LASTEXITCODE -ne 0){throw 'Fixture generation failed'}; $Sample=$generated}
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vc=Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$script=Join-Path $out 'compile.cmd'
@"
@echo off
call "$vc" >nul
cd /d "$out"
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DNOMINMAX /DLIBRAW_NODLL "$root\tests\raw_develop_tests.cpp" "$root\src\raw_decode.cpp" "$root\vendor\DitherPixels.cpp" "$root\vendor\libraw\lib\libraw_static.lib" /Fe:raw_develop_tests.exe
if errorlevel 1 exit /b 1
raw_develop_tests.exe "$Sample"
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $script -Encoding Default
$oldTemp=$env:TEMP;$oldTmp=$env:TMP
try{$env:TEMP=$out;$env:TMP=$out;& cmd /d /c $script;if($LASTEXITCODE -ne 0){throw 'RAW develop tests failed'}}
finally{$env:TEMP=$oldTemp;$env:TMP=$oldTmp;Remove-Item -LiteralPath $script -ErrorAction SilentlyContinue;if($generated){Remove-Item -LiteralPath $generated -ErrorAction SilentlyContinue}}
