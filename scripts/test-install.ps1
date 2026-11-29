param(
    [Parameter(Mandatory = $true)] [string]$Archive,
    [Parameter(Mandatory = $true)] [string]$Checksums,
    [string]$TempRoot = $env:TEMP
)

$ErrorActionPreference = 'Stop'
$archiveFile = (Get-Item -LiteralPath $Archive).FullName
$checksumFile = (Get-Item -LiteralPath $Checksums).FullName
$assetName = [IO.Path]::GetFileName($archiveFile)
if ($assetName -cnotmatch '^angelscript-cli-([0-9]+\.[0-9]+\.[0-9]+)-windows-(x64|x86)\.zip$') {
    throw 'Pass the packaged Windows x64 or x86 archive.'
}
$expectedVersion = $Matches[1]
$archiveArch = $Matches[2]
$installer = Join-Path $PSScriptRoot 'install.ps1'
$id = 'AngelScriptCliInstallTest-' + [Guid]::NewGuid().ToString('N')
$root = Join-Path (Get-Item -LiteralPath $TempRoot).FullName $id
[void][IO.Directory]::CreateDirectory($root)
$install = Join-Path $root 'test install'
$exe = Join-Path $install 'angelscript.exe'
$aliases = @('asc.exe', 'angelscript-cli.exe')
$keyName = "Software\$id"
$savedOverride = $env:ANGELSCRIPT_CLI_TEST_PATH_KEY
$savedVersion = $env:ANGELSCRIPT_CLI_VERSION
$savedInstallDir = $env:ANGELSCRIPT_CLI_INSTALL_DIR
$savedArch = $env:ANGELSCRIPT_CLI_ARCH
$original = '%LOCALAPPDATA%\existing;C:\Tools'
$kind = [Microsoft.Win32.RegistryValueKind]::ExpandString
$reg = $null

function Assert-Path([string]$Expected) {
    if ($reg.GetValue('Path', $null, 'DoNotExpandEnvironmentNames') -cne $Expected -or $reg.GetValueKind('Path') -ne $kind) {
        throw "Unexpected isolated registry Path. Expected $Expected with type $kind."
    }
}

function Assert-Version {
    foreach ($candidate in @($exe) + @($aliases | ForEach-Object { Join-Path $install $_ })) {
        $output = & $candidate --version
        if ($LASTEXITCODE -ne 0 -or $output -notmatch ('^angelscript ' + [regex]::Escape($expectedVersion) + '(?:\s|$)')) {
            throw "Unexpected installed version from ${candidate}: $output"
        }
    }
}

try {
    $reg = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($keyName)
    $reg.SetValue('Path', $original, $kind)
    $env:ANGELSCRIPT_CLI_TEST_PATH_KEY = "HKCU:\$keyName"

    & $installer -Archive $archiveFile -InstallDir $install -NoPath
    Assert-Version
    Assert-Path $original
    & $installer -Uninstall -InstallDir $install -NoPath
    if (Test-Path -LiteralPath $install) { throw 'Install directory still exists after -NoPath uninstall.' }
    Assert-Path $original

    1..2 | ForEach-Object {
        & $installer -Archive $archiveFile -Checksums $checksumFile -InstallDir $install
        Assert-Version
        Assert-Path "$original;$install"
    }

    # The user's addons survive an upgrade.
    $keptFile = Join-Path $install 'addons\sample\addon.json'
    [void][IO.Directory]::CreateDirectory((Split-Path $keptFile))
    Set-Content -LiteralPath $keptFile -Value 'keep'
    & $installer -Archive $archiveFile -Checksums $checksumFile -InstallDir $install
    if (-not (Test-Path -LiteralPath $keptFile)) { throw 'An upgrade removed the addons folder.' }
    Assert-Version

    $badChecksums = Join-Path $root 'bad-checksums'
    Set-Content -LiteralPath $badChecksums -Encoding Ascii -Value (('0' * 64) + "  $assetName")
    $rejected = $false
    try {
        & $installer -Archive $archiveFile -Checksums $badChecksums -InstallDir $install
    } catch {
        if ($_ -notmatch 'SHA-256 mismatch') { throw }
        $rejected = $true
    }
    if (-not $rejected) { throw 'Installer accepted an incorrect SHA-256.' }
    Assert-Version
    Assert-Path "$original;$install"

    # Substitute local release assets for network requests and exercise the documented iex invocation.
    & $installer -Uninstall -InstallDir $install
    Assert-Path $original
    & {
        function Invoke-WebRequest($Uri, $OutFile, [switch]$UseBasicParsing) {
            $base = 'https://github.com/angelscript-tools/angelscript-cli/releases/latest/download'
            if ($Uri -ceq "$base/SHA256SUMS") {
                Copy-Item -LiteralPath $checksumFile -Destination $OutFile
            } elseif ($Uri -ceq "$base/$assetName") {
                Copy-Item -LiteralPath $archiveFile -Destination $OutFile
            } else {
                throw "Unexpected download URL: $Uri"
            }
        }
        $env:ANGELSCRIPT_CLI_ARCH = $archiveArch
        $env:ANGELSCRIPT_CLI_VERSION = 'latest'
        $env:ANGELSCRIPT_CLI_INSTALL_DIR = $install
        Get-Content -LiteralPath $installer -Raw | Invoke-Expression
    }
    Assert-Version
    Assert-Path "$original;$install"

    1..2 | ForEach-Object {
        & $installer -Uninstall -InstallDir $install
        if (Test-Path -LiteralPath $install) { throw 'Install directory still exists after uninstall.' }
        Assert-Path $original
    }
    # The install is listed in the uninstall key with its remover, and -Uninstall deletes the entry.
    $uninstallName = "$keyName\Uninstall\angelscript-cli"
    & $installer -Archive $archiveFile -Checksums $checksumFile -InstallDir $install
    $entry = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($uninstallName)
    if (-not $entry) { throw 'The install did not write its uninstall entry.' }
    try {
        if ($entry.GetValue('InstallLocation') -cne $install -or $entry.GetValue('DisplayVersion') -cne $expectedVersion) {
            throw 'The uninstall entry does not describe the install.'
        }
    } finally {
        $entry.Dispose()
    }
    if (-not (Test-Path -LiteralPath (Join-Path $install 'uninstall.ps1'))) { throw 'The install did not write uninstall.ps1.' }

    # -RemoveOthers takes another copy found in PATH out of the user's PATH.
    $other = Join-Path $root 'other copy'
    [void][IO.Directory]::CreateDirectory($other)
    Copy-Item -LiteralPath $exe -Destination (Join-Path $other 'asc.exe')
    $reg.SetValue('Path', "$original;$other", $kind)
    $savedPath = $env:Path
    $env:Path = "$other;$savedPath"
    try {
        & $installer -Archive $archiveFile -Checksums $checksumFile -InstallDir $install -RemoveOthers
    } finally {
        $env:Path = $savedPath
    }
    Assert-Path "$original;$install"

    & $installer -Uninstall -InstallDir $install
    if ([Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($uninstallName)) { throw 'The uninstall entry survived -Uninstall.' }
    Assert-Path $original
    Write-Output 'Offline Windows installer test passed.'
} finally {
    $env:ANGELSCRIPT_CLI_TEST_PATH_KEY = $savedOverride
    $env:ANGELSCRIPT_CLI_VERSION = $savedVersion
    $env:ANGELSCRIPT_CLI_INSTALL_DIR = $savedInstallDir
    $env:ANGELSCRIPT_CLI_ARCH = $savedArch
    if ($reg) {
        $reg.Dispose()
        [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($keyName)
    }
    Remove-Item -LiteralPath $root -Recurse -Force
}
