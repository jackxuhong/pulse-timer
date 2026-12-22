@echo off
rem Installs or upgrades Pulse Timer for this Windows user; no admin needed.
rem Settings, presets and strength logs (Data) in the install folder are kept on upgrade. lang\ is replaced, so keep a
rem copy of any translation you've edited there.
rem install.cmd /update is how the app updates itself: wait for it to quit, no questions, then start the new version.
setlocal
set "SRC=%~dp0"
set "DEST=%LOCALAPPDATA%\Programs\PulseTimer"
set "MENU=%APPDATA%\Microsoft\Windows\Start Menu\Programs\PulseTimer"
set "DESK=%USERPROFILE%\Desktop"
set "V="
for /f %%v in ('type "%SRC%VERSION"') do set "V=%%v"
set "UPDATE="
if /i "%~1"=="/update" set "UPDATE=1"

set /a TRIES=0
:checkRunning
tasklist /fi "imagename eq pulsetimer.exe" | find /i "pulsetimer.exe" >nul
if errorlevel 1 goto notRunning
set /a TRIES+=1
rem ping waits about a second; timeout.exe needs a console that accepts input.
if defined UPDATE if %TRIES% lss 30 (ping -n 2 127.0.0.1 >nul & goto checkRunning)
echo Pulse Timer is running. Tap Exit in it, then run install.cmd again.
goto end
:notRunning

if not exist "%DEST%" mkdir "%DEST%"

rem First install: bring over the data of GymClock, the app this one grew out of. GymClock and its data stay as they are.
set "COPIED="
set "OLD=%LOCALAPPDATA%\Programs\GymClock\Data"
if exist "%DEST%\Data" goto dataReady
if not exist "%OLD%" goto dataReady
tasklist /fi "imagename eq gymclock.exe" | find /i "gymclock.exe" >nul
if errorlevel 1 goto copyData
echo GymClock is running. Tap Exit in it, then run install.cmd again, so its data can be copied.
goto end
:copyData
rem Copied under another name first, so a copy that stops halfway is never taken for the real data.
if exist "%DEST%\Data.tmp" rmdir /s /q "%DEST%\Data.tmp"
xcopy /e /y /q /i "%OLD%" "%DEST%\Data.tmp" >nul || goto failed
if exist "%DEST%\Data.tmp\running.txt" del "%DEST%\Data.tmp\running.txt"
ren "%DEST%\Data.tmp" Data || goto failed
set "COPIED=1"
:dataReady
for %%f in (pulsetimer.exe console-setup.cmd uninstall.cmd VERSION) do (
    copy /y "%SRC%%%f" "%DEST%\" >nul || goto failed
)
xcopy /y /q /i "%SRC%lang" "%DEST%\lang" >nul || goto failed
xcopy /y /q /i "%SRC%fonts" "%DEST%\fonts" >nul || goto failed
if not exist "%MENU%" mkdir "%MENU%"
powershell -NoProfile -Command "$w = New-Object -ComObject WScript.Shell; function L($p, $t) { $s = $w.CreateShortcut($p); $s.TargetPath = $t; $s.WorkingDirectory = $env:DEST; $s.Save() }; $exe = $env:DEST + '\pulsetimer.exe'; L ($env:MENU + '\Pulse Timer.lnk') $exe; L ($env:DESK + '\Pulse Timer.lnk') $exe; L ($env:MENU + '\Uninstall Pulse Timer.lnk') ($env:DEST + '\uninstall.cmd')"
if errorlevel 1 goto failed
if defined UPDATE goto started

echo Installed Pulse Timer %V% in:
echo   %DEST%
echo with shortcuts on the desktop and in the Start menu.
echo.
if defined COPIED echo Your profiles, history, presets and settings from GymClock were copied. GymClock still has its own.
echo.
choice /c yn /m "Start Pulse Timer by itself when you sign in (console mode)"
if errorlevel 2 goto end
call "%DEST%\console-setup.cmd"
goto end

:started
echo Updated Pulse Timer to %V%. Starting it...
start "" /d "%DEST%" "%DEST%\pulsetimer.exe"
exit /b 0

:failed
echo Install failed: couldn't copy files or make shortcuts in %DEST%.
:end
pause
