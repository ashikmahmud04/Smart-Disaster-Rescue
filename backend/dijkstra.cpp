
#include "dijkstra.h"
#include "geo_utils.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std;

namespace {

bool segmentHitsZone(Coordinate a, Coordinate b, const DisasterZone& z) {
    if (!z.active) return false;

    // Local equirectangular projection centered on the disaster zone.
    // Using the zone latitude avoids shifting the circle as the road segment changes.
    const double mx = 111320.0 * cos(GeoUtils::toRadians(z.location.latitude));
    const double my = 111320.0;

    const double ax = (a.longitude - z.location.longitude) * mx;
    const double ay = (a.latitude - z.location.latitude) * my;
    const double bx = (b.longitude - z.location.longitude) * mx;
    const double by = (b.latitude - z.location.latitude) * my;

    double dx = bx - ax;
    double dy = by - ay;

    double denom = dx * dx + dy * dy;

    double t = denom > 0
        ? -(ax * dx + ay * dy) / denom
        : 0;

    t = max(0.0, min(1.0, t));

    double x = ax + t * dx;
    double y = ay + t * dy;

    return x * x + y * y <= z.radius * z.radius;
}

bool blocked(Coordinate a, Coordinate b, const DisasterManager& zones) {
    for (const auto& z : zones.getAllZones()) {
        if (segmentHitsZone(a, b, z)) {
            return true;
        }
    }

    return false;
}

PathResult run(
    const Graph& graph,
    const DisasterManager* zones,
    long long start,
    long long destination,
    long long bannedA = 0,
    long long bannedB = 0
) {
    PathResult result;

    if (!graph.hasNode(start) || !graph.hasNode(destination)) {
        return result;
    }

    const Node* sn = graph.getNode(start);
    const Node* dn = graph.getNode(destination);

    if (!sn || !dn) {
        return result;
    }

    if (zones &&
        (zones->isLocationAffected(sn->coordinate) ||
         zones->isLocationAffected(dn->coordinate))) {
        return result;
    }

    if (start == destination) {
        result.found = true;
        result.path.push_back(start);
        return result;
    }

    unordered_map<long long, double> dist;
    unordered_map<long long, long long> parent;
    unordered_set<long long> settled;

    priority_queue<
        pair<double, long long>,
        vector<pair<double, long long> >,
        greater<pair<double, long long> >
    > pq;

    dist[start] = 0.0;
    pq.push(make_pair(0.0, start));

    while (!pq.empty()) {

        // GCC 6.3 compatible replacement for C++17 structured binding
        pair<double, long long> current = pq.top();
        pq.pop();

        double cost = current.first;
        long long u = current.second;

        unordered_map<long long, double>::iterator dit = dist.find(u);

        if (dit == dist.end() ||
            cost > dit->second ||
            !settled.insert(u).second) {
            continue;
        }

        ++result.exploredNodes;

        if (u == destination) {
            break;
        }

        const Node* un = graph.getNode(u);

        if (!un) {
            continue;
        }

        for (const auto& e : graph.getNeighbors(u)) {

            ++result.visitedEdges;

            if ((u == bannedA && e.destination == bannedB) ||
                (u == bannedB && e.destination == bannedA)) {
                continue;
            }

            const Node* vn = graph.getNode(e.destination);

            if (!vn) {
                continue;
            }

            if (zones &&
                (zones->isLocationAffected(vn->coordinate) ||
                 blocked(un->coordinate, vn->coordinate, *zones))) {
                continue;
            }

            double next = cost + e.distance;

            unordered_map<long long, double>::iterator it =
                dist.find(e.destination);

            if (it == dist.end() || next < it->second) {

                dist[e.destination] = next;
                parent[e.destination] = u;

                pq.push(make_pair(next, e.destination));
            }
        }
    }

    unordered_map<long long, double>::iterator found =
        dist.find(destination);

    if (found == dist.end()) {
        return result;
    }

    result.found = true;
    result.totalDistance = found->second;

    for (long long at = destination; at != start;) {

        result.path.push_back(at);

        unordered_map<long long, long long>::iterator it =
            parent.find(at);

        if (it == parent.end()) {
            result = PathResult();
            return result;
        }

        at = it->second;
    }

    result.path.push_back(start);

    reverse(result.path.begin(), result.path.end());

    return result;
}

} // namespace

PathResult Dijkstra::findShortestPath(
    const Graph& g,
    long long s,
    long long d
) {
    return run(g, NULL, s, d);
}

PathResult Dijkstra::findSafePath(
    const Graph& g,
    const DisasterManager& z,
    long long s,
    long long d
) {
    return run(g, &z, s, d);
}

PathResult Dijkstra::findAlternativePath(
    const Graph& g,
    const DisasterManager& z,
    long long s,
    long long d,
    const PathResult& primary
) {
    PathResult best;

    if (!primary.found || primary.path.size() < 2) {
        return best;
    }

    // Try a small, spread-out sample of primary-route edges.
    vector<size_t> indexes;

    const size_t edgeCount = primary.path.size() - 1;

    for (size_t k = 0; k < 5; ++k) {

        size_t index = (edgeCount <= 5)
            ? k
            : (k * (edgeCount - 1) / 4);

        if (index < edgeCount &&
            (indexes.empty() || indexes.back() != index)) {
            indexes.push_back(index);
        }
    }

    for (size_t i : indexes) {

        PathResult candidate = run(
            g,
            &z,
            s,
            d,
            primary.path[i],
            primary.path[i + 1]
        );

        if (candidate.found &&
            candidate.path != primary.path &&
            (!best.found ||
             candidate.totalDistance < best.totalDistance)) {

            best = std::move(candidate);
        }
    }

    return best;
}
