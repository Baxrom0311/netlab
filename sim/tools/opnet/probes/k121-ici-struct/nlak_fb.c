/* The sentinel's address must differ from anything a get can leave in p. A string-kind get
 * through the untyped op_ici_attr_get copies its bytes over p, and an empty string clears p's
 * low byte only (a defect of ours, finding K144); a sentinel whose address ends in 0x00 then
 * reads as untouched (our K10, seen 2026-12-25 after a relink moved it). Of two adjacent
 * bytes, at most one has an address ending in 0x00, so nlak_sentinel names the other. */
static char nlak_sentinel_area[2];
#define nlak_sentinel (nlak_sentinel_area[(((size_t) nlak_sentinel_area) & 0xff) == 0])
static int nlak_target = 0;
int ams_atm_DRP_sim_attr_get (int trace_active);
