param([string]$VerifiedGameExe='C:\LFS\LFS.exe')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$fixtureParent=[IO.Path]::GetFullPath("$projectRoot\artifacts")
$fixtureRoot=Join-Path $fixtureParent ("install-tests-"+[guid]::NewGuid().ToString('N'))
$hasVerifiedGame=Test-Path -LiteralPath $VerifiedGameExe -PathType Leaf
$script:checks=0
function Check([bool]$Pass,[string]$Label) {
    $script:checks++
    if (!$Pass) { throw "Check failed: $Label" }
}
function Reject([scriptblock]$Action,[string]$Label) {
    $rejected=$false
    try { & $Action | Out-Null } catch { $rejected=$true }
    Check $rejected $Label
}
function New-Fixture([string]$Name,[bool]$CopyGameExe=$true) {
    $root=Join-Path $fixtureRoot $Name
    New-Item -ItemType Directory -Path "$root\data\script" -Force | Out-Null
    if ($CopyGameExe) { Copy-Item -LiteralPath $VerifiedGameExe -Destination "$root\LFS.exe" }
    return $root
}
function Install([string]$Root) { & "$projectRoot\tools\install.ps1" -GameDirectory $Root | Out-Null }
function Uninstall([string]$Root) { & "$projectRoot\tools\uninstall.ps1" -GameDirectory $Root | Out-Null }
try {
    New-Item -ItemType Directory -Path $fixtureRoot -Force | Out-Null
    $builtDll="$projectRoot\build\dxgi.dll"
    $currentHash=(Get-FileHash -LiteralPath $builtDll).Hash
    $update=Join-Path $fixtureRoot 'update.dll'
    Copy-Item -LiteralPath $builtDll -Destination $update
    [IO.File]::AppendAllText($update,'updated-lfspad-fixture')
    $updateHash=(Get-FileHash -LiteralPath $update).Hash

    . "$projectRoot\tools\update.ps1"
    $assetName='LfsPad-0.4.0-rfs-win32.zip'
    $published=@{tag_name='v0.4.0'; draft=$false; prerelease=$true; assets=@(
        @{name=$assetName; state='uploaded'; size=2000; digest='sha256:'+('a'*64);
          browser_download_url="https://github.com/bervictus/LfsPad/releases/download/v0.4.0/$assetName"}
    )}
    $offer=Get-ReleaseAsset $published ([version]'0.3.0')
    Check ($offer.Version -eq '0.4.0' -and $offer.Hash -eq ('a'*64)) 'pre-release is offered'
    Check ($null -eq (Get-ReleaseAsset $published ([version]'0.4.0'))) 'current release does not download'
    $published.draft=$true
    Check ($null -eq (Get-ReleaseAsset $published ([version]'0.3.0'))) 'draft is ignored'
    $published.draft=$false
    $published.assets[0].browser_download_url='https://example.com/update.zip'
    Reject { Get-ReleaseAsset $published ([version]'0.3.0') } 'update asset on another host is refused'

    $patchAssetName='LfsPad-0.5.1.1-rfs-win32.zip'
    $patchRelease=@{tag_name='v0.5.1.1'; draft=$false; prerelease=$false; assets=@(
        @{name=$patchAssetName; state='uploaded'; size=2000; digest='sha256:'+('b'*64);
          browser_download_url="https://github.com/bervictus/LfsPad/releases/download/v0.5.1.1/$patchAssetName"}
    )}
    $patchOffer=Get-ReleaseAsset $patchRelease (ConvertTo-ComparableVersion '0.5.1')
    Check ($patchOffer -and $patchOffer.Version -eq '0.5.1.1' -and $patchOffer.Hash -eq ('b'*64)) '4-part update is offered over 3-part version'
    Check ($null -eq (Get-ReleaseAsset $patchRelease (ConvertTo-ComparableVersion '0.5.1.1'))) 'current 4-part release does not re-offer'
    Check ($null -eq (Get-ReleaseAsset $patchRelease (ConvertTo-ComparableVersion '0.5.2'))) 'newer 3-part release does not downgrade to 4-part'
    $zeroFourth=@{tag_name='v0.5.1.0'; draft=$false; prerelease=$false; assets=@(
        @{name='LfsPad-0.5.1.0-rfs-win32.zip'; state='uploaded'; size=2000; digest='sha256:'+('c'*64);
          browser_download_url='https://github.com/bervictus/LfsPad/releases/download/v0.5.1.0/LfsPad-0.5.1.0-rfs-win32.zip'}
    )}
    Check ($null -eq (Get-ReleaseAsset $zeroFourth (ConvertTo-ComparableVersion '0.5.1'))) '0.5.1.0 is equivalent to 0.5.1 and not offered'
    $fivePart=@{tag_name='v0.5.1.1.1'; draft=$false; prerelease=$false; assets=@()}
    Check ($null -eq (Get-ReleaseAsset $fivePart (ConvertTo-ComparableVersion '0.5.1'))) '5-part tag is ignored'

    Add-Type -AssemblyName System.IO.Compression,System.IO.Compression.FileSystem
    $zipStage=Join-Path $fixtureRoot 'zip-stage-0511'
    $zipSrc=Join-Path $zipStage 'src\LfsPad-0.5.1.1-rfs'
    $zipDest=Join-Path $zipStage 'dest'
    [IO.Directory]::CreateDirectory("$zipSrc\tools") | Out-Null
    [IO.Directory]::CreateDirectory($zipDest) | Out-Null
    foreach ($rel in @('dxgi.dll','tools\install-common.ps1','tools\install.ps1','tools\update.ps1')) {
        [IO.File]::WriteAllText((Join-Path $zipSrc $rel), "payload-$rel")
    }
    $zipPath=Join-Path $zipStage 'LfsPad-0.5.1.1-rfs-win32.zip'
    [IO.Compression.ZipFile]::CreateFromDirectory((Join-Path $zipStage 'src'), $zipPath)
    Copy-UpdateEntries $zipPath $zipDest '0.5.1.1'
    Check (([IO.File]::ReadAllText((Join-Path $zipDest 'dxgi.dll')) -eq 'payload-dxgi.dll') -and
           ([IO.File]::ReadAllText((Join-Path $zipDest 'update.ps1')) -eq 'payload-tools\update.ps1')) 'Copy-UpdateEntries extracts 4-part version package'

    $cleanRelease=@{tag_name='v1.0.0'; draft=$false; prerelease=$false; assets=@(
        @{name='LfsPad-1.0.0-win32.zip'; state='uploaded'; size=2000; digest='sha256:'+('d'*64);
          browser_download_url='https://github.com/bervictus/LfsPad/releases/download/v1.0.0/LfsPad-1.0.0-win32.zip'}
    )}
    $cleanOffer=Get-ReleaseAsset $cleanRelease (ConvertTo-ComparableVersion '0.13.1')
    Check ($cleanOffer -and $cleanOffer.Version -eq '1.0.0' -and $cleanOffer.Hash -eq ('d'*64)) 'clean LfsPad-1.0.0-win32.zip package asset is offered'
    $cleanZipStage=Join-Path $fixtureRoot 'zip-stage-100'
    $cleanZipSrc=Join-Path $cleanZipStage 'src\LfsPad-1.0.0'
    $cleanZipDest=Join-Path $cleanZipStage 'dest'
    [IO.Directory]::CreateDirectory("$cleanZipSrc\tools") | Out-Null
    [IO.Directory]::CreateDirectory($cleanZipDest) | Out-Null
    foreach ($rel in @('dxgi.dll','tools\install-common.ps1','tools\install.ps1','tools\update.ps1')) {
        [IO.File]::WriteAllText((Join-Path $cleanZipSrc $rel), "clean-$rel")
    }
    $cleanZipPath=Join-Path $cleanZipStage 'LfsPad-1.0.0-win32.zip'
    [IO.Compression.ZipFile]::CreateFromDirectory((Join-Path $cleanZipStage 'src'), $cleanZipPath)
    Copy-UpdateEntries $cleanZipPath $cleanZipDest '1.0.0'
    Check (([IO.File]::ReadAllText((Join-Path $cleanZipDest 'dxgi.dll')) -eq 'clean-dxgi.dll') -and
           ([IO.File]::ReadAllText((Join-Path $cleanZipDest 'update.ps1')) -eq 'clean-tools\update.ps1')) 'Copy-UpdateEntries extracts clean LfsPad-1.0.0 package'

    $stablePreRelease=@{tag_name='v1.1.0'; draft=$false; prerelease=$true; assets=@(
        @{name='LfsPad-1.1.0-win32.zip'; state='uploaded'; size=2000; digest='sha256:'+('e'*64);
          browser_download_url='https://github.com/bervictus/LfsPad/releases/download/v1.1.0/LfsPad-1.1.0-win32.zip'}
    )}
    Check ($null -eq (Get-ReleaseAsset $stablePreRelease (ConvertTo-ComparableVersion '1.0.2'))) 'stable 1.x ignores prerelease update'
    $stableFullRelease=@{tag_name='v1.0.3'; draft=$false; prerelease=$false; assets=@(
        @{name='LfsPad-1.0.3-win32.zip'; state='uploaded'; size=2000; digest='sha256:'+('f'*64);
          browser_download_url='https://github.com/bervictus/LfsPad/releases/download/v1.0.3/LfsPad-1.0.3-win32.zip'}
    )}
    $stableFullOffer=Get-ReleaseAsset $stableFullRelease (ConvertTo-ComparableVersion '1.0.2')
    Check ($stableFullOffer -and $stableFullOffer.Version -eq '1.0.3') 'stable 1.x accepts non-prerelease update'

    . "$projectRoot\tools\install-common.ps1"
    $pruneRoot=New-Fixture 'prune-backups' $false
    $initialBackup="$pruneRoot\addons\LfsPad\backups\20260101-000000-init"
    [IO.Directory]::CreateDirectory($initialBackup) | Out-Null
    $staleBackups=@()
    for ($bi=1; $bi -le 5; $bi++) {
        $kind=if ($bi -eq 2) { 'worker' } else { 'update' }
        $dir="$pruneRoot\addons\LfsPad\backups\$kind-20260101-00000$bi-test"
        $created=[IO.Directory]::CreateDirectory($dir)
        $created.LastWriteTimeUtc=[DateTime]::new(2026,1,1,0,0,$bi,[DateTimeKind]::Utc)
        $staleBackups+=$dir
    }
    Remove-OldBackups $pruneRoot $initialBackup 3
    Check ((Test-Path -LiteralPath $initialBackup) -and
           !(Test-Path -LiteralPath $staleBackups[0]) -and
           !(Test-Path -LiteralPath $staleBackups[1]) -and
           (Test-Path -LiteralPath $staleBackups[2]) -and
           (Test-Path -LiteralPath $staleBackups[3]) -and
           (Test-Path -LiteralPath $staleBackups[4])) 'Remove-OldBackups keeps initial backup and newest 3 update/worker backups'

    $unknownRoot=New-Fixture 'unknown-build' $false
    [IO.File]::WriteAllText("$unknownRoot\LFS.exe",'unknown-version-fixture')
    Reject { Install $unknownRoot } 'unknown executable refused'
    Check (!(Test-Path -LiteralPath "$unknownRoot\dxgi.dll")) 'unknown build made no DLL'

    & "$projectRoot\tools\sync-builds.ps1" -VerifyOnly
    Check $true 'LFS build hash table stays synchronized across C++ and scripts'

    $buildsCs="$fixtureRoot\LfsPadSupportedBuilds.cs"
    & "$projectRoot\tools\sync-builds.ps1" -CSharpOutput $buildsCs
    Add-Type -Path @("$projectRoot\tools\setup\LfsPadInstaller.cs", $buildsCs)

    $cfgRoot=New-Fixture 'config-backup' $false
    [IO.File]::WriteAllText("$cfgRoot\LfsPad.ini","[General]`r`nLanguage=tr`r`n[Input]`r`nDeadzonePercent=31`r`n")
    $cfgHash=(Get-FileHash -LiteralPath "$cfgRoot\LfsPad.ini").Hash
    $backupIni=Join-Path $fixtureRoot 'LfsPad-export.ini'
    $expMsg=[LfsPadSetup.LfsPadInstaller]::ExportConfig($cfgRoot, $backupIni, $true)
    Check ([IO.File]::Exists($backupIni) -and
           (Get-FileHash -LiteralPath $backupIni).Hash -eq $cfgHash -and
           !$expMsg.Contains('not found')) 'C# ExportConfig backs up LfsPad.ini byte-for-byte'
    $badIni=Join-Path $fixtureRoot 'invalid.ini'
    [IO.File]::WriteAllText($badIni, 'not a valid ini')
    Reject { [LfsPadSetup.LfsPadInstaller]::ImportConfig($cfgRoot, $badIni, $true) | Out-Null } 'ImportConfig rejects invalid INI without [General]/[Input]'
    [IO.File]::WriteAllText("$cfgRoot\LfsPad.ini", "[General]`r`nLanguage=en`r`n")
    [LfsPadSetup.LfsPadInstaller]::ImportConfig($cfgRoot, $backupIni, $true) | Out-Null
    Check ((Get-FileHash -LiteralPath "$cfgRoot\LfsPad.ini").Hash -eq $cfgHash -and
           [IO.File]::Exists("$cfgRoot\LfsPad.ini.bak")) 'C# ImportConfig restores backup cleanly and preserves LfsPad.ini.bak'
    $oversizedIni=Join-Path $fixtureRoot 'oversized.ini'
    $oversizedBytes=New-Object byte[] 1048577
    for ($oi=0; $oi -lt $oversizedBytes.Length; $oi++) { $oversizedBytes[$oi]=[byte][char]'A' }
    [IO.File]::WriteAllBytes($oversizedIni, $oversizedBytes)
    Reject { [LfsPadSetup.LfsPadInstaller]::ImportConfig($cfgRoot, $oversizedIni, $true) | Out-Null } 'ImportConfig rejects INI larger than 1 MB'
    $bigLogLines=[Text.StringBuilder]::new()
    for ($li=0; $li -lt 4000; $li++) {
        $null=$bigLogLines.AppendFormat("line-{0:D4} padding-for-bounded-tail-read-verification`r`n", $li)
    }
    [IO.File]::WriteAllText("$cfgRoot\LfsPad.log", $bigLogLines.ToString(), [Text.Encoding]::UTF8)
    $diagLog=[LfsPadSetup.LfsPadInstaller]::Diagnose($cfgRoot, $null, $true)
    Check ($diagLog.LogTail.Contains('line-3999') -and $diagLog.LogTail.Contains('line-3992') -and
           !$diagLog.LogTail.Contains('line-0000') -and !$diagLog.LogTail.Contains('line-3991')) 'C# Diagnose reads bounded trailing lines from large LfsPad.log'

    $stockCfg = "Screen Info 1`r`nOutSim Mode 0`r`nOutSim Delay 1`r`nOutSim IP 0.0.0.0`r`nOutSim Port 0`r`nOutSim ID 0`r`nOutSim Opts 0`r`n"
    $psEnabledCfg = Enable-DefaultOutSim $stockCfg
    $csEnabledCfg = [LfsPadSetup.LfsPadInstaller]::EnableDefaultOutSim($stockCfg)
    Check ($psEnabledCfg -eq $csEnabledCfg -and
           $psEnabledCfg -match '(?im)^OutSim Mode 2\r?$' -and
           $psEnabledCfg -match '(?im)^OutSim IP 127\.0\.0\.1\r?$' -and
           $psEnabledCfg -match '(?im)^OutSim Port 30001\r?$' -and
           $psEnabledCfg -match '(?im)^OutSim Opts 1ff\r?$' -and
           $psEnabledCfg.Contains("Screen Info 1`r`n")) 'PowerShell and C# EnableDefaultOutSim configure stock OutSim identically'
    $psDisabledCfg = Disable-OwnedOutSim $psEnabledCfg
    $csDisabledCfg = [LfsPadSetup.LfsPadInstaller]::DisableOwnedOutSim($csEnabledCfg)
    Check ($psDisabledCfg -eq $csDisabledCfg -and
           $psDisabledCfg -match '(?im)^OutSim Mode 0\r?$' -and
           $psDisabledCfg -match '(?im)^OutSim Port 30001\r?$') 'DisableOwnedOutSim reverts OutSim Mode back to 0 cleanly'
    $customCfg = "OutSim Mode 1`r`nOutSim Delay 5`r`nOutSim IP 10.0.0.2`r`nOutSim Port 31000`r`n"
    Check ((Enable-DefaultOutSim $customCfg) -ceq $customCfg -and
           ([LfsPadSetup.LfsPadInstaller]::EnableDefaultOutSim($customCfg)) -ceq $customCfg -and
           (Disable-OwnedOutSim $customCfg) -ceq $customCfg) 'pre-configured OutSim Mode 1 is left untouched'

    # 1.0.4.1 hotfix version update offer check
    $hotfixRelease=@{tag_name='v1.0.4.1'; draft=$false; prerelease=$false; assets=@(
        @{name='LfsPad-1.0.4.1-win32.zip'; state='uploaded'; size=2000; digest='sha256:'+('1'*64);
          browser_download_url='https://github.com/bervictus/LfsPad/releases/download/v1.0.4.1/LfsPad-1.0.4.1-win32.zip'}
    )}
    $hotfixOffer=Get-ReleaseAsset $hotfixRelease (ConvertTo-ComparableVersion '1.0.4')
    Check ($hotfixOffer -and $hotfixOffer.Version -eq '1.0.4.1' -and
           $null -eq (Get-ReleaseAsset $hotfixRelease (ConvertTo-ComparableVersion '1.0.4.1'))) '1.0.4.1 4-part hotfix offers over 1.0.4 and does not re-offer'

    # Bug #10: update.ps1 invokes staged "$stage\install.ps1" so staged install-common.ps1 is used.
    $updateScriptText=[IO.File]::ReadAllText("$projectRoot\tools\update.ps1")
    Check ($updateScriptText.Contains('$stageInstall=Join-Path $stage ''install.ps1''') -and
           $updateScriptText.Contains('Assert-SafePath $stageInstall') -and
           $updateScriptText.Contains('& $stageInstall ') -and
           !$updateScriptText.Contains('$PSScriptRoot\install.ps1')) 'update.ps1 validates and invokes staged install.ps1 instead of $PSScriptRoot\install.ps1'

    $bug10Root=New-Fixture 'bug10-staged-worker' $false
    [IO.File]::WriteAllText("$bug10Root\LFS.exe",'synthetic-new-lfs-build-for-bug10')
    $syntheticLfsHash=(Get-FileHash -LiteralPath "$bug10Root\LFS.exe").Hash
    [IO.File]::WriteAllText("$bug10Root\LfsPad.ini","[General]`r`nAutoUpdate=1`r`n")
    [IO.File]::WriteAllText("$bug10Root\data\script\autoexec.lfs","/insim 29999`r`n")
    Copy-Item -LiteralPath $builtDll -Destination "$bug10Root\dxgi.dll"
    $bug10Backup="$bug10Root\addons\LfsPad\backups\20260101-000000-init"
    [IO.Directory]::CreateDirectory($bug10Backup) | Out-Null
    @{GameDirectory=$bug10Root; BackupDirectory=$bug10Backup; ScriptChanged=$false; OutSimChanged=$false;
      InstalledHash=$currentHash; PreviousHash=''; Loader='dxgi'} |
        ConvertTo-Json | Set-Content -LiteralPath "$bug10Root\addons\LfsPad\installation.json" -Encoding utf8
    $bug10OldWorker="$bug10Root\addons\LfsPad\update"
    [IO.Directory]::CreateDirectory($bug10OldWorker) | Out-Null
    Copy-Item -LiteralPath "$projectRoot\tools\install.ps1","$projectRoot\tools\install-common.ps1","$projectRoot\tools\update.ps1" -Destination $bug10OldWorker
    $bug10Stage=Join-Path $fixtureRoot 'bug10-stage'
    [IO.Directory]::CreateDirectory($bug10Stage) | Out-Null
    Copy-Item -LiteralPath "$projectRoot\tools\install.ps1" -Destination $bug10Stage
    $stagedCommonText=[IO.File]::ReadAllText("$projectRoot\tools\install-common.ps1").Replace(
        "'0.8C45' = '69708C8E191CCA1DA7C6EBD437BF90BE2659A48D9123A2243B02ACDF9ED14385'",
        "'0.8C45' = '69708C8E191CCA1DA7C6EBD437BF90BE2659A48D9123A2243B02ACDF9ED14385'`r`n    '0.9TEST' = '$syntheticLfsHash'")
    [IO.File]::WriteAllText("$bug10Stage\install-common.ps1", $stagedCommonText)
    [IO.File]::WriteAllText("$bug10Stage\update.ps1",'# staged-bug10-worker')
    Reject { & "$bug10OldWorker\install.ps1" -GameDirectory $bug10Root -DllPath $update -Update -ExpectedCurrentHash $currentHash -ExpectedNewHash $updateHash -ManualApproval } 'old worker install-common.ps1 rejects synthetic build'
    & "$bug10Stage\install.ps1" -GameDirectory $bug10Root -DllPath $update -Update -WorkerSource $bug10Stage -ExpectedCurrentHash $currentHash -ExpectedNewHash $updateHash -ManualApproval | Out-Null
    Check ((Get-FileHash -LiteralPath "$bug10Root\dxgi.dll").Hash -eq $updateHash -and
           [IO.File]::ReadAllText("$bug10OldWorker\update.ps1") -eq '# staged-bug10-worker') 'staged install.ps1 executes using staged install-common.ps1 over older worker copy'

    # Bug #11: Zone.Identifier ADS (MOTW) is stripped when staging and extracting worker scripts.
    $motwRoot=New-Fixture 'bug11-motw' $false
    $motwSrc=Join-Path $fixtureRoot 'motw-src'
    $motwBackup="$motwRoot\addons\LfsPad\backups\motw-test"
    [IO.Directory]::CreateDirectory($motwSrc) | Out-Null
    [IO.Directory]::CreateDirectory($motwBackup) | Out-Null
    Copy-Item -LiteralPath "$projectRoot\tools\install-common.ps1","$projectRoot\tools\install.ps1","$projectRoot\tools\update.ps1" -Destination $motwSrc
    foreach ($psName in @('install-common.ps1','install.ps1','update.ps1')) {
        $srcFile=Join-Path $motwSrc $psName
        Set-Content -LiteralPath $srcFile -Stream 'Zone.Identifier' -Value "[ZoneTransfer]`r`nZoneId=3"
        Check ($null -ne (Get-Item -LiteralPath $srcFile -Stream 'Zone.Identifier' -ErrorAction SilentlyContinue)) "test fixture attached Zone.Identifier ADS to $psName"
    }
    $motwChanges=[ordered]@{}
    Add-UpdateWorkerChanges $motwRoot $motwSrc $motwBackup $motwChanges
    foreach ($stagedPath in $motwChanges.Values) {
        Check ($null -eq (Get-Item -LiteralPath $stagedPath -Stream 'Zone.Identifier' -ErrorAction SilentlyContinue)) "Add-UpdateWorkerChanges strips Zone.Identifier ADS from $stagedPath"
    }
    Set-InstallationFiles $motwRoot $motwBackup $motwChanges
    foreach ($psName in @('install-common.ps1','install.ps1','update.ps1')) {
        $installedWorker=Join-Path "$motwRoot\addons\LfsPad\update" $psName
        Check ($null -eq (Get-Item -LiteralPath $installedWorker -Stream 'Zone.Identifier' -ErrorAction SilentlyContinue)) "installed worker $psName has no Zone.Identifier ADS"
    }
    $motwZipStage=Join-Path $fixtureRoot 'motw-zip'
    $motwZipSrc=Join-Path $motwZipStage 'src\LfsPad-1.0.4.1\tools'
    $motwZipDest=Join-Path $motwZipStage 'dest'
    [IO.Directory]::CreateDirectory($motwZipSrc) | Out-Null
    [IO.Directory]::CreateDirectory($motwZipDest) | Out-Null
    Copy-Item -LiteralPath $builtDll -Destination (Join-Path $motwZipStage 'src\LfsPad-1.0.4.1\dxgi.dll')
    Copy-Item -LiteralPath "$motwSrc\install-common.ps1","$motwSrc\install.ps1","$motwSrc\update.ps1" -Destination $motwZipSrc
    $motwZipPath=Join-Path $motwZipStage 'LfsPad-1.0.4.1-win32.zip'
    [IO.Compression.ZipFile]::CreateFromDirectory((Join-Path $motwZipStage 'src'), $motwZipPath)
    Set-Content -LiteralPath $motwZipPath -Stream 'Zone.Identifier' -Value "[ZoneTransfer]`r`nZoneId=3"
    Copy-UpdateEntries $motwZipPath $motwZipDest '1.0.4.1'
    foreach ($extractedName in @('dxgi.dll','install-common.ps1','install.ps1','update.ps1')) {
        $extractedFile=Join-Path $motwZipDest $extractedName
        Check ([IO.File]::Exists($extractedFile) -and
               $null -eq (Get-Item -LiteralPath $extractedFile -Stream 'Zone.Identifier' -ErrorAction SilentlyContinue)) "Copy-UpdateEntries writes $extractedName without Zone.Identifier ADS"
    }

    if ($hasVerifiedGame) {
    $root=New-Fixture 'rfs-loader'
    $directInput="$root\dinput8.dll"
    $dxgi="$root\dxgi.dll"
    $ini="$root\LfsPad.ini"
    [IO.File]::WriteAllText($directInput,'original-rfs-loader-fixture')
    [IO.File]::WriteAllText($ini,"[Input]"+[Environment]::NewLine+"DeadzonePercent=31")
    [IO.File]::WriteAllText("$root\data\script\autoexec.lfs",'/insim 29999')
    $originalHash=(Get-FileHash -LiteralPath $directInput).Hash
    $scriptHash=(Get-FileHash -LiteralPath "$root\data\script\autoexec.lfs").Hash
    $iniHash=(Get-FileHash -LiteralPath $ini).Hash
    Install $root
    Check ((Get-FileHash -LiteralPath $directInput).Hash -eq $originalHash) 'RFS keeps its own dinput8 on installation'
    Check ((Get-FileHash -LiteralPath $dxgi).Hash -eq $currentHash) 'LfsPad uses a separate loader'
    Check (![IO.File]::Exists("$root\LfsPad.previous.dll")) 'no extra copy of RFS loader created'
    Check ((Get-FileHash -LiteralPath "$root\data\script\autoexec.lfs").Hash -eq $scriptHash) 'existing InSim script unchanged'
    Check ((Get-FileHash -LiteralPath $ini).Hash -eq $iniHash) 'existing settings retained'
    $worker="$root\addons\LfsPad\update\update.ps1"
    Check ((Get-FileHash -LiteralPath $worker).Hash -eq
        (Get-FileHash -LiteralPath "$projectRoot\tools\update.ps1").Hash) 'updater installed'
    Reject { Install $root } 'double installation refused'
    [IO.File]::AppendAllText($dxgi,'modified')
    $modifiedHash=(Get-FileHash -LiteralPath $dxgi).Hash
    Reject { Uninstall $root } 'changed LfsPad DLL protected'
    Check ((Get-FileHash -LiteralPath $dxgi).Hash -eq $modifiedHash) 'rejected uninstall did not change DLL'
    Copy-Item -LiteralPath $builtDll -Destination $dxgi -Force

    # The RFS updater owns dinput8.dll and may replace it repeatedly.
    [IO.File]::WriteAllText($directInput,'first-rfs-update-fixture')
    $rfsUpdateHash=(Get-FileHash -LiteralPath $directInput).Hash
    $workerInstaller="$root\addons\LfsPad\update\install.ps1"
    $validatedUpdate=@{GameDirectory=$root; DllPath=$update; Update=$true; ExpectedCurrentHash=$currentHash; ExpectedNewHash=$updateHash}
    $stale=$validatedUpdate.Clone()
    $stale.ExpectedCurrentHash='0'*64
    Reject { & $workerInstaller @stale } 'automatic update rejects stale installed hash'
    $invalid=$validatedUpdate.Clone()
    $invalid.ExpectedNewHash='0'*64
    Reject { & $workerInstaller @invalid } 'automatic update rejects unexpected download hash'
    $iniBefore=[IO.File]::ReadAllBytes($ini)
    [IO.File]::AppendAllLines($ini,[string[]]@('','[General]','AutoUpdate=0'))
    Reject { & $workerInstaller @validatedUpdate } 'automatic update respects new opt-out'
    Check ((Get-FileHash -LiteralPath $dxgi).Hash -eq $currentHash) 'rejected automatic updates leave DLL intact'
    $nextWorker=Join-Path $fixtureRoot 'next-worker'
    [IO.Directory]::CreateDirectory($nextWorker) | Out-Null
    Copy-Item -LiteralPath "$projectRoot\tools\install-common.ps1","$projectRoot\tools\install.ps1" -Destination $nextWorker
    [IO.File]::WriteAllText("$nextWorker\update.ps1",'# next update worker')
    & $workerInstaller @validatedUpdate -ManualApproval -WorkerSource $nextWorker | Out-Null
    Check ((Get-FileHash -LiteralPath $dxgi).Hash -eq $updateHash) 'manual approval bypasses launch check opt-out'
    Check ((Get-Content -LiteralPath $worker -Raw) -eq '# next update worker') 'worker and DLL advance together'
    [IO.File]::WriteAllBytes($ini,$iniBefore)
    Check ((Get-FileHash -LiteralPath $ini).Hash -eq $iniHash) 'update preserves settings'
    Check ((Get-FileHash -LiteralPath $directInput).Hash -eq $rfsUpdateHash) 'LfsPad update preserves new RFS loader'
    [IO.File]::WriteAllText($directInput,'second-rfs-update-fixture')
    $rfsUpdateHash=(Get-FileHash -LiteralPath $directInput).Hash
    Uninstall $root
    Check (![IO.File]::Exists($dxgi)) 'uninstall removes only LfsPad loader'
    Check ((Get-FileHash -LiteralPath $directInput).Hash -eq $rfsUpdateHash) 'uninstall preserves latest RFS loader'
    Check (![IO.File]::Exists("$root\addons\LfsPad\installation.json")) 'active manifest removed'
    Check (![IO.File]::Exists($worker)) 'uninstall cleans update worker files'
    Check (Test-Path -LiteralPath "$root\addons\LfsPad\backups") 'uninstall retains backup directory'
    Check ((Get-FileHash -LiteralPath $ini).Hash -eq $iniHash) 'uninstall preserves settings'

    foreach ($restored in @($false,$true)) {
        $root=New-Fixture "legacy-$restored"
        $backup="$root\addons\LfsPad\backups\legacy"
        [IO.Directory]::CreateDirectory($backup) | Out-Null
        [IO.File]::WriteAllText("$root\LfsPad.previous.dll",'original-rfs-loader')
        Copy-Item -LiteralPath "$root\LfsPad.previous.dll" -Destination "$backup\dinput8.dll"
        [IO.File]::WriteAllText("$root\dinput8.dll",'old-lfspad-loader')
        $oldHash=(Get-FileHash -LiteralPath "$root\dinput8.dll").Hash
        $previousHash=(Get-FileHash -LiteralPath "$root\LfsPad.previous.dll").Hash
        @{GameDirectory=$root; BackupDirectory=$backup; InstalledHash=$oldHash; PreviousHash=$previousHash; ScriptChanged=$false} |
            ConvertTo-Json | Set-Content -LiteralPath "$root\addons\LfsPad\installation.json"
        [IO.File]::WriteAllText("$root\LfsPad.ini",'[General]')
        $iniHash=(Get-FileHash -LiteralPath "$root\LfsPad.ini").Hash
        if ($restored) { Copy-Item -LiteralPath "$root\LfsPad.previous.dll" -Destination "$root\dinput8.dll" -Force }
        [IO.File]::AppendAllText("$backup\dinput8.dll",'modified')
        Reject { & "$projectRoot\tools\install.ps1" -GameDirectory $root -Update } 'migration refuses modified backup'
        Copy-Item -LiteralPath "$root\LfsPad.previous.dll" -Destination "$backup\dinput8.dll" -Force
        & "$projectRoot\tools\install.ps1" -GameDirectory $root -Update | Out-Null
        Check ((Get-FileHash -LiteralPath "$root\dinput8.dll").Hash -eq $previousHash) "migration restores or retains RFS loader: $restored"
        Check ((Get-FileHash -LiteralPath "$root\dxgi.dll").Hash -eq $currentHash) "migration installs DXGI loader: $restored"
        Check ((Get-FileHash -LiteralPath "$root\LfsPad.ini").Hash -eq $iniHash) "migration preserves INI: $restored"
        Check (![IO.File]::Exists("$root\LfsPad.previous.dll")) "migration backs up old chain file: $restored"
        Uninstall $root
        Check ((Get-FileHash -LiteralPath "$root\dinput8.dll").Hash -eq $previousHash) "post-migration uninstall leaves RFS intact: $restored"
    }

    $root=New-Fixture 'new-install'
    [IO.File]::WriteAllText("$root\data\script\autoexec.lfs","// existing`r`n/echo keep")
    [IO.File]::WriteAllText("$root\cfg.txt","Screen Info 1`r`nOutSim Mode 0`r`nOutSim Delay 1`r`nOutSim IP `r`nOutSim Port 0`r`nOutSim Opts 0`r`n")
    Install $root
    Check ([IO.File]::ReadAllText("$root\data\script\autoexec.lfs").Contains('/insim 29999')) 'missing InSim port added'
    $installedCfg=[IO.File]::ReadAllText("$root\cfg.txt")
    Check ($installedCfg -match '(?im)^OutSim Mode 2\r?$' -and
           $installedCfg -match '(?im)^OutSim IP 127\.0\.0\.1\r?$' -and
           $installedCfg -match '(?im)^OutSim Port 30001\r?$' -and
           $installedCfg -match '(?im)^OutSim Opts 1ff\r?$') 'stock cfg.txt gets OutSim auto-enabled on install'
    [IO.File]::AppendAllText("$root\data\script\autoexec.lfs","/echo later`r`n")
    [IO.File]::AppendAllText("$root\LfsPad.ini","`r`n; user preference")
    [IO.File]::WriteAllText("$root\cfg.txt",($installedCfg -replace 'Screen Info 1','Screen Info 0'))
    Uninstall $root
    $scriptText=[IO.File]::ReadAllText("$root\data\script\autoexec.lfs")
    $cfgAfterUninstall=[IO.File]::ReadAllText("$root\cfg.txt")
    Check (!$scriptText.Contains('/insim 29999')) 'owned InSim command removed'
    Check ($scriptText.Contains("/echo keep`r`n/echo later")) 'later user commands kept on separate lines'
    Check ([IO.File]::ReadAllText("$root\LfsPad.ini").Contains('user preference')) 'new user configuration kept'
    Check ($cfgAfterUninstall -match '(?im)^OutSim Mode 0\r?$' -and
           $cfgAfterUninstall.Contains('Screen Info 0')) 'uninstall reverts owned OutSim Mode while preserving user cfg edits'
    Check (!(Test-Path -LiteralPath "$root\dxgi.dll")) 'uninstall removes loader in a stock install'
    Check (!(Test-Path -LiteralPath "$root\dinput8.dll")) 'stock install does not create a DirectInput proxy'

    $customOutSimRoot=New-Fixture 'custom-outsim'
    [IO.File]::WriteAllText("$customOutSimRoot\cfg.txt","OutSim Mode 1`r`nOutSim Port 31000`r`nOutSim Opts 0`r`n")
    $customCfgHash=(Get-FileHash -LiteralPath "$customOutSimRoot\cfg.txt").Hash
    Install $customOutSimRoot
    Check ((Get-FileHash -LiteralPath "$customOutSimRoot\cfg.txt").Hash -eq $customCfgHash) 'custom OutSim cfg.txt untouched on install'
    Uninstall $customOutSimRoot
    Check ((Get-FileHash -LiteralPath "$customOutSimRoot\cfg.txt").Hash -eq $customCfgHash) 'custom OutSim cfg.txt untouched on uninstall'

    $upgradeOutSimRoot=New-Fixture 'upgrade-outsim'
    [IO.File]::WriteAllText("$upgradeOutSimRoot\cfg.txt","OutSim Mode 1`r`nOutSim Port 31000`r`n")
    Install $upgradeOutSimRoot
    [IO.File]::WriteAllText("$upgradeOutSimRoot\cfg.txt","OutSim Mode 0`r`nOutSim Delay 1`r`nOutSim IP 0.0.0.0`r`nOutSim Port 0`r`nOutSim Opts 0`r`n")
    & "$projectRoot\tools\install.ps1" -GameDirectory $upgradeOutSimRoot -DllPath $builtDll -Update | Out-Null
    $upgradedCfg=[IO.File]::ReadAllText("$upgradeOutSimRoot\cfg.txt")
    Check ($upgradedCfg -match '(?im)^OutSim Mode 2\r?$' -and $upgradedCfg -match '(?im)^OutSim Opts 1ff\r?$') 'same-version update enables OutSim if disabled in cfg.txt'
    Uninstall $upgradeOutSimRoot
    Check ([IO.File]::ReadAllText("$upgradeOutSimRoot\cfg.txt") -match '(?im)^OutSim Mode 0\r?$') 'uninstall reverts OutSim enabled during update'

    $root=New-Fixture 'different-port'
    $scriptPath="$root\data\script\autoexec.lfs"
    $customScript="// /insim 55555"+[Environment]::NewLine+"/insim 30000"
    [IO.File]::WriteAllText($scriptPath,$customScript)
    $scriptHash=(Get-FileHash -LiteralPath $scriptPath).Hash
    Install $root
    Check ([IO.File]::ReadAllText("$root\LfsPad.ini") -match '(?m)^InSimPort=30000\r?$') 'existing custom port copied into new config'
    Check ((Get-FileHash -LiteralPath $scriptPath).Hash -eq $scriptHash) 'custom port script left byte-for-byte intact'
    Uninstall $root
    Check ((Get-FileHash -LiteralPath $scriptPath).Hash -eq $scriptHash) 'uninstall leaves original custom port intact'

    $root=New-Fixture 'custom-port-existing-settings'
    $iniPath="$root\LfsPad.ini"
    $scriptPath="$root\data\script\autoexec.lfs"
    $customScript=@('/insim 29999','  /insim 065535') -join [Environment]::NewLine
    [IO.File]::WriteAllText($scriptPath,$customScript,[Text.Encoding]::UTF8)
    $ini=@('[General]','Language=en','; Keep this comment','InSimPort=29999','AllowRemoteInSim=1','','[Input]','DeadzonePercent=31')
    [IO.File]::WriteAllLines($iniPath,$ini,[Text.Encoding]::Unicode)
    $expected=[Text.Encoding]::Unicode.GetBytes(([IO.File]::ReadAllText($iniPath).Replace('InSimPort=29999','InSimPort=65535')))
    $expected=[Text.Encoding]::Unicode.GetPreamble()+$expected
    Install $root
    Check ([Convert]::ToBase64String([IO.File]::ReadAllBytes($iniPath)) -eq
        [Convert]::ToBase64String([byte[]]$expected)) 'effective startup port changes only the existing INI key'
    $iniHash=(Get-FileHash -LiteralPath $iniPath).Hash
    & "$projectRoot\tools\install.ps1" -GameDirectory $root -DllPath $update -Update | Out-Null
    Check ((Get-FileHash -LiteralPath $iniPath).Hash -eq $iniHash) 'update retains synchronized custom port and settings'
    [IO.File]::WriteAllText($scriptPath,'// Startup command removed by another mod')
    & "$projectRoot\tools\install.ps1" -GameDirectory $root -DllPath $update -Update | Out-Null
    $repaired=[IO.File]::ReadAllText($scriptPath)
    Check ($repaired.Contains('/insim 65535') -and $repaired.Contains('// Startup command removed by another mod')) 'manual update repairs missing InSim with existing Unicode INI port'
    Check ((Get-FileHash -LiteralPath $iniPath).Hash -eq $iniHash) 'InSim repair does not rewrite the INI'
    Uninstall $root
    Check (![IO.File]::ReadAllText($scriptPath).Contains('/insim 65535')) 'uninstall removes the repaired startup command'

    $root=New-Fixture 'custom-port-no-general-section'
    [IO.File]::WriteAllText("$root\data\script\autoexec.lfs",'/insim 12345')
    [IO.File]::WriteAllLines("$root\LfsPad.ini",@('[Input]','InSimPort=45678','DeadzonePercent=31'))
    Install $root
    $result=[IO.File]::ReadAllText("$root\LfsPad.ini")
    Check ($result -match '(?m)^\[General\]\r?\nInSimPort=12345\r?$') 'missing General section added for custom port'
    Check ($result -match '(?m)^\[Input\]\r?\nInSimPort=45678\r?\nDeadzonePercent=31\r?$') 'keys in other sections untouched'

    $root=New-Fixture 'invalid-port'
    foreach ($command in @('/insim 0','/insim 65536','/insim 30000x','/insim 999999999999')) {
        [IO.File]::WriteAllText("$root\data\script\autoexec.lfs",$command)
        Reject { Install $root } "invalid startup command rejected: $command"
    }
    Check (!(Test-Path -LiteralPath "$root\addons")) 'invalid port preflight made no installation files'

    $root=New-Fixture 'existing-dxgi'
    [IO.File]::WriteAllText("$root\dxgi.dll",'other-graphics-mod')
    Reject { Install $root } 'installer refuses to replace another DXGI mod'
    Check ([IO.File]::ReadAllText("$root\dxgi.dll") -eq 'other-graphics-mod') 'other DXGI mod preserved'

    $root=New-Fixture 'linked-directory'
    $outside=Join-Path $fixtureRoot 'outside'
    New-Item -ItemType Directory -Path $outside | Out-Null
    New-Item -ItemType Junction -Path "$root\addons" -Target $outside | Out-Null
    try {
        Reject { Install $root } 'installer rejects junction through add-on directory'
        Check (!(Test-Path -LiteralPath "$outside\LfsPad")) 'nothing written through junction'
    } finally { [IO.Directory]::Delete("$root\addons") }

    $root=New-Fixture 'busy'
    $lock=[IO.File]::Open("$root\.LfsPad-operation.lock",[IO.FileMode]::CreateNew,
        [IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
    try { Reject { Install $root } 'parallel installer cannot enter the same folder' }
    finally { $lock.Dispose() }

    $root=New-Fixture 'invalid-dll'
    Reject { & "$projectRoot\tools\install.ps1" -GameDirectory $root -DllPath $VerifiedGameExe } 'EXE cannot be installed as a DLL'
    Check (!(Test-Path -LiteralPath "$root\addons")) 'invalid DLL preflight made no backup'

    $root=New-Fixture 'legacy-script-encoding'
    $legacy="$root\data\script\autoexec.lfs"
    $legacyPrefix=[Text.Encoding]::GetEncoding(1254).GetBytes("// "+[char]0x131+[char]0x15f+"`r`n")
    [IO.File]::WriteAllBytes($legacy,$legacyPrefix)
    Install $root
    Uninstall $root
    $after=[IO.File]::ReadAllBytes($legacy)
    Check ([Convert]::ToBase64String($after,0,$legacyPrefix.Length) -eq
        [Convert]::ToBase64String($legacyPrefix)) 'autoexec retains original legacy encoded bytes'

    # Pure C# LfsPadInstaller verification (install, cross-compat uninstall, diagnose, repair, update)
    $payloadDir=Join-Path $fixtureRoot 'cs-payload'
    [IO.Directory]::CreateDirectory("$payloadDir\tools") | Out-Null
    Copy-Item -LiteralPath $builtDll -Destination "$payloadDir\dxgi.dll"
    Copy-Item -LiteralPath "$projectRoot\LfsPad.ini" -Destination "$payloadDir\LfsPad.ini"
    Copy-Item -LiteralPath "$projectRoot\tools\install-common.ps1","$projectRoot\tools\install.ps1","$projectRoot\tools\update.ps1" -Destination "$payloadDir\tools"
    $payload=[LfsPadSetup.PayloadProvider]::FromDirectory($payloadDir)
    $dllBytes=[IO.File]::ReadAllBytes($builtDll)

    $csRoot=New-Fixture 'csharp-install'
    [IO.File]::WriteAllText("$csRoot\cfg.txt","OutSim Mode 0`r`nOutSim Delay 1`r`nOutSim IP `r`nOutSim Port 0`r`nOutSim Opts 0`r`n")
    $res=[LfsPadSetup.LfsPadInstaller]::InstallOrUpdate($csRoot, $payload, $true, $false)
    Check ($res.Outcome -eq [LfsPadSetup.InstallOutcome]::Installed -and
           (Get-FileHash -LiteralPath "$csRoot\dxgi.dll").Hash -eq $currentHash -and
           [IO.File]::ReadAllText("$csRoot\data\script\autoexec.lfs").Contains('/insim 29999') -and
           ([IO.File]::ReadAllText("$csRoot\cfg.txt") -match '(?im)^OutSim Mode 2\r?$') -and
           [IO.File]::Exists("$csRoot\addons\LfsPad\installation.json") -and
           [IO.File]::Exists("$csRoot\addons\LfsPad\update\update.ps1")) 'pure C# installer installs identically and enables OutSim'

    $diagOk=[LfsPadSetup.LfsPadInstaller]::Diagnose($csRoot, $dllBytes, $true)
    Check ($diagOk.BuildVersion -ne $null -and !$diagOk.CanRepair) 'C# Diagnose reports healthy install cleanly'

    Uninstall $csRoot
    Check (![IO.File]::Exists("$csRoot\dxgi.dll") -and ![IO.File]::Exists("$csRoot\addons\LfsPad\installation.json") -and
           ([IO.File]::ReadAllText("$csRoot\cfg.txt") -match '(?im)^OutSim Mode 0\r?$')) 'PowerShell uninstaller removes pure C# installation cleanly'

    Install $csRoot
    $resUn=[LfsPadSetup.LfsPadInstaller]::Uninstall($csRoot, $true)
    Check ($resUn.Outcome -eq [LfsPadSetup.InstallOutcome]::Uninstalled -and ![IO.File]::Exists("$csRoot\dxgi.dll") -and
           ([IO.File]::ReadAllText("$csRoot\cfg.txt") -match '(?im)^OutSim Mode 0\r?$')) 'pure C# uninstaller removes PowerShell installation cleanly'

    # Diagnose + Repair test: drift DLL and erase /insim while preserving custom INI
    [LfsPadSetup.LfsPadInstaller]::InstallOrUpdate($csRoot, $payload, $false, $false) | Out-Null
    [IO.File]::AppendAllText("$csRoot\LfsPad.ini","`r`n; keep user edit")
    $customIniHash=(Get-FileHash -LiteralPath "$csRoot\LfsPad.ini").Hash
    [IO.File]::AppendAllText("$csRoot\dxgi.dll",'tampered')
    [IO.File]::WriteAllText("$csRoot\data\script\autoexec.lfs",'// wiped')
    $diagBad=[LfsPadSetup.LfsPadInstaller]::Diagnose($csRoot, $dllBytes, $true)
    Check ($diagBad.CanRepair) 'C# Diagnose detects tampered DLL and missing /insim as repairable'
    $resRep=[LfsPadSetup.LfsPadInstaller]::InstallOrUpdate($csRoot, $payload, $false, $true)
    Check ($resRep.Outcome -eq [LfsPadSetup.InstallOutcome]::Repaired -and
           (Get-FileHash -LiteralPath "$csRoot\dxgi.dll").Hash -eq $currentHash -and
           [IO.File]::ReadAllText("$csRoot\data\script\autoexec.lfs").Contains('/insim 29999') -and
           (Get-FileHash -LiteralPath "$csRoot\LfsPad.ini").Hash -eq $customIniHash) 'C# Repair fixes DLL and /insim while preserving LfsPad.ini'

    # Bug #13: OutSim Mode 0 in cfg.txt is detected as repairable and repaired to OutSim Mode 2.
    [IO.File]::WriteAllText("$csRoot\cfg.txt","OutSim Mode 0`r`nOutSim Delay 1`r`nOutSim IP 0.0.0.0`r`nOutSim Port 0`r`nOutSim Opts 0`r`n")
    $diagOutSim=[LfsPadSetup.LfsPadInstaller]::Diagnose($csRoot, $dllBytes, $true)
    Check ($diagOutSim.CanRepair) 'C# Diagnose marks healthy install with OutSim Mode 0 as repairable'
    $resOutSim=[LfsPadSetup.LfsPadInstaller]::InstallOrUpdate($csRoot, $payload, $false, $true)
    Check ($resOutSim.Outcome -eq [LfsPadSetup.InstallOutcome]::Repaired -and
           ([IO.File]::ReadAllText("$csRoot\cfg.txt") -match '(?im)^OutSim Mode 2\r?$') -and
           ![LfsPadSetup.LfsPadInstaller]::Diagnose($csRoot, $dllBytes, $true).CanRepair) 'C# Repair enables OutSim Mode 2 and clears CanRepair'

    # C# Update check
    Copy-Item -LiteralPath $update -Destination "$payloadDir\dxgi.dll" -Force
    $resUpd=[LfsPadSetup.LfsPadInstaller]::InstallOrUpdate($csRoot, $payload, $false, $false)
    Check ($resUpd.Outcome -eq [LfsPadSetup.InstallOutcome]::Updated -and
           (Get-FileHash -LiteralPath "$csRoot\dxgi.dll").Hash -eq $updateHash) 'pure C# updater updates DLL cleanly'
    } else {
        Write-Output "Skipped verified-LFS.exe fixture checks (no local $VerifiedGameExe)"
    }

    Write-Output "$script:checks installation checks passed"
} finally {
    # Resolve and validate the entire recursive deletion target before use.
    $resolvedFixture=[IO.Path]::GetFullPath($fixtureRoot)
    if (!$resolvedFixture.StartsWith($fixtureParent+'\install-tests-',[StringComparison]::OrdinalIgnoreCase)) {
        throw 'Unexpected test fixture location; cleanup refused.'
    }
    if (Test-Path -LiteralPath $resolvedFixture) { Remove-Item -LiteralPath $resolvedFixture -Recurse -Force }
}
