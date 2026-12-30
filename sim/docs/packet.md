# packet module (netlab::packet)

Depends only on `core` (SimTime). Behaviour requirements only were taken from the study notes; no OPNET material is reproduced.

## Pieces
- `FormatDef` / `Format` / `FormatRegistry` (format.hpp): plain-data format definitions. Field kinds: UInt (0..64 bits), Int (0..64 bits, or wider: the width is charged, the value stays an int64, and the format is not serializable - finding K51), Double (64, or narrower, or 0), String/Bytes (a multiple of 8 bits, or variable), Packet (nested). An Int may also be marked as the reference's `integer (64 bit)` type (`FieldDef::int64_type`, built by `FieldDef::int64_`): nothing in this module reads the mark - the value is an int64 either way - and it exists for ported reference C, whose untyped accessors pass four bytes or eight by that type and not by the width (finding K69). How much each contributes to the packet's size is `FieldDef::sizing`, not a per-kind reading of the width — see **Field sizing** below. `Format::make` validates; the registry is a value type (not global) iterating in registration order.
- `Record` (record.hpp): typed values for one format, validated on every set. Shared by packet headers and ICI.
- `Packet` (packet.hpp): COW handle. `size_bits()` = own size + payload size; own size = sum of field sizes, or the abstract override (replaces this layer's sum only). Encapsulation via `encapsulate/payload/decapsulate/depth`. Optional trace, optional attached `Ici`.
- **Which fields a packet is charged for** (finding K73, measured on the reference 2026-12-22): the
  reference charges only the fields that are *set*. `Record::size_bits` does the same for a format
  whose `FormatDef::unset_fields_are_free` is true -- a format whose per-field `initially_set`
  flags are the reference file's own set/unset tokens -- and charges every declared field for
  any other, as all formats were until then. Only `tr_mac_fr` and `tr_mac_tk` have been moved
  over (`sim/modules/refport/src/tr_formats.cpp`); the finding is open for the rest.
- `Ici` (ici.hpp): typed bag with COW copy, attachable to packets (and later interrupts).
- `PacketPool` (pool.hpp): size-class free-list arena used as a `pmr::memory_resource` for packet bodies and their value vectors.
- `BitWriter/BitReader` (bitio.hpp): big-endian, MSB-first bit packing.

## Rules
- Ids: `PacketIdGenerator(stream)` yields `(stream<<48)|seq`, seq from 1. One generator per partition; never pointer/time derived. A plain copy keeps its id (same logical packet); `clone(ids)` gets a new id and records `parent_id`.
- Threading: a packet is owned by one partition at a time and transferred by move. Handle refcounts are atomic (shared_ptr) but concurrent access to one Packet, or concurrent mutation via two handles, is unsupported. The pool is mutex-guarded so a moved packet may be freed by another thread; the pool must outlive its packets.
- Serialization: `to_bytes` writes header fields then payload, bit-concatenated, zero padded at the end. Fails with `not_serializable` for abstract-size packets, variable-width fields, or Packet-kind fields. `from_bytes(fmt, data, ids, now, bit_offset)` decodes one header and returns `end_bit` so the caller can decode the payload with its own format. Fixed strings are zero padded (trailing NULs trimmed on decode). Truncation returns `truncated` and consumes no id.
- Errors are `std::expected<_, Error>`; no exceptions cross the API.
- Registration: `FormatRegistry::add` refuses any duplicate name. `add_shared` is for a format
  that more than one module of a stack declares, because neither may depend on the other — the
  ICIs between a transport and the network layer are the case this was written for. It registers
  a free name, returns the registered format when the declaration is identical, and fails with
  `conflicting_format` when it differs, naming the first field that disagrees. Field order is part
  of the comparison: the same fields in a different order pack to different bytes.

  The alternative a module reaches for instead — "if someone already registered that name, say
  nothing and use theirs" — is silent and wrong the moment two declarations disagree. The yielding
  module then writes fields the registered format does not have, every write fails, and the reader
  reads a field that was never set; a destination address lost that way is indistinguishable from
  one never written. Three modules had that bug on 2026-12-17; see
  `sim/modules/validate/tests/test_format_agreement.cpp`, which holds every module's declarations
  of a shared name to the same rule and pins the ones still disagreeing.

- **Bulk size.** A packet's own size is its *structural* size -- the abstract override if one is
  installed, else the sum of its format's field sizes -- **plus** a separate bulk size. The
  reference's `op_pk_bulk_size_set` adds unstructured bulk to the declared fields rather than
  replacing them, and `ip/ip_encap_v4.pr.c:494-549` depends on exactly that: the IP datagram's
  `data` field is declared zero-sized "in order to allow breaking of the packet into
  pre-determined arbitrarily small sizes", and the bulk size then carries the payload's size while
  the 160-bit header field still counts. An unformatted packet has no fields, so its whole size is
  its bulk size. Finding K4.

  `op_pk_total_size_set` installs a total by solving for the bulk, leaving every declared field
  size alone, so a total below the structure plus the payload cannot be expressed and the call
  fails -- which five of its six reference call sites test for. That needed the pseudo fields
  below first, because our application, BGP, EIGRP and IS-IS formats declared real widths where the
  reference's declare size zero, and solving for the bulk then double-counted what those fields
  held. Finding K10.

- **Field sizing.** What a field contributes to its packet's size is a property of the field,
  `FieldDef::sizing`, and not something inferred from its kind:

  | `sizing` | contribution |
  |---|---|
  | `Declared` | exactly `bits`, whatever the field holds; **0 means charged nothing** -- a pseudo field, which still holds a value of unrestricted range or length |
  | `FromValue` | whatever the stored value occupies: a variable-length string or byte string, or the reference's `inherited` nested packet |
  | `Default` | neither, until `Format::make` resolves it; see `resolved_sizing` |

  The reference's format files state a size per field and it is independent of the kind. Three
  declarations of theirs show the range: `tcp/tcp_seg_v2.pk.m` and `ethernet/ethernet_v2.pk.m`
  declare `data` as `packet, inherited`; `ip/ip_dgram_v4.pk.m` declares `data` as `packet, 0` and
  leaves the payload's size to `op_pk_bulk_size_set`; and `applications/gna.pk.m` declares **all
  ten** of its fields with size 0 -- `service type` (integer), `response size` (floating point),
  `app name` (structure, unset) among them -- each holding a value the packet is charged nothing
  for.

  Until 2026-12-20 only the first two were expressible, through a `PacketFieldSize` that meant
  something for `FieldKind::Packet` alone, and every other kind inferred its contribution from
  `bits` by a rule that differed per kind: a zero-width integer was a pseudo field charged nothing,
  a zero-width string was variable and charged what it held. Two different answers to one question,
  picked by the kind. Promoting it to `FieldSizing` on every field is what makes the third
  declaration -- a string, byte string or real charged nothing -- sayable, through
  `FieldDef::string_pseudo`, `bytes_pseudo` and `real_pseudo` (`int_(n, 0)` and `uint_(n, 0)` were
  already that field for integers). Findings **K7** and **K10** were both blocked on exactly this
  and nothing else; see `reference-findings.md`.

  `Default` exists so that the per-kind rule above is written down in one function rather than
  assumed at every call site, and so that the tree's existing declarations keep their meaning
  untouched: `Format::make` resolves it, the stored `FieldDef` never carries it, and
  `definition_disagreement` resolves both sides before comparing, because two declarations agreeing
  on kind and width but not on sizing charge the packet differently and are not the same format.

  One consequence worth stating: a format whose only zero-width fields are `Declared` still has a
  **fixed** width (`fixed_bits()`), because a fixed contribution of nothing is still fixed. It is
  not serializable, which is a separate question -- a pseudo field holds a value that was never
  going to be packed into bits.

- **Numbered fields outside the format.** A `Record` also holds a sparse, index-keyed side of
  fields the format does not declare: `set_sparse(index, value, bits)`, `find_sparse`,
  `strip_sparse`, `sparse()`. The reference's indexed-field API (`op_pk_fd_*`) addresses a sparse
  map rather than the format's array, and reserves three indices for it --
  `include/ip_dgram_sup.h:35-38`, "Numbered fields of zero length used for special purposes":
  `IPC_DGRAM_FD_INDEX_VRF_INDEX 1000`, `IPC_DGRAM_FD_INDEX_ROUTE_RECORD 500`,
  `IPC_DGRAM_FD_INDEX_6PE 501`, with `include/oms_rr.h:51` pinning 500 again for the route
  recorder and warning at `:48-50` that "care must be taken to ensure that this field is not
  overwritten with other information". Finding **K7**.

  Each entry carries a `FieldDef` the setter synthesised from the kind written and the bit size
  passed, so a numbered field is charged exactly what the caller declared -- `0` for the
  reference's "pseudo-field, no size", which is the only size any of its call sites passes.
  An index the format declares is REFUSED here and belongs to `at`/`set_at`: one home per index, so
  a read never depends on which of two writers went last. A strip DELETES a numbered field, because
  there is no declaration to fall back to. The storage is a vector kept sorted by index, never a
  hash, so iteration order is a property of the data rather than of the allocator or the thread;
  it copies by value with the record, so a packet copy duplicates it and the body's destructor
  frees it, with nothing extra for `op_pk_copy` or the destructor to walk (the cost K6's scoping
  ruled out). A packet carrying one is not serializable: a decoder handed only the format could not
  know the field was there.

  `packet::field_bits(fd, v)` is the single definition of the arithmetic. It used to exist twice,
  the second copy being `value_bits` in `sim/modules/process/src/kp.cpp` behind `op_pk_fd_size` and
  `op_pk_nfd_size`; the two asked the `Packet`/`Declared` question in different orders and would
  have given different answers for a pseudo string. `value_bits` now forwards to it.
- **Declared defaults.** A `FieldDef` carries `std::optional<FieldDefault> initial` — the value the
- A field also carries a **set flag**, and it is not derived from the value. The reference's format files declare it per field as a `set` or `unset` token after the size (778 `set`, 475 `unset` across `*/*.pk.m`; `sim/tools/opnet/pk_reference_fields.tsv` is every one of them, and `netlab_format_agreement_tests` holds each format declared here under a reference file's name to it, finding K146); any setter raises it, a strip or a destructive get lowers it, and a field that declares a default starts set because the default is its value. A legal zero therefore reads back as SET -- `tcp/tcp_seg_v2.pk.m` declares `Window Scaling Option` `unset` and `tcp_conn_v3.pr.c:3440-3447` writes a shift of exactly 0 at the default receive buffer, which `:6227` must still see as set. Recomputing the flag from the value was finding K3.
  field holds before anything writes it — and `Record`'s constructor uses it. This mirrors the
  reference, whose format files declare one per attribute or field: read one with
  `strings -n 1 ip/ip_encap_req_v4.ic.m` and each record comes out as
  `@@@<name>@<type>@<default>@<flag>@`, that file declaring `TTL@integer@32` and
  `out_intf_index@integer@-50`.

  Added 2026-12-18, closing finding K1. Before it, every field started at the kind's zero. A
  higher layer that sets only the attributes it cares about and leaves the rest to the format —
  which is what the reference's own TCP does, setting five of thirteen — therefore handed `ip` a
  TTL of 0 and an `out_intf_index` of 0; the first passes `ip_encap`'s own range test and goes on
  the wire, and the second is not `kIfaceInvalid`, so **every TCP datagram in the simulator was
  pinned to interface 0 with no route lookup**. `udp` had worked around it with a module-local
  default table applied at ICI-create time, which is now deleted.

  `FieldDefault` is deliberately narrower than `Value`: no nested packet and no byte string,
  because the reference declares only integer, real, string and `OPC_NIL` defaults, and because
  `Value` would make `format.hpp` depend on `Packet`. `Format::make` refuses a default whose
  alternative does not match the field's kind, and the default is part of the signature
  `test_format_agreement.cpp` compares, so two modules declaring one shared ICI must agree about
  its defaults as well as its fields.

  Whether those agreed defaults are the reference's is a second test in the same executable,
  `test_ici_reference_defaults.cpp`: every registered ICI format that carries the name of one of
  the installation's 138 `.ic.m` files — 47 of them do — is compared, attribute by attribute,
  with `sim/tools/opnet/ici_reference_defaults.tsv`, the 610 attribute records of those files
  (184 of them with an empty default) as `sim/tools/opnet/ici_default_check.py --write` reads
  them. What is deliberately otherwise is pinned there by name: 4 reference attributes carried
  another way, 1 default of ours, 16 attributes of ours. Where the reference's default is empty,
  ours may declare none or the zero of the kind, the two being one answer (below). Before
  2026-12-25 the tool itself did the comparison, on 9 of the 47 formats, and was not a ctest.

  An *empty* declared default in a reference format file is not a third state. The reference's
  kernel answers `op_ici_attr_get` on such an attribute, when nobody has written it, with SUCCESS
  and 0 for an integer or a double and nil for a structure, the only three kinds its `.ic.m`
  files declare (finding K2, measured in the reference). Ours does the same. From 2026-12-18 to
  2026-12-25 ours failed that get instead, on a reading of the files that the measurement
  contradicted. The record still keeps a per-field written flag, which is what K3
  (`op_pk_nfd_is_set` as a flag rather than a test against zero) uses, and `Ici::attr_is_written`
  exposes it for an ICI. That query is ours: the reference has no such call.

## Benchmark
`netlab_packet_bench` (`sim/modules/packet/bench/bench_pool.cpp`), built with
`-DCMAKE_BUILD_TYPE=Release -DNETLAB_SANITIZE=OFF` and run with no arguments.

**On this machine the pool is not faster.** Re-taken 2026-12-22 on `79de9380`, GCC 15.2.0, 32
cores, **15 consecutive runs in the quietest window the day offered - load average 5.3 before and
after**, so about a sixth of the cores busy with other work, not an idle machine:

| | min | median | max |
|---|---|---|---|
| default allocator, ns/packet | 44.7 | 45.1 | 49.6 |
| packet pool, ns/packet | 45.6 | 46.0 | 46.3 |
| speed-up the program printed | 0.97x | 0.98x | 1.08x |

The pool was faster in 3 of the 15 runs and slower in 12; medians 46.0 against 45.1 ns, i.e. the
pool is 2 % slower, which is inside the 11 % the default allocator's own column spans. What this
supports: **no speed-up from the pool on this machine with this benchmark**, and no slow-down
larger than a few per cent. It does not support the 1.32x below.

SUPERSEDED (2026-12-22, `02dd31eb`): the same program, 15 runs at a load average of 44, read
default 79.0 / 136.8 / 186.6 ns, pool 74.5 / 102.8 / 188.8 ns, speed-up 0.80x / 1.06x / 1.63x, pool
faster in 9 of 15; an earlier single run read 71.3 against 74.3 ns. Those were measurements of the
load, as that text said, and are kept as what was seen.

NOT THIS MACHINE (published 2026-12-08 in `3804a5b0`): the figure this section
published until 2026-12-22 was default allocator 72.7 ns/packet, pool 54.9 ns/packet (1.32x),
measured with Apple clang on arm64 - the owner's Mac, where the work was before it moved here. It
is kept as what was seen there; it was never a measurement of this machine and `sim/CONTRACT.md`
asks for one.

Fields are held in a pmr vector so the body, control block and values all come from the pool; individual String/Bytes values still use the heap.
