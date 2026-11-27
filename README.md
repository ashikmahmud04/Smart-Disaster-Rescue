# ResQ — Smart Disaster Rescue (Algorithm Course Project)

A local C++/Leaflet demonstration using a real OpenStreetMap road graph for the included Rajshahi-area OSM extract. The routing algorithm is Dijkstra; approved disaster zones are excluded from safe-route searches.

## Included features
- Real OSM road nodes and directed road edges (no manually invented road links).
- Satellite imagery (Esri World Imagery) and OpenStreetMap street-map layer.
- Select start and destination directly on the map.
- C++ Dijkstra shortest safe route, distance in kilometres, explored-node and visited-edge counts.
- Alternative safe route search (when a different safe path exists).
- Each verified Disaster Zone card has a Get Route action using the browser's current location.
- The exact off-road Disaster Zone location stays marked; the road route ends at a safe road approach point when the zone is unsafe or away from roads.
- Public users can submit a Disaster Zone report; it remains pending.
- Admin login can approve/reject pending reports and remove approved zones.
- Only approved Disaster Zones are public and used by safe routing.
- Admin permissions are limited to report verification and removal of approved zones.

## Requirements (Windows 10/11)
1. MinGW-w64 g++ with C++17 support (g++ available in PATH).
2. Python 3.10+.
3. Internet connection for Python package installation, map tiles, and optional reverse-geocoding.

Install the OSM parser once:

```powershell
python -m pip install osmium
```

## Run
Double-click `start.bat`, or run these commands in VS Code Terminal from the project root:

```powershell
python -m pip install osmium
python backend\osm_to_graph.py
.\build.bat
.\rescue_server.exe
```

Open **http://localhost:8080**. The first OSM conversion may take several minutes and needs memory for the road graph. The generated files are saved to `backend/data/osm_nodes.csv` and `backend/data/osm_edges.csv`; keep them for later runs. The included PBF is the source extract.

## How to use
1. Click **Set Start**, then click a road location on the map.
2. Click **Set Destination**, then click another road location.
3. Press **Calculate Safe Route**. The backend snaps each selected coordinate to its nearest OSM road node (within 5 km) and runs Dijkstra.
4. Green is the shortest route avoiding all currently approved Disaster Zones. Yellow, if available, is a different safe alternative.
5. To report a hazard, click **Report Disaster**, select a map point, complete the form and submit. It is not published until an admin approves it.
6. In **Verified Disaster Zones**, press **Get Route** to calculate a route from your browser's current location to that zone's nearest safe road approach point. Allow location permission when prompted. The exact zone marker remains at its submitted coordinates; the dashed connector is only a straight-line gap, not a verified walking path.
7. Open **Admin Login**. Demo credentials: username `admin`, password `ResQAdmin2026!`. Everyone can submit reports; only the admin can approve/reject pending reports and delete approved zones. The backend checks the admin token for delete requests.

## Important notes
- The OSM extract defines the actual geographic coverage. If a selected point is more than 5 km from an included road node, choose a point closer to a mapped road.
- Satellite tiles, street tiles, and reverse geocoding require internet access. Satellite imagery is supplied by Esri; street tiles/data by OpenStreetMap contributors.
- Disaster reports and approved zones are currently stored in memory and are cleared when the server restarts. This is suitable for a local academic demonstration, not a production emergency system.
- Demo admin credentials and the session token are hard-coded for coursework. Do not expose this server to the public internet.
- The route is an algorithm demonstration based on OSM geometry; it does not include live traffic, verified closures, emergency vehicle restrictions, or operational validation. A dashed off-road connector shows only straight-line distance; it is not a confirmed pedestrian route. Do not enter a hazard area based only on this demo.

## Project layout
```text
Smart-Disaster-Rescue/
├── backend/
│   ├── data/rajshahi.osm.pbf
│   ├── data/osm_nodes.csv        # generated on first run
│   ├── data/osm_edges.csv        # generated on first run
│   ├── osm_to_graph.py
│   ├── server.cpp
│   ├── graph.h / graph.cpp
│   ├── dijkstra.h / dijkstra.cpp
│   └── disaster.h / disaster.cpp
├── frontend/index.html
├── frontend/script.js
├── frontend/style.css
├── build.bat
└── start.bat
```

Map attribution: © OpenStreetMap contributors; satellite imagery © Esri and its data providers.
