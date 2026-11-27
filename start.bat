@echo off
setlocal
cd /d "%~dp0"
if not exist "backend\data\osm_nodes.csv" goto GENERATE
if not exist "backend\data\osm_edges.csv" goto GENERATE
goto BUILD
:GENERATE
echo OSM CSV graph files were not found. Generating from the included PBF file...
python -c "import osmium" >nul 2>nul
if errorlevel 1 (
  echo Python package 'osmium' is required.
  echo Install it with: python -m pip install osmium
  pause
  exit /b 1
)
python backend\osm_to_graph.py
if errorlevel 1 (
  echo OSM graph generation failed.
  pause
  exit /b 1
)
:BUILD
call build.bat
if errorlevel 1 (pause & exit /b 1)
echo.
echo Opening ResQ at http://localhost:8080
start "ResQ Browser" http://localhost:8080
rescue_server.exe
pause
endlocal
