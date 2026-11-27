
#include "disaster.h"

#include <iostream>

using namespace std;

void DisasterManager::addZone(DisasterZone zone) {

    if (zone.radius <= 0 ||
        zone.severity < 1 ||
        zone.severity > 5) {
        return;
    }

    zones.push_back(zone);
}

bool DisasterManager::removeZone(int id) {

    for (auto it = zones.begin();
         it != zones.end(); ++it) {

        if (it->id == id) {
            zones.erase(it);
            return true;
        }
    }

    return false;
}

bool DisasterManager::setZoneActive(int id, bool active) {
    for (auto& zone : zones) {
        if (zone.id == id) {
            zone.active = active;
            return true;
        }
    }
    return false;
}

void DisasterManager::displayZones() const {

    cout << "\nDISASTER ZONES\n";
    cout << "-----------------------------\n";

    for (const auto& zone : zones) {

        cout << "ID: " << zone.id << endl;
        cout << "Type: " << zone.type << endl;
        cout << "Location Name: " << (zone.locationName.empty() ? "Unspecified" : zone.locationName) << endl;

        cout << "Location: "
             << zone.location.latitude << ", "
             << zone.location.longitude << endl;

        cout << "Radius: "
             << zone.radius << " meters\n";

        cout << "Severity: "
             << zone.severity << "/5\n";

        cout << "Status: "
             << (zone.active ? "ACTIVE" : "INACTIVE")
             << endl;

        cout << "-----------------------------\n";
    }
}

bool DisasterManager::isLocationAffected(
    Coordinate location
) const {

    for (const auto& zone : zones) {

        if (!zone.active) {
            continue;
        }

        double distance =
            GeoUtils::calculateDistance(
                location,
                zone.location
            );

        if (distance <= zone.radius) {
            return true;
        }
    }

    return false;
}

vector<DisasterZone> DisasterManager::getAffectedZones(
    Coordinate location
) const {

    vector<DisasterZone> affected;

    for (const auto& zone : zones) {

        if (!zone.active) {
            continue;
        }

        double distance =
            GeoUtils::calculateDistance(
                location,
                zone.location
            );

        if (distance <= zone.radius) {
            affected.push_back(zone);
        }
    }

    return affected;
}

const vector<DisasterZone>&
DisasterManager::getAllZones() const {
    return zones;
}

int DisasterManager::getTotalZones() const {
    return static_cast<int>(zones.size());
}
