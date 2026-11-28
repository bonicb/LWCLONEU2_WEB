@echo off
cd /d "%~dp0"
py -3 -m http.server 8765 --bind 127.0.0.1
