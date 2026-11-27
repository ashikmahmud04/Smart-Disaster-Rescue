
#ifndef GEO_UTILS_H
#define GEO_UTILS_H

struct Coordinate {
    double latitude;
    double longitude;
};

class GeoUtils {
public:
    static double calculateDistance(
        Coordinate a,
        Coordinate b
    );

    static double toRadians(double degree);
};

#endif
