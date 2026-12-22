/* See tail_c_probe.h for why this is C. PROVENANCE: ours; nothing here is copied from the
 * reference. */
#include <opnet.h>
#include <oms_data_def.h>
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
