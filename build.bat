
@echo off
echo ========================================
echo Building ResQ - Smart Disaster Rescue
echo ========================================

g++ -std=c++14 -O2 backend/server.cpp backend/graph.cpp backend/geo_utils.cpp backend/dijkstra.cpp backend/disaster.cpp -o rescue_server.exe -lws2_32

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo BUILD FAILED. Read the compiler errors above.
    pause
    exit /b 1
)

echo.
echo BUILD SUCCESSFUL!
echo Run start.bat to launch the server.
pause
