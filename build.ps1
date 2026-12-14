param([switch]$Test, [string]$OutputDirectory = 'dist')
$ErrorActionPreference = 'Stop'
$projectRoot = $PSScriptRoot
$buildRoot = Join-Path $projectRoot 'build'
$distRoot = [IO.Path]::GetFullPath((Join-Path $projectRoot $OutputDirectory))
if (!$distRoot.StartsWith($projectRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Build output must stay inside this project.' }
New-Item -ItemType Directory -Force $buildRoot,$distRoot | Out-Null
$previousTemp = $env:TEMP
$previousTmp = $env:TMP
$compilerTemp = Join-Path $buildRoot 'temp'
New-Item -ItemType Directory -Force $compilerTemp | Out-Null
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'MSVC C++ tools were not found.' }
$vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
# A static library cached from a newer MSVC may require unavailable EH runtime symbols.
$rawToolchainStamp = Join-Path $buildRoot 'libraw-toolchain.txt'
$toolsVersion = (Get-Content -LiteralPath (Join-Path $vsRoot 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -Raw).Trim()
$toolchainIdentity = $vsRoot + '|' + $toolsVersion + '|x64|MT|O2'
$stampHasher = [Security.Cryptography.SHA256]::Create()
try { $rawToolchainKey = ([BitConverter]::ToString($stampHasher.ComputeHash([Text.Encoding]::UTF8.GetBytes($toolchainIdentity)))).Replace('-','') } finally { $stampHasher.Dispose() }
$rawRebuild = if (!(Test-Path -LiteralPath $rawToolchainStamp) -or (Get-Content -LiteralPath $rawToolchainStamp -Raw).Trim() -ne $rawToolchainKey) { '/A' } else { '' }

& python (Join-Path $projectRoot 'tests\make_raw_fixture.py') (Join-Path $projectRoot 'examples\raw-demo.dng') 1600 1000
if($LASTEXITCODE -ne 0){throw 'RAW example creation failed.'}
& python (Join-Path $projectRoot 'package-raw-sources.py')
if($LASTEXITCODE -ne 0){throw 'RAW source packaging failed.'}
$commands = @"
@echo off
chcp 65001 >nul
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$projectRoot\vendor\libraw"
nmake /nologo $rawRebuild /f Makefile.msvc lib\libraw_static.lib "COPT=/EHsc /MP /MT /I. /DWIN32 /O2 /W0 /nologo"
if errorlevel 1 exit /b 1
> "$rawToolchainStamp" echo $rawToolchainKey
cd /d "$buildRoot"
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DLIBRAW_NODLL /c "$projectRoot\src\raw_decode.cpp"
if errorlevel 1 exit /b 1
cl /nologo /c /O2 /MT /W3 /utf-8 /D_USE_MATH_DEFINES /TC "$projectRoot\vendor\BrushPixels.c" "$projectRoot\vendor\LevelsPixels.c" "$projectRoot\vendor\WandPixels.c" "$projectRoot\vendor\TonalPixels.c" "$projectRoot\vendor\CameraRawPixels.c" "$projectRoot\vendor\CameraRawColorPixels.c" "$projectRoot\vendor\CameraRawDetailPixels.c" "$projectRoot\vendor\CameraRawOpticsPixels.c" "$projectRoot\vendor\NoisePixels.c" "$projectRoot\vendor\LensPixels.c" "$projectRoot\vendor\LensRows.c" "$projectRoot\vendor\HealPixels.c" "$projectRoot\vendor\ContentFill.c"
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /W3 /TC /c "$projectRoot\vendor\zlib\adler32.c" "$projectRoot\vendor\zlib\crc32.c" "$projectRoot\vendor\zlib\inffast.c" "$projectRoot\vendor\zlib\inflate.c" "$projectRoot\vendor\zlib\inftrees.c" "$projectRoot\vendor\zlib\zutil.c"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /W3 /utf-8 /c "$projectRoot\vendor\DitherPixels.cpp"
if errorlevel 1 exit /b 1
cl /nologo /bigobj /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /c "$projectRoot\src\core.cpp" "$projectRoot\src\layer_groups.cpp" "$projectRoot\src\io.cpp" "$projectRoot\src\localization.cpp" "$projectRoot\src\text_render.cpp" "$projectRoot\src\svg_import.cpp" "$projectRoot\src\psd_import.cpp" "$projectRoot\src\subject_model.cpp" "$projectRoot\src\object_model.cpp"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /fp:strict /arch:AVX2 /MT /W4 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /c "$projectRoot\src\downsample_accel.cpp"
if errorlevel 1 exit /b 1
rc /nologo /I "$projectRoot\src" /fo app.res "$projectRoot\src\app.rc"
if errorlevel 1 exit /b 1
cl /nologo /bigobj /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX "$projectRoot\src\app.cpp" core.obj downsample_accel.obj layer_groups.obj io.obj localization.obj text_render.obj svg_import.obj psd_import.obj subject_model.obj object_model.obj BrushPixels.obj LevelsPixels.obj WandPixels.obj TonalPixels.obj CameraRawPixels.obj CameraRawColorPixels.obj CameraRawDetailPixels.obj CameraRawOpticsPixels.obj NoisePixels.obj LensPixels.obj LensRows.obj HealPixels.obj ContentFill.obj DitherPixels.obj adler32.obj crc32.obj inffast.obj inflate.obj inftrees.obj zutil.obj raw_decode.obj "$projectRoot\vendor\libraw\lib\libraw_static.lib" app.res /Fe:"$distRoot\CompositorWindows.exe" /link /STACK:4194304 /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:"$projectRoot\src\app.manifest" user32.lib gdi32.lib comdlg32.lib comctl32.lib shell32.lib ole32.lib windowscodecs.lib d2d1.lib shlwapi.lib uuid.lib
if errorlevel 1 exit /b 1
cl /nologo /bigobj /std:c++17 /EHsc /O2 /MT /W4 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX "$projectRoot\tests\tests.cpp" core.obj downsample_accel.obj layer_groups.obj io.obj localization.obj text_render.obj svg_import.obj psd_import.obj subject_model.obj object_model.obj BrushPixels.obj LevelsPixels.obj WandPixels.obj TonalPixels.obj CameraRawPixels.obj CameraRawColorPixels.obj CameraRawDetailPixels.obj CameraRawOpticsPixels.obj NoisePixels.obj LensPixels.obj LensRows.obj HealPixels.obj ContentFill.obj DitherPixels.obj adler32.obj crc32.obj inffast.obj inflate.obj inftrees.obj zutil.obj /Fe:"$buildRoot\tests.exe" /link user32.lib gdi32.lib ole32.lib windowscodecs.lib uuid.lib
exit /b %errorlevel%
"@
$cmdPath = Join-Path $buildRoot 'compile.cmd'
Set-Content -LiteralPath $cmdPath -Value $commands -Encoding utf8NoBOM
try {
    $env:TEMP = $compilerTemp
    $env:TMP = $compilerTemp
    & cmd.exe /d /c $cmdPath
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }
    Copy-Item (Join-Path $projectRoot 'vendor\*-LICENSE.txt') $distRoot
    Copy-Item (Join-Path $projectRoot 'vendor\zlib\LICENSE') (Join-Path $distRoot 'ZLIB-LICENSE.txt')
    Copy-Item (Join-Path $projectRoot 'vendor\object\LICENSE') (Join-Path $distRoot 'RTMDet-LICENSE.txt')
    Copy-Item (Join-Path $projectRoot 'vendor\object\NOTICE.md') (Join-Path $distRoot 'RTMDet-NOTICE.md')
    Copy-Item (Join-Path $buildRoot 'raw-source.zip') $distRoot
    Copy-Item (Join-Path $projectRoot 'docs\RAW-LICENSES.md') $distRoot
    New-Item -ItemType Directory -Force (Join-Path $distRoot 'docs') | Out-Null
    Copy-Item (Join-Path $projectRoot 'docs\RAW-*.md') (Join-Path $distRoot 'docs') -Force
    Copy-Item (Join-Path $projectRoot 'LICENSE') $distRoot
    Copy-Item (Join-Path $projectRoot 'README.zh-CN.md') $distRoot
    Copy-Item (Join-Path $projectRoot 'TESTING.zh-CN.md') $distRoot
    Copy-Item (Join-Path $projectRoot 'verify.ps1'),(Join-Path $projectRoot 'test.cmd') $distRoot
    New-Item -ItemType Directory -Force (Join-Path $distRoot 'examples') | Out-Null
    Copy-Item (Join-Path $projectRoot 'examples\subject-astronaut.png'),(Join-Path $projectRoot 'examples\raw-demo.dng'),(Join-Path $projectRoot 'examples\svg-css-demo.svg'),(Join-Path $projectRoot 'examples\svg-selector-demo.svg'),(Join-Path $projectRoot 'examples\svg-structure-demo.svg'),(Join-Path $projectRoot 'examples\svg-embedded-images-demo.svg'),(Join-Path $projectRoot 'examples\svg-embedded-image-invalid.svg') (Join-Path $distRoot 'examples') -Force
    Copy-Item -LiteralPath (Join-Path $projectRoot 'examples\document-capacity-demo.comp') -Destination (Join-Path $distRoot 'examples') -Recurse -Force
    Copy-Item -LiteralPath (Join-Path $projectRoot 'examples\psd-text-vector-crop-demo.psd'),(Join-Path $projectRoot 'examples\psb-text-vector-crop-demo.psb') -Destination (Join-Path $distRoot 'examples')
    Copy-Item -LiteralPath (Join-Path $projectRoot 'examples\psb-zip-prediction-demo.psb'),(Join-Path $projectRoot 'examples\psd-zip-demo.psd') -Destination (Join-Path $distRoot 'examples')
    foreach ($document in @('PARITY.zh-CN.md','PORTING-DOCUMENT-LIMITS.zh-CN.md','PORTING-SVG.zh-CN.md','VALIDATION-0.12[89].*.md','VALIDATION-0.13[0-9].*.md','VALIDATION-1.0.0.md')) {
        $sourceDocument = Join-Path $projectRoot "docs\$document"
        if (Test-Path -Path $sourceDocument) {
            Copy-Item -Path $sourceDocument -Destination (Join-Path $distRoot 'docs') -Force
        }
    }
    Copy-Item -LiteralPath (Join-Path $projectRoot 'examples\large-canvas-demo.png') -Destination (Join-Path $distRoot 'examples')
    New-Item -ItemType Directory -Force (Join-Path $distRoot 'diagnostics') | Out-Null
    Copy-Item (Join-Path $buildRoot 'tests.exe') (Join-Path $distRoot 'diagnostics\CompositorTests.exe')
    if ($Test) {
        $testOutput = Join-Path $buildRoot ('test-artifacts-' + [guid]::NewGuid().ToString())
        $corePassed = $false
        try {
            $coreLog = Join-Path $buildRoot 'tests.log'
            $coreErrorLog = Join-Path $buildRoot 'test-error.log'
            $coreProcess = New-Object System.Diagnostics.Process
            $coreProcess.StartInfo.FileName = Join-Path $buildRoot 'tests.exe'
            $coreProcess.StartInfo.Arguments = '"{0}"' -f $testOutput
            $coreProcess.StartInfo.WorkingDirectory = $projectRoot
            $coreProcess.StartInfo.UseShellExecute = $false
            $coreProcess.StartInfo.CreateNoWindow = $true
            $coreProcess.StartInfo.RedirectStandardOutput = $true
            $coreProcess.StartInfo.RedirectStandardError = $true
            if (!$coreProcess.Start()) { throw 'Cannot start core tests.' }
            $coreStdoutTask = $coreProcess.StandardOutput.ReadToEndAsync()
            $coreStderrTask = $coreProcess.StandardError.ReadToEndAsync()
            if (!$coreProcess.WaitForExit(60000)) { $coreProcess.Kill(); $coreProcess.WaitForExit(); throw ('Core tests timed out; evidence retained: ' + $testOutput) }
            [IO.File]::WriteAllText($coreLog,$coreStdoutTask.GetAwaiter().GetResult(),(New-Object System.Text.UTF8Encoding($true)))
            [IO.File]::WriteAllText($coreErrorLog,$coreStderrTask.GetAwaiter().GetResult(),(New-Object System.Text.UTF8Encoding($true)))
            Get-Content -LiteralPath $coreLog -Encoding UTF8
            Get-Content -LiteralPath $coreErrorLog -Encoding UTF8
            if ($coreProcess.ExitCode -ne 0) { throw ('Core tests failed; exit code: ' + $coreProcess.ExitCode + '; evidence retained: ' + $testOutput) }
            if (!(Select-String -LiteralPath $coreLog -Pattern '^TOTAL [0-9]+ checks passed' -Quiet)) { throw ('Core completion evidence missing: ' + $testOutput) }
            foreach ($name in @('rgb16-layers.psd','gray16-layers.psb')) {
                Copy-Item -LiteralPath (Join-Path $testOutput "psd-fixtures\$name") -Destination (Join-Path $distRoot 'examples')
            }
            $corePassed = $true
        } finally {
            if ($corePassed -and (Test-Path -LiteralPath $testOutput)) {
                $resolvedTest = (Resolve-Path -LiteralPath $testOutput).Path
                if (!$resolvedTest.StartsWith($buildRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe test cleanup path.' }
                $cleanupPath = if ($resolvedTest.StartsWith('\\')) { '\\?\UNC\' + $resolvedTest.Substring(2) } else { '\\?\' + $resolvedTest }
                Remove-Item -LiteralPath $cleanupPath -Recurse -Force
            }
        }
    }
} finally {
    $env:TEMP = $previousTemp
    $env:TMP = $previousTmp
    Remove-Item -LiteralPath $cmdPath -ErrorAction SilentlyContinue
    if ((Test-Path -LiteralPath $compilerTemp) -and !(Get-ChildItem -LiteralPath $compilerTemp -Force)) { Remove-Item -LiteralPath $compilerTemp }
}
