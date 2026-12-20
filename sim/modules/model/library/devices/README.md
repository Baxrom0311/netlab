# Reference device library

One `.nlm` JSON document per OPNET Modeler 14.5 model family, holding the structure of that
family's node models: the module list, the process model each module runs, the stream wiring with
its source and destination indices, the statistic wires with their source statistic and
destination instat index, and the transceiver channel counts and per-channel data rates and packet
formats. `index.tsv` is the census; `sim/modules/model/tests/test_device_library.cpp` checks the
documents against it and against the structural rules.

**How many of these devices can run** is a separate question with a separate test:
`sim/modules/model/tests/test_device_coverage.cpp` measures each device against the product's
process-model registry and asserts the figures `sim/docs/node-models.md` section 2a publishes.
Read that section before quoting any "N devices work" number - it states which of four definitions
each figure answers, because two published figures once differed by seven times for want of one.

**Provenance.** Extracted from the reference installation's binary `.nd.m` files with its own
`Ema_Model_Code_Gen` (`sim/CONTRACT.md`, "Using the reference's source"). The extractor, the
generated EMA sources and the staging JSON stay outside this repository, at
`~/netlab-oracles/opnet/ema/`; `sim/tools/opnet/nodelib_import.py` is what turns the staging JSON
into these documents. `sim/docs/node-models.md` records the method and what is and is not
extracted.
