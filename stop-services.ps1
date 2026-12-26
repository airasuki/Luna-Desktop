$root=$PSScriptRoot
foreach ($name in 'llm','voice') {
    $file=Join-Path $root "logs\$name.pid"
    if (!(Test-Path -LiteralPath $file)) {continue}
    $wrapperId=[int](Get-Content -LiteralPath $file -Raw)
    $wrapper=Get-CimInstance Win32_Process -Filter "ProcessId=$wrapperId"
    if ($wrapper.ExecutablePath -ne "$root\app\Scripts\python.exe") {continue}
    $marker=if ($name -eq 'llm') {'-m uvicorn api:app --host 127.0.0.1 --port 8000'} else {'-m gsv.api -s gsv/weights/xxx_sovits_e24_s456.pth'}
    $fastMarker=if ($name -eq 'llm') {'-m uvicorn fast_chat:app --app-dir'} else {"$root\fast\fast_voice.py -s gsv/weights/xxx_sovits_e24_s456.pth"}
    $workers=Get-CimInstance Win32_Process -Filter "ParentProcessId=$wrapperId"
    foreach($worker in $workers){
        if ($worker.ExecutablePath -eq "$root\python\python.exe" -and ($worker.CommandLine.Contains($marker) -or $worker.CommandLine.Contains($fastMarker) -or ($name -eq 'llm' -and $worker.CommandLine.Contains('-m uvicorn cloud_chat:app --app-dir')))) {
            Stop-Process -Id $worker.ProcessId
            Wait-Process -Id $worker.ProcessId -ErrorAction SilentlyContinue
            Write-Host "Stopped Luna $name"
        }
    }
}

