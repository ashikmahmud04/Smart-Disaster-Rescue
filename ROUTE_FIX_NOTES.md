# ResQ Route Fix — Option BOTH

This patch preserves the existing C++14 backend, Dijkstra implementation, OSM CSV road graph, and Leaflet frontend.

## Replace these files

Copy the files in this patch into the matching paths in your project, overwriting the old versions:

- `backend/graph.h`
- `backend/graph.cpp`
- `backend/dijkstra.cpp`
- `backend/server.cpp`
- `frontend/script.js`
- `frontend/style.css`

## Build and run (Windows)

From the project root in VS Code Terminal:

```bat
build.bat
rescue_server.exe
```

Then open `http://localhost:8080` and hard-refresh the browser with `Ctrl + F5`.

## New destination behavior

1. If the selected start coordinate is inside an active Disaster Zone, the API returns a clear error.
2. If the selected destination coordinate is inside an active zone, the backend finds the nearest OSM road node outside all active zones and routes to it.
3. If the original destination is outside a zone but its nearest road node is inside a zone, it also redirects to a safe road node.
4. The map keeps the originally selected destination in red, shows the safe road destination in teal, and draws a dashed connector.
5. If no safe road node exists within the supported 5 km snap distance, or no connected safe route exists, the UI explains the issue rather than claiming a successful route.

## Validation performed

- Backend compiled successfully with `g++ -std=c++14 -O2`.
- Frontend JavaScript passed `node --check`.
- A small graph test verified that a destination inside a disaster zone is redirected to a safe node and Dijkstra refuses the hazardous destination node.

This remains an academic demo. OSM coverage, one-way streets, disconnected road segments, and map snap distance can still affect route availability.

## 2026-11-28 update: GPS marker and nearest road segment

- Replaced the ordinary current-location circle marker in the website UI with a fixed blue navigation-arrow marker and soft blue glow. The marker does not rotate, and the map is not rotated.
- Added nearest OSM road-segment projection for the route origin instead of snapping the GPS origin only to the nearest road node.
- The route response now returns the projected start road point and its GPS-to-road distance. The frontend draws a dashed orange connector from the actual GPS point to that road point, then starts the road route from the snapped segment.
- Existing destination snapping, Disaster Zone checks, safe-route selection, and admin features remain in place.
- Run `start.bat` on Windows to rebuild the C++ backend before launching the website. The startup script calls `build.bat` automatically.

Validation performed: C++ backend compiled successfully with GCC using the project's C++14 build command, and `frontend/script.js` passed `node --check`.
