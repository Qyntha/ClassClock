@echo off
rem Preview mode launcher: opens a 1280x720 window instead of fullscreen.
rem (ASCII only on purpose: cmd can garble non-ASCII text inside .bat files.)
chcp 65001 >nul

rem %~dp0 is this script's folder (with a trailing backslash);
rem cd /d switches drive AND directory, so double-clicking always works.
cd /d "%~dp0"

rem If "python" is not on PATH, replace it with "py".
python main.py --preview

rem Keep the console window open when something goes wrong, so the traceback
rem stays readable instead of the window vanishing instantly.
if errorlevel 1 pause
