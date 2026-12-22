@echo off
rem Script to video, step by step. Type: ./film --help
if not exist "%~dp0studio\.voice-env\Scripts\python.exe" (
  echo Run ./setup first. It installs what ./film needs.
  exit /b 1
)
"%~dp0studio\.voice-env\Scripts\python.exe" "%~dp0.claude\skills\script-to-video\scripts\film.py" %*
