@echo off
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
title DipStick Lite: go back to your backup
echo.
echo   This puts the backup made by install.bat back on your 2.8" NanoVNA-H,
echo   exactly as it was before.
echo.
if not exist "dfu-util.exe" (
  echo   dfu-util.exe is missing from this folder.
  echo   Unzip the whole kit into one folder and run restore.bat from there.
  echo   If you did, your antivirus may have removed it: see README.txt.
  goto :end
)

rem A dfu-util left running by an earlier try still holds the H: stop it.
taskkill /f /im dfu-util.exe >nul 2>&1

set "N=0"
for %%F in (h-backup-*.bin) do (
  set /a N+=1
  set "B!N!=%%F"
  echo     !N!  %%F
)
if "%N%"=="0" (
  echo   No backup ^(h-backup-....bin^) found in this folder.
  goto :end
)
echo.
if not "%N%"=="1" (
  echo   Number 1 is the oldest. If an install was ever left unfinished, the
  echo   backups made after it are of the unfinished H: pick the oldest one.
  echo.
)
set "PICK=1"
if not "%N%"=="1" set /p "PICK=  Which backup? Type its number and press Enter: "
set "BACKUP=!B%PICK%!"
if not defined BACKUP (
  echo   No backup with that number.
  goto :end
)
for %%A in ("%BACKUP%") do set "BSIZE=%%~zA"
if not "%BSIZE%"=="131072" (
  echo   %BACKUP% is not a whole backup ^(%BSIZE% bytes, not 131,072^). Not using it.
  goto :end
)
echo.
echo   Put the H in update mode: switch it off, hold the jog button in,
echo   switch it on, and plug it in.
echo.
pause
rem An earlier try that stopped partway can leave the H's update mode in the
rem middle of a command ("dfuDNBUSY", issue #305), and dfu-util 0.11 then fails
rem at once. Reading 4 bytes first, up to 3 times, moves it on if it can be.
rem It changes nothing on the H.
set "PTRY=0"
set "PSTUCK="
:probe
set /a PTRY+=1
set "PSIZE=0"
if exist "%TEMP%\dipstick_probe.bin" del "%TEMP%\dipstick_probe.bin" >nul 2>&1
dfu-util.exe -d 0483:df11 -a 0 -s 0x08000000:4 -U "%TEMP%\dipstick_probe.bin" > "%TEMP%\dipstick_probe.txt" 2>&1
if exist "%TEMP%\dipstick_probe.bin" for %%A in ("%TEMP%\dipstick_probe.bin") do set "PSIZE=%%~zA"
set "PSTUCK="
findstr /c:"dfuDNBUSY" /c:"LIBUSB_ERROR_PIPE" "%TEMP%\dipstick_probe.txt" >nul 2>&1 && set "PSTUCK=1"
if not "%PSIZE%"=="4" if defined PSTUCK if %PTRY% lss 3 (
  echo   The H is still busy from an earlier try. Trying again...
  >nul ping -n 3 127.0.0.1
  goto :probe
)
if not "%PSIZE%"=="4" if defined PSTUCK (
  echo.
  echo   The H's update mode is stuck from an earlier try that stopped
  echo   partway. Only switching it off clears that: switch the H off, take
  echo   the cable out and wait 10 seconds. Then put it back in update mode
  echo   and run restore.bat again.
  goto :end
)
echo   Don't unplug the H until this says it is done. It takes up to a minute;
echo   the dots show it is still working.
call :flash "%BACKUP%" "%TEMP%\dipstick_restore.txt"
if "%FLASH%"=="fail" (
  echo.
  echo   It did not finish. What dfu-util said:
  type "%TEMP%\dipstick_restore.txt"
  echo.
  echo   Unplug the H, switch it off, put it back in update mode and try again.
  echo   If it stops partway again, plug the H in through a USB hub: some newer
  echo   computers lose the transfer partway, and a hub usually fixes that.
  echo   Help: https://github.com/HamRadioDude/NanoVNA-DipStick/issues
  goto :end
)
echo.
if "%FLASH%"=="stuck" (
  echo   Done. Your H is back as it was before, but it did not restart by
  echo   itself: unplug it, then switch it off and on.
) else (
  echo   Done. Your H is back as it was before. It restarts by itself.
)
:end
echo.
pause
endlocal
goto :eof

rem ---- :flash FILE LOG -------------------------------------------------------
rem Writes FILE with dfu-util, which runs in the background so this window can
rem show it is still working and so it can't wait for ever. dfu-util prints
rem "File downloaded successfully" once every byte is written, and only then asks
rem the H to restart ("leave"). On some PCs that last request never comes back
rem (issue #286), so if dfu-util is still running %FW_GRACE% s after that line,
rem or %FW_LIMIT% s in all, it is stopped.
rem Sets FLASH to ok, stuck (written, but dfu-util had to be stopped) or fail.
:flash
set "FLASH=fail"
set "FW_KILLED="
set "FLOG=%~2"
set /a "FW_T=0, FW_OKT=-1, FW_GRACE=15, FW_LIMIT=180"
if exist "%FLOG%" del "%FLOG%" >nul 2>&1
start "" /b dfu-util.exe -d 0483:df11 -a 0 -s 0x08000000:leave -D "%~1" > "%FLOG%" 2>&1
<nul set /p "=  Working "
:flash_wait
>nul ping -n 2 127.0.0.1
set /a FW_T+=1
tasklist /nh /fi "imagename eq dfu-util.exe" 2>nul | find /i "dfu-util.exe" >nul
if errorlevel 1 goto :flash_end
<nul set /p "=."
if !FW_OKT! lss 0 (
  findstr /c:"File downloaded successfully" "%FLOG%" >nul 2>&1
  if not errorlevel 1 set /a FW_OKT=FW_T
)
if !FW_OKT! geq 0 (
  set /a "FW_AFTER=FW_T-FW_OKT"
  if !FW_AFTER! geq !FW_GRACE! goto :flash_kill
)
if !FW_T! geq !FW_LIMIT! goto :flash_kill
goto :flash_wait
:flash_kill
set "FW_KILLED=1"
taskkill /f /im dfu-util.exe >nul 2>&1
>nul ping -n 3 127.0.0.1
:flash_end
echo.
findstr /c:"File downloaded successfully" "%FLOG%" >nul 2>&1
if errorlevel 1 exit /b
if defined FW_KILLED (set "FLASH=stuck") else set "FLASH=ok"
exit /b
