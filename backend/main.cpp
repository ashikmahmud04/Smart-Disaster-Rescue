
#include <iostream>
#include "graph.h"
#include "disaster.h"
#include "dijkstra.h"

using namespace std;

int main() {

    Graph graph;
    DisasterManager disasterManager;

    // Create road nodes
    graph.addNode(1, {24.3700, 88.6000});
    graph.addNode(2, {24.3745, 88.6042});
    graph.addNode(3, {24.3680, 88.6100});
    graph.addNode(4, {24.3800, 88.6150});

    // Create roads
    graph.addRoadConnection(1, 2);
    graph.addRoadConnection(2, 4);

    graph.addRoadConnection(1, 3);
    graph.addRoadConnection(3, 4);

    // Add disaster zone around Node 2
    DisasterZone flood = {
        1,
        "Flood",
        {24.3745, 88.6042},
        500,
        5,
        true
    };

    disasterManager.addZone(flood);

    cout << "================================\n";
    cout << " SMART DISASTER RESCUE SYSTEM\n";
    cout << "================================\n";

    cout << "\nSTART NODE: 1";
    cout << "\nDESTINATION NODE: 4\n";

    // Normal shortest path
    PathResult normal =
        Dijkstra::findShortestPath(graph, 1, 4);

    cout << "\nNORMAL SHORTEST ROUTE\n";
    cout << "-----------------------------\n";

    if (normal.found) {
        for (size_t i = 0; i < normal.path.size(); i++) {
            cout << normal.path[i];

            if (i + 1 < normal.path.size()) {
                cout << " -> ";
            }
        }

        cout << "\nDistance: "
             << normal.totalDistance << " meters\n";
    }

    // Disaster safe path
    PathResult safe =
        Dijkstra::findSafePath(
            graph,
            disasterManager,
            1,
            4
        );

    cout << "\nDISASTER SAFE ROUTE\n";
    cout << "-----------------------------\n";

    if (safe.found) {

        cout << "Safe Route: ";

        for (size_t i = 0; i < safe.path.size(); i++) {
            cout << safe.path[i];

            if (i + 1 < safe.path.size()) {
                cout << " -> ";
            }
        }

        cout << "\nSafe Distance: "
             << safe.totalDistance << " meters\n";

    } else {
        cout << "No safe route available!\n";
    }

    cout << "\nSafe Route Test Completed!\n";

    return 0;
}
