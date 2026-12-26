# Installs the package for Setup.iss, next to which Setup unpacks this file. Exits with the error code of Windows.

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
Add-Type -AssemblyName System.IO.Compression.FileSystem

try {
    # Leaves out the libraries that Windows already has. Installing one again closes every app that uses it.
    $missing = @(Get-ChildItem "$PSScriptRoot\*" -Include *.appx, *.msix | Where-Object {
        $zip = [IO.Compression.ZipFile]::OpenRead($_.FullName)
        try {
            $reader = New-Object IO.StreamReader $zip.GetEntry('AppxManifest.xml').Open()
            $library = ([xml]$reader.ReadToEnd()).Package.Identity
        }
        finally { $zip.Dispose() }

        -not (Get-AppxPackage $library.Name | Where-Object {
            $_.Architecture -eq $library.ProcessorArchitecture -and [version]$_.Version -ge [version]$library.Version
        })
    } | ForEach-Object FullName)

    # Closes only Foca, if it's running.
    $options = @{ Path = "$PSScriptRoot\Foca.msixbundle"; ForceTargetApplicationShutdown = $true }
    if ($missing) { $options.DependencyPath = $missing }
    Add-AppxPackage @options
}
catch {
    if ([string]$_ -match '0x[0-9A-Fa-f]{8}') { exit [Convert]::ToInt32($Matches[0], 16) }
    exit 1
}
