#pragma once
// The reference's generic data files, found as its op_prg_gdf_read finds them in this product: the
// name as given, then with `.gdf`, then the same two in refport's one model directory, ref/data
// (src/opnet_c_shim.cpp). Each element is one record line; nullopt for a file in none of them.
//
// PROVENANCE: ours.
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace netlab::refport {
std::optional<std::vector<std::string>> gdf_read_lines(std::string_view file_name);
}  // namespace netlab::refport
