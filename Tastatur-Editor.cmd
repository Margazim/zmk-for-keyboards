@echo off
rem Oeffnet den Tastatur-Editor im Browser. Dieses Fenster offen lassen.
title Lily58 Tastatur-Editor
where py >nul 2>nul
if %errorlevel%==0 (py -3 "%~dp0config\keymap_editor.py" %*) else (python "%~dp0config\keymap_editor.py" %*)
if errorlevel 1 pause
