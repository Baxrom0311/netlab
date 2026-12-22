# OpenFlow: scouting findings

Measurement taken before any OpenFlow module exists, so that the module is
designed against what the protocol and the available oracles actually say.
`vectors/` holds the known-answer corpus and its own README; this file records
the findings that bear on the design.

## Longest-prefix match is not an OpenFlow concept

Two of the controller implementations we have in hand resolve longest-prefix
match in opposite places, and the difference decides whether our flow table is
a *table* or a *cache*:

- `legacy/python-netlab`'s `lab/templates/sdn/l3_router.py` (ours) compares
  `prefixlen` **in the controller** and installs one host flow per resolved
  destination.
- Ryu's `ryu/app/rest_router.py` sets `priority = STATIC_ROUTING + netmask`
  and installs the prefix itself, so the **switch** does the matching.

**Ryu's is the one that matches the specification's model, and ours sidesteps
the question.** From the OpenFlow Switch Specification version 1.3.0, wire
protocol 0x04, ONF TS-006, 25 June 2012, read from the PDF rather than from
memory:

> The packet is matched against the table and only the highest priority flow
> entry that matches the packet must be selected. [...] If there are multiple
> matching flow entries with the same highest priority, the selected flow
> entry is explicitly undefined. (section 5.3, Matching)

> Flow entries match packets in priority order, with the first matching entry
> in each table being used. (section 4, Switch Components)

> A flow table entry is identified by its match fields and priority. (section
> 5.2, Flow Table)

The spec does say masks exist - *"If the switch supports arbitrary bitmasks on
specific match fields, these masks can more precisely specify matches"* - so a
prefix is **expressible** as a masked OXM. What it never says is that a longer
mask wins. **The words "longest" and "prefix" do not appear anywhere in the
document**, in any context: zero occurrences each across all 6023 lines of
extracted text. Precedence is priority and nothing else, and two entries whose
masks differ in length but whose priorities are equal are explicitly
undefined, not resolved in favour of the longer one.

So a faithful OF1.3 flow table is **a priority-ordered set, not a trie**. The
consequences for us:

1. The table must implement priority ordering, with equal-highest-priority
   selection left undefined rather than quietly resolved - and
   `OFPFF_CHECK_OVERLAP` (`1 << 1`) is the flag by which a controller asks the
   switch to refuse an overlapping add in the first place, which is how the
   reference expects the ambiguity to be avoided.
2. Longest-prefix match belongs to the **controller**, as its choice of
   priority. Encoding prefix length as priority arithmetic is not a Ryu idiom;
   it is the only way the protocol offers.
3. Our `l3_router.py` is then an application running *on top of* a correct
   table rather than a substitute for one. Installing host flows is correct
   behaviour and it is already tested, but it exercises none of the priority
   semantics, so adopting it alone would leave the table unmeasured. If the
   module is to claim an OF1.3 flow table, it needs a case in the shape of
   `rest_router.py`: overlapping prefixes at different priorities, matched in
   priority order.

## The two oracles

Measured, not assumed; both Apache-2.0 and both usable without root, without a
running switch and without a built Open vSwitch. See `vectors/README.md` for
the corpus and `vectors/provenance.json` for commits and digests.

- **Open vSwitch 3.7.1.** `ovs-ofctl -O OpenFlow13 -mmmmm parse-flow "<flow>"`
  encodes a human-readable flow to wire bytes and prints the hex, `xid` pinned
  to 1 so successive runs are byte-identical; `ovs-ofctl ofp-print "<hex>"`
  decodes. Both are in an undocumented block of `utilities/ovs-ofctl.c` headed
  `/* Undocumented commands for testing. */` and are compiled into the stock
  Ubuntu binary. `ovs-appctl ofproto/trace` is the one facility that needs
  root and a live `ovs-vswitchd`; nothing in the vector path does.
- **Ryu 4.34.** 105 raw `.packet` binaries with 104 matching field trees.
  Independent of Open vSwitch: Ryu expresses the wire format as hand-written
  `struct` format strings asserted against hand-written sizes, so the two
  agree only where both are right. Ryu itself is unmaintained; **os-ken** is
  the live fork, and our own legacy branch already probes `os_ken` first and
  falls back to `ryu`.

## Why Open vSwitch's codec is not imported

Not a licence question. `lib/ofp-msgs.c`, `lib/ofp-actions.c` and
`lib/ofp-flow.c` each compile cleanly on their own - all three to object files
with empty stderr at the project's warning bar - but each pulls **143 of the
204 `lib` objects that build** into its link closure, individually and
together, because they sit in one strongly connected component. That closure
reaches `conntrack`, `dpif-netdev`, `netdev-linux`, `vlog`, `poll-loop`,
`jsonrpc` and `stream`. Two independent bridges carry it:

```
ofp-msgs.o --[ofperr_encode_reply]--> ofp-errors.o --[ofp_to_string]--> ofp-print.o
           --[netdev_free_custom_stats_counters]--> netdev.o --> dpif.o --> dpif-netdev.o --> conntrack.o
ofp-actions.o --[flow_hash_fields_valid]--> flow.o --[netdev_from_name]--> netdev.o --> ...
```

Severing `ofp-print.o` drops the closure only from 143 to 134. On top of that,
the codec does not build without generated bodies - `lib/ofp-msgs.c:163`
includes a 162 KB `ofp-msgs.inc`, and `ofp-actions.c` includes two more -
produced by Python scripts that parse the public headers, so importing the
codec means importing that generator too. That is a second architecture to
reconcile, and it is not OPNET's. Measuring against the oracle gives
byte-level known answers for our own code instead.

## `op_esys_interface_*`: the reference's own door to real software

OPNET's External System Interface, which SITL is built on, is the in-corpus
analogue of talking to real software. This product **refuses it by name**
(#249, 2026-12-22): nothing in the reference's model library calls it and no
node model holds the module it needs. `sim/docs/process.md` section 13.1 has
the counts and every place the refusal stands.

## The codec that these vectors judge

`sim/modules/openflow/` holds this product's own OpenFlow 1.3 decoder and flow
table, written after the corpus and measured against it. Its module document is
`sim/docs/openflow.md`. The acceptance gate is `netlab_openflow_tests`, which
reads `vectors/*.ndjson` as data on every run: the test rediscovers which
vectors are negative rather than listing their ids, so the corpus and the
expectations cannot drift apart without a failure.

The LPM finding above is what the flow table is built on: it is a
priority-ordered `std::map`, not a trie, an equal-highest-priority tie is
reported through `Lookup::ambiguous` rather than resolved, and
`OFPFF_CHECK_OVERLAP` is the flag by which a controller asks the switch to
refuse an overlap up front.
