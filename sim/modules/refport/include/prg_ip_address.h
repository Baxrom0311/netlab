/* prg_ip_address.h -- the reference's prg IP-address value type, RECONSTRUCTED from reference
 * usage. See prg_types.h for the provenance of this whole family. Ours, not copied.
 *
 * This is the header that was measured to sit on the include path of 444 of the 555 reference
 * sources, reached through include/ip_addr_v4.h, and so the single largest obstacle to compiling
 * the model corpus. */

#ifndef NETLAB_PRG_IP_ADDRESS_H_INCL_
#define NETLAB_PRG_IP_ADDRESS_H_INCL_

#include <prg_types.h>
#include <prg_list_funcs.h>
#include <prg_string_funcs.h>
#include <prg_mem_funcs.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* The value is 32 bits unsigned: ip/ip_addr_v4.ex.c:4269 feeds prg_ip_address_value_get and
 * prg_ip_address_mask_get straight into inet_ipv4_address_range_create, whose parameters are
 * IpT_Address, which ip_addr_v4.h declares as `unsigned int`. */
typedef unsigned int    PrgT_IP_Address_Value;

#define PRGC_IP_ADDRESS_INVALID_VALUE   ((PrgT_IP_Address_Value) 0xFFFFFFFFu)

/* The six enumerators are every one in the reference. `Auto`, `Unnumbered` and `No_IP_Address`
 * are the three states that carry no value, and ip_addr_v4.ex.c:4259 branches on exactly those. */
typedef enum PrgT_IP_Address_Type {
    PrgC_IP_Address_Type_Invalid = 0,
    PrgC_IP_Address_Type_Host = 1,
    PrgC_IP_Address_Type_Subnet = 2,
    PrgC_IP_Address_Type_Auto = 3,
    PrgC_IP_Address_Type_Unnumbered = 4,
    PrgC_IP_Address_Type_No_IP_Address = 5
} PrgT_IP_Address_Type;

/* A VALUE type, not a handle: ip_addr_v4.ex.c:4220 returns one by value, :4223 declares one as a
 * local, and the setters take one by value and return the modified copy
 * (`prg_addr = prg_ip_address_value_set (prg_addr, v4_addr)`). The members are ours. */
typedef struct PrgT_IP_Address {
    PrgT_IP_Address_Value   value;
    PrgT_IP_Address_Value   mask;
    PrgT_IP_Address_Type    type;
} PrgT_IP_Address;

/* Parse takes an address string, a mask string that may be OPC_NIL, and the destination.
 * ip_addr_v4.ex.c:4232 calls it with "Auto Assigned" purely to initialise, which is what says the
 * special strings the reference documents ("Auto Assigned", "Unnumbered", "No IP Address") are
 * recognised here and not by the caller. */
extern PrgT_Compcode            prg_ip_address_parse (const char* addr_str, const char* mask_str,
                                                      PrgT_IP_Address* addr_ptr);
extern PrgT_Compcode            prg_ip_address_format (const PrgT_IP_Address* addr_ptr, char* out_str,
                                                       int out_size);
extern PrgT_Boolean             prg_ip_address_is_ip_address (const char* addr_str);
extern PrgT_IP_Address_Value    prg_ip_address_value_get (PrgT_IP_Address addr);
extern PrgT_IP_Address          prg_ip_address_value_set (PrgT_IP_Address addr, PrgT_IP_Address_Value value);
extern PrgT_IP_Address_Value    prg_ip_address_mask_get (PrgT_IP_Address addr);
extern PrgT_IP_Address          prg_ip_address_mask_set (PrgT_IP_Address addr, PrgT_IP_Address_Value mask);
extern PrgT_IP_Address_Type     prg_ip_address_type_get (PrgT_IP_Address addr);
extern PrgT_IP_Address          prg_ip_address_type_set (PrgT_IP_Address addr, PrgT_IP_Address_Type type);
extern PrgT_Compcode            prg_ip_address_subnet_next (PrgT_IP_Address* addr_ptr);
extern PrgT_Boolean             prg_ip_address_subnets_equal (PrgT_IP_Address a, PrgT_IP_Address b);
extern int                      prg_ip_address_mask_prefix_length_compute (PrgT_IP_Address_Value mask);
extern PrgT_Compcode            prg_ip_address_value_to_string (PrgT_IP_Address_Value value, char* out_str);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_IP_ADDRESS_H_INCL_ */
