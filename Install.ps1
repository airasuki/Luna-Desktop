$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$base = 'https://github.com/airasuki/Luna-Desktop/releases/download/v3.5.0'
if ($PSScriptRoot.StartsWith('\\') -or $PSScriptRoot.Length -gt 80) { throw 'Please extract to a short local folder, e.g. D:\Luna' }
if (-not (Get-Command nvidia-smi.exe -ErrorAction SilentlyContinue)) {throw 'NVIDIA driver required. Install the NVIDIA driver first.'}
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
    Write-Host "Installing $($part.name) ..."
    if (!(Test-Path -LiteralPath $file) -or (Get-Item -LiteralPath $file).Length -ne $part.size) {
        & curl.exe --fail --location --retry 4 --connect-timeout 30 --speed-limit 512 --speed-time 90 --continue-at - --output $file "$base/$($part.name)"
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
$cfg = Join-Path $PSScriptRoot 'app\pyvenv.cfg'
[IO.File]::WriteAllText($cfg, "home = $PSScriptRoot\python`ninclude-system-site-packages = false`nversion = 3.12.14`n", [Text.UTF8Encoding]::new($false))
& .\app\Scripts\python.exe -I -c "import torch, torchaudio, fastapi, sys; print(torch.cuda.get_device_name(0)); print(torch.ones(1,device='cuda').item())"
if ($LASTEXITCODE -ne 0) {throw 'CUDA check failed. Please update the NVIDIA driver.'}
New-Item -ItemType File -Path .installed-350 -Force | Out-Null
