$script:SupportedGameBuilds = [ordered]@{
    '0.8C38' = '77606E57885FEC33CDDABDFD2271D2F181C65806C2D7EC0049654BD5487D8A52'
    '0.8C39' = 'B7E3BB23288C907F5060075BCDD9ACCF9B7BB26ED57AD76BBE3A3404DA76E881'
    '0.8C40' = 'A3E1C4F0E2A5343FE8DD008EB6B77BB967128CD1F2C4B63E8EC2A113901140E7'
    '0.8C41' = 'B592128078E33D30D3971EE1FA81A4BC613229312F1267D1096942A8E749923E'
    '0.8C43' = 'E5E85A95B9B735AF45A8CDDAB4273C9CDCA4868D47C1A17952362BC65D0D5EAC'
    '0.8C45' = '69708C8E191CCA1DA7C6EBD437BF90BE2659A48D9123A2243B02ACDF9ED14385'
    '0.8D' = 'B6C35684C8E6719B61216B709D2E6F6761587B01ECA24F36C3401BF448D9994A'
}

function Get-SupportedGameBuild([string]$ExePath) {
    $hash = (Get-FileHash -LiteralPath $ExePath).Hash
    foreach ($entry in $script:SupportedGameBuilds.GetEnumerator()) {
        if ($entry.Value -eq $hash) { return $entry.Key }
    }
    return $null
}

function Assert-SafePath([string]$Path, [switch]$Directory) {
    $current=[IO.Path]::GetFullPath($Path)
    $expectDirectory=$Directory.IsPresent
    while ($current) {
        try {
            $attributes=[IO.File]::GetAttributes($current)
            if ($attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Reparse point in installation path: $current"
            }
            if ([bool]($attributes -band [IO.FileAttributes]::Directory) -ne $expectDirectory) {
                throw "Unexpected file type: $current"
            }
        } catch [IO.FileNotFoundException], [IO.DirectoryNotFoundException] {
            # A new file or directory may not exist yet. Check its parents.
        }
        $expectDirectory=$true
        $current=[IO.Path]::GetDirectoryName($current)
    }
}

function Open-Installation([string]$Root) {
    if (!$Root -or ![IO.Directory]::Exists($Root)) { throw 'LFS directory not found.' }
    Assert-SafePath $Root -Directory
    $lockPath=Join-Path $Root '.LfsPad-operation.lock'
    Assert-SafePath $lockPath
    $lock=[IO.FileStream]::new($lockPath,[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,
        [IO.FileShare]::None,1,[IO.FileOptions]::DeleteOnClose)
    try {
        foreach ($game in (Get-Process LFS -ErrorAction SilentlyContinue)) {
            if (!$game.Path -or $game.Path -eq (Join-Path $Root 'LFS.exe')) {
                throw 'Close LFS before changing the installation.'
            }
        }
        foreach ($relative in @('LFS.exe','dxgi.dll','LfsPad.ini','cfg.txt',
                'data\script\autoexec.lfs','addons\LfsPad\installation.json')) {
            Assert-SafePath (Join-Path $Root $relative)
        }
        return $lock
    } catch {
        $lock.Dispose()
        throw
    }
}

function Read-Installation([string]$Root, [string]$ManifestPath, [switch]$Migrate) {
    $record=Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json
    if ($record -is [array] -or $record.GameDirectory -ne $Root -or
        $record.InstalledHash -notmatch '^[A-Fa-f0-9]{64}$' -or
        $record.PreviousHash -isnot [string] -or
        ($record.PreviousHash -ne '' -and $record.PreviousHash -notmatch '^[A-Fa-f0-9]{64}$') -or
        $record.ScriptChanged -isnot [bool] -or
        ($null -ne $record.OutSimChanged -and $record.OutSimChanged -isnot [bool])) {
        throw 'Invalid LfsPad installation record.'
    }
    $backup=[IO.Path]::GetFullPath($record.BackupDirectory)
    $backupParent=Join-Path $Root 'addons\LfsPad\backups'
    if ([IO.Path]::GetDirectoryName($backup) -ne $backupParent) { throw 'Unexpected backup location.' }
    Assert-SafePath $backup -Directory
    if (![IO.Directory]::Exists($backup)) { throw 'Installation backup directory is missing.' }
    $record.BackupDirectory=$backup
    if ($record.Loader -ceq 'dxgi') {
        $currentHash=(Get-FileHash -LiteralPath "$Root\dxgi.dll").Hash
        if ($currentHash -ne $record.InstalledHash) {
            throw 'Installed LfsPad does not match the installation record.'
        }
        return @{Record=$record; CurrentHash=$currentHash; Legacy=$false}
    }
    if ($record.PSObject.Properties['Loader']) { throw 'Unknown LfsPad loader in installation record.' }
    $directInput="$Root\dinput8.dll"
    $previous="$Root\LfsPad.previous.dll"
    Assert-SafePath $directInput
    Assert-SafePath $previous
    $previousHash=if ([IO.File]::Exists($previous)) { (Get-FileHash -LiteralPath $previous).Hash } else { '' }
    if ($previousHash -ne $record.PreviousHash) { throw 'The chained DLL changed.' }
    if ($record.PreviousHash) {
        $original=Join-Path $backup 'dinput8.dll'
        Assert-SafePath $original
        if ((Get-FileHash -LiteralPath $original).Hash -ne $record.PreviousHash) {
            throw 'The backed-up DLL changed.'
        }
    }
    $currentHash=if ([IO.File]::Exists($directInput)) { (Get-FileHash -LiteralPath $directInput).Hash } else { '' }
    if ($currentHash -ne $record.InstalledHash -and $currentHash -ne $previousHash) {
        if (!$Migrate -or ($currentHash -and
                [Diagnostics.FileVersionInfo]::GetVersionInfo($directInput).ProductName -cne 'RFS - Live for Speed role-play mod')) {
            throw 'Installed LfsPad does not match the installation record.'
        }
        if ($currentHash) { Assert-Win32Dll $directInput }
    }
    return @{Record=$record; CurrentHash=$currentHash; Legacy=$true}
}

function New-BackupFolder([string]$Root, [string]$Prefix='') {
    $name=$Prefix+(Get-Date -Format yyyyMMdd-HHmmss)+'-'+[guid]::NewGuid().ToString('N')
    $backup=Join-Path $Root "addons\LfsPad\backups\$name"
    Assert-SafePath $backup -Directory
    [IO.Directory]::CreateDirectory($backup).FullName
}

function Remove-OldBackups([string]$Root, [string]$KeepBackupDirectory='', [int]$MaxUpdateBackups=3) {
    $backupsDir=Join-Path $Root 'addons\LfsPad\backups'
    if (![IO.Directory]::Exists($backupsDir)) { return }
    Assert-SafePath $backupsDir -Directory
    $keep=if ($KeepBackupDirectory) { [IO.Path]::GetFullPath($KeepBackupDirectory).TrimEnd('\') } else { '' }
    $entries=@(Get-ChildItem -LiteralPath $backupsDir -Directory | Where-Object {
        !($_.Attributes -band [IO.FileAttributes]::ReparsePoint) -and
        $_.Name -cmatch '^(update|worker|repair)-' -and
        (!$keep -or ![String]::Equals([IO.Path]::GetFullPath($_.FullName).TrimEnd('\'), $keep, [StringComparison]::OrdinalIgnoreCase))
    } | Sort-Object @{Expression={$_.LastWriteTimeUtc}; Descending=$true}, @{Expression={$_.Name}; Descending=$true})
    if ($entries.Count -le $MaxUpdateBackups) { return }
    foreach ($stale in $entries[$MaxUpdateBackups..($entries.Count - 1)]) {
        try {
            Assert-SafePath $stale.FullName -Directory
            Remove-Item -LiteralPath $stale.FullName -Recurse -Force
        } catch { }
    }
}

function Add-UpdateWorkerChanges([string]$Root, [string]$Source, [string]$Backup,
        [Collections.IDictionary]$Changes) {
    if (![IO.File]::Exists((Join-Path $Source 'update.ps1'))) { return }
    $target=Join-Path $Root 'addons\LfsPad\update'
    if ($Source -eq $target) { return }
    Assert-SafePath $target -Directory
    $files='install-common.ps1','install.ps1','update.ps1'
    [IO.Directory]::CreateDirectory($target) | Out-Null
    foreach ($name in $files) {
        $original=Join-Path $Source $name
        Assert-SafePath $original
        $staged=Join-Path $Backup "$name.new"
        [IO.File]::WriteAllBytes($staged, [IO.File]::ReadAllBytes($original))
        $Changes["addons\LfsPad\update\$name"]=$staged
    }
}

function Get-LfsPadGeneralInt([string]$Root, [string]$Key, [int]$Default) {
    $path=Join-Path $Root 'LfsPad.ini'
    Assert-SafePath $path
    $general=$false
    $keyPattern='^[ \t]*'+[regex]::Escape($Key)+'[ \t]*=[ \t]*([+-]?[0-9]+)'
    foreach ($line in ((Read-GameText $path).Text -split '\r?\n')) {
        if ($line -match '^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*\[([^\]]+)\]') {
            if ($general) { break }
            $general=$Matches[1] -eq 'General'
        }
        if ($general -and $line -match $keyPattern) {
            $value=0
            if ([int]::TryParse($Matches[1],[ref]$value)) { return $value }
            return 0
        }
    }
    return $Default
}

function Test-AutoUpdateEnabled([string]$Root) {
    return (Get-LfsPadGeneralInt $Root 'AutoUpdate' 1) -ne 0
}

function Set-InstallationFile([string]$Staged, [string]$Destination) {
    if ([IO.File]::Exists($Destination)) {
        # Replace the directory entry instead of writing through links or an
        # already-open file handle. Keep the replaced file with the backup.
        $backup=Join-Path (Split-Path -Parent $Staged) ([guid]::NewGuid().ToString('N')+'.old')
        [IO.File]::Replace($Staged,$Destination,$backup)
    } else {
        [IO.File]::Move($Staged,$Destination)
    }
}

function Set-InstallationFiles([string]$Root, [string]$Backup,
        [Collections.IDictionary]$Changes, [switch]$NewLoader) {
    $applied=[Collections.Generic.List[string]]::new()
    try {
        foreach ($relative in $Changes.Keys) {
            $destination=Join-Path $Root $relative
            $saved=Join-Path $Backup "before\$relative"
            $staged=$Changes[$relative]
            Assert-SafePath $destination
            if ($NewLoader -and $relative -eq 'dxgi.dll') {
                [IO.File]::Move($staged,$destination)
            } elseif ([IO.File]::Exists($destination)) {
                [IO.Directory]::CreateDirectory((Split-Path -Parent $saved)) | Out-Null
                if ($staged) { [IO.File]::Replace($staged,$destination,$saved) }
                else { [IO.File]::Move($destination,$saved) }
            } elseif ($staged) {
                [IO.File]::Move($staged,$destination)
            } else { continue }
            $applied.Add($relative)
        }
    } catch {
        $applied.Reverse()
        foreach ($relative in $applied) {
            $destination=Join-Path $Root $relative
            $saved=Join-Path $Backup "before\$relative"
            if ([IO.File]::Exists($saved)) { Set-InstallationFile $saved $destination }
            else { [IO.File]::Delete($destination) }
        }
        throw
    }
}

function Read-GameText([string]$Path) {
    # LFS files may use legacy code pages. Latin-1 here is a reversible
    # byte mapping for ASCII edits and preserves all other characters exactly.
    $encoding=[Text.Encoding]::GetEncoding(28591)
    $bytes=if ([IO.File]::Exists($Path)) { [IO.File]::ReadAllBytes($Path) }
    if ($bytes.Length -ge 2 -and $bytes[0] -eq 255 -and $bytes[1] -eq 254) {
        $encoding=[Text.Encoding]::Unicode
    } elseif ($bytes.Length -ge 2 -and $bytes[0] -eq 254 -and $bytes[1] -eq 255) {
        $encoding=[Text.Encoding]::BigEndianUnicode
    }
    $text=if ($bytes.Length) { $encoding.GetString([byte[]]$bytes) } else { '' }
    return @{Text=$text; Encoding=$encoding}
}

function Get-StartupInSimPort([string]$Text) {
    $commands=[regex]::Matches($Text,'(?im)^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*/insim(?=[ \t\r\n]|$)([^\r\n]*)')
    $port=$null
    foreach ($command in $commands) {
        $arguments=$command.Groups[1].Value
        $candidate=0
        if ($arguments -notmatch '^[ \t]*([0-9]+)[ \t]*(?://.*)?$' -or
            ![int]::TryParse($Matches[1],[ref]$candidate) -or $candidate -lt 1 -or $candidate -gt 65535) {
            throw 'Invalid InSim port in autoexec.lfs. Use /insim followed by a port from 1 to 65535.'
        }
        $port=$candidate
    }
    return $port
}

function Set-LfsPadInSimPort([string]$Text, [int]$Port) {
    $line="InSimPort=$Port"
    $eol=if ($Text -match '\r?\n') { $Matches[0] } else { [Environment]::NewLine }
    $general=[regex]::Match($Text,'(?im)^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*\[General\][^\r\n]*(?:\r?\n|$)')
    if (!$general.Success) {
        if ($Port -eq 29999) { return $Text } # The DLL already defaults to 29999.
        if ($Text -and !$Text.EndsWith([string][char]10)) { $Text+=$eol }
        return ($Text+'[General]'+$eol+$line+$eol)
    }
    $offset=$general.Index+$general.Length
    $remaining=$Text.Substring($offset)
    $next=[regex]::Match($remaining,'(?m)^[ \t]*\[')
    $bodyLength=if ($next.Success) { $next.Index } else { $remaining.Length }
    $body=$remaining.Substring(0,$bodyLength)
    $key='(?im)^[ \t]*InSimPort[ \t]*=[^\r\n]*'
    if ($body -match $key) {
        $body=$body -replace $key,$line
    } elseif ($Port -ne 29999) {
        if (!$general.Value.EndsWith([string][char]10)) { $line=$eol+$line }
        $body=$line+$eol+$body
    }
    return ($Text.Substring(0,$offset)+$body+$remaining.Substring($bodyLength))
}

function Enable-DefaultOutSim([string]$Text) {
    if (!$Text -or $Text -notmatch '(?im)^OutSim Mode[ \t]+0[ \t]*(?=\r?$)') {
        return $Text
    }
    $updated=$Text -replace '(?im)^OutSim Mode[ \t]+0[ \t]*(?=\r?$)','OutSim Mode 2'
    $updated=$updated -replace '(?im)^OutSim Delay[ \t]+\d+[ \t]*(?=\r?$)','OutSim Delay 1'
    $updated=$updated -replace '(?im)^OutSim IP(?:[ \t]+0\.0\.0\.0)?[ \t]*(?=\r?$)','OutSim IP 127.0.0.1'
    $updated=$updated -replace '(?im)^OutSim Port[ \t]+0[ \t]*(?=\r?$)','OutSim Port 30001'
    $updated=$updated -replace '(?im)^OutSim Opts[ \t]+0[ \t]*(?=\r?$)','OutSim Opts 1ff'
    return $updated
}

function Disable-OwnedOutSim([string]$Text) {
    if (!$Text) { return $Text }
    return ($Text -replace '(?im)^OutSim Mode[ \t]+2[ \t]*(?=\r?$)','OutSim Mode 0')
}

function Assert-Win32Dll([string]$Path) {
    $file=[IO.File]::OpenRead($Path)
    try {
        $reader=[IO.BinaryReader]::new($file)
        if ($file.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5a4d) { throw 'Package DLL is invalid.' }
        $file.Position=60
        $offset=$reader.ReadInt32()
        if ($offset -lt 64 -or $offset -gt $file.Length-26) { throw 'Package DLL is invalid.' }
        $file.Position=$offset
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x14c) {
            throw 'Package must contain a 32-bit Windows DLL.'
        }
        $file.Position=$offset+22
        if (!($reader.ReadUInt16() -band 0x2000) -or $reader.ReadUInt16() -ne 0x10b) {
            throw 'Package must contain a 32-bit Windows DLL.'
        }
    } finally {
        $file.Dispose()
    }
}

