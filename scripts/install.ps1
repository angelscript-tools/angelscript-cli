param(
    [string]$Version = $env:ANGELSCRIPT_CLI_VERSION,
    [string]$Engine = $env:ANGELSCRIPT_ENGINE_VERSION,
    [switch]$Jit = [bool]$env:ANGELSCRIPT_CLI_JIT,
    [string]$Archive,
    [string]$Checksums,
    [string]$InstallDir = $env:ANGELSCRIPT_CLI_INSTALL_DIR,
    [ValidateSet('', 'x64', 'x86')][string]$TargetArch = $env:ANGELSCRIPT_CLI_ARCH,
    [switch]$NoPath,
    [switch]$Uninstall,
    [switch]$RemoveOthers = [bool]$env:ANGELSCRIPT_CLI_REMOVE_OTHERS
)

# Keep preferences and helper functions local when the script is piped to iex.
& {
    $ErrorActionPreference = 'Stop'

    function Get-ComparablePath([string]$Path) {
        [Environment]::ExpandEnvironmentVariables($Path.Trim().Trim('"')).Replace('/', '\').TrimEnd('\')
    }

    function Update-UserPath([string]$Directory, [bool]$Remove) {
        $keyName = 'Environment'
        $override = $env:ANGELSCRIPT_CLI_TEST_PATH_KEY
        if ($override) {
            if ($override -notmatch '^HKCU:\\Software\\.+$') {
                throw 'ANGELSCRIPT_CLI_TEST_PATH_KEY must be a key below HKCU:\Software.'
            }
            $keyName = $override.Substring(6)
        }
        $key = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($keyName, $true)
        if (-not $key) {
            if ($override) { throw "Test registry key does not exist: $override" }
            if ($Remove) { return }
            $key = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($keyName)
        }
        try {
            $kind = [Microsoft.Win32.RegistryValueKind]::ExpandString
            $current = $key.GetValue('Path', $null, 'DoNotExpandEnvironmentNames')
            if ($null -ne $current) {
                $kind = $key.GetValueKind('Path')
                if ($kind -notin @('String', 'ExpandString')) {
                    throw "Unexpected registry type for the user Path: $kind"
                }
            }
            $target = Get-ComparablePath $Directory
            $entries = @()
            if ($current) { $entries = $current.Split(';') }
            $remaining = @($entries | Where-Object { (Get-ComparablePath $_) -ne $target })
            $found = $entries.Count -ne $remaining.Count
            if ($Remove -and $found) {
                $key.SetValue('Path', ($remaining -join ';'), $kind)
            } elseif (-not $Remove -and -not $found) {
                $key.SetValue('Path', (($entries + $Directory) -join ';'), $kind)
            } else {
                return
            }
        } finally {
            $key.Dispose()
        }

        if ($override) { return }
        if (-not ('AngelScriptCli.EnvironmentChange' -as [type])) {
            Add-Type -Namespace AngelScriptCli -Name EnvironmentChange -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
public static extern System.IntPtr SendMessageTimeout(
    System.IntPtr window, uint message, System.UIntPtr wParam, string lParam,
    uint flags, uint timeout, out System.UIntPtr result);
'@
        }
        $result = [UIntPtr]::Zero
        [void][AngelScriptCli.EnvironmentChange]::SendMessageTimeout(
            [IntPtr]0xffff, 0x1a, [UIntPtr]::Zero, 'Environment', 2, 2000, [ref]$result)
    }

    function Get-ListedHash([string[]]$Lines, [string]$AssetName) {
        $hashes = @(foreach ($line in $Lines) {
            if ($line -cmatch '^([a-fA-F0-9]{64})  (.+)$' -and $Matches[2] -ceq $AssetName) {
                $Matches[1]
            }
        })
        if ($hashes.Count -ne 1) { throw "Expected one SHA-256 entry for $AssetName in SHA256SUMS." }
        $hashes[0]
    }

    function Save-ReleaseFile([string]$Url, [string]$Destination) {
        $protocol = [Net.ServicePointManager]::SecurityProtocol
        try {
            [Net.ServicePointManager]::SecurityProtocol = $protocol -bor [Net.SecurityProtocolType]::Tls12
            $ProgressPreference = 'SilentlyContinue'
            Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile $Destination
        } finally {
            [Net.ServicePointManager]::SecurityProtocol = $protocol
        }
    }

    function Get-InstalledVersion([string]$Directory) {
        $output = & (Join-Path $Directory 'angelscript.exe') --version
        if ($LASTEXITCODE -ne 0 -or $output -notmatch '^angelscript [0-9]+\.[0-9]+\.[0-9]+(?:\s|$)') {
            throw 'The executable did not report a valid angelscript version.'
        }
        $output
    }

    function Get-UninstallKeyName {
        $override = $env:ANGELSCRIPT_CLI_TEST_PATH_KEY
        if ($override) { return $override.Substring(6) + '\Uninstall\angelscript-cli' }
        'Software\Microsoft\Windows\CurrentVersion\Uninstall\angelscript-cli'
    }

    # Lists the Settings > Apps entry and writes the script that removes this install, so that a later setup or
    # this script with -RemoveOthers can find it and take it away.
    function Register-Uninstall([string]$Directory, [string]$VersionText) {
        $remover = @'
$ErrorActionPreference = 'Stop'
$dir = $PSScriptRoot
$env = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Environment', $true)
if ($env) {
    try {
        $current = $env.GetValue('Path', $null, 'DoNotExpandEnvironmentNames')
        if ($current) {
            $kept = @($current.Split(';') | Where-Object {
                $_ -and ([Environment]::ExpandEnvironmentVariables($_.Trim().Trim('"')).Replace('/', '\').TrimEnd('\') -ne $dir.TrimEnd('\'))
            })
            $env.SetValue('Path', ($kept -join ';'), $env.GetValueKind('Path'))
        }
    } finally { $env.Dispose() }
}
[Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree('Software\Microsoft\Windows\CurrentVersion\Uninstall\angelscript-cli', $false)
foreach ($name in 'asc.exe', 'angelscript.exe', 'angelscript-cli.exe', 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'README.md') {
    Remove-Item -LiteralPath (Join-Path $dir $name) -Force -ErrorAction SilentlyContinue
}
Start-Process -WindowStyle Hidden -FilePath cmd.exe -ArgumentList '/c', "ping -n 3 127.0.0.1 >nul & rmdir /s /q `"$dir`""
'@
        $scriptPath = Join-Path $Directory 'uninstall.ps1'
        Set-Content -LiteralPath $scriptPath -Value $remover -Encoding UTF8
        $key = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey((Get-UninstallKeyName))
        try {
            $command = 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "' + $scriptPath + '"'
            $key.SetValue('DisplayName', "AngelScript $VersionText")
            $key.SetValue('DisplayVersion', $VersionText)
            $key.SetValue('Publisher', 'angelscript-tools')
            $key.SetValue('InstallLocation', $Directory)
            $key.SetValue('UninstallString', $command)
            $key.SetValue('QuietUninstallString', $command)
            $key.SetValue('NoModify', 1, [Microsoft.Win32.RegistryValueKind]::DWord)
            $key.SetValue('NoRepair', 1, [Microsoft.Win32.RegistryValueKind]::DWord)
        } finally {
            $key.Dispose()
        }
    }

    # Folders in the user and process PATH, other than $Directory, that hold an angelscript executable.
    function Get-OtherInstalls([string]$Directory) {
        $here = Get-ComparablePath $Directory
        if ($env:ANGELSCRIPT_CLI_TEST_PATH_KEY) {
            # A test run looks only at its isolated registry key, never at the machine's real installs.
            $key = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($env:ANGELSCRIPT_CLI_TEST_PATH_KEY.Substring(6))
            $searched = if ($key) { try { [string]$key.GetValue('Path', '') } finally { $key.Dispose() } } else { '' }
        } else {
            $searched = [Environment]::GetEnvironmentVariable('Path', 'User') + ';' + $env:Path
        }
        @($searched.Split(';') | Where-Object { $_ } | ForEach-Object { Get-ComparablePath $_ } |
            Where-Object { $_ -ne $here } | Select-Object -Unique |
            Where-Object { (Test-Path -LiteralPath (Join-Path $_ 'asc.exe')) -or (Test-Path -LiteralPath (Join-Path $_ 'angelscript.exe')) })
    }

    # Runs the other copy's own uninstaller (Inno Setup or this script's). A copy with neither only loses its PATH entry.
    function Remove-OtherInstall([string]$Directory) {
        $setup = Join-Path $Directory 'unins000.exe'
        $remover = Join-Path $Directory 'uninstall.ps1'
        if (Test-Path -LiteralPath $setup) {
            Start-Process -FilePath $setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait
        } elseif (Test-Path -LiteralPath $remover) {
            & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $remover
        }
        Update-UserPath $Directory $true
    }

    if ($Engine -and $Engine -cnotmatch '^[0-9]+\.[0-9]+\.[0-9]+$') {
        throw 'The engine must be an AngelScript version such as 2.35.1.'
    }
    # One AngelScript release is installed at a time, like Python: -Engine and -Jit choose which build replaces the
    # installed one (same folder, same commands).
    if (-not $InstallDir) { $InstallDir = Join-Path $env:LOCALAPPDATA 'Programs\angelscript-cli' }
    $InstallDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($InstallDir)
    $InstallDir = $InstallDir.TrimEnd('\', '/')
    $parent = [IO.Path]::GetDirectoryName($InstallDir)
    if (-not $parent -or $InstallDir.Contains(';')) { throw 'Choose an install directory below the drive root with no semicolons.' }

    $packageFiles = @('angelscript.exe', 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'README.md')
    $aliasFiles = @('asc.exe', 'angelscript-cli.exe')
    $generatedFiles = @('uninstall.ps1')
    $existing = Get-Item -LiteralPath $InstallDir -Force -ErrorAction SilentlyContinue
    if ($existing) {
        if (-not $existing.PSIsContainer -or ($existing.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "The install path must be a regular directory: $InstallDir"
        }
        $contents = @(Get-ChildItem -LiteralPath $InstallDir -Force)
        $unknown = @($contents | Where-Object {
            # `addons` is the user's folder of native addons: it is not ours to refuse, and an upgrade keeps it.
            ($_.PSIsContainer -and $_.Name -cne 'addons') -or (-not $_.PSIsContainer -and $_.Name -cnotin $packageFiles -and $_.Name -cnotin $aliasFiles -and $_.Name -cnotin $generatedFiles) -or ($_.Attributes -band [IO.FileAttributes]::ReparsePoint)
        })
        if ($unknown.Count) { throw "The install directory contains files owned by something else: $InstallDir" }
    }
    if ($Uninstall) {
        if ($existing) { Remove-Item -LiteralPath $InstallDir -Recurse -Force }
        if (-not $NoPath) { Update-UserPath $InstallDir $true }
        [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree((Get-UninstallKeyName), $false)
        Write-Output 'Uninstalled angelscript. Open a new terminal to pick up the PATH change.'
        return
    }

    $arch = $env:PROCESSOR_ARCHITEW6432
    if (-not $arch) { $arch = $env:PROCESSOR_ARCHITECTURE }
    if (-not $TargetArch -and $arch -eq 'ARM64') { throw 'No Windows arm64 build of angelscript-cli exists yet.' }
    $platform = if ($TargetArch) { $TargetArch } else { switch ($arch) { 'AMD64' { 'x64' } 'x86' { 'x86' } default { throw "Unsupported Windows architecture: $arch. The available builds are x64 and x86." } } }
    if (-not $Version) { $Version = 'latest' }
    if ($Version -cne 'latest' -and $Version -cnotmatch '^[0-9]+\.[0-9]+\.[0-9]+$') {
        throw 'Version must be x.y.z or latest.'
    }

    [void][IO.Directory]::CreateDirectory($parent)
    $work = Join-Path $parent ('.angelscript-cli-' + [Guid]::NewGuid().ToString('N'))
    $stage = Join-Path $work 'stage'
    $backup = Join-Path $work 'previous'
    $keepBackup = $false
    [void][IO.Directory]::CreateDirectory($work)
    try {
        if ($Archive) {
            $zipPath = (Get-Item -LiteralPath $Archive).FullName
            $asset = [IO.Path]::GetFileName($zipPath)
            if (-not $Checksums) { Write-Output 'Local archive supplied without SHA256SUMS. Skipping checksum verification.' }
        } else {
            $base = 'https://github.com/angelscript-tools/angelscript-cli/releases'
            if ($Version -eq 'latest') { $base += '/latest/download' } else { $base += "/download/v$Version" }
            if (-not $Checksums) {
                $Checksums = Join-Path $work 'SHA256SUMS'
                Save-ReleaseFile "$base/SHA256SUMS" $Checksums
            }
            if ($Version -eq 'latest') {
                $assets = @(foreach ($line in (Get-Content -LiteralPath $Checksums)) {
                    if ($line -cmatch ('^[a-fA-F0-9]{64}  (angelscript-cli-[0-9]+\.[0-9]+\.[0-9]+-windows-' + $platform + '\.zip)$')) {
                        $Matches[1]
                    }
                })
                if ($assets.Count -ne 1) { throw "Expected one Windows $platform asset in the latest release SHA256SUMS." }
                $asset = $assets[0]
            } else {
                $asset = "angelscript-cli-$Version-windows-$platform.zip"
            }
            if ($Engine -or $Jit) {
                # Builds against a given release are listed as angelscript-cli-<cli>-as<engine>[-jit]-windows-<arch>.zip.
                # With -Jit alone, the newest release that has a JIT build is used.
                $engineName = if ($Engine) { [regex]::Escape($Engine) } else { '[0-9]+\.[0-9]+\.[0-9]+' }
                $jitName = if ($Jit) { '-jit' } else { '' }
                $engineAssets = @(foreach ($line in (Get-Content -LiteralPath $Checksums)) {
                    if ($line -cmatch ('^[a-fA-F0-9]{64}  (angelscript-cli-[0-9]+\.[0-9]+\.[0-9]+-as(' + $engineName + ')' + $jitName + '-windows-' + $platform + '\.zip)$')) {
                        [pscustomobject]@{ Name = $Matches[1]; Engine = [version]$Matches[2] }
                    }
                })
                $asset = if ($engineAssets.Count) { ($engineAssets | Sort-Object Engine -Descending | Select-Object -First 1).Name } else { '' }
                if (-not $asset) {
                    $wanted = if ($Engine) { "AngelScript $Engine" } else { 'AngelScript' }
                    if ($Jit) {
                        $wanted += ' with the JIT'
                        $hint = 'Build it from source with: python scripts/build-engine.py <version> --jit (the JIT needs AngelScript 2.33 or later and a 64-bit system).'
                    } else {
                        $hint = "Build it from source with: python scripts/build-engine.py $Engine"
                    }
                    throw "No prebuilt build of $wanted for Windows $platform in this release. $hint"
                }
            }
            $zipPath = Join-Path $work $asset
            Save-ReleaseFile "$base/$asset" $zipPath
        }
        if ($Checksums) {
            $expected = Get-ListedHash (Get-Content -LiteralPath $Checksums) $asset
            if ((Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash -ne $expected) {
                throw "SHA-256 mismatch for $asset."
            }
        }

        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $zip = [IO.Compression.ZipFile]::OpenRead($zipPath)
        try {
            $names = @($zip.Entries | ForEach-Object { $_.FullName })
            $missing = @($packageFiles | Where-Object { $_ -cnotin $names })
            if ($names.Count -ne $packageFiles.Count -or $missing.Count) {
                throw "Unexpected files in $asset. Expected $($packageFiles -join ', ') at the archive root."
            }
        } finally {
            $zip.Dispose()
        }
        [IO.Compression.ZipFile]::ExtractToDirectory($zipPath, $stage)
        $null = Get-InstalledVersion $stage

        $keptAddons = Join-Path $InstallDir 'addons'
        if ($existing -and (Test-Path -LiteralPath $keptAddons -PathType Container)) {
            Copy-Item -LiteralPath $keptAddons -Destination (Join-Path $stage 'addons') -Recurse
        }
        if ($existing) { [IO.Directory]::Move($InstallDir, $backup) }
        try {
            [IO.Directory]::Move($stage, $InstallDir)
        } catch {
            if ($existing) {
                $keepBackup = $true
                [IO.Directory]::Move($backup, $InstallDir)
                $keepBackup = $false
            }
            throw
        }
        foreach ($alias in $aliasFiles) {
            Copy-Item -LiteralPath (Join-Path $InstallDir 'angelscript.exe') -Destination (Join-Path $InstallDir $alias)
        }
        if (-not $NoPath) { Update-UserPath $InstallDir $false }
        $installed = Get-InstalledVersion $InstallDir
        Register-Uninstall $InstallDir ($installed -replace '^angelscript ([0-9.]+).*$', '$1')
        if (-not $NoPath) {
            # An older copy elsewhere in PATH (for example from a previous setup) can hide this one.
            foreach ($dir in (Get-OtherInstalls $InstallDir)) {
                if ($RemoveOthers) {
                    Remove-OtherInstall $dir
                    Write-Output "Removed another AngelScript copy: $dir"
                    continue
                }
                Write-Warning "Another AngelScript copy is in PATH: $dir. It can take precedence over this install."
                Write-Warning 'Run the script again with -RemoveOthers (or set ANGELSCRIPT_CLI_REMOVE_OTHERS=1 before piping it to iex) to remove it.'
            }
        }
        Write-Output 'Open a new terminal to pick up the PATH change.'
    } finally {
        if ($keepBackup) {
            Write-Warning "The previous installation could not be restored. It is at $backup."
        } else {
            Remove-Item -LiteralPath $work -Recurse -Force
        }
    }
}
