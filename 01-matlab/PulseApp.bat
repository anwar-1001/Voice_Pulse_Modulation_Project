@echo off
cd /d "%~dp0"
start "" matlab -nosplash -sd "%~dp0" -r "pulse_mod_app"
