/* The sentinel a structure get is given: its address must differ from nil and from anything a
 * partial write could leave, so of two adjacent bytes it names the one whose address does not
 * end in 0x00 (the K121 probe's lesson, sim/tools/opnet/probes/k121-ici-struct/nlak_fb.c). */
static char nlua_sentinel_area[2];
#define nlua_sentinel (nlua_sentinel_area[(((size_t) nlua_sentinel_area) & 0xff) == 0])
