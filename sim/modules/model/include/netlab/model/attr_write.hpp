#pragma once
// Writing a document's attribute values onto a live module: shared by the device library
// (instantiate_device) and the network-document instantiator (registry/src/instantiate.cpp), so a
// value means one thing whichever document carries it.
//
// PROVENANCE: ours. Moved here from registry/src/instantiate.cpp on 2026-12-30, unchanged, when the
// device library started applying the values its documents carry (sim/docs/node-models.md 2b).
#include <optional>
#include <string>
#include <string_view>

#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"

namespace netlab::model {

// "an integer", "a number", "a string" or "a compound", for a refusal's text.
std::string_view kind_name(const process::AttrValue& v);

// Does a value agree with the kind the process model declares for that attribute? An int for a
// double or the reverse agrees (every model reads either); otherwise the kinds must be the same.
//
// WHY THIS IS CHECKED AT ALL. Several models declare an attribute whose value is a DISTRIBUTION
// STRING -- `simple_source`'s "Packet Interarrival Time" defaults to "constant (1.0)" -- and a
// model file that sets it to the number 0.01 instead sets a string attribute from a double. The
// model then reads no distribution, gets an interarrival of zero, and generates packets forever at
// one simulation time: an UNBOUNDED RUN rather than an error. Measured on 2026-12-21 while testing
// the network instantiator, which is how it was found. The declared default is the only statement
// of intent available, so it is what the check compares against.
bool kinds_agree(const process::AttrValue& declared, const process::AttrValue& given);

// A plain Value as the process layer's AttrValue (a bool is 0 or 1); nullopt for a Compound or a
// List, which is an object in a live network and has no AttrValue: write_compound makes it.
std::optional<process::AttrValue> to_attr(const Value& v);

// Is every element of a List a Compound (a table of rows)? A list of plain values (the device
// library's `ecc threshold`, a vector) has no compound object.
bool rows_of_compounds(const Value& v);

// A Compound or List value, written as the objects the process layer keeps a compound attribute
// in -- the shape `ip::apply_config` and `op_ima_obj_attr_get` on a compound both use (spec 16 of
// sim/docs/spec-ip-icmp.md): a Compound is one compound object `name` under `owner` whose fields are
// its attributes; a List is one compound object `name` whose ROWS are its elements, each element a
// Compound whose fields are the row's attributes. Either may nest. A field that is a list of plain
// values is skipped. Anything deeper than the model format allows is refused. Answers why it could
// not, prefixed by `where`, or nullopt.
std::optional<std::string> write_compound(process::Network& net, process::ObjId owner, const std::string& name,
                                          const Value& v, const std::string& where, int depth = 0);

}  // namespace netlab::model
