/* prg_geo.h -- the reference's prg geodesy procedures, RECONSTRUCTED from reference usage.
 * See prg_types.h for provenance. Ours, not copied. */

#ifndef NETLAB_PRG_GEO_H_INCL_
#define NETLAB_PRG_GEO_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef int             PrgT_Distance_Units_Type;
#define PrgC_Unit_Meters_Type           2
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
extern void     Prg_Geo_Degrees_To_Distances_Convert (double lat, double lon, double alt,
                                                      PrgT_Distance_Units_Type units,
                                                      double* x_ptr, double* y_ptr, double* z_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_GEO_H_INCL_ */
