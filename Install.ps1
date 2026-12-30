$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$base = 'https://github.com/airasuki/Luna-Desktop/releases/download/v4.3.0'
if ($PSScriptRoot.StartsWith('\\') -or $PSScriptRoot.Length -gt 80) { throw 'Please extract to a short local folder, e.g. D:\Luna' }
if (-not (Get-Command nvidia-smi.exe -ErrorAction SilentlyContinue)) {throw 'NVIDIA driver required. Install the NVIDIA driver first.'}
$driver = Get-Command nvidia-smi.exe -ErrorAction Stop
& $driver.Source --query-gpu=name,driver_version --format=csv
if ($LASTEXITCODE -ne 0) {throw 'No usable NVIDIA GPU detected. Check your driver.'}
function Test-LunaVC {
    foreach ($dll in 'msvcp140.dll','msvcp140_1.dll','vcruntime140.dll','vcruntime140_1.dll') {
        if (!(Test-Path -LiteralPath (Join-Path ([Environment]::SystemDirectory) $dll))) {return $false}
    }
    return $true
}
if (!(Test-LunaVC)) {
    $link = 'https://aka.ms/vs/17/release/vc_redist.x64.exe'
    Write-Host "缺少 Microsoft Visual C++ x64 运行库。即将下载微软官方安装程序，请按提示完成安装。"
    $vc = Join-Path $PSScriptRoot 'vc_redist.x64.exe'
    & curl.exe -fL --retry 3 --output $vc $link
    if ($LASTEXITCODE -ne 0) {throw "Download failed. Install manually: $link"}
    $signature = Get-AuthenticodeSignature -LiteralPath $vc
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Microsoft Corporation(,|$)') {throw 'Microsoft signature verification failed.'}
    $setup = Start-Process -FilePath $vc -Wait -PassThru
    if ($setup.ExitCode -eq 3010) {throw 'Please restart Windows, then run Luna.cmd again.'}
    if (!(Test-LunaVC)) {throw "Install Microsoft Visual C++ x64 first: $link"}
    Remove-Item -LiteralPath $vc
}
$directory = Join-Path $PSScriptRoot 'downloads'
foreach ($folder in 'downloads','tmp','logs','private','origin/luna_llm','out_repl') {
    [IO.Directory]::CreateDirectory((Join-Path $PSScriptRoot $folder)) | Out-Null
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
function Expand-LunaPackage([string]$file) {
    $zip = [IO.Compression.ZipFile]::OpenRead($file)
    try {
        foreach ($entry in $zip.Entries) {
            $target = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot $entry.FullName))
            if (!$target.StartsWith("$PSScriptRoot\",[StringComparison]::OrdinalIgnoreCase)) {throw 'Invalid path'}
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$target,$true)
        }
    } finally { $zip.Dispose() }
}
$parts = Get-Content -LiteralPath '.\packages.json' -Raw | ConvertFrom-Json
foreach ($part in $parts) {
    $file = Join-Path $directory $part.name
    $marker = Join-Path $directory $part.sha256
    if (Test-Path -LiteralPath $marker) {continue}
    Write-Host "正在安装 $($part.name)，首次总下载约 5 GB。中断后可双击 Luna.cmd 继续。"
    if (!(Test-Path -LiteralPath $file) -or (Get-Item -LiteralPath $file).Length -ne $part.size) {
        & curl.exe --fail --location --retry 4 --connect-timeout 30 --speed-limit 512 --speed-time 90 --continue-at - --output $file $(if ($part.url) {$part.url} else {"$base/$($part.name)"})
        if ($LASTEXITCODE -ne 0) {throw "Download interrupted. Run Luna.cmd again. $file"}
    }
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $part.sha256) {
        Remove-Item -LiteralPath $file
        throw "Checksum failed. Run Luna.cmd again. $file"
    }
    Expand-LunaPackage $file
    New-Item -ItemType File -Path $marker -Force | Out-Null
    Remove-Item -LiteralPath $file
}
# The voice base must be unpacked before the optimized 4.0 overlay.
foreach ($entry in $parts) {
    if ($entry.name -eq 'pet.zip' -and !(Test-Path -LiteralPath '.installed-430')) {
        foreach ($prop in $entry.verify.PSObject.Properties) {
            $file = Join-Path $PSScriptRoot $prop.Name
            if (!(Test-Path -LiteralPath $file) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $prop.Value) {
                Remove-Item -LiteralPath (Join-Path $directory $entry.sha256) -ErrorAction SilentlyContinue
                throw 'Incomplete voice overlay. Please run Luna.cmd again.'
            }
        }
    }
}
$cfg = Join-Path $PSScriptRoot 'app\pyvenv.cfg'
[IO.File]::WriteAllText($cfg, "home = $PSScriptRoot\python`ninclude-system-site-packages = false`nversion = 3.12.14`n", [Text.UTF8Encoding]::new($false))
& .\app\Scripts\python.exe -I -c "import torch, torchaudio, fastapi, sys; print(torch.cuda.get_device_name(0)); print(torch.ones(1,device='cuda').item())"
if ($LASTEXITCODE -ne 0) {throw 'CUDA check failed. Please update the NVIDIA driver.'}
New-Item -ItemType File -Path .installed-430 -Force | Out-Null
