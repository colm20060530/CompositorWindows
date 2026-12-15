param([switch]$KeepScreenshots)
$ErrorActionPreference = 'Stop'
$verifyRoot = $PSScriptRoot
$appPath = Join-Path $verifyRoot 'CompositorWindows.exe'
$testPath = Join-Path $verifyRoot 'diagnostics\CompositorTests.exe'
if (!(Test-Path -LiteralPath $appPath)) {
    $appPath = Join-Path $verifyRoot 'dist\CompositorWindows.exe'
    $testPath = Join-Path $verifyRoot 'build\tests.exe'
    # Separate release output avoids replacing a running older editor.
    $releaseApp = Join-Path $verifyRoot 'dist\1.0.1\CompositorWindows.exe'
    if ((Test-Path -LiteralPath $releaseApp) -and (!(Test-Path -LiteralPath $appPath) -or (Get-Item -LiteralPath $appPath).VersionInfo.FileVersion -ne '1.0.1')) {
        $appPath = $releaseApp
        $testPath = Join-Path $verifyRoot 'dist\1.0.1\diagnostics\CompositorTests.exe'
    }
}
if (!(Test-Path -LiteralPath $appPath) -or !(Test-Path -LiteralPath $testPath)) { throw 'Build with build.ps1 first, or extract the complete portable package.' }
$resultsRoot = Join-Path $verifyRoot 'test-results'
New-Item -ItemType Directory -Path $resultsRoot -Force | Out-Null
$workRoot = Join-Path $resultsRoot ('run-' + [guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $workRoot | Out-Null
$logPath = Join-Path $resultsRoot 'latest.txt'
$logEncoding = New-Object System.Text.UTF8Encoding($true)
function Write-TestLog {
    param([Parameter(ValueFromPipeline=$true)][object]$Entry)
    process {
        $line = [string]$Entry
        [IO.File]::AppendAllText($logPath,$line + [Environment]::NewLine,$logEncoding)
        Write-Output $line
    }
}
$allPassed = $false
try {
    [IO.File]::WriteAllText($logPath,"Compositor Windows 1.0.1 - $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')" + [Environment]::NewLine,$logEncoding)
    & $testPath (Join-Path $workRoot 'core-artifacts') | Write-TestLog
    if ($LASTEXITCODE -ne 0) { throw 'Core or localization checks failed.' }
    foreach ($layoutLanguage in @('zh-CN','en')) {
        $layoutCapture = Join-Path $workRoot ('layout-' + $layoutLanguage + '.png')
        $layoutArguments = '--smoke-layout "{0}" --language {1} --settings "{0}.language"' -f $layoutCapture,$layoutLanguage
        $layoutProcess = Start-Process -FilePath $appPath -ArgumentList $layoutArguments -PassThru -WindowStyle Hidden
        if (!$layoutProcess.WaitForExit(90000)) { $layoutProcess.Kill(); $layoutProcess.WaitForExit(); throw ('Button layout audit timed out: ' + $layoutLanguage) }
        $layoutProcess.Refresh()
        if ($layoutProcess.ExitCode -ne 0) {
            if (Test-Path -LiteralPath ($layoutCapture + '.error.txt')) { Get-Content -LiteralPath ($layoutCapture + '.error.txt') | Write-TestLog }
            throw ('Button layout audit failed: ' + $layoutLanguage)
        }
        if (!(Test-Path -LiteralPath ($layoutCapture + '.checks.txt'))) { throw 'Button layout evidence is missing.' }
        Get-Content -LiteralPath ($layoutCapture + '.checks.txt') | Write-TestLog
        Write-TestLog "PASS native dialog button layouts at 100/125/150 percent: $layoutLanguage"
    }
    $fileAudits = [ordered]@{'large-canvas'='large canvas'; 'psd-crop'='PSD editable layer crop'; 'virtual-raw'='virtual RAW drop'}
    foreach ($audit in $fileAudits.Keys) {
        foreach ($language in @('zh-CN','en')) {
            $capture = Join-Path $workRoot ("$audit-$language.png")
            $arguments = '--smoke-{0} "{1}" --language {2} --settings "{1}.language"' -f $audit,$capture,$language
            $process = Start-Process -FilePath $appPath -ArgumentList $arguments -PassThru -WindowStyle Hidden
            if (!$process.WaitForExit(90000)) { $process.Kill(); $process.WaitForExit(); throw ("{0} audit timed out: {1}" -f $fileAudits[$audit],$language) }
            $process.Refresh()
            if ($process.ExitCode -ne 0) {
                if (Test-Path -LiteralPath ($capture + '.error.txt')) { Get-Content -LiteralPath ($capture + '.error.txt') | Write-TestLog }
                throw ("{0} audit failed: {1}" -f $fileAudits[$audit],$language)
            }
            Get-Content -LiteralPath ($capture + '.checks.txt') | Write-TestLog
            Write-TestLog ("PASS Windows {0} audit: {1}" -f $fileAudits[$audit],$language)
        }
    }
    foreach ($uiLanguage in @('zh-CN','en')) {
        # Each UI process gets fresh project paths. Only the settings path is shared across restart.
        $uiRoot = Join-Path $workRoot ($uiLanguage + '-capture')
        New-Item -ItemType Directory -Path $uiRoot | Out-Null
        $capture = Join-Path $uiRoot ($uiLanguage + '.png')
        $settings = Join-Path $workRoot ($uiLanguage + '.language')
        $arguments = '--smoke-test "{0}" --language {1} --settings "{2}"' -f $capture,$uiLanguage,$settings
        $process = Start-Process -FilePath $appPath -ArgumentList $arguments -PassThru -WindowStyle Hidden
        if (!$process.WaitForExit(360000)) { $process.Kill(); $process.WaitForExit(); throw ('UI test timed out: ' + $uiLanguage) }
        $process.Refresh()
        if ($process.ExitCode -ne 0) {
            $errorPath = $capture + '.error.txt'
            if (Test-Path -LiteralPath $errorPath) { Get-Content -LiteralPath $errorPath | Write-TestLog }
            throw ('UI test failed: ' + $uiLanguage + '; process exit code: ' + $process.ExitCode)
        }
        if (!(Test-Path -LiteralPath $capture) -or !(Test-Path -LiteralPath ($capture + '.checks.txt'))) { throw ('UI evidence is missing: ' + $uiLanguage) }
        Get-Content -LiteralPath ($capture + '.checks.txt') | Write-TestLog
        if (!(Select-String -LiteralPath ($capture + '.checks.txt') -SimpleMatch 'START import-size=0' -Quiet)) { throw 'Fresh settings did not use default fit canvas import mode.' }
        Write-TestLog "PASS fresh process defaults to fit canvas import mode: $uiLanguage"
        ('PASS native window rendered and exited: ' + $uiLanguage) | Write-TestLog
        if ($KeepScreenshots) {
            foreach ($rawName in @('camera-raw-light','camera-raw-color','camera-raw-presence','camera-raw-glow','camera-raw-vignette','camera-raw-grain','camera-raw-grading','camera-raw-calibration','camera-raw-parametric','camera-raw-point-curve','camera-raw-mixer-hsl','camera-raw-mixer-color','camera-raw-point-color','camera-raw-sharpening','camera-raw-noise-luminance','camera-raw-noise-color','camera-raw-sharpen-mask','camera-raw-optics-lens','camera-raw-optics-defringe','camera-raw-optics-vignette','camera-raw-geometry-upright','camera-raw-geometry-perspective','camera-raw-geometry-frame')) { Copy-Item -LiteralPath ($capture + '.' + $rawName + '.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-' + $rawName + '.png')) -Force }
            foreach ($contextCapture in @('type-edit','type-paragraph','recent-projects','layer-context','layer-rename','distort','distort-mask','distort-group','floating-distort','floating-distort-effects','drag-quality','import-size','import-fit','image-decode','new-canvas')) { Copy-Item -LiteralPath ($capture + ".$contextCapture.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-$contextCapture.png")) -Force }
            Copy-Item -LiteralPath ($capture + '.marquee-autoscroll.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-marquee-autoscroll.png')) -Force
            foreach ($footerCapture in @('layer-footer','footer-effects','footer-adjustments')) { Copy-Item -LiteralPath ($capture + ".$footerCapture.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-$footerCapture.png")) -Force }
            Copy-Item -LiteralPath ($capture + '.edit-permissions.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-edit-permissions.png')) -Force
            Copy-Item -LiteralPath ($capture + '.rotation-cursor.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-rotation-cursor.png')) -Force
            Copy-Item -LiteralPath ($capture + '.floating-transform.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-floating-transform.png')) -Force
            for ($effectIndex=0; $effectIndex -lt 6; $effectIndex++) { Copy-Item -LiteralPath ($capture + ".effect-$effectIndex.png") -Destination (Join-Path $resultsRoot ("$uiLanguage-effect-$effectIndex.png")) -Force }
            Copy-Item -LiteralPath ($capture + ".effects-canvas.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-effects-canvas.png")) -Force
            foreach ($spatialAdjustment in 8..11) { foreach ($spatialCapture in @('adjustment-spatial','adjustment-spatial-canvas')) { Copy-Item -LiteralPath ($capture + ".$spatialCapture-$spatialAdjustment.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-$spatialCapture-$spatialAdjustment.png")) -Force } }
            foreach ($tonalAdjustment in @('adjustment-tonal-3','adjustment-tonal-5','adjustment-tonal-6','adjustment-tonal-7','adjustment-tonal-canvas-3','adjustment-tonal-canvas-5','adjustment-tonal-canvas-6','adjustment-tonal-canvas-7','inverse-layer')) { Copy-Item -LiteralPath ($capture + ".$tonalAdjustment.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-$tonalAdjustment.png")) -Force }
            foreach ($adjustmentKind in @('adjustment','adjustment-canvas','adjustment-1','adjustment-2')) { Copy-Item -LiteralPath ($capture + ".$adjustmentKind.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-$adjustmentKind.png")) -Force }
            foreach ($retouchMode in 0..5) { Copy-Item -LiteralPath ($capture + ".retouch-$retouchMode.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-retouch-$retouchMode.png")) -Force }
            foreach ($newCapture in @('external-conflict','external-reload','background-save','idle-tab','project-tabs','status-only-0','status-only-1','status-only-2','effect-list','effect-copy','spatial-brush','content-fill','mask-canvas','sampling','picker-floating','inspector','navigation','canvas-only','command-palette','pixel-grid','mask-transfer','mask-drag','shapes','retouch-wash','retouch-large','clone','gradient','bloom','bloom-canvas','jpeg')) { Copy-Item -LiteralPath ($capture + ".$newCapture.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-$newCapture.png")) -Force }
            foreach ($toneKind in 1..11) { Copy-Item -LiteralPath ($capture + ".tone-$toneKind.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-tone-$toneKind.png")) -Force }
            foreach ($ditherStyle in 0..10) { Copy-Item -LiteralPath ($capture + ".dither-$ditherStyle.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-dither-$ditherStyle.png")) -Force }
            foreach ($ditherStyle in 9..10) { Copy-Item -LiteralPath ($capture + ".dither-canvas-$ditherStyle.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-dither-canvas-$ditherStyle.png")) -Force }
            foreach ($spatialKind in 9..11) { Copy-Item -LiteralPath ($capture + ".spatial-canvas-$spatialKind.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-spatial-canvas-$spatialKind.png")) -Force }
            foreach ($finishingKind in 7..8) { Copy-Item -LiteralPath ($capture + ".finishing-canvas-$finishingKind.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-finishing-canvas-$finishingKind.png")) -Force }
            Copy-Item -LiteralPath ($capture + '.vignette-empty.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-vignette-empty.png')) -Force
            foreach ($textureKind in 5..6) { Copy-Item -LiteralPath ($capture + ".texture-canvas-$textureKind.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-texture-canvas-$textureKind.png")) -Force }
            Copy-Item -LiteralPath ($capture + '.hue.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-hue.png')) -Force
            Copy-Item -LiteralPath ($capture + '.hue-canvas.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-hue-canvas.png')) -Force
            Copy-Item -LiteralPath ($capture + '.curves.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-curves.png')) -Force
            Copy-Item -LiteralPath ($capture + '.curves-canvas.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-curves-canvas.png')) -Force
            Copy-Item -LiteralPath ($capture + '.levels-sample.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-levels-sample.png')) -Force
            Copy-Item -LiteralPath ($capture + '.levels.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-levels.png')) -Force
            Copy-Item -LiteralPath ($capture + '.levels-canvas.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-levels-canvas.png')) -Force
            Copy-Item -LiteralPath ($capture + '.crop-shared-snap.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-crop-shared-snap.png')) -Force
            Copy-Item -LiteralPath ($capture + '.marquee-shared-snap.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-marquee-shared-snap.png')) -Force
            Copy-Item -LiteralPath ($capture + '.grid.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-grid.png')) -Force
            Copy-Item -LiteralPath ($capture + '.grid-settings.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-grid-settings.png')) -Force
            Copy-Item -LiteralPath ($capture + '.auto-select.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-auto-select.png')) -Force
            Copy-Item -LiteralPath ($capture + '.transform-snap.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-transform-snap.png')) -Force
            Copy-Item -LiteralPath ($capture + '.guides.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-guides.png')) -Force
            Copy-Item -LiteralPath ($capture + '.guide-queue.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-guide-queue.png')) -Force
            Copy-Item -LiteralPath ($capture + '.canvas-duplicate.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-canvas-duplicate.png')) -Force
            Copy-Item -LiteralPath ($capture + '.group-transform-handles.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-group-transform-handles.png')) -Force
            Copy-Item -LiteralPath ($capture + '.mask-transform-handles.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-mask-transform-handles.png')) -Force
            Copy-Item -LiteralPath ($capture + '.transform-handles.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-transform-handles.png')) -Force
            Copy-Item -LiteralPath ($capture + '.pixel-move.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-pixel-move.png')) -Force
            Copy-Item -LiteralPath ($capture + ".mask-alone.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-mask-alone.png")) -Force
            Copy-Item -LiteralPath ($capture + ".layer-via-copy.png") -Destination (Join-Path $resultsRoot ($uiLanguage + "-layer-via-copy.png")) -Force
            Copy-Item -LiteralPath ($capture + '.selection-dismiss.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-selection-dismiss.png')) -Force
            Copy-Item -LiteralPath ($capture + '.startup.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-startup.png')) -Force
            Copy-Item -LiteralPath ($capture + '.selection-mask.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-selection-mask.png')) -Force
            Copy-Item -LiteralPath ($capture + '.wand.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-wand.png')) -Force
            Copy-Item -LiteralPath ($capture + '.clipboard.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-clipboard.png')) -Force
            Copy-Item -LiteralPath ($capture + '.selection-amount.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-selection-amount.png')) -Force
            Copy-Item -LiteralPath ($capture + '.selection-feather.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-selection-feather.png')) -Force
            Copy-Item -LiteralPath ($capture + '.color-range.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-color-range.png')) -Force
            Copy-Item -LiteralPath ($capture + '.lasso.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-lasso.png')) -Force
            Copy-Item -LiteralPath ($capture + '.pixel-selection.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-pixel-selection.png')) -Force
            Copy-Item -LiteralPath ($capture + '.crop.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-crop.png')) -Force
            Copy-Item -LiteralPath ($capture + '.image-size.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-image-size.png')) -Force
            Copy-Item -LiteralPath ($capture + '.trim.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-trim.png')) -Force
            Copy-Item -LiteralPath ($capture + '.image-operations.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-image-operations.png')) -Force
            Copy-Item -LiteralPath ($capture + '.canvas-size.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-canvas-size.png')) -Force
            Copy-Item -LiteralPath ($capture + '.canvas-operations.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-canvas-operations.png')) -Force
            Copy-Item -LiteralPath ($capture + '.brush-controls.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-brush-controls.png')) -Force
            Copy-Item -LiteralPath ($capture + '.smoothing100.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-smoothing100.png')) -Force
            Copy-Item -LiteralPath ($capture + '.brush-tip.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-brush-tip.png')) -Force
            Copy-Item -LiteralPath ($capture + '.brush-input.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-brush-input.png')) -Force
            Copy-Item -LiteralPath ($capture + '.color-workflow.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-color-workflow.png')) -Force
            Copy-Item -LiteralPath ($capture + '.color-picker.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-color-picker.png')) -Force
            Copy-Item -LiteralPath ($capture + '.appearance.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-appearance.png')) -Force
            Copy-Item -LiteralPath ($capture + '.brush-opacity.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-brush-opacity.png')) -Force
            Copy-Item -LiteralPath ($capture + '.shortcuts.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-shortcuts.png')) -Force
            Copy-Item -LiteralPath ($capture + '.multi-transform.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-multi-transform.png')) -Force
            Copy-Item -LiteralPath ($capture + '.drag.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-drag.png')) -Force
            Copy-Item -LiteralPath ($capture + '.drag-folder.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-drag-folder.png')) -Force
            Copy-Item -LiteralPath ($capture + '.batch.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-batch.png')) -Force
            Copy-Item -LiteralPath ($capture + '.selection.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-selection.png')) -Force
            Copy-Item -LiteralPath ($capture + '.merge.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-merge.png')) -Force
            Copy-Item -LiteralPath ($capture + '.clipping.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-clipping.png')) -Force
            Copy-Item -LiteralPath ($capture + '.menu.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-menu.png')) -Force
            Copy-Item -LiteralPath ($capture + '.placement.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-placement.png')) -Force
            Copy-Item -LiteralPath ($capture + '.masks.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-masks.png')) -Force
            Copy-Item -LiteralPath ($capture + '.groups.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-groups.png')) -Force
            Copy-Item -LiteralPath ($capture + '.blends.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-blends.png')) -Force
            Copy-Item -LiteralPath $capture -Destination (Join-Path $resultsRoot ($uiLanguage + '.png')) -Force
            Copy-Item -LiteralPath ($capture + '.brush.png') -Destination (Join-Path $resultsRoot ($uiLanguage + '-brush.png')) -Force
        }
        # A second process receives no --language override: verify actual startup restore.
        # Each UI process gets fresh project paths. Only the settings path is shared across restart.
        $uiRoot = Join-Path $workRoot ($uiLanguage + '-restartCapture')
        New-Item -ItemType Directory -Path $uiRoot | Out-Null
        $restartCapture = Join-Path $uiRoot ($uiLanguage + '-restart.png')
        $restartArgs = '--smoke-test "{0}" --settings "{1}"' -f $restartCapture,$settings
        $restart = Start-Process -FilePath $appPath -ArgumentList $restartArgs -PassThru -WindowStyle Hidden
        if (!$restart.WaitForExit(360000)) { $restart.Kill(); $restart.WaitForExit(); throw ('Restart test timed out: ' + $uiLanguage) }
        $restart.Refresh()
        $restartLog = $restartCapture + '.checks.txt'
        if ($restart.ExitCode -ne 0 -or !(Test-Path -LiteralPath $restartLog)) {
            $restartError = $restartCapture + '.error.txt'
            if (Test-Path -LiteralPath $restartError) { Get-Content -LiteralPath $restartError | Write-TestLog }
            throw ('Restart test failed: ' + $uiLanguage + '; process exit code: ' + $restart.ExitCode)
        }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch ('language=' + $uiLanguage) -Quiet)) { throw ('Saved language was not restored at startup: ' + $uiLanguage) }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START panel-width=312' -Quiet)) { throw 'Saved layer panel width was not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'shortcuts=1 shortcut-brush=75' -Quiet)) { throw 'Saved custom brush shortcut was not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START common-color20=3678732' -Quiet)) { throw 'Saved common color slot 20 was not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START auto-select=1' -Quiet)) { throw 'Saved Auto Select was not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START snap=1 layers=0 bounds=1' -Quiet)) { throw 'Saved snapping preferences were not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START guides rulers=1 visible=0 locked=1 snap=0' -Quiet)) { throw 'Saved guide preferences were not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START jpeg-quality=0.73' -Quiet)) { throw 'Saved JPEG quality was not restored at startup.' }
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START recent-projects=1 recent-load-ok=1' -Quiet)) { throw 'Recent projects were not restored in a new process.' }
        Write-TestLog "PASS new process restores recent project paths: $uiLanguage"
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START workspace canvas-only=0 pixel-grid=0' -Quiet)) { throw 'Workspace persistence is incorrect.' }
        Write-TestLog "PASS pixel grid persists and Canvas Only remains transient: $uiLanguage"
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START import-size=1' -Quiet)) { throw 'Import size mode was not restored at startup.' }
        Write-TestLog "PASS new process restores import size mode: $uiLanguage"
        Write-TestLog "PASS new process restores saved JPEG quality: $uiLanguage"
        Write-TestLog "PASS new process restores saved rulers and guide preferences: $uiLanguage"
        if (!(Select-String -LiteralPath $restartLog -SimpleMatch 'START grid visible=1 snap=1 spacing=100 subdivisions=3 preset=9 style=1 opacity=63 custom=10441509' -Quiet)) { throw 'Saved grid geometry and appearance were not restored at startup.' }
        Write-TestLog "PASS new process restores grid display snapping geometry style opacity and custom color: $uiLanguage"
        Write-TestLog "PASS new process restores saved snapping targets: $uiLanguage"
        ('PASS new process restores saved Auto Select: ' + $uiLanguage) | Write-TestLog
        ('PASS new process restores common color slot 20: ' + $uiLanguage) | Write-TestLog
        ('PASS new process restores custom brush shortcut K: ' + $uiLanguage) | Write-TestLog
        ('PASS new process restores saved language without override: ' + $uiLanguage) | Write-TestLog
        ('PASS new process restores saved layer panel width: ' + $uiLanguage) | Write-TestLog
    }
    foreach($rawLanguage in @('zh-CN','en')) {
        $capture=Join-Path $workRoot ('raw-develop-'+$rawLanguage+'.png')
        $arguments='--smoke-develop "{0}" --language {1} --settings "{0}.settings"' -f $capture,$rawLanguage
        $process=Start-Process -FilePath $appPath -ArgumentList $arguments -WindowStyle Hidden -PassThru
        if(!$process.WaitForExit(90000)){$process.Kill();throw 'RAW develop UI test timed out.'}
        if($process.ExitCode -ne 0){if(Test-Path -LiteralPath ($capture+'.error.txt')){Get-Content ($capture+'.error.txt') | Write-TestLog};throw 'RAW develop UI test failed.'}
        Get-Content ($capture+'.checks.txt') | Write-TestLog
        if($KeepScreenshots){Copy-Item -LiteralPath ($capture+'.develop.png') -Destination (Join-Path $resultsRoot ('raw-develop-'+$rawLanguage+'.png')) -Force}
    }
    'AUTOMATED CHECKS PASSED. Complete the manual checklist in TESTING.zh-CN.md before accepting a release.' | Write-TestLog
    $allPassed = $true
} catch {
    ('FAILED: ' + $_.Exception.Message) | Write-TestLog
    throw
} finally {
    if ($allPassed -and (Test-Path -LiteralPath $workRoot)) {
        $resolvedWork = (Resolve-Path -LiteralPath $workRoot).Path
        $resolvedResults = (Resolve-Path -LiteralPath $resultsRoot).Path
        if (!$resolvedWork.StartsWith($resolvedResults + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe cleanup path.' }
        $cleanupPath = if ($resolvedWork.StartsWith('\\')) { '\\?\UNC\' + $resolvedWork.Substring(2) } else { '\\?\' + $resolvedWork }
        Remove-Item -LiteralPath $cleanupPath -Recurse -Force
    }
    Write-Output ('Test report: ' + $logPath)
}

