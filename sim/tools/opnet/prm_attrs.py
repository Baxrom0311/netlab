#!/usr/bin/env python3
"""Read the model-attribute declarations out of a process model's .pr.m: each attribute's type,
units, declared default, symbol map and, for a compound attribute, its row attributes and the rows
of its default -- so that a ported model's attribute declarer is written from the file and not by
hand.

PROVENANCE: ours. It reads the reference's binary model files and copies nothing from them. The
layout is the one sim/docs/process.md section 1 describes, carried down to compound attributes on
2026-12-23 by reading the bytes of models whose defaults were already known.

The encoding, as read (big-endian 32-bit words; a string is a length word and its bytes):

  attribute  name  type  limit  public|ff  type  units|ff  flags  2 VALUE  [symbol|ff]
             RANGE  nsym SYMBOL*  ndesc LINE*  [children]  [5 x (handler|ff)]  [0xa55a0000 w w]
             (the handlers when flags has bit 0x80, on a scalar; the close only from release 140 on). When the
             public slot names a type, the record is that name and the close, nothing else.
  RANGE      w  p VALUE ff  w  p VALUE ff  w         (a string's VALUE is absent; a compound's
                                                      RANGE is seven words)
  SYMBOL     name  2 VALUE [ff]  2                    (the ff only after a number)
  children   a compound has two records, `count` and `list`; a list (type 9) has eleven unread
             words, the number of row attributes, and their records
  VALUE      int, toggle: one word; double: eight bytes; string: a string; compound: a kind word,
             1 = inline (n ENTRY*), 2 = a symbol of the attribute's own map (its name)
  ENTRY      1|3  name  type  x  flags  VALUE [symbol|ff]  flags     (flags 0x0a, 0x4a, 0x0e ...; for
             `list`, VALUE is nrows ROW*, a ROW n ENTRY* -- the entries it SETS, every other row
             attribute at its default)

Type codes decoded: 0 integer, 1 double, 2 toggle, 4 string, 6 a file name (laid out as a string:
x25's `External Permanent Channel Table`, default `NOT_USED`; the name is ours), 9 list, 10 color
(one word, as the 3dnv_examples ovis_* models write it), 14 compound. Anything else is refused by
name rather than guessed at.

    python3 -I sim/tools/opnet/prm_attrs.py ~/opnet_std/std/base/dist_source.pr.m
    python3 -I sim/tools/opnet/prm_attrs.py --full FILE   # every field of every record
    python3 -I sim/tools/opnet/prm_attrs.py --check        # known answers, sweep, .inc current
    python3 -I sim/tools/opnet/prm_attrs.py --write        # regenerate ref_prm_defaults.inc

The reference library is ~/opnet_std/std or $NETLAB_OPNET_STD; without it --check exits 77.
"""

import json
import os
import struct
import sys

END = 0xA55A0000
TYPES = {0: 'integer', 1: 'double', 2: 'toggle', 4: 'string', 6: 'file', 9: 'list', 10: 'color', 14: 'compound'}


class Bad(Exception):
    pass


class Unresolved(Exception):
    """The record decodes, but its default is not in the file."""


class Reader:
    def __init__(self, data, pos=0):
        self.b, self.p = data, pos
        self.marked = release(data) >= 140

    def u32(self):
        if self.p + 4 > len(self.b):
            raise Bad('ran off the end at %d' % self.p)
        v, = struct.unpack_from('>I', self.b, self.p)
        self.p += 4
        return v

    def i32(self):
        v = self.u32()
        return v - (1 << 32) if v >= 1 << 31 else v

    def expect(self, want, what):
        at = self.p
        got = self.u32()
        if got != want:
            raise Bad('%s: expected %#x at %d, got %#x' % (what, want, at, got))

    def string(self):
        n = self.u32()
        if n > 100000 or self.p + n > len(self.b):
            raise Bad('implausible string length %d at %d' % (n, self.p - 4))
        s = self.b[self.p:self.p + n].decode('latin-1')
        self.p += n
        return s

    def string_or_none(self):
        """A string, or None for the 0xffffffff that stands where an optional string is absent."""
        v, = struct.unpack_from('>I', self.b, self.p)
        if v == 0xFFFFFFFF:
            self.p += 4
            return None
        return self.string()

    def double(self):
        v, = struct.unpack_from('>d', self.b, self.p)
        self.p += 8
        return v


def release(data):
    """The release that wrote the file, from its header: `MIL_3_Tfile_Hdr_ 140A ...` is 140."""
    if not data.startswith(b'MIL_3_Tfile_Hdr_ '):
        raise Bad('not a MIL_3 Tfile')
    word = data[17:data.index(b' ', 17)].decode('latin-1')
    if not word[:-1].isdigit():
        raise Bad('header release %r is not read' % word)
    return int(word[:-1])


def trailer(r, a):
    """From release 140 a record closes with 0xa55a0000 and two words: zero in most, 0x3000 0 on
    oms_packet_discarder's `Start Time` row attribute; what they mean is not known, they are kept
    and nothing reads them. Earlier releases (33 of the 353 files; pnni_overload_proc is 115A)
    write no close at all, and the next record follows the last field."""
    if r.marked:
        r.expect(END, 'attribute %r end' % a['name'])
        a['trailer'] = [r.u32(), r.u32()]
        # The second word is a count: igrp.pr.m alone writes 1 there, on three of its tables, and
        # then that many (word, string) pairs -- 0x20, "Name" each time, a key column by its look;
        # kept and not read. Every other file writes 0.
        if a['trailer'][1]:
            a['keys'] = [(r.u32(), r.string()) for _ in range(a['trailer'][1])]


def numeric(t):
    return t in (0, 1, 2, 10)


def value(r, t):
    if t in (0, 2, 10):
        return r.i32()
    if t == 1:
        return r.double()
    if t in (4, 6):
        return r.string_or_none()  # a string with no default stores 0xffffffff (atv's `Range File`)
    if t == 14:
        kind = r.u32()
        if kind == 1:
            n = r.u32()
            return {'entries': [entry(r) for _ in range(n)]}
        if kind == 2:
            return {'symbol': r.string()}
        raise Bad('compound value of kind %d at %d' % (kind, r.p - 4))
    raise Bad('a value of type %d (%s) is not decoded' % (t, TYPES.get(t, 'unknown')))


def entry(r):
    # 1 everywhere but x25_dce_root and x25_dte_root, which write 3; the rest of the entry is
    # the same, and which it is is kept.
    mark = r.u32()
    if mark not in (1, 3):
        raise Bad('entry marked %d at %d' % (mark, r.p - 4))
    name = r.string()
    t = r.u32()
    r.u32()  # 0x7fffffff in a compound's own count/list, 0 in a row
    # 10, or 0x4a on server_definer's 252-row `list`, 0x0e and 0x4000000e in docsis_cmts_rtp's
    # `subqueue` setting: low four bits 2, 0xa or 0xe and flags above them, kept and not read.
    eflags = r.u32()
    if eflags & 0x0F not in (0x02, 0x0A, 0x0E):
        raise Bad('entry %r flagged %#x at %d' % (name, eflags, r.p - 4))
    if t == 9:
        nrows = r.u32()
        v = [[entry(r) for _ in range(r.u32())] for _ in range(nrows)]
        sym = None
    else:
        v = value(r, t)
        sym = r.string_or_none() if numeric(t) else None
    close = r.u32()  # the same flags again
    if close & 0x0F not in (0x02, 0x0A, 0x0E):
        raise Bad('entry %r closed with %#x at %d' % (name, close, r.p - 4))
    return {'name': name, 'type': TYPES.get(t, t), 'value': v, 'symbol': sym, 'mark': mark, 'flags': eflags}


def attribute(r):
    name = r.string()
    t = r.u32()
    if t not in TYPES:
        raise Bad('attribute %r has type %d, not decoded' % (name, t))
    # 0x7fffffff, but 25 on x25's file-name attribute: a limit, it seems; kept, not used.
    limit = r.u32()
    public = r.string_or_none()
    if public is not None:
        # An attribute of a public type (`SLA Parameters` of test_flow_parameters is of
        # `survan_cfg_sla`): the record ends here, and the type's definition, with the default,
        # is elsewhere -- for survan_cfg_sla, nowhere in the shipped model tree.
        a = {'name': name, 'type': TYPES[t], 'limit': limit, 'public': public}
        trailer(r, a)
        return a
    r.expect(t, 'attribute %r repeats its type' % name)
    units = r.string_or_none()
    flags = r.u32()
    a = {'name': name, 'type': TYPES[t], 'limit': limit, 'units': units, 'flags': flags}
    if t == 9:
        for _ in range(11):  # zero from release 140, `2 0 2 2 0 2 2 0 2 0 0` before; not read
            r.u32()
        a['row'] = [attribute(r) for _ in range(r.u32())]
        trailer(r, a)
        return a
    r.expect(2, 'attribute %r default' % name)
    a['default'] = value(r, t)
    a['default_symbol'] = r.string_or_none() if numeric(t) else None
    if t == 14:
        r.expect(2, 'compound %r range' % name)
        for _ in range(6):
            r.u32()
    else:
        for _ in range(2):
            r.u32()
            r.u32()  # present flag
            if t not in (4, 6):
                value(r, t)
            r.expect(0xFFFFFFFF, 'attribute %r range' % name)
        r.u32()
    symbols = []
    for _ in range(r.u32()):
        disp = r.string()
        r.expect(2, 'symbol %r of %r' % (disp, name))
        v = value(r, t)
        if numeric(t):
            r.expect(0xFFFFFFFF, 'symbol %r of %r' % (disp, name))
        r.expect(2, 'symbol %r of %r end' % (disp, name))
        symbols.append([disp, v])
    a['symbols'] = symbols
    a['description'] = [r.string() for _ in range(r.u32())]
    # With flag 0x80, five slots naming the attribute's dialog procedures follow, each a string
    # or 0xffffffff (`oms_dist_configure` and its click and new-value handlers in
    # simple_jammer_source, flags 0x90). On a compound they come after its two children
    # (igrp's `igrp_confirm_handler`). Measured by peeking at the 4,300 records of the
    # release-140 files, where the close marker makes it unambiguous: 0x80 and slots coincide
    # on every scalar, and no compound has slots before its children.
    if t == 14:
        a['children'] = [attribute(r), attribute(r)]
    a['handlers'] = []
    if flags & 0x80:
        a['handlers'] = [h for h in (r.string_or_none() for _ in range(5)) if h is not None]
    trailer(r, a)
    return a


MAGIC = 0xABCD6789


def sections(data):
    """The file's section directory: after the header, the word 0xabcd6789, a count (14 in every
    shipped process model), and that many offsets counted from the magic word. Section 0 holds
    the model attributes, section 1 the simulation attributes the model declares, section 2 the
    attribute settings (`begsim intrpt` and the rest, process.md section 1)."""
    m = data.find(struct.pack('>I', MAGIC))
    if m < 0:
        raise Bad('no section directory')
    n, = struct.unpack_from('>I', data, m + 4)
    if not 3 <= n <= 64:
        raise Bad('a section directory of %d entries' % n)
    offs = [m + o for o in struct.unpack_from('>%dI' % n, data, m + 8)]
    # Not all in file order (tdma_config's last offset is below the four before it), but the
    # first three are, and those are all this reads.
    if not offs[0] < offs[1] < offs[2] <= len(data):
        raise Bad('sections 0-2 out of order')
    return offs


def section_attributes(data, k):
    """Section k's attribute records, which must end exactly where section k + 1 starts."""
    offs = sections(data)
    r = Reader(data, offs[k])
    attrs = [attribute(r) for _ in range(r.u32())]
    if r.p != offs[k + 1]:
        raise Bad('section %d decodes to %d, but section %d starts at %d' % (k, r.p, k + 1, offs[k + 1]))
    return attrs


def model_attributes(data):
    """The model attributes, each by the name its C asks for. A record may be named
    `group\x07name` -- `ATM\x07ATM Parameters` in ams_atm_layer_v3, 42 of the library's files --
    where the group is the folder the attribute is shown in and `name` is what
    `op_ima_obj_attr_get` is called with (atm/ams_atm_layer_v3.pr.c:250 asks for "ATM
    Parameters"); the group is kept under 'group'."""
    attrs = section_attributes(data, 0)
    for a in attrs:
        if '\x07' in a['name']:
            a['group'], a['name'] = a['name'].rsplit('\x07', 1)
    return attrs


def simulation_attributes(data):
    """The simulation attributes a model declares; a name is `group\x07name`."""
    return section_attributes(data, 1)


def resolve(a, v=None, sym=None):
    """An attribute's effective default: the symbol's value when the default names one."""
    if 'public' in a:
        raise Unresolved('%r is of public type %r, whose default is not in this file' % (a['name'], a['public']))
    v = a.get('default') if v is None and sym is None else v
    sym = a.get('default_symbol') if sym is None and v is a.get('default') else sym
    if isinstance(v, dict) and 'symbol' in v:
        sym = v['symbol']
    if sym is not None:
        for disp, sv in a.get('symbols', []):
            if disp == sym:
                return sv
        raise Bad('attribute %r names symbol %r, which it does not declare' % (a['name'], sym))
    if a['type'] in ('string', 'file'):
        # A string's default is stored as the symbol's display name and read as its value:
        # oms_bgutil_attr_definer's `Packet Size Variability` holds "Default", which is
        # "exponential (Auto_Calculated, Not_Used)", and its C parses the `name (args)` form
        # (ref/src/oms_bgutil_attr_definer.pr.c, attr_def_bgutil_traf_config_parse).
        for disp, sv in a.get('symbols', []):
            if disp == v:
                return sv
    return v


def rows(a, v=None, omitted=None, path=()):
    """A compound attribute's default rows, each a {row attribute: effective value} map, with
    every attribute a row does not set at that attribute's own effective default. A row field of
    a public type raises Unresolved; given a list `omitted`, it is left out of its row instead and
    its path appended there."""
    v = resolve(a) if v is None else v
    count_def, list_def = a['children']
    entries = {e['name']: e for e in v['entries']}
    out = []
    for row in entries['list']['value'] if 'list' in entries else []:
        got = {e['name']: e for e in row}
        r = {}
        for child in list_def['row']:
            here = path + (child['name'],)
            if 'public' in child and omitted is not None:
                if here not in omitted:
                    omitted.append(here)
                continue
            e = got.get(child['name'])
            if e is None:
                r[child['name']] = rows(child, None, omitted, here) if child['type'] == 'compound' else resolve(child)
            elif child['type'] == 'compound':
                r[child['name']] = rows(child, resolve(child, e['value']), omitted, here)
            else:
                r[child['name']] = resolve(child, e['value'], e['symbol'])
        out.append(r)
    return out


def summary(attrs):
    out = {}
    for a in attrs:
        try:
            out[a['name']] = rows(a) if a['type'] == 'compound' else resolve(a)
        except Unresolved as e:
            out[a['name']] = {'unresolved': str(e)}
    return out


def settings(data):
    """Section 2, the model's attribute settings (process.md section 1): name -> value. A record is
    `name type w C value [ff] C`, with ff after a numeric value (types 0 integer, 2 toggle,
    3 double), C 2 for "inherited default" or 10 for "set", and w 1 or 2, not read."""
    offs = sections(data)
    r = Reader(data, offs[2])
    out = {}
    for _ in range(r.u32()):
        name = r.string()
        t = r.u32()
        r.u32()  # 1 or 2; not read
        c = r.u32()
        if t in (0, 2):
            v = r.i32()
        elif t == 3:
            v = r.double()
        elif t in (4, 8):
            v = r.string()
        elif t == 14:
            v = value(r, t)  # `subqueue`, as an attribute's compound default is written
        else:
            raise Bad('setting %r has type %d, not decoded' % (name, t))
        if t in (0, 2, 3):
            r.expect(0xFFFFFFFF, 'setting %r' % name)
        close = r.u32()  # as it opened, in the low bits (0x8000000e opens docsis_cmts_rtp's subqueue, 0xe closes)
        if close & 0x0F != c & 0x0F:
            raise Bad('setting %r opens %#x and closes %#x' % (name, c, close))
        out[name] = v
    if r.p != offs[3]:
        raise Bad('section 2 decodes to %d, but section 3 starts at %d' % (r.p, offs[3]))
    return out


# The models whose defaults the product takes from this decoder, written to
# sim/modules/refport/src/ref_prm_defaults.inc by --write and checked current by --check.
GENERATED = [
    # First, so that a branch appending its own models below does not touch these lines: the
    # ATM layer's `ATM Parameters` tree, for the ATM branch.
    'atm/ams_atm_layer_v3.pr.m',
    'atm/ams_aal_disp_v3.pr.m',
    'atm/ams_atm_call_control.pr.m',
    'atm/ams_atm_signaling.pr.m',
    'atm/ams_atm_rte.pr.m',
    'atm/ams_ipif_v4.pr.m',
    'atm/ams_traf_gen_v3.pr.m',
    'atm/ams_traf_sink_v3.pr.m',
    'atm/ams_atm_dr_v3.pr.m',
    'atm/ams_aal5_conn_v3.pr.m',
    'atm/ams_aal_sscop.pr.m',
    'atm/ams_atm_call_src_v3.pr.m',
    'atm/ams_atm_call_net_v3.pr.m',
    'atm/ams_atm_call_dst_v3.pr.m',
    'base/test_flow_parameters.pr.m',
    'utilities/import/vnes/no_attributes.pr.m',
    'atv/at_attribute_definer.pr.m',
    'base/dist_source.pr.m',
    'jammers/jam_pulse_proc.pr.m',
    'jammers/simple_jammer_source.pr.m',
    'utilities/oms/oms_packet_discarder.pr.m',
    'pnni/pnni_overload_proc.pr.m',
    'utilities/oms/oms_bgutil_attr_definer.pr.m',
    'utilities/oms/oms_buffer_pool_demo.pr.m',
    'tcp/tcp_traffic_analyzer.pr.m',
    'example_networks/parallel_simulations/starburst_end_sim_info.pr.m',
    'wireless/smac/smart_mac_config.pr.m',
    'docsis/docsis_attribute_definer.pr.m',
    'dhcp/dhcp_mgr.pr.m',
    'servers/server_mgr.pr.m',
    'igrp/igrp.pr.m',
    'ip/serial_hub.pr.m',
    'utilities/oms/oms_failrec.pr.m',
    'manet/manet_rte_mgr.pr.m',
    'wireless_lan/wlan_dispatch.pr.m',
    'wireless_lan/wlan_mac_interface.pr.m',
    'llm/llm_mac.pr.m',
    'umts/umts_gtp.pr.m',
    'umts/umts_sgsn.pr.m',
    # The models the bulk import landed (sim/tools/opnet/bulk_import.py land, sim/docs/bulk-import.md).
    'zigbee/802_15_4_mac.pr.m',
    'base/acb_fifo_ms.pr.m',
    'base/acp_fifo.pr.m',
    'x25/cloud_encap.pr.m',
    'base/csma_ca.pr.m',
    'fc/fc_mac.pr.m',
    'fddi/fddi_ring_out_proc.pr.m',
    'frelay/frms_mgmt_v2.pr.m',
    'frelay/frms_traf_gen.pr.m',
    'applications/gna_discv_mgr.pr.m',
    'mobile_ip/mobile_ip_reg_mgr.pr.m',
    'utilities/oms/oms_mux_demux_mac_interface.pr.m',
    'sna/sna_host.pr.m',
    'sna/sna_sess_cntl.pr.m',
    'example_networks/parallel_simulations/starburst_sink.pr.m',
    'tr/tr_ring_out_proc.pr.m',
    'applications/traffic_engine.pr.m',
    'umts/umts_layer1_mgr.pr.m',
    'wimax/wimax_attribute_definer.pr.m',
    # The bulk import's second landing (2026-12-30).
    'ip/ip_attribute_definer.pr.m',
    'ip/qos_attribute_definer.pr.m',
    # The bulk import's third landing (2026-12-31).
    'jammers/comm_station.pr.m',
    'docsis/docsis_cmts.pr.m',
    'wireless/random_mobility_mgr.pr.m',
    # The ATM SPVC configuration (sim/atm-spvc, 2027-01-02): the config node's root, its parser,
    # and the background-traffic pair call control spawns for a node with a demand.
    'utilities/oms/oms_atm_spvx_conf.pr.m',
    'atm/atm_spvx_conf.pr.m',
    'atm/ams_basetraf.pr.m',
    'utilities/oms/oms_basetraf_src.pr.m',
]

# The files the decoder does not read through, by name: every one is a large protocol model's
# nested compounds, and none is a model the product takes defaults from. --check fails if this
# list and the sweep disagree in either direction.
# Seventeen more decode since 2026-12-24, when the record close's second word was read as the
# count of the key-column pairs igrp.pr.m writes (trailer, above).
UNDECODED = sorted("""
ip/ip_system_management.pr.m mpls/mpls_mgr.pr.m umts/umts_gmm.pr.m umts/umts_rach.pr.m
""".split())

CPP_TYPES = {'integer': 'Int', 'toggle': 'Int', 'color': 'Int', 'double': 'Dbl', 'string': 'Str', 'file': 'Str'}


def c_str(v):
    if v is None:
        return 'nullptr'
    out = '"'
    for ch in v:
        o = ord(ch)
        if ch in '"\\':
            out += '\\' + ch
        elif 32 <= o < 127:
            out += ch
        else:
            out += '\\%03o' % o
    return out + '"'


def c_num(kind, v):
    if kind == 'Dbl':
        r = repr(float(v))
        return r if r not in ('inf', '-inf') else ('HUGE_VAL' if v > 0 else '-HUGE_VAL')
    return str(int(v))


def emit_value(out, name, kind, v, depth, units=None):
    if kind == 'Str':
        out.append('    {Op::Str, %d, %s, %s, 0, 0.0, %s},' % (depth, c_str(name), c_str(v), c_str(units)))
    elif kind == 'Dbl':
        out.append('    {Op::Dbl, %d, %s, nullptr, 0, %s, %s},' % (depth, c_str(name), c_num(kind, v), c_str(units)))
    else:
        out.append('    {Op::Int, %d, %s, nullptr, %s, 0.0, %s},' % (depth, c_str(name), c_num(kind, v), c_str(units)))


def public_of(a, path):
    for name in path:
        a = next(c for c in a['children'][1]['row'] if c['name'] == name)
    return a['public']


def emit_rows(out, a, rows_, depth):
    out.append('    {Op::Compound, %d, %s, nullptr, %d, 0.0, nullptr},' % (depth, c_str(a['name']), len(rows_)))
    row_defs = {c['name']: c for c in a['children'][1]['row']}
    for row in rows_:
        out.append('    {Op::Row, %d, nullptr, nullptr, 0, 0.0, nullptr},' % (depth + 1))
        for k, v in row.items():
            c = row_defs[k]
            if c['type'] == 'compound':
                emit_rows(out, c, v, depth + 2)
            else:
                emit_value(out, k, CPP_TYPES[c['type']], v, depth + 2)


def generate(root):
    lines = ['// GENERATED by sim/tools/opnet/prm_attrs.py --write from the reference\'s .pr.m files: do not',
             '// edit; ctest netlab_refport_prm_defaults_current fails when it is stale.',
             '// PROVENANCE: the values are the reference\'s own declared defaults (OPNET Modeler 14.5),',
             '// read out of its model files; the layout of this table is ours (ref_prm_defaults.hpp).',
             '//',
             '// NETLAB_PRM_MODEL(name, begsim, endsim, ops): ops in file order; depth 0 is a model attribute.',
             '// A scalar at depth 0 carries its units; a Symbol op follows the attribute it belongs to.',
             '// A Compound op counts its rows; each Row op is followed by its fields, one level deeper.']
    for rel in GENERATED:
        data = open(os.path.join(root, rel), 'rb').read()
        name = os.path.basename(rel)[:-len('.pr.m')]
        attrs = model_attributes(data)
        st = settings(data)
        out = []
        for a in attrs:
            if 'public' in a:
                out.append('    // %s: of public type %s, whose definition is not in the model tree; not declared.'
                           % (a['name'], a['public']))
                continue
            if a['type'] == 'compound':
                try:
                    r = rows(a)
                except Unresolved:
                    # A field of a row is of a public type, whose definition is not in the model
                    # tree (ams_atm_rte's `ATM Routing Parameters` holds `CBR` of
                    # atm_load_balancing_parameters, four levels down): the compound is declared
                    # without that field, and the field is named here. A read of it fails.
                    omitted = []
                    r = rows(a, None, omitted)
                    for o in omitted:
                        out.append('    // %s: of public type %s, whose definition is not in the model tree; not declared.'
                                   % (' / '.join((a['name'],) + o), public_of(a, o)))
                emit_rows(out, a, r, 0)
                continue
            kind = CPP_TYPES[a['type']]
            emit_value(out, a['name'], kind, resolve(a), 0, a['units'])
            if kind != 'Str':
                for disp, v in a['symbols']:
                    out.append('    {Op::Symbol, 0, %s, nullptr, 0, %s, nullptr},' % (c_str(disp), c_num('Dbl', v)))
        lines.append('')
        lines.append('// %s' % rel)
        lines.append('NETLAB_PRM_MODEL(%s, %s, %s,' % (c_str(name), 'true' if st['begsim intrpt'] else 'false',
                                                     'true' if st['endsim intrpt'] else 'false'))
        lines.extend(out or ['    // no model attributes'])
        lines.append(')')
    return '\n'.join(lines) + '\n'


INC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'modules', 'refport', 'src',
                   'ref_prm_defaults.inc')
STD = os.path.expanduser(os.environ.get('NETLAB_OPNET_STD', '~/opnet_std/std'))


def sweep(root):
    bad = []
    n = 0
    for d, _, fs in os.walk(root):
        for f in fs:
            if f.endswith('.pr.m'):
                n += 1
                rel = os.path.relpath(os.path.join(d, f), root)
                data = open(os.path.join(d, f), 'rb').read()
                try:
                    summary(model_attributes(data))
                    simulation_attributes(data)
                    settings(data)
                except (Bad, struct.error):
                    bad.append(rel)
    return n, sorted(bad)


# What the decoder must reproduce, each already known another way: the previous ports' declarers
# (src/refport_tail_models.cpp), the interrupt-setting survey of process.md section 1, and values
# read off the reference's own documentation strings in the same files.
KNOWN = [
    ('jammers/jam_pulse_proc.pr.m', {'pulse on time': 1.0, 'pulse off time': 2.0}),
    ('jammers/simple_jammer_source.pr.m', {'Packet Interarrival Time': 'constant (1.0)', 'Packet Size': 'constant (1024)',
                                           'Start Time': 10.0, 'Stop Time': -1.0}),
    ('atv/at_attribute_definer.pr.m', {'Reachability Info Export': 0}),
    ('utilities/oms/oms_packet_discarder.pr.m', {'Packet Discard Modeling': 1, 'Packet Discard Configuration': []}),
    ('base/dist_source.pr.m', {'Number of Samples/Distribution': 10000,
                               'Distribution Specification': [{'Distribution Parameters': 'uniform (10, 100)',
                                                               'Restriction on Outcome Values': 0}]}),
    ('pnni/pnni_overload_proc.pr.m', {'PNNI Overload Config': []}),
    # Its C trims the character before `(` off the distribution name, so the value it reads is a
    # `name (args)` string and not the symbol's display name "Default".
    ('utilities/oms/oms_bgutil_attr_definer.pr.m',
     {'Packet Size Variability': 'exponential (Auto_Calculated, Not_Used)'}),
    # rrp_mgr's `HSRP Parameters` is "Not Configured", no rows: read off the file's strings when
    # the model was ported, before the decoder read through it (refport_rrp_models.cpp).
    ('rrp/rrp_mgr.pr.m', {'HSRP Parameters': []}),
]

# Leaves deep inside a compound default: (file, path, value), a path of attribute names and row
# indices. ams_atm_layer_v3's `ATM Parameters` is a tree five levels deep (processing, per-port
# QoS for five service classes, policing, queues and buffers, the address). The first two leaves
# were also read out of the bytes by hand, and both are symbols: `Size` stores the value 0 and
# the symbol "10000" (units "cells"), and the CBR objective's `ppCDV` the value 0.0 and the symbol
# "5 microsecs"; each attribute's symbol map gives 10000 and 0.005 (the double 3f747ae147ae147b).
# Sic: `ppCDV`'s units are "millisec" and its symbols say microsecs, "1 microsecs" being 0.001.
KNOWN_LEAVES = [
    ('atm/ams_atm_layer_v3.pr.m', ('ATM Parameters', 0, 'Queue Configuration', 0, 'Queue Parameters', 0, 'Size'), 10000),
    ('atm/ams_atm_layer_v3.pr.m', ('ATM Parameters', 0, 'Per-Port Configuration', 0, 'QoS Parameters', 0, 'CBR', 0,
                                   'ppCDV'), 0.005),
    ('atm/ams_atm_layer_v3.pr.m', ('ATM Parameters', 0, 'Queue Configuration', 4, 'Category'), 'UBR'),
    ('atm/ams_atm_layer_v3.pr.m', ('ATM Parameters', 0, 'Processing Parameters', 0, 'VC Lookup Delay'), 1e-10),
    ('atm/ams_atm_layer_v3.pr.m', ('ATM Parameters', 0, 'Policing Parameters', 0, 'VBR traffic', 0, 'UPC Scheme'), 3),
    ('atm/ams_atm_layer_v3.pr.m', ('ATM Parameters', 0, 'Address'), -2),
    ('utilities/oms/oms_bgutil_attr_definer.pr.m',
     ('Congestion Areas', 0, 'Congestion Thresholds', 0, 'Number of Flows'), 10),
    ('utilities/oms/oms_bgutil_attr_definer.pr.m', ('Convergence Detection', 0, 'Number of Attempts'), 17),
    # igrp's own documentation string for its coefficients: "The default version of IGRP has
    # K1 = K3 = 1, K2 = K4 = K5 = 0" (igrp.pr.m, the description of each of K1-K5).
    ('igrp/igrp.pr.m', ('IGRP Parameters', 0, 'Processes', 0, 'Process Parameters', 0,
                        'Metric Computation Coefficients', 0, 'K1'), 1.0),
    ('igrp/igrp.pr.m', ('IGRP Parameters', 0, 'Processes', 0, 'Process Parameters', 0,
                        'Metric Computation Coefficients', 0, 'K3'), 1.0),
    ('igrp/igrp.pr.m', ('IGRP Parameters', 0, 'Processes', 0, 'Process Parameters', 0,
                        'Metric Computation Coefficients', 0, 'K5'), 0.0),
]



def check(root):
    bad = 0
    for rel, want in KNOWN:
        got = summary(model_attributes(open(os.path.join(root, rel), 'rb').read()))
        for k, v in want.items():
            ok = k in got and got[k] == v
            bad += not ok
            if not ok:
                print('FAIL %s: %r = %r, want %r' % (rel, k, got.get(k), v))
    for rel, path, want in KNOWN_LEAVES:
        got = summary(model_attributes(open(os.path.join(root, rel), 'rb').read()))
        try:
            for step in path:
                got = got[step]
        except (KeyError, IndexError, TypeError):
            got = KeyError(step)
        ok = got == want
        bad += not ok
        if not ok:
            print('FAIL %s: %s = %r, want %r' % (rel, '/'.join(map(str, path)), got, want))
    n, undecoded = sweep(root)
    if undecoded != UNDECODED:
        bad += 1
        print('FAIL the sweep: newly undecoded %s, newly decoded %s'
              % (sorted(set(undecoded) - set(UNDECODED)), sorted(set(UNDECODED) - set(undecoded))))
    print('%d of %d process models decode (attributes, simulation attributes, settings); %d known answers'
          % (n - len(undecoded), n, sum(len(w) for _, w in KNOWN) + len(KNOWN_LEAVES)))
    want = generate(root)
    have = open(INC).read() if os.path.exists(INC) else ''
    if have != want:
        bad += 1
        print('FAIL %s is stale: run prm_attrs.py --write' % os.path.relpath(INC))
    return bad


def main(argv):
    if argv[:1] in (['--check'], ['--write']):
        root = os.path.expanduser(argv[1]) if len(argv) > 1 else STD
        if not os.path.isdir(root):
            print('no reference library at %s: skipped' % root)
            return 77
        if argv[0] == '--write':
            text = generate(root)  # before the open: a failure must not leave the .inc empty
            open(INC, 'w').write(text)
            return 0
        return 1 if check(root) else 0
    full = argv[:1] == ['--full']
    for path in argv[1:] if full else argv:
        data = open(path, 'rb').read()
        attrs = model_attributes(data)
        print(json.dumps(attrs if full else summary(attrs), indent=1))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
