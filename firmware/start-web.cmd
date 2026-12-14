@echo off
setlocal
pushd "%~dp0"
if not exist "web\dist\index.html" goto portable
node -e "process.exit(Number(process.versions.node.split('.')[0]) >= 20 ? 0 : 1)" >nul 2>&1
if errorlevel 1 goto portable
node web\server\launch.mjs
if errorlevel 1 pause
goto done
:portable
echo Opening the standalone installer. To build the full website, see README.md.
start "" msedge "%CD%\PixelPom-Installer.html"
:done
popd
endlocal
