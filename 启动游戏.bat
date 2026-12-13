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
start "" /D "%GAME_DIR%" "%GAME_DIR%\unweave_game.exe"
if errorlevel 1 (
    echo Failed to start UNWEAVE.
    pause
    exit /b 1
)
exit /b 0
