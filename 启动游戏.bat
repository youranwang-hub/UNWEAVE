@echo off
setlocal
cd /d "%~dp0"
set "GAME_DIR=%~dp0build-game\Release"
if not exist "%GAME_DIR%\unweave_game.exe" (
    echo Release executable not found. Build the game in Release mode first.
    pause
    exit /b 1
)
if not exist "%GAME_DIR%\data\levels\25.json" (
    echo Campaign resources not found. Rebuild the game to copy its data directory.
    pause
    exit /b 1
)
if not exist "%GAME_DIR%\data\showcases\3.json" (
    echo Showcase data missing. Rebuild the Release target.
    pause
    exit /b 1
)
if not exist "%GAME_DIR%\data\fonts\glyphs.txt" (
    echo UI glyph data missing. Rebuild the Release target.
    pause
    exit /b 1
)
for %%F in (UnweaveSans-Regular.ttf UnweaveSans-Semibold.ttf UnweaveDisplay-Semibold.ttf UnweaveMono-Regular.ttf) do (
    if not exist "%GAME_DIR%\data\fonts\%%F" (
        echo Bundled font %%F missing. Rebuild the Release target to copy font resources.
        pause
        exit /b 1
    )
)
if not exist "%GAME_DIR%\data\audio\gymnopedie-no-1.mp3" (
    echo Piano music missing. Rebuild the Release target to copy audio resources.
    pause
    exit /b 1
)
cd /d "%GAME_DIR%" || exit /b 1
title UNWEAVE
echo Starting UNWEAVE... Please keep this window open while playing.
set "LOG=unweave-startup.log"
if exist "%LOG%" for %%L in ("%LOG%") do if %%~zL GTR 1048576 move /y "%LOG%" "%LOG%.old.log" >nul
>>"%LOG%" echo [%date% %time%] Starting UNWEAVE
if errorlevel 1 goto no_log
".\unweave_game.exe" >>"%LOG%" 2>&1
set "RESULT=%errorlevel%"
>>"%LOG%" echo [%date% %time%] Exit code: %RESULT%
if "%RESULT%"=="0" exit /b 0
echo UNWEAVE exited with code %RESULT%.
echo See "%GAME_DIR%\%LOG%" for details.
pause
exit /b %RESULT%

:no_log
echo Cannot write the startup log. Starting with console output.
".\unweave_game.exe"
set "RESULT=%errorlevel%"
if not "%RESULT%"=="0" pause
exit /b %RESULT%
