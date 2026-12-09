param([Parameter(Mandatory=$true)][string]$Output, [switch]$Deploy)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$null = [IO.Directory]::CreateDirectory($Output)
$Output = (Resolve-Path -LiteralPath $Output).Path
$cache = if ($env:DP_PACKAGE_CACHE) { $env:DP_PACKAGE_CACHE } else { Join-Path $Output 'nuget-cache' }
$null = [IO.Directory]::CreateDirectory($cache)
$notices = Join-Path $Output 'licenses\monitor'
$null = [IO.Directory]::CreateDirectory($notices)
$packages = Get-Content -LiteralPath "$PSScriptRoot\packages.lock.json" -Raw | ConvertFrom-Json
foreach ($pkg in $packages) {
    $id = $pkg.id
    $v = $pkg.version
    $archive = Join-Path $cache "$id.$v.nupkg"
    if (!(Test-Path -LiteralPath $archive)) {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -UseBasicParsing -Uri "https://api.nuget.org/v3-flatcontainer/$id/$v/$id.$v.nupkg" -OutFile $archive -TimeoutSec 60
    }
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash -ne $pkg.sha256) { throw "Package verification failed for $id $v" }
    $zip = [IO.Compression.ZipFile]::OpenRead($archive)
    try {
        $lib = $zip.GetEntry($pkg.entry)
        if (!$lib) { throw "Missing assembly $id" }
        [IO.Compression.ZipFileExtensions]::ExtractToFile($lib, (Join-Path $Output $lib.Name), $true)
        foreach ($doc in $zip.Entries | Where-Object { $_.FullName -match '^(license|third-party-notices)\.txt$' }) {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($doc, (Join-Path $notices "$id-$($doc.Name)"), $true)
        }
    } finally { $zip.Dispose() }
}
Copy-Item -LiteralPath "$PSScriptRoot\NOTICES.txt", "$PSScriptRoot\MPL-2.0.txt", "$PSScriptRoot\packages.lock.json" -Destination $notices -Force
Copy-Item -LiteralPath "$PSScriptRoot\DPcoolService.exe.config" -Destination $Output -Force
if ($Deploy) {
    Copy-Item -LiteralPath "$env:DP_BUILD\DPcoolService.exe","$env:DP_BUILD\DPcoolRuntime.dll" -Destination $Output -Force
    return
}
$fx = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
$csc = Join-Path $env:VSROOT 'MSBuild\Current\Bin\Roslyn\csc.exe'
if (!(Test-Path -LiteralPath $csc)) { throw "Visual Studio Roslyn compiler required: $csc" }
$refs = @('mscorlib','System','System.Core','System.Management','System.ServiceProcess','System.Web.Extensions','System.Xml','System.Security','netstandard') | ForEach-Object { "/reference:$fx\$_.dll" }
$files = (Get-ChildItem -LiteralPath $PSScriptRoot -Filter '*.cs' -File).FullName
& $csc /nologo /noconfig /nostdlib+ /optimize+ /deterministic+ /langversion:7.3 /codepage:65001 /platform:x64 /target:exe "/out:$Output\DPcoolService.exe" "/reference:$Output\LibreHardwareMonitorLib.dll" $refs $files
if ($LASTEXITCODE) { throw "Service compilation failed" }
