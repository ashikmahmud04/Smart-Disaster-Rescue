#ifndef DIJKSTRA_H
#define DIJKSTRA_H

#include "graph.h"
#include "disaster.h"
#include <vector>

struct PathResult {
    bool found = false;
    double totalDistance = 0.0;
    std::vector<long long> path;
    std::size_t exploredNodes = 0;
    std::size_t visitedEdges = 0;
};

class Dijkstra {
public:
    static PathResult findShortestPath(const Graph& graph, long long start, long long destination);
    static PathResult findSafePath(const Graph& graph, const DisasterManager& zones,
                                   long long start, long long destination);
    static PathResult findAlternativePath(const Graph& graph, const DisasterManager& zones,
                                          long long start, long long destination,
                                          const PathResult& primary);
};

#endif
