/* prg_geo.h -- the reference's prg geodesy procedures, RECONSTRUCTED from reference usage.
 * See prg_types.h for provenance. Ours, not copied. */

#ifndef NETLAB_PRG_GEO_H_INCL_
#define NETLAB_PRG_GEO_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef int             PrgT_Distance_Units_Type;
/* kernel_include/prg.h:517-526 numbers the units 0 to 6 in this order; wireless/random_waypoint.pr.c
 * :243-256 maps a subnet's unit onto the four lengths. */
#define PrgC_Unit_Local_Type            0
#define PrgC_Unit_Degrees_Type          1
#define PrgC_Unit_Meters_Type           2
#define PrgC_Unit_Kilometers_Type       3
#define PrgC_Unit_Feet_Type             4
#define PrgC_Unit_Miles_Type            5
#define PrgC_Unit_Arc_Seconds           6
#define PrgC_Geocentric_Left_Sphere     1

/* Six arguments: three for each end point -- latitude, longitude and altitude. manet/grp_rte.pr.c
 * calls it with (-90.0, 0.0, 0.0, 0.0, 0.0, 0.0)-shaped literals, which is what fixes the grouping
 * as two triples rather than two pairs plus options. */
extern double   prg_geo_lat_long_distance_get (double lat_a, double long_a, double alt_a,
                                               double lat_b, double long_b, double alt_b);
extern double   prg_geo_bearing_compute (double lat_a, double long_a, double lat_b, double long_b);
extern int      prg_geo_geocentric_reference_get (void);
extern double   Prg_Geo_Great_Circle_Distance_Get (double lat_a, double long_a,
                                                   double lat_b, double long_b);
/* kernel_include/prg_geo.h:20-22 makes each capitalised name a macro over the lower-case one;
 * wireless/random_waypoint.pr.c:465 and :541 write them in lower case. The same refused
 * procedures. */
#define prg_geo_great_circle_distance_get       Prg_Geo_Great_Circle_Distance_Get
#define prg_geo_degrees_to_distances_convert    Prg_Geo_Degrees_To_Distances_Convert
/* kernel_include/prg_geo.h:32-38: a point, an offset from it in degrees, the unit, and the two
 * distances out. Until finding K57 this was declared (lat, lon, alt, units, x, y, z) -- seven
 * arguments in another order -- and the one reference call
 * (umts/umts_pathloss_file_support.ex.c:379) compiled against it only because
 * PrgC_Unit_Meters_Type was 0 here and a literal 0 is a null pointer: the unit went to a
 * double* and the latitude offset to the unit. With the kernel's 2 it stopped compiling, which is
 * how the declaration was found. */
extern void     Prg_Geo_Degrees_To_Distances_Convert (double longitude, double latitude,
                                                      double long_degrees, double lat_degrees,
                                                      PrgT_Distance_Units_Type units,
                                                      double* x_dist, double* y_dist);
/* kernel_include/prg_geo.h:40-46, the inverse: distances from a point to degrees. Refused, as the
 * other geodesy procedures are (src/prg_c_shim.cpp); wireless/random_waypoint.pr.c:264 and :312
 * call it. */
extern void     prg_geo_distances_to_degrees_convert (double longitude, double latitude,
                                                      double x_dist, double y_dist,
                                                      PrgT_Distance_Units_Type units,
                                                      double* long_degrees, double* lat_degrees);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_GEO_H_INCL_ */
