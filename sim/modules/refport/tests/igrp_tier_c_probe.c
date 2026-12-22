/* See igrp_tier_c_probe.h for why this is C. PROVENANCE: ours; nothing here is copied from the
 * reference. The queuing client below does for the queue manager what the reference's own client
 * does (ip/ip_qos_support.ex.c and ip/ip_output_iface.pr.c, neither carried yet): it was written
 * from what ref/src/oms_qm.ex.c asks of a client, and the lines cited are that file's. */
#include <opnet.h>
#include <oms_qm.h>
#include <oms_buffer_pk.h>
#include <ip_addr_v4.h>
#include <ip_cmn_rte_table.h>
#include <igrp.h>
#include <igrp_notif_log_support.h>
#include <mpls_support.h>
#include <string.h>

#include "igrp_tier_c_probe.h"

/* The architecture row the probe fills. The reference's writers fill OmsC_Qm_IP, _ATM and _STB;
 * this one is the row no carried or uncarried file of ours will fill for a while. */
#define QMP_ARCH OmsC_Qm_UMTS

static OmsT_Qm_Info* qmp_info[2];
static OmsT_Qm_Queue_Pool* qmp_pool[2];
static int qmp_queue_in_service[2];
static int qmp_tag_in_service[2];
static int qmp_next_queue;
static int qmp_scheme[2];

/* :5053 asks the client for each queue's size; :1377 and :1384 ask the priority scheme's two
 * attributes. LLQ "not used" keeps Oms_Qm_Pq_Vars_Create from making a rate limiter. */
static Compcode qmp_attribute_get(OmsT_Qm_Queue_Pool* pool, OmsT_Qm_Attribute_Type type, int q, void* out)
    {
    (void) pool;
    (void) q;
    switch (type)
        {
        case OmsC_Qm_Max_Size: *(double*) out = 3.0; return OPC_COMPCODE_SUCCESS;
        case OmsC_Qm_LLQ_Rate_Limit: *(double*) out = OMS_LLQ_RATE_LIMITER_NOT_USED; return OPC_COMPCODE_SUCCESS;
        default: return OPC_COMPCODE_FAILURE;
        }
    }
/* :656 the client decides whether a packet may join the queue; the buffer's own limits decide
 * after that. */
static OmsT_Buffer_Insert qmp_enqueue_test(OmsT_Qm_Info* qm, OmsT_Qm_Queue_Info* q, Packet* pk, OmsT_Qm_Pkt_Info info)
    {
    (void) qm;
    (void) q;
    (void) pk;
    (void) info;
    return OmsC_Buffer_Insert_After;
    }
static Boolean qmp_dequeue_test(OmsT_Qm_Queue_Info* q)
    {
    (void) q;
    return OPC_TRUE;
    }
/* :3450 a packet that arrived after the previous one left starts service when it arrived. */
static double qmp_dequeue_time_get(OmsT_Qm_Info* qm, double insert_time, double prev_departure)
    {
    (void) qm;
    (void) prev_departure;
    return insert_time;
    }
static double qmp_service_time_get(OmsT_Qm_Info* qm, Packet* pk)
    {
    return (double) op_pk_total_size_get(pk) / qm->service_rate;
    }

/* The assign procedure Oms_Qm_Info_Create calls at :213: the pool, its attributes, its queues. */
static OmsT_Qm_Info* qmp_assign(int interface_index, double speed, OmsT_Qm_Info* qm, OmsT_Buffer_Pool_Handle unused)
    {
    OmsT_Buffer_Create status;
    OmsT_Qm_Attributes* attrs;
    OmsT_Qm_Queue_Pool* pool;
    int queues = qm->queue_processing_scheme == OmsC_Qm_Priority_Queuing ? 2 : 1;
    int i;
    char name[64];

    (void) unused;
    sprintf(name, "qmp interface %d", interface_index);
    qm->service_rate = speed;
    qm->max_buffer_size = 3.0;
    /* No limit on bytes, three packets. */
    qm->buffer_pool_handle = oms_buffer_pk_pool_create(OmsC_Buffer_Infinite, 3.0,
        (OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL, OPC_NIL, name, qm, &status);
    if (status != OmsC_Buffer_Create_Success)
        return qm;

    attrs = oms_qm_support_attributes_mem_alloc();
    attrs->no_queues = queues;
    attrs->default_queue = 0;
    attrs->max_total_no_buf_pkts = 3;
    /* :1450-1456 Oms_Qm_Pq_Queue_Select walks this from its last entry down: the last entry is
     * the queue served first. */
    attrs->priority_mapping = (int*) op_prg_mem_alloc(sizeof(int) * (size_t) queues);
    for (i = 0; i < queues; ++i)
        attrs->priority_mapping[i] = i;

    pool = oms_qm_support_queue_pool_mem_alloc();
    pool->queue_processing_scheme = qm->queue_processing_scheme;
    pool->attributes_ptr = attrs;
    pool->buffer_pool_handle = qm->buffer_pool_handle;
    pool->qmgmt_info_ptr = qm;
    oms_qm_support_queues_create(qm, pool, queues, OPC_NIL);
    qm->child_queue_pool_ptr = pool;
    qm->default_queue_pool_ptr = pool;
    oms_qm_initialize_all_pools(pool, op_sim_time());
    return qm;
    }

/* The classifier Oms_Qm_Packet_Process calls at :490. */
static OmsT_Qm_Pkt_Info qmp_classify(Packet* pk, OmsT_Qm_Queue_Pool** pool, int* queue)
    {
    OmsT_Qm_Pkt_Info info;
    (void) pk;
    (void) pool;
    memset(&info, 0, sizeof info);
    *queue = qmp_next_queue;
    return info;
    }

/* What the reference's client does when the processor is free: ask for the next packet, note
 * when its service ends, and schedule that moment. */
static void qmp_take_next(QmSeen* s, int which)
    {
    OmsT_Qm_Info* qm = qmp_info[which];
    OmsT_Qm_Queue_Pool* pool = qmp_pool[which];
    int q = qmp_queue_in_service[which];
    double complete = -1.0, dequeued = -1.0;
    Packet* pk;

    Oms_Qm_Packet_Dequeue(&pool, &q, &complete, &dequeued);
    pk = qm->sending_packet_ptr;
    if (pk == OPC_NIL)
        {
        s->idle_signal = (int) qm->signal;
        s->idle_busy = qm->processor_busy == OPC_TRUE;
        s->idle_t = op_sim_time();
        return;
        }
    qmp_pool[which] = pool;
    qmp_queue_in_service[which] = q;
    if (s->n_sent < QMP_MAX)
        {
        int tag = -1;
        op_ici_attr_get_int32(op_pk_ici_get(pk), "tag", &tag);
        s->sent_tag[s->n_sent] = tag;
        s->sent_queue[s->n_sent] = q;
        s->sent_dequeue_t[s->n_sent] = dequeued;
        s->sent_complete_t[s->n_sent] = complete;
        ++s->n_sent;
        }
    /* ip_output_iface.pr.c:583 in the reference: the client, not the manager, records when the
     * packet in service leaves. */
    qm->prev_pkt_departure_time = complete;
    op_ici_destroy(op_pk_ici_get(pk));
    op_pk_destroy(pk);
    op_intrpt_schedule_self(complete, qm->interface_index);
    }

static void qmp_offer(QmSeen* s, int which, int tag, int queue, OpT_Packet_Size bits)
    {
    OmsT_Qm_Info* qm = qmp_info[which];
    OmsT_Qm_Queue_Pool* selected = OPC_NIL;
    int enqueued_in = -1;
    Packet* pk = op_pk_create(bits);
    Ici* ici = op_ici_create("qmp_ici");
    int n = s->n_arrivals;

    op_ici_attr_set_int32(ici, "tag", tag);
    op_pk_ici_set(pk, ici);
    qmp_next_queue = qmp_scheme[which] == QMP_PRIORITY ? queue : 0;
    Oms_Qm_Packet_Process(pk, qm, qmp_classify, &selected, &enqueued_in);
    if (n < QMP_MAX)
        {
        s->signal[n] = (int) qm->signal;
        s->queue[n] = enqueued_in;
        ++s->n_arrivals;
        }
    if (qm->signal == OmsC_Qm_Dropped_Packet)
        {
        /* :605 "Packet will be destroyed by the OMS_QM client". */
        op_ici_destroy(ici);
        op_pk_destroy(pk);
        }
    else if (qm->processor_busy == OPC_FALSE)
        qmp_take_next(s, which);
    }

void qmp_begin(QmSeen* s, int which, int interface_index)
    {
    OmsT_Qm_Queuing_Scheme scheme = which == QMP_PRIORITY ? OmsC_Qm_Priority_Queuing : OmsC_Qm_FIFO_Queuing;

    OmsI_Arch_Specific_Func_Table[QMP_ARCH][OmsC_Qm_Attribute_Get_Func] = (OmsT_Qm_Arch_Void_Func) qmp_attribute_get;
    OmsI_Arch_Specific_Func_Table[QMP_ARCH][OmsC_Qm_Enqueue_Test_Func] = (OmsT_Qm_Arch_Void_Func) qmp_enqueue_test;
    OmsI_Arch_Specific_Func_Table[QMP_ARCH][OmsC_Qm_Dequeue_Test_Func] = (OmsT_Qm_Arch_Void_Func) qmp_dequeue_test;
    OmsI_Arch_Specific_Func_Table[QMP_ARCH][OmsC_Qm_Dequeue_Time_Get_Func] = (OmsT_Qm_Arch_Void_Func) qmp_dequeue_time_get;
    OmsI_Arch_Specific_Func_Table[QMP_ARCH][OmsC_Qm_Service_Time_Get_Func] = (OmsT_Qm_Arch_Void_Func) qmp_service_time_get;

    qmp_scheme[which] = which;
    qmp_queue_in_service[which] = 0;
    qmp_info[which] = Oms_Qm_Info_Create(interface_index, 8000.0, qmp_assign, OPC_NIL, scheme,
        op_pro_self(), QMP_ARCH, OPC_NIL);
    s->created = qmp_info[which] != OPC_NIL && qmp_info[which]->child_queue_pool_ptr != OPC_NIL;
    if (!s->created)
        return;
    qmp_pool[which] = qmp_info[which]->child_queue_pool_ptr;
    oms_qm_queuing_scheme_name_get(scheme, s->scheme_name);

    /* tag, queue (1 is served first under priority queuing), bits. */
    qmp_offer(s, which, 0, 0, 800);
    qmp_offer(s, which, 1, 0, 1600);
    qmp_offer(s, which, 2, 1, 800);
    qmp_offer(s, which, 3, 0, 800);
    qmp_offer(s, which, 4, 1, 800);
    s->pool_packets_after_arrivals = (int) oms_buffer_pool_num_packets_get(qmp_info[which]->buffer_pool_handle);
    s->pool_bytes_after_arrivals = oms_buffer_pool_num_bytes_get(qmp_info[which]->buffer_pool_handle);
    }

void qmp_service_done(QmSeen* s, int which)
    {
    qmp_take_next(s, which);
    }

void igt_logs_probe(void)
    {
    char node[] = "igt_node", lsp[] = "igt_lsp", bogus[] = "igt-bogus";

    igrp_notification_log_init();
    /* :120-139 written once however often it is asked. */
    igrp_sim_eff_attr_log_write(bogus);
    igrp_sim_eff_attr_log_write(bogus);
    /* :549 written every time. */
    igrp_neg_start_time_log_write(-3.5);
    igrp_neg_start_time_log_write(-4.5);

    mpls_notification_log_init();
    /* :149-154 the retry line depends on how many attempts are left. */
    mpls_lsp_setup_failed(node, lsp, 12.5, 3);
    mpls_lsp_setup_failed(node, lsp, 0.0, 0);
    /* :218-220 once. */
    mpls_discovery_not_configured();
    mpls_discovery_not_configured();
    /* :568-583 one summary entry at the end of the run, each name once. */
    mpls_single_hop_lsp_interference_log_write("igt_single_a");
    mpls_single_hop_lsp_interference_log_write("igt_single_b");
    mpls_single_hop_lsp_interference_log_write("igt_single_a");
    }
