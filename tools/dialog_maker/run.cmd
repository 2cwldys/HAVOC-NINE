@echo off
REM run.cmd -- opens H9 Dialog Maker's window. Needs Python 3.10 or newer, no packages. run.cmd STORY opens that story.
setlocal
where pyw >nul 2>nul && (start "" pyw -3 "%~dp0h9dialog.py" window %* & exit /b 0)
where pythonw >nul 2>nul && (start "" pythonw "%~dp0h9dialog.py" window %* & exit /b 0)
echo   No Python here. Get Python 3 from python.org and run this again.
pause
exit /b 1
