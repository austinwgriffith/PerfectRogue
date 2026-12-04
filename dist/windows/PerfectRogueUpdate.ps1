param(
    [Parameter(Mandatory = $true)] [ValidateSet('Check','Download','Install')] [string] $Action,
    [Parameter(Mandatory = $true)] [string] $Work,
    [Parameter(Mandatory = $true)] [string] $Game,
    [Parameter(Mandatory = $true)] [int] $GamePid,
    [int] $Build
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$repo = 'austinwgriffith/PerfectRogue'
$asset = 'PerfectRogue-Windows-x86_64.zip'
$headers = @{ 'User-Agent' = 'PerfectRogue-Updater'; Accept = 'application/vnd.github+json' }
$stage = Join-Path $Work 'package'
$install = Split-Path -LiteralPath $Game
$status = Join-Path $Work 'result.txt'

function Get-ManagedPath([string] $Name) {
    $Name = $Name.Replace('\', '/')
    # The archive owns these paths. Personal ROMs, saves, configs and mods stay in place.
    $bundledFont = $Name -match '^mods/HD Text/(?:bottomup\.txt|(?:fonthandelgothic(?:sm|md|xs|lg)|fontnumeric)/(?:outlines/)?[0-9a-f]{2}\.png)$'
    if (!$bundledFont -and $Name -notmatch '^(?:pd\.x86_64\.exe|[^/]+\.dll|PerfectRogueUpdate\.ps1|README\.md|PLAYER_GUIDE\.txt|LICENSE|data/PUT_YOUR_ROM_HERE\.txt|data/sounds/scream\.wav|data/spawns/stage_[0-9a-f]{2}/Default\.txt|data/builtin-female-heads/(?:11_05a[9ab]|12_0d(?:3f|40|41)|13_05e[cde])\.bin)$') {
        return $null
    }

    foreach ($part in $Name.Split('/')) {
        if (!$part -or $part -eq '.' -or $part -eq '..' -or $part -match '[:*?"<>|\\\x00-\x1f]|[. ]$|^(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$)') {
            throw "Invalid path in release: $Name"
        }
    }
    return $Name.Replace('/', [IO.Path]::DirectorySeparatorChar)
}

function Assert-NoLinks([string] $Path) {
    while ($Path) {
        if (Test-Path -LiteralPath $Path) {
            $item = Get-Item -LiteralPath $Path -Force
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Update path is a link: $Path"
            }
        }
        $Path = Split-Path -Path $Path -Parent
    }
}

# Replace the directory entry instead of writing through an existing file.
# A hard link to a player's copy elsewhere retains the original contents.
function Set-InstalledFile([string] $Source, [string] $Target) {
    Assert-NoLinks $Target
    $parent = Split-Path -LiteralPath $Target
    [IO.Directory]::CreateDirectory($parent) | Out-Null
    $swap = Join-Path $parent ('.rogue-update-' + [guid]::NewGuid().ToString('N'))
    $old = $swap + '.old'
    try {
        [IO.File]::Copy($Source, $swap, $false)
        if (Test-Path -LiteralPath $Target) {
            [IO.File]::Replace($swap, $Target, $old)
        } else {
            [IO.File]::Move($swap, $Target)
        }
    } finally {
        Remove-Item -LiteralPath $swap, $old -Force -ErrorAction SilentlyContinue
    }
}

function Start-Game {
    $originalArgs = [IO.File]::ReadAllText((Join-Path $Work 'arguments.txt'), [Text.Encoding]::Unicode)
    $launch = @{ FilePath = $Game; WorkingDirectory = (Get-Location).Path }
    if ($originalArgs.Trim()) { $launch.ArgumentList = $originalArgs }
    Start-Process @launch
}

try {
    if ($Action -eq 'Check') {
        $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/releases/latest" -Headers $headers -TimeoutSec 20
        if ($release.tag_name -notmatch '^build-([1-9][0-9]{0,8})$') {
            throw 'The latest release does not have a supported build number.'
        }
        $latest = [int] $Matches[1]
        $names = @($release.assets | ForEach-Object { $_.name })
        $hasPackage = [int](($names -contains $asset) -and ($names -contains 'SHA256SUMS.txt'))
        [IO.File]::WriteAllText($status, "$latest $hasPackage")
    } elseif ($Action -eq 'Download') {
        if ($Build -lt 1) { throw 'Invalid release number.' }
        $base = "https://github.com/$repo/releases/download/build-$Build"
        $archive = Join-Path $Work $asset
        $checksums = (Invoke-WebRequest -Uri "$base/SHA256SUMS.txt" -UseBasicParsing -TimeoutSec 25).Content
        if ($checksums -is [byte[]]) {
            $checksums = [Text.Encoding]::UTF8.GetString($checksums)
        }
        $pattern = '(?im)^([a-f0-9]{64})[ \t]+\*?' + [regex]::Escape($asset) + '\r?$'
        $entries = [regex]::Matches($checksums, $pattern)
        if ($entries.Count -ne 1) { throw 'The Windows package checksum is missing or ambiguous.' }
        Invoke-WebRequest -Uri "$base/$asset" -UseBasicParsing -TimeoutSec 300 -OutFile $archive
        $sha256 = [Security.Cryptography.SHA256]::Create()
        try {
            $stream = [IO.File]::OpenRead($archive)
            try {
                $hash = [BitConverter]::ToString($sha256.ComputeHash($stream)).Replace('-', '')
            } finally {
                $stream.Dispose()
            }
        } finally {
            $sha256.Dispose()
        }
        if ($hash -ne $entries[0].Groups[1].Value) {
            throw 'The update download did not match its SHA-256 checksum.'
        }

        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
        [IO.Directory]::CreateDirectory($stage) | Out-Null
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $zip = [IO.Compression.ZipFile]::OpenRead($archive)
        try {
            $total = 0L
            foreach ($entry in $zip.Entries) {
                if (!$entry.Name) { continue }
                $relative = Get-ManagedPath $entry.FullName
                if (!$relative) { continue }
                $total += $entry.Length
                if ($total -gt 2GB) { throw 'The unpacked update is too large.' }
                $target = Join-Path $stage $relative
                [IO.Directory]::CreateDirectory((Split-Path -LiteralPath $target)) | Out-Null
                [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $false)
            }
        } finally {
            $zip.Dispose()
        }

        if (!(Test-Path -LiteralPath (Join-Path $stage 'pd.x86_64.exe') -PathType Leaf)) {
            throw 'The update does not contain the game executable.'
        }
        Remove-Item -LiteralPath $archive
        [IO.File]::WriteAllText($status, 'ready')
    } else {
        # Wait for the game's normal shutdown to finish saving and release its EXE and DLLs.
        $running = Get-Process -Id $GamePid -ErrorAction SilentlyContinue
        if ($running -and !$running.WaitForExit(30000)) { throw 'The game did not close in time.' }

        $backup = Join-Path $Work 'backup'
        $installed = [Collections.Generic.List[object]]::new()
        try {
            if (!(Test-Path -LiteralPath (Join-Path $stage 'pd.x86_64.exe') -PathType Leaf)) { throw 'The staged update is missing.' }
            Assert-NoLinks $install
            $files = @(Get-ChildItem -LiteralPath $stage -File -Recurse)
            $installedFont = Join-Path $install 'mods/HD Text'
            $preserveFont = Test-Path -LiteralPath $installedFont
            foreach ($file in $files) {
                $name = $file.FullName.Substring($stage.Length + 1).Replace('\', '/')
                $relative = Get-ManagedPath $name
                if (!$relative -or ($preserveFont -and $name.StartsWith('mods/HD Text/', [StringComparison]::OrdinalIgnoreCase))) { continue }
                $target = if ($name -eq 'pd.x86_64.exe') { $Game } else { Join-Path $install $relative }
                Assert-NoLinks $target
                $saved = $null
                if (Test-Path -LiteralPath $target) {
                    if (!(Test-Path -LiteralPath $target -PathType Leaf)) { throw "A folder occupies $target" }
                    if ((Get-Item -LiteralPath $target -Force).IsReadOnly) { throw "This file is read-only: $target" }
                    $saved = Join-Path $backup $relative
                    [IO.Directory]::CreateDirectory((Split-Path -LiteralPath $saved)) | Out-Null
                    [IO.File]::Copy($target, $saved, $false)
                }
                Set-InstalledFile $file.FullName $target
                $installed.Add(@{ Target = $target; Backup = $saved })
            }
            Start-Game
        } catch {
            $installError = $_
            $restoreFailures = @()
            for ($i = $installed.Count - 1; $i -ge 0; $i--) {
                $file = $installed[$i]
                try {
                    if ($file.Backup) {
                        Set-InstalledFile $file.Backup $file.Target
                    } else {
                        [IO.File]::Delete($file.Target)
                    }
                } catch {
                    $restoreFailures += $file.Target
                }
            }
            if ($restoreFailures) {
                throw "Install failed and these files could not be restored: $($restoreFailures -join ', ')"
            }
            Start-Game
            throw $installError
        }
        Remove-Item -LiteralPath $Work -Recurse -Force -ErrorAction SilentlyContinue
    }
} catch {
    [IO.File]::WriteAllText((Join-Path $Work 'error.txt'), $_.Exception.Message)
    if ($Action -eq 'Install') {
        Add-Type -AssemblyName System.Windows.Forms
        [void][Windows.Forms.MessageBox]::Show($_.Exception.Message + "`n`nUpdate files: $Work", 'Perfect Rogue update failed')
    }
    exit 1
}
