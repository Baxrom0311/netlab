#!/usr/bin/env python3
# Turns the W29 probe's capture (run.txt beside this file) into
# sim/validation/reference/netmodel-processing-gain/opnet.ref.
# PROVENANCE: ours (2026-12-23). Usage: nlpg_to_ref.py run.txt > opnet.ref
import re, sys

MODE = {1: "disabled", 2: "disabled", 3: "unset", 4: "enabled 3", 5: "disabled", 6: "disabled, bandwidth set to 22000 kHz at begsim"}
rows = {}
attrs = {}
for line in open(sys.argv[1], encoding="latin-1"):
    if not line.startswith("NLPG RX "):
        continue
    name = line.split()[2]
    kv = dict(re.findall(r"(\w+)=(\S+)", line))
    cfg, k = int(kv["cfg"]), int(kv["k"])
    rec = (kv["snr"], kv["proc_gain"], kv["ber"])
    if (cfg, k) in rows:
        assert rows[(cfg, k)] == rec, (name, cfg, k)  # the node's own receiver and pgNr agree
    rows[(cfg, k)] = rec
    a = (kv["rx_bw"], kv["rx_drate"])
    assert attrs.setdefault(cfg, a) == a
assert len(rows) == 606, len(rows)
print("# netlab reference numbers - see sim/docs/netmodel.md section 1.5")
print("# Numbers only: what the reference simulator's kernel wrote. No model or result file of it is in")
print("# this directory; the meta lines below are the provenance of these numbers.")
print("version 1")
print("case netmodel-processing-gain")
print("source opnet")
print("meta producer NLPGmk.em.c (sim/tools/opnet/probes/w29-proc-gain/, and ~/netlab-oracles/opnet/ema/src/), an EMA program writing six radio node models and a network; built with op_mkema and run once with op_runsim -duration 20 -seed 11 in OPNET Modeler 14.5.A on 2026-12-23 (nlpg_capture.sh). Converted from its stdout (run.txt there) by nlpg_to_ref.py beside it.")
print("meta setup per configuration a sending node and a receive-only node at one point (distance 0); 101 packets of 1000 bits, the transmitter channel's power set before each so the SNR steps by 1 dB from -50 dB; bpsk; ecc threshold 1. Both receivers of a configuration wrote the same three values for every packet (checked by the converter), so each packet appears once.")
print("meta columns cfgN|bandwidth_hz and cfgN|data_rate (OPC_TDA_RA_RX_BW, _RX_DRATE), cfgN|mode (the processing gain attribute: disabled, unset, enabled 3); cfgN|kK|snr, |proc_gain, |ber (OPC_TDA_RA_SNR, _PROC_GAIN, _BER of packet K), 17 significant digits as printed")
print("meta checked-by sim/modules/netmodel/tests/test_radio.cpp")
print("meta count %d" % (len(rows) * 3 + len(attrs) * 2))
for cfg in sorted(attrs):
    print('value "cfg%d|bandwidth_hz" %s' % (cfg, attrs[cfg][0]))
    print('value "cfg%d|data_rate" %s' % (cfg, attrs[cfg][1]))
    print('meta cfg%d mode %s' % (cfg, MODE[cfg]))
for (cfg, k) in sorted(rows):
    snr, pg, ber = rows[(cfg, k)]
    print('value "cfg%d|k%d|snr" %s' % (cfg, k, snr))
    print('value "cfg%d|k%d|proc_gain" %s' % (cfg, k, pg))
    print('value "cfg%d|k%d|ber" %s' % (cfg, k, ber))
