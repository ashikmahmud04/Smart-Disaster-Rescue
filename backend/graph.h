#ifndef GRAPH_H
#define GRAPH_H

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>
#include "geo_utils.h"

class DisasterManager;

struct Node {
    long long id{};
    Coordinate coordinate{};
};

struct RoadSnap {
    Coordinate coordinate{};
    long long routeNode{};
    double distanceMeters{};
    double alongRoadMeters{};
    bool found = false;
};

struct Edge {
    long long destination{};
    double distance{}; // meters
    long long wayId{};
    std::string roadName;
};

class Graph {
private:
    std::unordered_map<long long, Node> nodes;
    std::unordered_map<long long, std::vector<Edge>> adjacencyList;

public:
    void reserve(std::size_t nodeCount, std::size_t edgeCount);
    void addNode(long long id, Coordinate coordinate);
    void addEdge(long long from, long long to, double distance,
                 long long wayId = 0, const std::string& roadName = "");
    const Node* getNode(long long id) const;
    const std::vector<Edge>& getNeighbors(long long id) const;
    bool hasNode(long long id) const;
    std::size_t getNodeCount() const;
    std::size_t getEdgeCount() const;
    bool loadFromCsv(const std::string& nodesFile, const std::string& edgesFile);
    long long findNearestNode(double latitude, double longitude,
                              double* distanceMeters = nullptr) const;
    RoadSnap findNearestRoadSegment(double latitude, double longitude) const;
    long long findNearestSafeNode(double latitude, double longitude,
                                  const DisasterManager& zones,
                                  double* distanceMeters = nullptr) const;
    void clear();
};

#endif
