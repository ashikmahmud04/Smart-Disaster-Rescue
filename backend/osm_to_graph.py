
import osmium
import csv
import math
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
DATA_DIR = BASE_DIR / "data"

PBF_FILE = DATA_DIR / "rajshahi.osm.pbf"
NODES_FILE = DATA_DIR / "osm_nodes.csv"
EDGES_FILE = DATA_DIR / "osm_edges.csv"

ROAD_TYPES = {
    "motorway", "motorway_link",
    "trunk", "trunk_link",
    "primary", "primary_link",
    "secondary", "secondary_link",
    "tertiary", "tertiary_link",
    "unclassified", "residential",
    "living_street", "service",
    "road"
}


def distance_m(lat1, lon1, lat2, lon2):
    radius = 6371000

    p1 = math.radians(lat1)
    p2 = math.radians(lat2)

    dp = math.radians(lat2 - lat1)
    dl = math.radians(lon2 - lon1)

    a = (
        math.sin(dp / 2) ** 2
        + math.cos(p1) * math.cos(p2)
        * math.sin(dl / 2) ** 2
    )

    return radius * 2 * math.atan2(
        math.sqrt(a), math.sqrt(1 - a)
    )


class RoadHandler(osmium.SimpleHandler):

    def __init__(self):
        super().__init__()
        self.nodes = {}
        self.edges = []
        self.way_count = 0

    def way(self, way):

        highway = way.tags.get("highway")

        if highway not in ROAD_TYPES:
            return

        if way.tags.get("access") == "no":
            return

        if way.tags.get("motor_vehicle") == "no":
            return

        road_name = way.tags.get("name", "Unnamed Road")
        oneway = way.tags.get("oneway", "no")

        refs = []

        for node in way.nodes:
            if not node.location.valid():
                continue

            lat = node.location.lat
            lon = node.location.lon

            refs.append((node.ref, lat, lon))

            self.nodes[node.ref] = (lat, lon)

        if len(refs) < 2:
            return

        if oneway == "-1":
            refs.reverse()

        is_oneway = (
            oneway in ("yes", "1", "true", "-1")
            or way.tags.get("junction") == "roundabout"
        )

        for i in range(len(refs) - 1):

            a = refs[i]
            b = refs[i + 1]

            dist = distance_m(
                a[1], a[2],
                b[1], b[2]
            )

            if dist <= 0:
                continue

            self.edges.append((
                a[0], b[0], dist,
                way.id, road_name
            ))

            if not is_oneway:
                self.edges.append((
                    b[0], a[0], dist,
                    way.id, road_name
                ))

        self.way_count += 1


def main():

    if not PBF_FILE.exists():
        print("ERROR: Rajshahi OSM PBF file not found!")
        print(PBF_FILE)
        return

    DATA_DIR.mkdir(exist_ok=True)

    print("====================================")
    print(" RAJSHAHI REAL OSM ROAD GRAPH")
    print("====================================")

    handler = RoadHandler()

    print("Reading real OSM road network...")
    print("Please wait...")

    handler.apply_file(
        str(PBF_FILE),
        locations=True
    )

    print("Saving graph nodes...")

    with open(
        NODES_FILE, "w",
        newline="", encoding="utf-8"
    ) as file:

        writer = csv.writer(file)

        writer.writerow(["id", "lat", "lon"])

        for node_id, coord in handler.nodes.items():
            writer.writerow([
                node_id,
                coord[0],
                coord[1]
            ])

    print("Saving graph edges...")

    with open(
        EDGES_FILE, "w",
        newline="", encoding="utf-8"
    ) as file:

        writer = csv.writer(file)

        writer.writerow([
            "from", "to", "distance",
            "way_id", "road_name"
        ])

        writer.writerows(handler.edges)

    print("\nGRAPH GENERATION COMPLETE!")
    print("------------------------------------")
    print("Road Ways:", handler.way_count)
    print("Graph Nodes:", len(handler.nodes))
    print("Directed Edges:", len(handler.edges))
    print("------------------------------------")
    print("Nodes:", NODES_FILE)
    print("Edges:", EDGES_FILE)


if __name__ == "__main__":
    main()
