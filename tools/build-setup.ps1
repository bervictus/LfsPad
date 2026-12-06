$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$buildRoot=Join-Path $projectRoot 'build'
$generatedBuilds=Join-Path $buildRoot 'LfsPadSupportedBuilds.cs'
& "$PSScriptRoot\sync-builds.ps1" -CSharpOutput $generatedBuilds -VerifyOnly
$versionLine=Select-String -LiteralPath "$buildRoot\CMakeCache.txt" -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(\d+\.\d+\.\d+(?:\.\d+)?)$'
if (!$versionLine) { throw 'Run tools/build.ps1 before building the installer.' }
$version=$versionLine.Matches[0].Groups[1].Value
$artifactRoot=Join-Path $projectRoot 'artifacts'
$payloadRoot=Join-Path $artifactRoot "LfsPad-$version-rfs"
$compiler=Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe'
if (!(Test-Path -LiteralPath $compiler)) { throw 'The .NET Framework C# compiler is missing.' }

$resources=@(
    @{File='dxgi.dll'; Name='dxgi.dll'},
    @{File='LfsPad.ini'; Name='LfsPad.ini'},
    @{File='tools\install-common.ps1'; Name='install-common.ps1'},
    @{File='tools\install.ps1'; Name='install.ps1'},
    @{File='tools\uninstall.ps1'; Name='uninstall.ps1'},
    @{File='tools\update.ps1'; Name='update.ps1'},
    @{File='Dear-ImGui-LICENSE.txt'; Name='Dear-ImGui-LICENSE.txt'},
    @{File='SDL-LICENSE.txt'; Name='SDL-LICENSE.txt'},
    @{File='SDL-HIDAPI-LICENSE.txt'; Name='SDL-HIDAPI-LICENSE.txt'}
)
$resourceFlags=foreach ($resource in $resources) {
    $path=Join-Path $payloadRoot $resource.File
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing package file: $path" }
    "/resource:$path,$($resource.Name)"
}
$dllHash=(Get-FileHash -LiteralPath "$payloadRoot\dxgi.dll").Hash
if ($dllHash -ne (Get-FileHash -LiteralPath "$buildRoot\dxgi.dll").Hash) {
    throw 'The package DLL differs from the current build. Run tools/package.ps1 first.'
}

$assemblyVersion=if ($version.Split('.').Count -ge 4) { $version } else { "$version.0" }
$versionSource=Join-Path $buildRoot 'LfsPadSetupVersion.cs'
@"
using System.Reflection;
[assembly: AssemblyTitle("LfsPad Setup")]
[assembly: AssemblyProduct("LfsPad")]
[assembly: AssemblyVersion("$assemblyVersion")]
[assembly: AssemblyFileVersion("$assemblyVersion")]
[assembly: AssemblyInformationalVersion("$version")]
"@ | Set-Content -LiteralPath $versionSource -Encoding ascii
$iconPath=Join-Path $PSScriptRoot 'setup\lfspad.ico'
$manifestPath=Join-Path $PSScriptRoot 'setup\LfsPadSetup.manifest'
$extraFlags=@()
if (Test-Path -LiteralPath $iconPath -PathType Leaf) { $extraFlags += "/win32icon:$iconPath" }
if (Test-Path -LiteralPath $manifestPath -PathType Leaf) { $extraFlags += "/win32manifest:$manifestPath" }
$output=Join-Path $artifactRoot "LfsPad-$version-rfs-setup.exe"
& $compiler /nologo /target:winexe /optimize+ /platform:anycpu /codepage:65001 @extraFlags `
    /reference:System.Drawing.dll /reference:System.Windows.Forms.dll "/out:$output" `
    @resourceFlags "$PSScriptRoot\setup\LfsPadSetup.cs" $generatedBuilds $versionSource
if ($LASTEXITCODE -ne 0) { throw 'Installer compilation failed.' }
Get-FileHash -LiteralPath $output
