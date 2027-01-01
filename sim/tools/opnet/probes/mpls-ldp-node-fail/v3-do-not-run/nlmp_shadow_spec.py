#!/usr/bin/env python3
"""The probe lines of K154 case 2, visit V3: one table, two uses.

PROVENANCE: ours (2027-01-01). Each entry names an installed process model of the reference
(std/mpls), a marker (a complete C statement that occurs exactly once in that model's function
block) and the probe line that goes on the line after it. The probe lines are printf calls only,
each followed by fflush (stdout) on the same line so that a run stopped at its deadline still
shows them; each carries the provenance comment PROBE_TAG.

  nlmp_shadow_spec.py check  <std/mpls dir>          every marker once in its function block
  nlmp_shadow_spec.py diff   <std/mpls dir> <outdir> write <model>.pr.c as the installed file
                                                     with the lines inserted, and the unified diff
  nlmp_shadow_spec.py ctable                         the C table, on stdout
  nlmp_shadow_spec.py em | em-check                  write NLMPmk.em.c from NLMPmk.em.c.in and the
                                                     table, or exit 1 if it is not what that writes

The EMA program (NLMPmk.em.c, `shadow` mode) reads each installed process model with Ema_Model_Read, inserts the
same lines into its `function block` textlist after the same markers, refuses to write unless
every marker matched exactly once, and writes the model under its own name into op_models, where
it shadows the installation's while it is there. The .pr.c the reference generates from it is
copied out after the run and compared with the one `diff` writes.
"""
import difflib
import pathlib
import sys

PROBE_TAG = "/* NLMP probe line: ours, K154 case 2 V3, 2027-01-01 */"


def line(fmt: str, args: str) -> str:
    return '\tprintf ("NLMP %s\\n", %s); fflush (stdout); %s' % (fmt, args, PROBE_TAG)


T = "t=%.9f"
SPEC = [
    ("mpls_discovery_mgr", "op_pk_send (hello_pkt, strm_to_tpal);",
     line(T + " HELLO_TX node=%s dest=%s next=%.9f end=%.9f",
          "op_sim_time (), local_tpal_addr, remote_dest, op_sim_time () + interval_time, hello_end_time")),
    ("mpls_ldp_mgr", 'op_pk_nfd_access (pkt_ptr, "Mandatory Parameters", &hello_common_message_params);',
     line(T + " HELLO_RX node=%s from=%s", "op_sim_time (), my_node_name, session_identifier")),
    ("mpls_ldp_mgr", "strcpy (hello_adjacency_ptr->session_identifier, session_identifier);",
     line(T + " ADJ_NEW node=%s from=%s hold=%.9f",
          "op_sim_time (), my_node_name, session_identifier, resolved_hello_hold_time")),
    ("mpls_ldp_mgr", "strcpy (sess_identifier, exp_hello_adj_ptr->session_identifier);",
     line(T + " HOLD_EXPIRE node=%s sess=%s", "op_sim_time (), my_node_name, sess_identifier")),
    ("mpls_ldp_mgr", "MplsT_LDP_Session_Type session_role));",
     line(T + " SESSION_START node=%s remote=%s role=%d",
          "op_sim_time (), my_node_name, remote_ldp_identifier_ptr->router_name, (int) session_role")),
    ("mpls_ldp_mgr", "state_ptr = (MplsT_LSP_Start_Params*) mpls_state_ptr;",
     line(T + " LSP_START node=%s lsp=%s code=%d",
          'op_sim_time (), my_node_name, (state_ptr != OPC_NIL && state_ptr->lsp_name != OPC_NIL) ? state_ptr->lsp_name : "-", code')),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_label_request_packet_process (Packet*\tpkt_ptr));",
     line(T + " LABEL_REQUEST_RX node=%s", "op_sim_time (), my_node_name")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_label_mapping_packet_process (Packet*\tpkt_ptr));",
     line(T + " LABEL_MAPPING_RX node=%s", "op_sim_time (), my_node_name")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_notification_packet_process (Packet*\tpkt_ptr));",
     line(T + " NOTIFICATION_RX node=%s", "op_sim_time (), my_node_name")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_lsp_mgr_start (hello_adjacency_ptr ,copied_state_ptr, code));",
     line(T + " LSP_MGR_START node=%s code=%d", "op_sim_time (), my_node_name, code")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_hello_adjacency_destroy (MplsT_LDP_Hello_Adjacency* hello_adjacency_ptr));",
     line(T + " ADJ_DESTROY node=%s sess=%s", "op_sim_time (), my_node_name, hello_adjacency_ptr->session_identifier")),
    ("mpls_ldp_mgr", "source_objid =  op_intrpt_source ();",
     line(T + " FAILREC node=%s type=%d source=%d self=%d",
          "op_sim_time (), my_node_name, intrpt_type, (int) source_objid, (int) (source_objid == my_node_objid)")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_hello_adjacency_recover (MplsT_LDP_Hello_Adjacency* hello_adjacency_ptr));",
     line(T + " ADJ_RECOVER node=%s sess=%s", "op_sim_time (), my_node_name, hello_adjacency_ptr->session_identifier")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_lsp_fail_time_write (MplsT_LDP_Hello_Adjacency* hello_adjacency_ptr));",
     line(T + " LSP_FAILTIME node=%s sess=%s", "op_sim_time (), my_node_name, hello_adjacency_ptr->session_identifier")),
    ("mpls_ldp_mgr", "FIN (mpls_ldp_mgr_start_retry ());",
     line(T + " LSP_RETRY node=%s", "op_sim_time (), my_node_name")),
]
MODELS = sorted({m for m, _, _ in SPEC})


def fb_range(lines):
    a = next(i for i, l in enumerate(lines) if l.strip() == "/* Function Block */")
    b = next(i for i, l in enumerate(lines) if l.strip() == "/* End of Function Block */")
    return a, b


def read(stddir, model):
    raw = (pathlib.Path(stddir) / f"{model}.pr.c").read_bytes().decode("latin-1")
    return raw.split("\r\n") if "\r\n" in raw else raw.split("\n"), ("\r\n" if "\r\n" in raw else "\n")


def check(stddir):
    bad = 0
    for model in MODELS:
        lines, _ = read(stddir, model)
        a, b = fb_range(lines)
        for m, marker, _ in SPEC:
            if m != model:
                continue
            hits = [i for i in range(a, b) if marker in lines[i]]
            every = [i for i, l in enumerate(lines) if marker in l]
            ok = len(hits) == 1 and len(every) == 1
            bad += not ok
            print(f"{'ok ' if ok else 'BAD'} {model}:{[h + 1 for h in every]} {marker}")
    return bad


def patched(stddir, model):
    lines, nl = read(stddir, model)
    a, b = fb_range(lines)
    points = []
    for m, marker, probe in SPEC:
        if m != model:
            continue
        (i,) = [i for i in range(a, b) if marker in lines[i]]
        points.append((i, probe))
    out = list(lines)
    for i, probe in sorted(points, reverse=True):   # bottom up, so earlier indexes stay valid
        out.insert(i + 1, probe)
    return lines, out, nl


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\t", "\\t") + '"'


def ctable():
    out = ["/* GENERATED by nlmp_shadow_spec.py - the probe lines and their markers; edit the spec, not this. */",
           "static const char* nlmp_spec [][3] = {"]
    for m, marker, probe in SPEC:
        out.append(f"\t{{ {cstr(m)},\n\t  {cstr(marker)},\n\t  {cstr(probe)} }},")
    out.append("\t};")
    out.append(f"#define NLMP_NSPEC {len(SPEC)}")
    out.append("static const char* nlmp_models [] = { " + ", ".join(cstr(m) for m in MODELS) + " };")
    out.append(f"#define NLMP_NMODELS {len(MODELS)}")
    return "\n".join(out)


def main(argv):
    if len(argv) >= 3 and argv[1] == "check":
        return 1 if check(argv[2]) else 0
    if len(argv) >= 4 and argv[1] == "diff":
        if check(argv[2]):
            return 1
        out = pathlib.Path(argv[3])
        out.mkdir(parents=True, exist_ok=True)
        for model in MODELS:
            old, new, nl = patched(argv[2], model)
            (out / f"{model}.pr.c").write_bytes(nl.join(new).encode("latin-1"))
            d = difflib.unified_diff(old, new, f"installed/{model}.pr.c", f"shadow/{model}.pr.c", lineterm="", n=2)
            (out / f"{model}.pr.c.diff").write_text("\n".join(d) + "\n", encoding="latin-1")
            print(f"wrote {out / (model + '.pr.c')} (+{len(new) - len(old)} lines) and its .diff")
        return 0
    if len(argv) >= 2 and argv[1] in ("em", "em-check"):
        here = pathlib.Path(__file__).resolve().parent
        text = (here / "NLMPmk.em.c.in").read_text().replace("@SPEC_TABLE@", ctable())
        dst = here / "NLMPmk.em.c"
        if argv[1] == "em-check":
            same = dst.exists() and dst.read_text() == text
            print("NLMPmk.em.c is " + ("what the spec generates" if same else "NOT what the spec generates"))
            return 0 if same else 1
        dst.write_text(text)
        print(f"wrote {dst}")
        return 0
    if len(argv) >= 2 and argv[1] == "ctable":
        print(ctable())
        return 0
    print(__doc__)
    return 64


if __name__ == "__main__":
    sys.exit(main(sys.argv))
