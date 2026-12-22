// A seed rule and a sweep over it: the producer for every "ours over N runs" figure.
//
// `run` compares a case over the case's own seed list, and `run-stats` prints one seed. Neither
// could produce a figure taken over a list the case does not ship - a 1000-run estimate of a
// spread, a disjoint sample of the same size, the per-seed distribution a cherry-picked list is
// drawn from - so those figures were taken with one-off drivers that were never committed, and
// the documents that publish them could not be regenerated (issue #267). This is the committed
// driver: a seed list is NAMED BY A RULE, so the command that produced a table is the whole
// description of its sample.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/validate/case.hpp"
#include "netlab/validate/error.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

// The first `count` four-digit decimal blocks of the FRACTIONAL digits of pi and of e, computed
// here (pi by Machin's formula, e by its series) rather than transcribed: block 1 of pi is 1415,
// block 1 of e is 7182. A block with leading zeros is the number it reads as (0781 is 781), which
// is how the shipped lists carry them.
std::vector<std::uint32_t> pi_blocks(std::size_t count);
std::vector<std::uint32_t> e_blocks(std::size_t count);

struct SeedList {
    std::string rule;                  // as given
    std::vector<std::uint64_t> seeds;  // in rule order, first occurrence of each value only
    std::size_t repeats_dropped = 0;   // values the rule produced again and that were therefore skipped
};

// Rules:
//   case            the case's own list
//   pi:A-B, e:A-B   blocks A to B (1-based, inclusive) of the constant
//   range:A-B[:S]   A, A+S, ... up to B inclusive (S defaults to 1)
//   list:a,b,c      the seeds as written
// A value that repeats an earlier one is dropped and counted, by rule and not by choice: the
// same seed is the same run, so running it twice adds a copy and not an observation.
Result<SeedList> seeds_from_rule(std::string_view rule, const std::vector<std::uint64_t>& case_seeds);

struct SweepResult {
    std::vector<std::uint64_t> seeds;
    std::vector<std::string> stats;                        // the case's statistics, in case order
    std::map<std::string, std::vector<double>> values;     // per statistic, one value per seed, in seed order
};

// Runs the case's model once per seed and measures every statistic of the case in each run. No
// reference is consulted and no verdict is formed. `on_run`, if set, is called after each run with
// the index of the seed just finished. A statistic that cannot be measured in some run fails the
// sweep: a summary over "the runs that worked" would be a different sample from the one named.
Result<SweepResult> sweep_case(const ValidationCase& c, const RunnerRegistry& runners,
                               std::span<const std::uint64_t> seeds, const RunOptions& opt,
                               const std::function<void(std::size_t)>& on_run = {});

}  // namespace netlab::validate
