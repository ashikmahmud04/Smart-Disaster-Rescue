
#include <iostream>
#include <sstream>
#include <fstream>
#include <string>
#include <vector>
#include <regex>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <cstdlib>
#include <utility>

#include "graph.h"
#include "disaster.h"
#include "dijkstra.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using Socket = SOCKET;
const Socket INVALID_SOCKET_VALUE = INVALID_SOCKET;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
using Socket = int;
const Socket INVALID_SOCKET_VALUE = -1;
#endif

using namespace std;

static Graph graph;
static DisasterManager disasterManager;

static const string ADMIN_USERNAME = "admin";
static const string ADMIN_PASSWORD = "ResQAdmin2026!";
static const string ADMIN_TOKEN = "RESQ_ADMIN_SESSION_2026_CHANGE_ME";

struct Report {
    int id;
    string type;
    string locationName;
    string details;
    Coordinate location;
    double radius;
    int severity;
};

static vector<Report> pendingReports;
static int nextReportId = 1;
static int nextZoneId = 1;

// ----------------------------------------
// JSON HELPERS
// ----------------------------------------

static string jsonEscape(const string& s) {
    string o;

    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);

        switch (c) {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': break;
            case '\t': o += "\\t"; break;
            default:
                if (c >= 32) o += static_cast<char>(c);
        }
    }

    return o;
}

static string num(double v) {
    ostringstream o;
    o << fixed << setprecision(6) << v;
    return o.str();
}

static string getString(
    const string& body,
    const string& key,
    const string& fallback = ""
) {
    string pattern =
        "\"" + key + "\"\\s*:\\s*\"((?:\\\\.|[^\"\\\\])*)\"";

    regex r(pattern);
    smatch m;

    if (!regex_search(body, m, r))
        return fallback;

    string value = m[1].str();
    string result;

    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            char next = value[++i];

            switch (next) {
                case 'n': result += '\n'; break;
                case 't': result += '\t'; break;
                case 'r': result += '\r'; break;
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                default: result += next;
            }
        } else {
            result += value[i];
        }
    }

    return result;
}

static double getNumber(
    const string& body,
    const string& key,
    double fallback = 0
) {
    string pattern =
        "\"" + key + "\"\\s*:\\s*(-?[0-9]+(?:\\.[0-9]+)?)";

    regex r(pattern);
    smatch m;

    if (regex_search(body, m, r))
        return atof(m[1].str().c_str());

    return fallback;
}

static bool isAdmin(const string& headers) {
    return headers.find("X-Admin-Token: " + ADMIN_TOKEN) != string::npos ||
           headers.find("x-admin-token: " + ADMIN_TOKEN) != string::npos;
}

// ----------------------------------------
// DISASTER ZONE JSON
// ----------------------------------------

static string zonesJson() {
    ostringstream o;

    o << "{\"disasters\":[";
    const auto& zones = disasterManager.getAllZones();

    for (size_t i = 0; i < zones.size(); ++i) {
        const auto& z = zones[i];

        if (i) o << ",";

        o << "{"
          << "\"id\":" << z.id
          << ",\"type\":\"" << jsonEscape(z.type) << "\""
          << ",\"locationName\":\"" << jsonEscape(z.locationName) << "\""
          << ",\"lat\":" << num(z.location.latitude)
          << ",\"lng\":" << num(z.location.longitude)
          << ",\"radius\":" << num(z.radius)
          << ",\"severity\":" << z.severity
          << ",\"active\":" << (z.active ? "true" : "false")
          << "}";
    }

    o << "]}";
    return o.str();
}

// ----------------------------------------
// PENDING REPORT JSON
// ----------------------------------------

static string reportsJson() {
    ostringstream o;

    o << "{\"reports\":[";

    for (size_t i = 0; i < pendingReports.size(); ++i) {
        const Report& r = pendingReports[i];

        if (i) o << ",";

        o << "{"
          << "\"id\":" << r.id
          << ",\"type\":\"" << jsonEscape(r.type) << "\""
          << ",\"locationName\":\"" << jsonEscape(r.locationName) << "\""
          << ",\"details\":\"" << jsonEscape(r.details) << "\""
          << ",\"lat\":" << num(r.location.latitude)
          << ",\"lng\":" << num(r.location.longitude)
          << ",\"radius\":" << num(r.radius)
          << ",\"severity\":" << r.severity
          << "}";
    }

    o << "]}";
    return o.str();
}

// ----------------------------------------
// ROUTE JSON
// ----------------------------------------

static string pathJson(const PathResult& r) {
    ostringstream o;

    o << "{\"found\":" << (r.found ? "true" : "false")
      << ",\"distance\":" << num(r.totalDistance)
      << ",\"exploredNodes\":" << r.exploredNodes
      << ",\"visitedEdges\":" << r.visitedEdges
      << ",\"path\":[";

    bool first = true;

    for (size_t i = 0; i < r.path.size(); ++i) {
        const Node* n = graph.getNode(r.path[i]);

        if (!n) continue;

        if (!first) o << ",";
        first = false;

        o << "{"
          << "\"id\":" << n->id
          << ",\"lat\":" << num(n->coordinate.latitude)
          << ",\"lng\":" << num(n->coordinate.longitude)
          << "}";
    }

    o << "]}";
    return o.str();
}

static string routeJson(const string& body) {
    const double slat = getNumber(body, "startLat", 999);
    const double slng = getNumber(body, "startLng", 999);
    const double dlat = getNumber(body, "destinationLat", 999);
    const double dlng = getNumber(body, "destinationLng", 999);

    if (!isfinite(slat) || !isfinite(slng) || !isfinite(dlat) || !isfinite(dlng) ||
        slat < -90 || slat > 90 || slng < -180 || slng > 180 ||
        dlat < -90 || dlat > 90 || dlng < -180 || dlng > 180) {
        return "{\"error\":\"Select valid start and destination coordinates on the map.\"}";
    }

    const Coordinate requestedStart{slat, slng};
    const Coordinate requestedDestination{dlat, dlng};

    // A start point inside an active hazard must never be silently treated as safe.
    if (disasterManager.isLocationAffected(requestedStart)) {
        return "{\"error\":\"Your selected start point is inside an active Disaster Zone. Choose a safe starting point outside the red zone.\",\"reason\":\"START_IN_DISASTER_ZONE\"}";
    }

    double startSnapDistance = 0.0;
    double destinationSnapDistance = 0.0;
    const RoadSnap startRoadSnap = graph.findNearestRoadSegment(slat, slng);
    if (!startRoadSnap.found || startRoadSnap.distanceMeters > 5000.0) {
        return "{\"error\":\"No mapped road segment found within 5 km of your current location.\",\"reason\":\"START_TOO_FAR_FROM_ROAD\"}";
    }
    startSnapDistance = startRoadSnap.distanceMeters;
    const long long startNode = startRoadSnap.routeNode;
    const Node* startRoadNode = graph.getNode(startNode);
    if (!startRoadNode) {
        return "{\"error\":\"Could not locate the nearest road segment.\"}";
    }
    if (disasterManager.isLocationAffected(startRoadSnap.coordinate) ||
        disasterManager.isLocationAffected(startRoadNode->coordinate)) {
        return "{\"error\":\"The nearest road segment is inside a Disaster Zone. Select a safe location outside the hazard area.\",\"reason\":\"START_ROAD_BLOCKED\"}";
    }

    // Destination behavior (Option BOTH): if the selected destination or its
    // nearest road node is hazardous, route to the closest safe OSM road node.
    const bool requestedDestinationAffected =
        disasterManager.isLocationAffected(requestedDestination);

    long long destinationNode = graph.findNearestNode(
        dlat, dlng, &destinationSnapDistance);
    const Node* nearestDestinationNode = graph.getNode(destinationNode);

    const bool nearestRoadAffected = !nearestDestinationNode ||
        disasterManager.isLocationAffected(nearestDestinationNode->coordinate);

    const bool redirected = requestedDestinationAffected || nearestRoadAffected;
    if (redirected) {
        destinationNode = graph.findNearestSafeNode(
            dlat, dlng, disasterManager, &destinationSnapDistance);
        if (!destinationNode) {
            return "{\"error\":\"The selected destination is in a Disaster Zone and no safe road point exists in the loaded OSM graph.\",\"reason\":\"NO_SAFE_DESTINATION\"}";
        }
    }

    if (!destinationNode || destinationSnapDistance > 5000.0) {
        return "{\"error\":\"No suitable OSM road node found within 5 km of the selected destination. Select a point closer to a mapped road.\",\"reason\":\"DESTINATION_TOO_FAR_FROM_ROAD\"}";
    }

    const Node* destinationRoadNode = graph.getNode(destinationNode);
    if (!destinationRoadNode) {
        return "{\"error\":\"Could not locate the destination road node.\"}";
    }

    PathResult safe = Dijkstra::findSafePath(
        graph, disasterManager, startNode, destinationNode);

    PathResult alternative;
    if (safe.found) {
        // Include the short GPS-to-road gap and the remaining part of the
        // snapped OSM segment in the displayed route distance.
        safe.totalDistance += startSnapDistance + startRoadSnap.alongRoadMeters;
        alternative = Dijkstra::findAlternativePath(
            graph, disasterManager, startNode, destinationNode, safe);
        if (alternative.found) {
            alternative.totalDistance += startSnapDistance + startRoadSnap.alongRoadMeters;
        }
    }

    ostringstream o;
    o << "{"
      << "\"requestedDestination\":{\"lat\":" << num(dlat)
      << ",\"lng\":" << num(dlng) << "},"
      << "\"destinationInDisasterZone\":" << (requestedDestinationAffected ? "true" : "false") << ","
      << "\"destinationRedirected\":" << (redirected ? "true" : "false") << ","
      << "\"startSnap\":{\"lat\":" << num(startRoadSnap.coordinate.latitude)
      << ",\"lng\":" << num(startRoadSnap.coordinate.longitude)
      << ",\"distance\":" << num(startSnapDistance)
      << ",\"roadDistance\":" << num(startRoadSnap.alongRoadMeters) << "},"
      << "\"destinationSnap\":{\"lat\":" << num(destinationRoadNode->coordinate.latitude)
      << ",\"lng\":" << num(destinationRoadNode->coordinate.longitude)
      << ",\"distance\":" << num(destinationSnapDistance) << "},"
      << "\"safe\":" << pathJson(safe) << ","
      << "\"alternative\":" << pathJson(alternative)
      << "}";
    return o.str();
}

// ----------------------------------------
// HTTP HELPERS
// ----------------------------------------

static string contentType(const string& p) {
    if (p.size() >= 5 && p.substr(p.size() - 5) == ".html")
        return "text/html; charset=utf-8";

    if (p.size() >= 4 && p.substr(p.size() - 4) == ".css")
        return "text/css; charset=utf-8";

    if (p.size() >= 3 && p.substr(p.size() - 3) == ".js")
        return "application/javascript; charset=utf-8";

    if (p.size() >= 4 && p.substr(p.size() - 4) == ".svg")
        return "image/svg+xml";

    return "application/octet-stream";
}

static string queryValue(const string& q, const string& k) {
    string token = k + "=";

    size_t p = q.find(token);

    if (p == string::npos)
        return "";

    p += token.size();

    size_t e = q.find('&', p);

    return q.substr(
        p,
        e == string::npos ? string::npos : e - p
    );
}

static void closeSocket(Socket s) {
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}

static void sendResponse(
    Socket c,
    int status,
    const string& type,
    const string& body
) {
    string reason =
        status == 200 ? "OK" :
        status == 400 ? "Bad Request" :
        status == 401 ? "Unauthorized" :
        status == 404 ? "Not Found" :
        status == 503 ? "Service Unavailable" :
        "Internal Server Error";

    ostringstream h;

    h << "HTTP/1.1 " << status << " " << reason << "\r\n"
      << "Content-Type: " << type << "\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Access-Control-Allow-Origin: *\r\n"
      << "Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n"
      << "Access-Control-Allow-Headers: Content-Type, X-Admin-Token\r\n"
      << "Connection: close\r\n\r\n"
      << body;

    string data = h.str();
    size_t sent = 0;

    while (sent < data.size()) {
        int n = send(
            c,
            data.data() + sent,
            static_cast<int>(data.size() - sent),
            0
        );

        if (n <= 0) break;

        sent += static_cast<size_t>(n);
    }
}

// ----------------------------------------
// CLIENT REQUEST HANDLER
// ----------------------------------------

static void handleClient(Socket client) {
    string req;
    char buf[8192];

    size_t he = string::npos;
    size_t cl = 0;

    // Read HTTP headers
    while ((he = req.find("\r\n\r\n")) == string::npos) {
        int n = recv(client, buf, sizeof(buf), 0);

        if (n <= 0) {
            closeSocket(client);
            return;
        }

        req.append(buf, n);

        if (req.size() > 1024 * 1024) {
            closeSocket(client);
            return;
        }
    }

    string headers = req.substr(0, he);

    smatch m;

    regex cr(
        "Content-Length:\\s*([0-9]+)",
        regex_constants::icase
    );

    if (regex_search(headers, m, cr)) {
        cl = static_cast<size_t>(
            strtoul(m[1].str().c_str(), nullptr, 10)
        );
    }

    size_t bs = he + 4;

    while (req.size() - bs < cl) {
        int n = recv(client, buf, sizeof(buf), 0);

        if (n <= 0) break;

        req.append(buf, n);
    }

    istringstream first(
        req.substr(0, req.find("\r\n"))
    );

    string method, target, version;

    first >> method >> target >> version;

    size_t qp = target.find('?');

    string path =
        qp == string::npos ? target : target.substr(0, qp);

    string query =
        qp == string::npos ? "" : target.substr(qp + 1);

    string body =
        bs <= req.size()
        ? req.substr(bs, min(cl, req.size() - bs))
        : "";

    // OPTIONS
    if (method == "OPTIONS") {
        sendResponse(client, 200, "text/plain", "");
        closeSocket(client);
        return;
    }

    // ------------------------------------
    // HEALTH CHECK
    // ------------------------------------

    if (method == "GET" && path == "/api/health") {
        bool loaded = graph.getNodeCount() > 0;

        ostringstream o;

        o << "{"
          << "\"status\":\"" << (loaded ? "ok" : "error") << "\""
          << ",\"nodes\":" << graph.getNodeCount()
          << ",\"edges\":" << graph.getEdgeCount()
          << "}";

        sendResponse(
            client,
            loaded ? 200 : 503,
            "application/json",
            o.str()
        );
    }

    // ------------------------------------
    // PUBLIC MAP STATE
    // ------------------------------------

    else if (method == "GET" && path == "/api/state") {
        ostringstream o;

        o << "{"
          << "\"graph\":{"
          << "\"nodes\":" << graph.getNodeCount()
          << ",\"edges\":" << graph.getEdgeCount()
          << "},"
          << "\"incidentData\":" << zonesJson()
          << "}";

        sendResponse(
            client,
            200,
            "application/json",
            o.str()
        );
    }

    // ------------------------------------
    // SAFE ROUTE
    // ------------------------------------

    else if (method == "POST" && path == "/api/route") {
        if (!graph.getNodeCount()) {
            sendResponse(
                client,
                503,
                "application/json",
                "{\"error\":\"Road graph is not loaded. Run the OSM converter first.\"}"
            );
        } else {
            sendResponse(
                client,
                200,
                "application/json",
                routeJson(body)
            );
        }
    }

    // ------------------------------------
    // PUBLIC DISASTER REPORT SUBMISSION
    // ------------------------------------

    else if (method == "POST" && path == "/api/reports") {
        string type = getString(body, "type", "Flood");
        string name = getString(body, "locationName");
        string details = getString(body, "details");

        double lat = getNumber(body, "lat", 999);
        double lng = getNumber(body, "lng", 999);
        double radius = getNumber(body, "radius", 500);

        int severity = static_cast<int>(
            getNumber(body, "severity", 3)
        );

        if (
            name.empty() ||
            type.empty() ||
            lat < -90 || lat > 90 ||
            lng < -180 || lng > 180 ||
            radius < 50 || radius > 50000 ||
            severity < 1 || severity > 5
        ) {
            sendResponse(
                client,
                400,
                "application/json",
                "{\"error\":\"Please provide valid disaster details and select a map location.\"}"
            );
        } else {
            pendingReports.push_back({
                nextReportId++,
                type,
                name,
                details,
                {lat, lng},
                radius,
                severity
            });

            sendResponse(
                client,
                200,
                "application/json",
                "{\"ok\":true,\"message\":\"Submitted. Waiting for admin verification.\"}"
            );
        }
    }

    // ------------------------------------
    // ADMIN LOGIN
    // ------------------------------------

    else if (method == "POST" && path == "/api/admin/login") {
        string username = getString(body, "username");
        string password = getString(body, "password");

        if (
            username == ADMIN_USERNAME &&
            password == ADMIN_PASSWORD
        ) {
            sendResponse(
                client,
                200,
                "application/json",
                "{\"ok\":true,\"token\":\"" + ADMIN_TOKEN + "\"}"
            );
        } else {
            sendResponse(
                client,
                401,
                "application/json",
                "{\"error\":\"Invalid admin username or password.\"}"
            );
        }
    }

    // ------------------------------------
    // ADMIN: VIEW PENDING REPORTS
    // ------------------------------------

    else if (
        method == "GET" &&
        path == "/api/admin/reports"
    ) {
        if (!isAdmin(headers)) {
            sendResponse(
                client,
                401,
                "application/json",
                "{\"error\":\"Admin login required.\"}"
            );
        } else {
            sendResponse(
                client,
                200,
                "application/json",
                reportsJson()
            );
        }
    }

    // ------------------------------------
    // ADMIN: APPROVE OR REJECT REPORT
    // ------------------------------------

    else if (
        method == "POST" &&
        path == "/api/admin/reports"
    ) {
        if (!isAdmin(headers)) {
            sendResponse(
                client,
                401,
                "application/json",
                "{\"error\":\"Admin login required.\"}"
            );
        } else {
            int id = static_cast<int>(
                getNumber(body, "id", -1)
            );

            string action = getString(body, "action");

            vector<Report>::iterator it = find_if(
                pendingReports.begin(),
                pendingReports.end(),
                [id](const Report& r) {
                    return r.id == id;
                }
            );

            if (it == pendingReports.end()) {
                sendResponse(
                    client,
                    404,
                    "application/json",
                    "{\"error\":\"Submission not found.\"}"
                );
            } else if (
                action != "approve" &&
                action != "reject"
            ) {
                sendResponse(
                    client,
                    400,
                    "application/json",
                    "{\"error\":\"Action must be approve or reject.\"}"
                );
            } else {
                if (action == "approve") {
                    disasterManager.addZone({
                        nextZoneId++,
                        it->type,
                        it->location,
                        it->radius,
                        it->severity,
                        true,
                        it->locationName
                    });
                }

                pendingReports.erase(it);

                sendResponse(
                    client,
                    200,
                    "application/json",
                    "{\"ok\":true,\"reports\":" +
                    reportsJson() +
                    ",\"zones\":" +
                    zonesJson() +
                    "}"
                );
            }
        }
    }

    // ------------------------------------
    // ADMIN: DELETE APPROVED DISASTER ZONE
    // ------------------------------------

    else if (
        method == "DELETE" &&
        path == "/api/disasters"
    ) {
        if (!isAdmin(headers)) {
            sendResponse(
                client,
                401,
                "application/json",
                "{\"error\":\"Only admin can remove an approved Disaster Zone.\"}"
            );
        } else {
            int id = atoi(
                queryValue(query, "id").c_str()
            );

            bool removed = disasterManager.removeZone(id);

            sendResponse(
                client,
                200,
                "application/json",
                string("{\"removed\":") +
                (removed ? "true" : "false") +
                ",\"data\":" +
                zonesJson() +
                "}"
            );
        }
    }

    // ------------------------------------
    // FRONTEND FILES
    // ------------------------------------

    else {
        string rel = path == "/" ? "/index.html" : path;

        if (rel.find("..") != string::npos) {
            sendResponse(
                client,
                400,
                "text/plain",
                "Invalid path"
            );
        } else {
            ifstream f("frontend" + rel, ios::binary);

            if (!f) {
                sendResponse(
                    client,
                    404,
                    "text/plain",
                    "File not found: " + rel
                );
            } else {
                ostringstream x;
                x << f.rdbuf();

                sendResponse(
                    client,
                    200,
                    contentType(rel),
                    x.str()
                );
            }
        }
    }

    closeSocket(client);
}

// ----------------------------------------
// MAIN SERVER
// ----------------------------------------

int main(int argc, char* argv[]) {
    int port = 8080;

    if (argc > 1)
        port = atoi(argv[1]);

    cout << "Loading real OSM road graph...\n";

    if (!graph.loadFromCsv(
        "backend/data/osm_nodes.csv",
        "backend/data/osm_edges.csv"
    )) {
        cerr << "\nOSM CSV files are missing or could not be loaded.\n";
        cerr << "Run: python backend/osm_to_graph.py\n";
    }

    // Set next zone ID from existing zones, if any.
    const auto& zones = disasterManager.getAllZones();

    for (size_t i = 0; i < zones.size(); ++i) {
        nextZoneId = max(nextZoneId, zones[i].id + 1);
    }

#ifdef _WIN32
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cerr << "Winsock initialization failed.\n";
        return 1;
    }
#endif

    Socket server = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if (server == INVALID_SOCKET_VALUE) {
        cerr << "Could not create server socket.\n";
        return 1;
    }

    int reuse = 1;

#ifdef _WIN32
    setsockopt(
        server,
        SOL_SOCKET,
        SO_REUSEADDR,
        reinterpret_cast<const char*>(&reuse),
        sizeof(reuse)
    );
#else
    setsockopt(
        server,
        SOL_SOCKET,
        SO_REUSEADDR,
        &reuse,
        sizeof(reuse)
    );
#endif

    sockaddr_in addr = {};

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(
        static_cast<unsigned short>(port)
    );

    if (
        bind(
            server,
            reinterpret_cast<sockaddr*>(&addr),
            sizeof(addr)
        ) < 0
    ) {
        cerr << "Port " << port << " is busy.\n";

        closeSocket(server);

#ifdef _WIN32
        WSACleanup();
#endif

        return 1;
    }

    if (listen(server, 32) < 0) {
        cerr << "Could not listen.\n";

        closeSocket(server);

#ifdef _WIN32
        WSACleanup();
#endif

        return 1;
    }

    cout << "\n====================================\n";
    cout << " SMART DISASTER RESCUE - ResQ\n";
    cout << "====================================\n";

    cout << "Dashboard: http://localhost:" << port << "\n";
    cout << "API:       http://localhost:" << port << "/api/health\n";

    cout << "Graph nodes: " << graph.getNodeCount() << "\n";
    cout << "Directed edges: " << graph.getEdgeCount() << "\n";

    cout << "Admin username: " << ADMIN_USERNAME << "\n";
    cout << "Admin password: " << ADMIN_PASSWORD << "\n";

    cout << "Press Ctrl+C to stop.\n\n";

    // GCC 6.3 win32-thread compatible:
    // Handle one client at a time, without std::thread or std::mutex.

    while (true) {
        sockaddr_in ca = {};

#ifdef _WIN32
        int len = sizeof(ca);
#else
        socklen_t len = sizeof(ca);
#endif

        Socket c = accept(
            server,
            reinterpret_cast<sockaddr*>(&ca),
            &len
        );

        if (c == INVALID_SOCKET_VALUE)
            continue;

        handleClient(c);
    }

    closeSocket(server);

#ifdef _WIN32
    WSACleanup();
#endif

    return 0;
}
