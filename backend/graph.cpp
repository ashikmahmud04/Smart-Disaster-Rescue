#include "graph.h"
#include "geo_utils.h"
#include "disaster.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace std;

namespace {
vector<string> splitCsv(const string& line) {
    vector<string> fields;
    string field;
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
                field += '"'; ++i;
            } else quoted = !quoted;
        } else if (c == ',' && !quoted) {
            fields.push_back(field); field.clear();
        } else field += c;
    }
    fields.push_back(field);
    return fields;
}
}

void Graph::reserve(size_t nodeCount, size_t edgeCount) {
    nodes.reserve(nodeCount);
    adjacencyList.reserve(nodeCount);
}

void Graph::addNode(long long id, Coordinate coordinate) {
    if (id == 0 || !isfinite(coordinate.latitude) || !isfinite(coordinate.longitude) ||
        coordinate.latitude < -90 || coordinate.latitude > 90 ||
        coordinate.longitude < -180 || coordinate.longitude > 180) return;
    nodes[id] = {id, coordinate};
}

void Graph::addEdge(long long from, long long to, double distance,
                    long long wayId, const string& roadName) {
    if (from == to || distance <= 0 || !isfinite(distance) ||
        !hasNode(from) || !hasNode(to)) return;
    adjacencyList[from].push_back({to, distance, wayId, roadName});
}

const Node* Graph::getNode(long long id) const {
    auto it = nodes.find(id);
    return it == nodes.end() ? nullptr : &it->second;
}

const vector<Edge>& Graph::getNeighbors(long long id) const {
    static const vector<Edge> empty;
    auto it = adjacencyList.find(id);
    return it == adjacencyList.end() ? empty : it->second;
}

bool Graph::hasNode(long long id) const { return nodes.find(id) != nodes.end(); }
size_t Graph::getNodeCount() const { return nodes.size(); }

size_t Graph::getEdgeCount() const {
    size_t total = 0;
    for (const auto& item : adjacencyList) total += item.second.size();
    return total;
}

bool Graph::loadFromCsv(const string& nodesFile, const string& edgesFile) {
    clear();
    ifstream nf(nodesFile);
    if (!nf) { cerr << "Cannot open nodes CSV: " << nodesFile << '\n'; return false; }
    string line;
    getline(nf, line);
    size_t count = 0;
    while (getline(nf, line)) {
        if (line.empty()) continue;
        auto f = splitCsv(line);
        if (f.size() < 3) continue;
        try {
            long long id = stoll(f[0]);
            double lat = stod(f[1]), lon = stod(f[2]);
            addNode(id, {lat, lon});
            ++count;
        } catch (...) {}
    }
    nf.close();
    if (!count) { cerr << "No valid nodes in CSV.\n"; return false; }
    cout << "Loaded OSM nodes: " << getNodeCount() << '\n';

    ifstream ef(edgesFile);
    if (!ef) { cerr << "Cannot open edges CSV: " << edgesFile << '\n'; clear(); return false; }
    getline(ef, line);
    size_t loaded = 0;
    while (getline(ef, line)) {
        if (line.empty()) continue;
        auto f = splitCsv(line);
        if (f.size() < 5) continue;
        try {
            long long from = stoll(f[0]), to = stoll(f[1]);
            double distance = stod(f[2]);
            long long way = stoll(f[3]);
            addEdge(from, to, distance, way, f[4]);
            ++loaded;
        } catch (...) {}
    }
    ef.close();
    if (!loaded || !getEdgeCount()) { cerr << "No valid road edges in CSV.\n"; clear(); return false; }
    cout << "Loaded directed OSM edges: " << getEdgeCount() << '\n';
    return true;
}

long long Graph::findNearestNode(double lat, double lon, double* distanceMeters) const {
    long long nearest = 0;
    double best = 1e100;
    Coordinate target{lat, lon};
    for (const auto& item : nodes) {
        double d = GeoUtils::calculateDistance(target, item.second.coordinate);
        if (d < best) { best = d; nearest = item.first; }
    }
    if (distanceMeters) *distanceMeters = best;
    return nearest;
}

RoadSnap Graph::findNearestRoadSegment(double lat, double lon) const {
    RoadSnap bestSnap;
    bestSnap.distanceMeters = 1e100;
    const Coordinate target{lat, lon};
    const double metersPerDegreeX = 111320.0 * cos(GeoUtils::toRadians(lat));
    const double metersPerDegreeY = 111320.0;

    // Project the GPS point onto every mapped directed road segment.
    // The segment's destination is used as the graph entry node, preserving
    // the direction of one-way OSM edges.
    for (const auto& entry : adjacencyList) {
        const Node* fromNode = getNode(entry.first);
        if (!fromNode) continue;

        for (const Edge& edge : entry.second) {
            const Node* toNode = getNode(edge.destination);
            if (!toNode) continue;

            const double ax = (fromNode->coordinate.longitude - lon) * metersPerDegreeX;
            const double ay = (fromNode->coordinate.latitude - lat) * metersPerDegreeY;
            const double bx = (toNode->coordinate.longitude - lon) * metersPerDegreeX;
            const double by = (toNode->coordinate.latitude - lat) * metersPerDegreeY;
            const double dx = bx - ax;
            const double dy = by - ay;
            const double lengthSquared = dx * dx + dy * dy;
            if (lengthSquared <= 0.000001) continue;

            double t = -((ax * dx) + (ay * dy)) / lengthSquared;
            t = max(0.0, min(1.0, t));
            const double px = ax + t * dx;
            const double py = ay + t * dy;
            const double distance = sqrt(px * px + py * py);

            if (distance < bestSnap.distanceMeters) {
                bestSnap.coordinate = {
                    fromNode->coordinate.latitude +
                        t * (toNode->coordinate.latitude - fromNode->coordinate.latitude),
                    fromNode->coordinate.longitude +
                        t * (toNode->coordinate.longitude - fromNode->coordinate.longitude)
                };
                bestSnap.routeNode = edge.destination;
                bestSnap.distanceMeters = distance;
                bestSnap.alongRoadMeters = (1.0 - t) * edge.distance;
                bestSnap.found = true;
            }
        }
    }

    if (!bestSnap.found) bestSnap.distanceMeters = 1e100;
    return bestSnap;
}

long long Graph::findNearestSafeNode(double lat, double lon,
                                     const DisasterManager& zones,
                                     double* distanceMeters) const {
    long long nearest = 0;
    double best = 1e100;
    const Coordinate target{lat, lon};

    for (const auto& item : nodes) {
        const Coordinate candidate = item.second.coordinate;
        if (zones.isLocationAffected(candidate)) continue;

        const double distance = GeoUtils::calculateDistance(target, candidate);
        if (distance < best) {
            best = distance;
            nearest = item.first;
        }
    }

    if (distanceMeters) *distanceMeters = best;
    return nearest;
}

void Graph::clear() { nodes.clear(); adjacencyList.clear(); }
