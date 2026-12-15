@echo off
rem LAN compatibility shortcut. No network or instrument changes.
call "%~dp0ScopeAir.cmd" --disconnect
exit /b %ERRORLEVEL%
