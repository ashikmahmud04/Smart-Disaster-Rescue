
#ifndef DISASTER_H
#define DISASTER_H

#include <string>
#include <vector>
#include "geo_utils.h"

struct DisasterZone {
    int id;
    std::string type;
    Coordinate location;
    double radius;
    int severity;
    bool active;
    std::string locationName;
};

class DisasterManager {
private:
    std::vector<DisasterZone> zones;

public:
    void addZone(DisasterZone zone);

    bool removeZone(int id);

    bool setZoneActive(int id, bool active);

    void displayZones() const;

    bool isLocationAffected(Coordinate location) const;

    std::vector<DisasterZone> getAffectedZones(
        Coordinate location
    ) const;

    const std::vector<DisasterZone>& getAllZones() const;

    int getTotalZones() const;
};

#endif
