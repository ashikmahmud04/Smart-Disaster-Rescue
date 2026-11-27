# ResQ Architecture

- `backend/osm_to_graph.py` reads the included OSM PBF extract and creates a directed road graph in CSV format. OSM way tags determine road eligibility and one-way direction.
- `Graph` loads OSM node coordinates and directed road edges from CSV. It does not create synthetic links.
- `Dijkstra` finds a shortest path. Safe routing ignores graph nodes and road segments intersecting approved circular Disaster Zones. A sampled edge-ban search looks for a different safe alternative.
- `server.cpp` exposes the local HTTP API and serves the Leaflet frontend. Coordinates clicked on the map are snapped to the nearest OSM node.
- Public reports remain pending. Only the authenticated admin verification endpoints can approve/reject them; only approved zones are returned to the public map and considered by safe routing. Admin can delete approved zones.
- The frontend uses Leaflet with satellite and street basemaps and displays route geometry directly from the OSM graph.

Current storage is in-memory for reports/zones. The road graph is loaded from local CSV files generated from the included PBF.
