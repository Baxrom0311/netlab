#include "netlab/validate/sweep.hpp"

#include <charconv>
#include <filesystem>
#include <set>
#include <system_error>

#include <unistd.h>

namespace netlab::validate {

namespace {

namespace fs = std::filesystem;

// Fixed-point decimal: limb 0 is the integer part, every further limb four decimal digits of the
// fraction. All operands here are non-negative and every subtraction is of a smaller number.
using Fixed = std::vector<std::uint32_t>;
constexpr std::uint32_t kBase = 10000;
// Guard limbs. Every division truncates by less than one unit of the last limb, and the longest
// sum here (arctan(1/5) to 4 * count digits) has under 3 * count terms, so the accumulated error
// stays far below one guard limb for any count this is used with; four are carried.
constexpr std::size_t kGuard = 4;

bool is_zero(const Fixed& a) {
    for (std::uint32_t v : a)
        if (v != 0) return false;
    return true;
}

void div_small(Fixed& a, std::uint64_t d) {
    std::uint64_t rem = 0;
    for (std::uint32_t& limb : a) {
        const std::uint64_t cur = rem * kBase + limb;
        limb = static_cast<std::uint32_t>(cur / d);
        rem = cur % d;
    }
}

void mul_small(Fixed& a, std::uint64_t m) {
    std::uint64_t carry = 0;
    for (std::size_t i = a.size(); i-- > 1;) {
        const std::uint64_t cur = a[i] * m + carry;
        a[i] = static_cast<std::uint32_t>(cur % kBase);
        carry = cur / kBase;
    }
    a[0] = static_cast<std::uint32_t>(a[0] * m + carry);
}

void add(Fixed& a, const Fixed& b) {
    std::uint32_t carry = 0;
    for (std::size_t i = a.size(); i-- > 1;) {
        const std::uint32_t cur = a[i] + b[i] + carry;
        a[i] = cur % kBase;
        carry = cur / kBase;
    }
    a[0] += b[0] + carry;
}

void sub(Fixed& a, const Fixed& b) {
    std::uint32_t borrow = 0;
    for (std::size_t i = a.size(); i-- > 1;) {
        const std::uint32_t take = b[i] + borrow;
        if (a[i] >= take) {
            a[i] -= take;
            borrow = 0;
        } else {
            a[i] = a[i] + kBase - take;
            borrow = 1;
        }
    }
    a[0] -= b[0] + borrow;
}

// arctan(1/x) = sum over k of (-1)^k / ((2k+1) x^(2k+1)).
Fixed arctan_inverse(std::uint64_t x, std::size_t limbs) {
    Fixed power(limbs, 0);
    power[0] = 1;
    div_small(power, x);
    Fixed sum = power;
    for (std::uint64_t k = 1; !is_zero(power); ++k) {
        div_small(power, x * x);
        Fixed term = power;
        div_small(term, 2 * k + 1);
        if (k % 2 == 1)
            sub(sum, term);
        else
            add(sum, term);
    }
    return sum;
}

std::vector<std::uint32_t> fraction_blocks(const Fixed& a, std::size_t count) {
    return {a.begin() + 1, a.begin() + 1 + static_cast<std::ptrdiff_t>(count)};
}

bool parse_u64(std::string_view s, std::uint64_t& out) {
    if (s.empty()) return false;
    const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size();
}

// "A-B" into [a, b].
bool parse_span(std::string_view s, std::uint64_t& a, std::uint64_t& b) {
    const std::size_t dash = s.find('-');
    if (dash == std::string_view::npos) return false;
    return parse_u64(s.substr(0, dash), a) && parse_u64(s.substr(dash + 1), b) && a <= b;
}

}  // namespace

std::vector<std::uint32_t> pi_blocks(std::size_t count) {
    const std::size_t limbs = 1 + count + kGuard;
    // Machin: pi = 16 arctan(1/5) - 4 arctan(1/239).
    Fixed a = arctan_inverse(5, limbs);
    mul_small(a, 16);
    Fixed b = arctan_inverse(239, limbs);
    mul_small(b, 4);
    sub(a, b);
    return fraction_blocks(a, count);
}

std::vector<std::uint32_t> e_blocks(std::size_t count) {
    const std::size_t limbs = 1 + count + kGuard;
    // e = sum over k of 1/k!.
    Fixed term(limbs, 0);
    term[0] = 1;
    Fixed sum = term;
    for (std::uint64_t k = 1; !is_zero(term); ++k) {
        div_small(term, k);
        add(sum, term);
    }
    return fraction_blocks(sum, count);
}

Result<SeedList> seeds_from_rule(std::string_view rule, const std::vector<std::uint64_t>& case_seeds) {
    const std::string shown(rule);
    const auto bad = [&](const std::string& why) {
        return fail(Errc::InvalidArgument,
                    "seed rule '" + shown + "': " + why +
                        " (rules: case, pi:A-B, e:A-B, range:A-B[:step], list:a,b,c)");
    };
    std::vector<std::uint64_t> raw;
    if (rule == "case") {
        raw = case_seeds;
    } else {
        const std::size_t colon = rule.find(':');
        if (colon == std::string_view::npos) return bad("no such rule");
        const std::string_view kind = rule.substr(0, colon);
        const std::string_view body = rule.substr(colon + 1);
        if (kind == "pi" || kind == "e") {
            std::uint64_t a = 0, b = 0;
            if (!parse_span(body, a, b) || a == 0) return bad("blocks are A-B with 1 <= A <= B");
            // A bound, not a taste: the guard-limb argument above is for lists of this order.
            if (b > 100000) return bad("more than 100000 blocks is not supported");
            const std::vector<std::uint32_t> blocks =
                kind == "pi" ? pi_blocks(static_cast<std::size_t>(b)) : e_blocks(static_cast<std::size_t>(b));
            for (std::uint64_t i = a; i <= b; ++i) raw.push_back(blocks[static_cast<std::size_t>(i - 1)]);
        } else if (kind == "range") {
            std::uint64_t step = 1;
            std::string_view span = body;
            if (const std::size_t c2 = body.find(':'); c2 != std::string_view::npos) {
                span = body.substr(0, c2);
                if (!parse_u64(body.substr(c2 + 1), step) || step == 0) return bad("the step is a positive number");
            }
            std::uint64_t a = 0, b = 0;
            if (!parse_span(span, a, b)) return bad("a range is A-B with A <= B");
            if ((b - a) / step >= 10000000) return bad("more than ten million seeds");
            for (std::uint64_t s = a;; s += step) {
                raw.push_back(s);
                if (b - s < step) break;
            }
        } else if (kind == "list") {
            std::string_view rest = body;
            while (true) {
                const std::size_t comma = rest.find(',');
                std::uint64_t v = 0;
                if (!parse_u64(rest.substr(0, comma), v)) return bad("a list is numbers separated by commas");
                raw.push_back(v);
                if (comma == std::string_view::npos) break;
                rest = rest.substr(comma + 1);
            }
        } else {
            return bad("no such rule");
        }
    }
    SeedList out;
    out.rule = shown;
    std::set<std::uint64_t> seen;
    for (std::uint64_t s : raw) {
        if (seen.insert(s).second)
            out.seeds.push_back(s);
        else
            ++out.repeats_dropped;
    }
    if (out.seeds.empty()) return bad("the rule names no seed");
    return out;
}

Result<SweepResult> sweep_case(const ValidationCase& c, const RunnerRegistry& runners,
                               std::span<const std::uint64_t> seeds, const RunOptions& opt,
                               const std::function<void(std::size_t)>& on_run) {
    const CaseRunner* runner = runners.find(c.model.kind == ModelKind::Nlm ? std::string("nlm") : c.model.builder);
    if (!runner) return fail(Errc::NotFound, "case '" + c.id + "': no runner for its model");
    std::error_code ec;
    const bool own_work = opt.work_dir.empty();
    const fs::path work = own_work ? fs::temp_directory_path(ec) /
                                         ("netlab-sweep-" + c.id + "-" + std::to_string(::getpid()))
                                   : opt.work_dir;
    fs::create_directories(work, ec);
    SweepResult res;
    res.seeds.assign(seeds.begin(), seeds.end());
    for (const auto& t : c.stats) res.stats.push_back(t.key.to_string());
    for (std::size_t i = 0; i < seeds.size(); ++i) {
        RunRequest rq;
        rq.kase = &c;
        rq.seed = seeds[i];
        rq.partitions = c.partitions;
        rq.threads = c.threads;
        rq.out_dir = work / ("seed-" + std::to_string(seeds[i]));
        fs::remove_all(rq.out_dir, ec);
        auto out = (*runner)(rq);
        if (!out) return std::unexpected(out.error());
        auto vals = measure_run_each(c, *out);
        if (!vals) return std::unexpected(vals.error());
        for (const std::string& key : res.stats) {
            const auto it = vals->find(key);
            if (it == vals->end())
                return fail(Errc::Statistic, "seed " + std::to_string(seeds[i]) + ": '" + key + "' was not measured");
            if (!it->second)
                return fail(Errc::Statistic,
                            "seed " + std::to_string(seeds[i]) + ": '" + key + "': " + it->second.error().message);
            res.values[key].push_back(*it->second);
        }
        if (!opt.keep_runs) fs::remove_all(rq.out_dir, ec);
        if (on_run) on_run(i);
    }
    if (own_work && !opt.keep_runs) fs::remove_all(work, ec);
    return res;
}

}  // namespace netlab::validate
