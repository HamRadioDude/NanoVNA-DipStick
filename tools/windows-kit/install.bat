@echo off
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
title DipStick Lite installer
color 0F

echo.
echo  ==========================================================
echo   DipStick Lite installer for the 2.8" NanoVNA-H
echo  ==========================================================
echo.
echo   This puts DipStick Lite on your NanoVNA-H. It makes a backup
echo   of what is on it now first, so you can go back.
echo.
echo   For the 2.8" NanoVNA-H only. Not for the 4" H4.
echo.
echo   Free software with no warranty. You install it at your own risk.
echo.

if not exist "dfu-util.exe" (
  echo   dfu-util.exe is missing from this folder.
  echo   Unzip the whole kit into one folder and run install.bat from there.
  echo   If you did, your antivirus may have removed it: see README.txt.
  goto :end
)

rem A dfu-util left running by an earlier try still holds the H: stop it.
taskkill /f /im dfu-util.exe >nul 2>&1

rem ---- Which file -----------------------------------------------------------
set "FW_STD="
set "FW_SMITH="
for %%F in (NanoVNA-H_DipStick-Lite-*.bin) do (
  echo %%~nF | findstr /i /c:"-smith" >nul && set "FW_SMITH=%%F" || set "FW_STD=%%F"
)
if not defined FW_STD if not defined FW_SMITH (
  echo   No DipStick Lite file found in this folder.
  goto :end
)
set "FW=%FW_STD%"
if defined FW_STD if defined FW_SMITH (
  echo   Which version?
  echo     1  Standard           %FW_STD%
  echo     2  With Smith chart   %FW_SMITH%  ^(no SD card or PC link commands^)
  echo.
  choice /c 12 /n /m "  Press 1 or 2: "
  if errorlevel 2 (set "FW=%FW_SMITH%") else (set "FW=%FW_STD%")
)
if not defined FW set "FW=%FW_SMITH%"
echo.
echo   File: %FW%
echo.

rem ---- Update mode ----------------------------------------------------------
:connect
echo  ----------------------------------------------------------
echo   1. Switch the H off.
echo   2. Hold the jog button in ^(push it like a button^) and switch the H on.
echo      The screen stays dark ^(or blank white^). That is update mode.
echo   3. Plug the H into this computer with a USB cable that carries data.
echo  ----------------------------------------------------------
echo.
pause
echo.
echo   Looking for the H...
dfu-util.exe -l > "%TEMP%\dipstick_list.txt" 2>&1
findstr /c:"0483:df11" "%TEMP%\dipstick_list.txt" >nul
if errorlevel 1 (
  echo.
  echo   The H was not found. Check, then try again:
  echo     - the screen is dark ^(update mode^): switch it off, hold the jog in, switch on
  echo     - the cable carries data ^(try another cable and another USB port^)
  echo.
  echo   If it still isn't found, Windows may need a driver for it. See
  echo   "If the H is not found" in README.txt ^(it uses a free tool called Zadig^).
  echo.
  choice /c YN /m "  Try again"
  if errorlevel 2 goto :end
  echo.
  goto :connect
)
findstr /i /c:"Cannot open" /c:"LIBUSB_ERROR" "%TEMP%\dipstick_list.txt" >nul
if not errorlevel 1 (
  echo.
  echo   The H was found, but Windows won't let this program talk to it.
  echo   It needs the WinUSB driver: see "If the H is not found" in README.txt.
  goto :end
)
rem ---- Is it really a 2.8" H? ------------------------------------------------
rem The H and the 4" H4 look the same in update mode. dfu-util shows the chip's
rem flash layout: the H says 064*0002Kg, the H4 128*0002Kg.
findstr /c:"/0x08000000/128*" "%TEMP%\dipstick_list.txt" >nul
if not errorlevel 1 (
  echo.
  echo   This looks like a 4 inch NanoVNA-H4, not a 2.8 inch NanoVNA-H.
  echo   DipStick Lite is for the 2.8 inch H only. On an H4 it gives a blank screen.
  echo   Nothing was changed. The H4 has its own DipStick file.
  goto :end
)
findstr /c:"/0x08000000/064*" "%TEMP%\dipstick_list.txt" >nul
if errorlevel 1 (
  echo.
  echo   This does not look like the usual 2.8 inch NanoVNA-H with a 128 KB chip.
  echo   DipStick Lite may not fit or may not work on it. What it reported:
  findstr /c:"0483:df11" "%TEMP%\dipstick_list.txt"
  echo.
  choice /c YN /m "  Carry on anyway"
  if errorlevel 2 goto :end
)
echo   Found it.
echo.

rem ---- Backup ---------------------------------------------------------------
for /f %%T in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd-HHmmss"') do set "TS=%%T"
if not defined TS set "TS=%RANDOM%"
set "BACKUP=h-backup-%TS%.bin"
echo   Step 1 of 2: backing up what is on the H now to %BACKUP%
echo   This takes a few seconds. If it is still here after a minute, nothing
echo   has been changed yet: close this window and see README.txt, under
echo   "If the install stops partway".
rem An earlier try that stopped partway can leave the H's update mode in the
rem middle of a command ("dfuDNBUSY", issue #305). dfu-util 0.11 does not wait
rem for that, so its next request is refused (LIBUSB_ERROR_PIPE). Each start of
rem dfu-util asks the H's status, which can move it on, so the backup, which
rem only reads, is tried up to 3 times. If it stays stuck, only switching the
rem H off clears it.
set "BTRY=0"
:backup_try
set /a BTRY+=1
if exist "%BACKUP%" del "%BACKUP%" >nul 2>&1
dfu-util.exe -d 0483:df11 -a 0 -s 0x08000000:131072 -U "%BACKUP%" > "%TEMP%\dipstick_backup.txt" 2>&1
set "BSIZE=0"
if exist "%BACKUP%" for %%A in ("%BACKUP%") do set "BSIZE=%%~zA"
set "BSTUCK="
findstr /c:"dfuDNBUSY" /c:"LIBUSB_ERROR_PIPE" "%TEMP%\dipstick_backup.txt" >nul 2>&1 && set "BSTUCK=1"
if not "%BSIZE%"=="131072" if defined BSTUCK if %BTRY% lss 3 (
  echo   The H is still busy from an earlier try. Trying again...
  >nul ping -n 3 127.0.0.1
  goto :backup_try
)
if not "%BSIZE%"=="131072" (
  if exist "%BACKUP%" del "%BACKUP%" >nul 2>&1
  echo.
  echo   The backup did not complete, so nothing was installed. Your H is unchanged.
  if defined BSTUCK (
    echo   The H's update mode is stuck from an earlier try that stopped
    echo   partway. Only switching it off clears that: switch the H off, take
    echo   the cable out and wait 10 seconds. Then put it back in update mode
    echo   and run install.bat again.
  )
  echo   What dfu-util said:
  type "%TEMP%\dipstick_backup.txt"
  goto :help
)
echo   Backup done ^(131,072 bytes^). Keep this file: it is how you go back.
echo.

rem ---- Install --------------------------------------------------------------
echo   Step 2 of 2: installing %FW%
echo   Don't unplug the H until this says it is done. It takes up to a minute;
echo   the dots show it is still working. If the transfer stops partway, it
echo   is tried again by itself, up to 3 times.
call :flash "%FW%" "%TEMP%\dipstick_flash.txt"
if "%FLASH%"=="fail" (
  echo.
  echo   The install did not finish. The H can always be flashed again:
  echo   unplug it, switch it off, put it back in update mode and run
  echo   install.bat once more.
  echo   What dfu-util said:
  type "%TEMP%\dipstick_flash.txt"
  goto :help
)

echo.
echo  ==========================================================
echo   Done. DipStick Lite is installed.
echo  ==========================================================
echo.
if "%FLASH%"=="stuck" (
  echo   DipStick Lite was written, but the H did not restart by itself.
  echo   Unplug it, then switch it off and on.
) else (
  echo   The H restarts by itself. If the screen stays dark, unplug it and
  echo   switch it off and on.
)
echo.
echo   Next:
echo     1. Settings ^> Generator: check it matches the chip in your H
echo        ^(the FAQ explains how to tell^).
echo     2. Menu ^> Calibrate: do HF ALL and VHF/UHF with the parts that
echo        came with the H. Readings aren't trustworthy until you do.
echo.
echo   Your backup is %BACKUP% in this folder.
echo   To go back to what was on the H before, run restore.bat.
goto :end

:help
echo.
echo   If it stopped partway, try one of these:
echo     - Plug the H in through a USB hub and run install.bat again. Some
echo       newer computers find the H but then lose the transfer partway,
echo       and a hub between the computer and the H usually fixes that.
echo     - Or install from your browser, in Chrome or Edge, at
echo       https://nanovna-dipstick.com - made by RaveOfTheWaves of the
echo       DipStick team and still in beta. It backs up the H first.
echo       VU22DX's web installer at https://ds.vu22dx.com works too. It is
echo       not part of DipStick, but it installs the same release files.
echo.
echo   Need help? Open an issue at
echo     https://github.com/HamRadioDude/NanoVNA-DipStick/issues
echo   with your hardware version and the text above (copy and paste it).

:end
echo.
pause
endlocal
goto :eof

rem ---- :flash FILE LOG -------------------------------------------------------
rem Writes FILE with dfu-util, which runs in the background so this window can
rem show it is still working and so it can't wait for ever.
rem
rem A transfer that stops partway (issues #288, #293): dfu-util erases, then
rem writes, 2 KB at a time, and adds to its progress line in LOG as it goes
rem (it doesn't buffer its output). If the H stops answering anything but
rem "busy", dfu-util 0.11 asks again for ever and prints nothing. So if LOG
rem hasn't grown for about %FW_STALL% s before the write is done, dfu-util is
rem stopped and the whole flash is tried again from the start. A try that
rem fails with a USB or DfuSe error is tried again too, as is one that finds
rem the H still busy from the last (dfuDNBUSY, LIBUSB_ERROR_PIPE, issue #305):
rem each start of dfu-util asks the H's status, which can move it on, and a
rem refused request can leave it in dfuERROR, which dfu-util clears at start.
rem %FW_TRIES% tries in all. Any other failure is not tried again.
rem LOG is read through a copy, so the size is right while dfu-util still has
rem it open. If the copy can't be read, it is empty and the check is skipped.
rem
rem A restart that never comes back (issue #286): dfu-util prints "File
rem downloaded successfully" once every byte is written, and only then asks the
rem H to restart ("leave"). If it is still running %FW_GRACE% s after that line,
rem it is stopped. Nothing is retried then: the write is done.
rem
rem Each try is also stopped after %FW_LIMIT% s in all.
rem Sets FLASH to ok, stuck (written, but dfu-util had to be stopped) or fail.
rem LOG ends up holding what dfu-util said on every try.
:flash
set "FLASH=fail"
set "FLOG=%~2"
set "FSNAP=%TEMP%\dipstick_snap.txt"
set "FALL=%TEMP%\dipstick_tries.txt"
set /a "FW_TRY=0, FW_TRIES=3, FW_STALL=15, FW_GRACE=15, FW_LIMIT=180"
if exist "%FALL%" del "%FALL%" >nul 2>&1
:flash_try
set /a FW_TRY+=1
set "FW_KILLED="
set "FW_STALLED="
set /a "FW_T=0, FW_OKT=-1, FW_SEEN=-1, FW_MOVET=0"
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
) else (
  set "FW_SIZE=0"
  type "%FLOG%" > "%FSNAP%" 2>nul
  for %%A in ("%FSNAP%") do set "FW_SIZE=%%~zA"
  if not "!FW_SIZE!"=="" if not "!FW_SIZE!"=="0" if not "!FW_SIZE!"=="!FW_SEEN!" set /a "FW_SEEN=FW_SIZE, FW_MOVET=FW_T"
  set /a "FW_IDLE=FW_T-FW_MOVET"
  if !FW_SEEN! geq 0 if !FW_IDLE! geq !FW_STALL! (
    set "FW_STALLED=1"
    goto :flash_kill
  )
)
if !FW_T! geq !FW_LIMIT! goto :flash_kill
goto :flash_wait
:flash_kill
set "FW_KILLED=1"
taskkill /f /im dfu-util.exe >nul 2>&1
>nul ping -n 3 127.0.0.1
:flash_end
echo.
>>"%FALL%" echo ---- try !FW_TRY! of !FW_TRIES! ----
type "%FLOG%" >>"%FALL%" 2>nul
>>"%FALL%" echo.
findstr /c:"File downloaded successfully" "%FLOG%" >nul 2>&1
if not errorlevel 1 (
  if defined FW_KILLED (set "FLASH=stuck") else set "FLASH=ok"
  goto :flash_done
)
set "FW_BUSY="
findstr /c:"dfuDNBUSY" /c:"LIBUSB_ERROR" /c:"Error during special command" /c:"Device stuck" /c:"Wrong state" "%FLOG%" >nul 2>&1 && set "FW_BUSY=1"
if !FW_TRY! geq !FW_TRIES! goto :flash_done
set /a FW_NEXT=FW_TRY+1
if defined FW_STALLED (
  echo   The transfer stopped partway ^(no progress for !FW_STALL! seconds^).
  echo   Trying again from the start, try !FW_NEXT! of !FW_TRIES!...
  goto :flash_again
)
if defined FW_KILLED (
  echo   The transfer took too long.
  echo   Trying again from the start, try !FW_NEXT! of !FW_TRIES!...
  goto :flash_again
)
if defined FW_BUSY (
  echo   The transfer failed, or the H was still busy from the last try.
  echo   Trying again from the start, try !FW_NEXT! of !FW_TRIES!...
  goto :flash_again
)
goto :flash_done
:flash_again
>nul ping -n 3 127.0.0.1
goto :flash_try
:flash_done
if exist "%FALL%" copy /y "%FALL%" "%FLOG%" >nul 2>&1
exit /b
