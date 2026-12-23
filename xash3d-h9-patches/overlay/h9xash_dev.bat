@if not exist "%~dp0logs" md "%~dp0logs"
h9xash.bat +exec autoexec.cfg -dev 2 -log logs/engine.log
