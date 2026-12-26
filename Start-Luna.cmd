@echo off
cd /d "%~dp0"
set "TEMP=%CD%\tmp"
set "TMP=%TEMP%"
set "HF_HOME=%CD%\hf"
set "HF_HUB_OFFLINE=1"
set "HF_HUB_DISABLE_TELEMETRY=1"
set "TORCH_HOME=%CD%\torch"
set "NLTK_DATA=%CD%\nltk_data"
set "PYTHONUTF8=1"
set "PYTHONNOUSERSITE=1"
set "PYTHONIOENCODING=utf-8"
set "PYTHONPYCACHEPREFIX=%CD%\pycache"
set "CUDA_CACHE_PATH=%CD%\cuda"
set "NUMBA_CACHE_DIR=%CD%\numba"
set "MPLCONFIGDIR=%CD%\mpl"
set "NO_PROXY=localhost,127.0.0.1"
set "PATH=%CD%\app\Scripts;%PATH%"
echo Starting optimized Luna services. Please wait...
app\Scripts\python.exe -u launch_mode.py fast
if errorlevel 1 (
 echo Check logs in the logs directory.
 pause
 exit /b 1
)
start "" /D "%CD%\client\build" "%CD%\client\build\luna_diary.exe"
