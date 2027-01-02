# Checked-in reference numbers

One directory per validation case, holding the numbers a case is compared against:

| file | meaning |
|---|---|
| `analytic.ref` | closed-form ground truth, derived by hand; the `meta` lines carry the derivation |
| `opnet.ref` | per-seed numbers measured on the real reference simulator, captured by `netlab-validate capture-reference` |
| `ns3.ref` | numbers from an ns-3 oracle program kept outside the repository and named in the file's `meta producer` line; read by the module test that cites it, not by `netlab-validate` (first: `tcp-cubic-dumbbell`, issue #294, read by `sim/modules/tcp/tests/test_cc_oracle.cpp`; then `tcp-bbr-dumbbell`, issue #298, read by `sim/modules/tcp/tests/test_bbr_oracle.cpp`; then `tcp-dctcp-dumbbell`, read by `sim/modules/tcp/tests/test_dctcp_oracle.cpp`) |
| `picoquic.ref` | numbers from a picoquic oracle program (picoquic run natively on its own simulated link) kept outside the repository and named in the file's `meta producer` line; read by the module test that cites it, not by `netlab-validate` (`quic-dumbbell`, issue #298, read by `sim/modules/quic/tests/test_oracle.cpp`) |

The format is documented in `sim/modules/validate/include/netlab/validate/reference.hpp` and in
`sim/docs/validation.md`. `opnet.ref` wins over `analytic.ref` for any statistic it contains, so a
case moves from "validated against theory" to "validated against the reference simulator" by
adding one file and nothing else.

**Clean-room rule.** Nothing in this tree may be a file of the reference simulator: no model, no
project, no scenario, no `.ov`/`.os`/`.ot` container, no excerpt of its documentation. Only numbers
we measured ourselves, plus a provenance header saying how. The staging text that the export
scripts produce is intermediate and is not checked in either (it lands in
`<case>/staging/` and is ignored by git).
