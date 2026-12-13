@echo off
rem Doppelklick: installiert Strata (fragt nach Administratorrechten).
powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process powershell -Verb RunAs -ArgumentList '-NoProfile -ExecutionPolicy Bypass -File ""%~dp0Install-Strata.ps1""'"
