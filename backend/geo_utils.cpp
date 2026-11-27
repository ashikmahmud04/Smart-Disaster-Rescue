
#include "geo_utils.h"
#include <cmath>

const double EARTH_RADIUS = 6371000.0;
const double PI_VALUE = 3.14159265358979323846;

double GeoUtils::toRadians(double degree) {
    return degree * PI_VALUE / 180.0;
}

double GeoUtils::calculateDistance(
    Coordinate a,
    Coordinate b
) {
    double lat1 = toRadians(a.latitude);
    double lon1 = toRadians(a.longitude);

    double lat2 = toRadians(b.latitude);
    double lon2 = toRadians(b.longitude);

    double dLat = lat2 - lat1;
    double dLon = lon2 - lon1;

    double h =
        pow(sin(dLat / 2), 2) +
        cos(lat1) * cos(lat2) *
        pow(sin(dLon / 2), 2);

    double centralAngle =
        2 * atan2(sqrt(h), sqrt(1 - h));

    return EARTH_RADIUS * centralAngle;
}
