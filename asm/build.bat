@echo off
setlocal
echo ==============================================================================
echo Building Stack Overflow Search Pro (FASM x64 + fasm-modern-sdk)
echo ==============================================================================

set "FASM_SDK=%~dp0..\.."
if not exist "%FASM_SDK%\include\net_https.inc" set "FASM_SDK=C:\proekts\fasm-modern-sdk"
set "FASM_BIN=%FASM_SDK%\bin\fasm.exe"
if not exist "%FASM_BIN%" set "FASM_BIN=C:\asm\hdd\FASM.EXE"
set "INCLUDE=%FASM_SDK%\include\core;%FASM_SDK%\include"

if not exist "%FASM_BIN%" (
    echo [ERROR] FASM compiler not found at "%FASM_BIN%"!
    exit /b 1
)

echo SDK: %FASM_SDK%
echo Compiler: %FASM_BIN%
echo Compiling stackoverflow.asm ...
"%FASM_BIN%" "%~dp0stackoverflow.asm" "%~dp0StackOverflowSearch.exe"
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [ERROR] Compilation failed with error code %ERRORLEVEL%!
    exit /b %ERRORLEVEL%
)

echo.
echo ==============================================================================
echo [SUCCESS] Built: "%~dp0StackOverflowSearch.exe"
echo ==============================================================================
