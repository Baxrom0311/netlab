/* See tail_c_probe.h for why this is C. PROVENANCE: ours; nothing here is copied from the
 * reference. */
#include <opnet.h>
#include <oms_data_def.h>
#include <smart_mac_support.h>
#include <oms_data_def_ds_defs.h>
#include <stdlib.h>
#include <string.h>

#include "tail_c_probe.h"

void tail_bgutil_probe(TailBgutilSeen* s)
    {
    const OmsT_Bgutil_Traf_Config_Info* c;

    memset(s, 0, sizeof *s);
    c = (const OmsT_Bgutil_Traf_Config_Info*) oms_data_def_entry_access("Bgutil Traffic Config",
                                                                         "Bgutil Traffic Config");
    if (c == OPC_NIL)
        return;
    s->found = 1;
    s->long_duration = c->long_duration;
    s->micro_duration = c->micro_duration;
    s->cnvg_intvl_incr_limit = c->cnvg_intvl_incr_limit;
    s->mean_tolerance = c->mean_tolerance;
    s->std_dev_tolerance = c->std_dev_tolerance;
    s->do_scaling = c->do_scaling;
    s->flow_mixing_enabled = c->flow_mixing_enabled;
    s->ip_flow_mixing_enabled = c->ip_flow_mixing_enabled;
    s->atm_flow_mixing_enabled = c->atm_flow_mixing_enabled;
    memcpy(s->pk_pdf_name, c->pk_pdf_name, sizeof s->pk_pdf_name);
    memcpy(s->ia_pdf_name, c->ia_pdf_name, sizeof s->ia_pdf_name);
    s->pk_pdf_is_exponential = c->pk_pdf == OmsC_Bgutil_Exponential;
    s->ia_pdf_is_exponential = c->ia_pdf == OmsC_Bgutil_Exponential;
    s->pk_var_over_mean_sq = c->pk_var_over_mean_sq;
    s->ia_var_over_mean_sq = c->ia_var_over_mean_sq;
    s->pk_variance = c->pk_variance;
    s->pk_min = c->pk_min;
    s->congestion_areas_enabled = c->congestion_areas_enabled;
    if (c->congestion_area_def_ptr != OPC_NIL)
        {
        s->report_time_bucket = c->congestion_area_def_ptr->report_time_bucket;
        s->match_all = c->congestion_area_def_ptr->match_all;
        if (c->congestion_area_def_ptr->metrics_ptr != OPC_NIL)
            {
            s->utilization = c->congestion_area_def_ptr->metrics_ptr->utilization;
            s->num_flows = c->congestion_area_def_ptr->metrics_ptr->num_flows;
            }
        }
    }

void* tail_smac_member_new(unsigned mac_addr_objid, const char* name)
    {
    SmacT_Contention_Member_Info* m = (SmacT_Contention_Member_Info*) calloc(1, sizeof *m);
    m->mac_addr_objid = (Objid) mac_addr_objid;
    strncpy(m->node_name_str, name, sizeof m->node_name_str - 1);
    return m;
    }

void tail_smac_member_free(void* member)
    {
    free(member);
    }

void tail_smac_domain_probe(const void* domain, TailSmacSeen* s)
    {
    const SmacT_Contention_Domain_Info* d = (const SmacT_Contention_Domain_Info*) domain;
    int i;

    memset(s, 0, sizeof *s);
    if (d == OPC_NIL)
        return;
    s->total_nodes = d->total_nodes;
    if (d->fix_set_ptr != OPC_NIL)
        {
        s->fix_count = d->fix_set_ptr->nodes_count;
        for (i = 0; i < s->fix_count && i < TAIL_SMAC_MAX; i++)
            {
            s->fix_mac[i] = (unsigned) d->fix_set_ptr->members_array_ptr[i]->mac_addr_objid;
            s->fix_index[i] = d->fix_set_ptr->members_array_ptr[i]->index;
            }
        }
    if (d->mobile_set_ptr != OPC_NIL)
        {
        s->mobile_count = d->mobile_set_ptr->nodes_count;
        for (i = 0; i < s->mobile_count && i < TAIL_SMAC_MAX; i++)
            {
            s->mobile_mac[i] = (unsigned) d->mobile_set_ptr->members_array_ptr[i]->mac_addr_objid;
            s->mobile_index[i] = d->mobile_set_ptr->members_array_ptr[i]->index;
            }
        }
    s->bitmap_segments_count = d->bitmap_info.bitmap_segments_count;
    s->last_fix_nodes_segment_index = d->bitmap_info.last_fix_nodes_segment_index;
    s->last_fix_nodes_segment_mask = (unsigned long long) d->bitmap_info.last_fix_nodes_segment_mask;
    s->avg_num_contenders = d->avg_num_contenders;
    if (d->contention_table_ptr != OPC_NIL)
        {
        s->table_rows = d->contention_table_ptr->total_rows;
        if (s->table_rows > 5)
            {
            s->row0_nodes = d->contention_table_ptr->contention_entry_array[0].number_of_nodes;
            s->row0_rate_bps = d->contention_table_ptr->contention_entry_array[0].tx_data_rate_bps;
            s->row5_unicast_drop = d->contention_table_ptr->contention_entry_array[5].unicast_drop_probability;
            s->row5_retx_avg = d->contention_table_ptr->contention_entry_array[5].retransmission_avg;
            }
        }
    s->reach_update_time = d->reach_update_time;
    s->hidden_node_check_flag = d->hidden_node_check_flag;
    s->phy_overhead = d->phy_overhead;
    s->ack_overhead = d->ack_overhead;
    s->max_retransmission_count = d->max_retransmission_count;
    s->phy_chnl_data_rate = d->phy_chnl_data_rate;
    }

static double tail_phs_bits(const char* name)
    {
    const DocsisT_PHS_Profile_Info* p = (const DocsisT_PHS_Profile_Info*) oms_data_def_entry_access("PHS Profiles", name);
    return p != OPC_NIL ? p->header_suppress_size : -1.0;
    }

void tail_docsis_probe(const char* long_name_prefix, TailDocsisSeen* s)
    {
    const DocsisT_PMD_Ohd_Profile_Info* req;
    const DocsisT_PMD_Ohd_Profile_Info* req_data;
    const DocsisT_PMD_Ohd_Profile_Info* shrt;
    const DocsisT_PMD_Ohd_Profile_Info* lng;
    const DocsisT_Modulation_Profile_Info* mod;
    const DocsisT_Dnstrm_Ch_Profile_Info* dn;
    const DocsisT_PHS_Profile_Info* longp;

    memset(s, 0, sizeof *s);
    s->phs_default = tail_phs_bits("Default");
    s->phs_all = tail_phs_bits("Suppress All");
    s->phs_tcp = tail_phs_bits("Suppress TCP Only");
    s->phs_udp = tail_phs_bits("Suppress UDP Only");
    s->phs_fallback = tail_phs_bits("DefaultPHS#");
    req = (const DocsisT_PMD_Ohd_Profile_Info*) oms_data_def_entry_access("Physical Media Overhead Profiles", "Request Frames Overhead");
    req_data = (const DocsisT_PMD_Ohd_Profile_Info*) oms_data_def_entry_access("Physical Media Overhead Profiles", "Request/Data Frames Overhead");
    shrt = (const DocsisT_PMD_Ohd_Profile_Info*) oms_data_def_entry_access("Physical Media Overhead Profiles", "Short Data Frames Overhead");
    lng = (const DocsisT_PMD_Ohd_Profile_Info*) oms_data_def_entry_access("Physical Media Overhead Profiles", "Long Data Frames Overhead");
    s->pmd_req_preamble = req != OPC_NIL ? req->preamble : -1;
    s->pmd_long_codeword = lng != OPC_NIL ? lng->FEC_codeword : -1;
    mod = (const DocsisT_Modulation_Profile_Info*) oms_data_def_entry_access("Modulation Profiles", "Default");
    s->mod_points_at_pmd = mod != OPC_NIL && req != OPC_NIL && mod->req_frames_ohd == req &&
                           mod->req_data_frames_ohd == req_data && mod->short_data_frames_ohd == shrt &&
                           mod->long_data_frames_ohd == lng;
    dn = (const DocsisT_Dnstrm_Ch_Profile_Info*) oms_data_def_entry_access("Downstream Channel Profiles", "64QAM");
    s->dn_64qam_rate = dn != OPC_NIL ? dn->dnstrm_data_rate : -1.0;
    s->dn_64qam_width = dn != OPC_NIL ? dn->dnstrm_channel_width : -1.0;
    s->long_name_bits = -1.0;
    if (long_name_prefix != OPC_NIL)
        {
        longp = (const DocsisT_PHS_Profile_Info*) oms_data_def_entry_access("PHS Profiles", long_name_prefix);
        if (longp != OPC_NIL)
            {
            strncpy(s->long_name, longp->profile_name, sizeof s->long_name - 1);
            s->long_name_bits = longp->header_suppress_size;
            }
        }
    }
