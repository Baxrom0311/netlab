#include "netlab/validate/reduction.hpp"

#include <charconv>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "netlab/results/series_bounds.hpp"

namespace netlab::validate {
namespace {

struct Name {
    Reduction r;
    std::string_view s;
};
// The spelling used in case definitions, reference files and reports.
constexpr std::array<Name, 10> kNames{{
    {Reduction::Mean, "mean"},
    {Reduction::TimeAverage, "time-average"},
    {Reduction::SumPerTime, "sum-per-time"},
    {Reduction::CountPerTime, "count-per-time"},
    {Reduction::Sum, "sum"},
    {Reduction::Count, "count"},
    {Reduction::Last, "last"},
    {Reduction::Min, "min"},
    {Reduction::Max, "max"},
    {Reduction::FirstTime, "first-time"},
}};

}  // namespace

const char* to_string(Errc c) {
    switch (c) {
        case Errc::InvalidArgument: return "invalid-argument";
        case Errc::NotFound: return "not-found";
        case Errc::Io: return "io";
        case Errc::Parse: return "parse";
        case Errc::Run: return "run";
        case Errc::Statistic: return "statistic";
        case Errc::Unavailable: return "unavailable";
    }
    return "unknown";
}

std::string Error::to_string() const {
    return std::string(netlab::validate::to_string(code)) + ": " + message;
}

std::string_view to_string(Reduction r) {
    for (const auto& n : kNames)
        if (n.r == r) return n.s;
    return "mean";
}

Result<Reduction> reduction_from_string(std::string_view s) {
    for (const auto& n : kNames)
        if (n.s == s) return n.r;
    return fail(Errc::InvalidArgument, "unknown reduction '" + std::string(s) + "'");
}

Result<double> reduce(Reduction r, const std::vector<Sample>& all_rows, const Window& w) {
    if (w.end < w.start) return fail(Errc::InvalidArgument, "measurement window ends before it starts");
    // A row that carries no value is not a sample, on either side. The reference's converter
    // prints the word `Undefined` for one and `parse_export` counts those rows without reducing
    // them; ours writes a quiet NaN (results/series_bounds.hpp), which is what the opening row of
    // an object-attached statistic with no value at the run's start is made of. Dropping them here
    // rather than in each reduction is what keeps the two sides reduced by the same arithmetic -
    // and it matters beyond `count`: a NaN sitting just before the window would otherwise become
    // the starting LEVEL of a time average and poison the whole integral.
    //
    // Only a NaN is dropped, not every non-finite value. An infinity is a value - a wrong one - and
    // dropping it here would hide it: carried through, it reaches `summarize`, which refuses a
    // non-finite per-seed number by name. A silent 0 instead of a loud error is the worse failure.
    std::vector<Sample> defined;
    const bool any_undefined = std::any_of(all_rows.begin(), all_rows.end(),
                                           [](const Sample& s) { return results::is_no_value(s.value); });
    if (any_undefined) {
        defined.reserve(all_rows.size());
        for (const Sample& s : all_rows)
            if (!results::is_no_value(s.value)) defined.push_back(s);
    }
    const std::vector<Sample>& samples = any_undefined ? defined : all_rows;
    const double len = w.length_s();
    const bool needs_time = r == Reduction::SumPerTime || r == Reduction::CountPerTime || r == Reduction::TimeAverage;
    if (needs_time && !(len > 0))
        return fail(Errc::InvalidArgument, std::string(to_string(r)) + " needs a measurement window of positive length");

    // The series is sorted by time (every writer in this project appends in time order).
    //
    // The sample set of the window is half-open, [start, end): a sample at exactly `end` belongs
    // to the next window. Closed at both ends it would hold one sample too many over a window
    // whose length is end - start, and every reduction that divides by that length would come out
    // high by 1/n whenever the series happens to be aligned to a window edge - a periodic source
    // with warmup_s a multiple of its interval, say. The reference simulator's series is reduced
    // by the same function, so both sides count the same set.
    //
    // `w.edge_tolerance` (zero unless a reference series set it) snaps an instant printed just
    // short of an edge onto that edge instead of letting its sign decide a whole sample; the
    // window is still half-open afterwards, so a snapped `start` sample is in and a snapped `end`
    // sample is out.
    const SimTime tol = w.edge_tolerance;
    const auto first = std::lower_bound(samples.begin(), samples.end(), w.start - tol,
                                        [](const Sample& s, SimTime t) { return s.time < t; });
    const auto last = std::lower_bound(samples.begin(), samples.end(), w.end - tol,
                                       [](const Sample& s, SimTime t) { return s.time < t; });
    // `last` and `time-average` are about the *level* of the signal rather than about the sample
    // set, and a signal is defined at the closing instant of the window, so they use the closed
    // end. (For the time average the two agree anyway: a sample at `end` contributes no area.)
    const auto last_closed = std::upper_bound(samples.begin(), samples.end(), w.end,
                                              [](SimTime t, const Sample& s) { return t < s.time; });
    const std::size_t n = static_cast<std::size_t>(last - first);

    switch (r) {
        case Reduction::Count:
            return static_cast<double>(n);
        case Reduction::CountPerTime:
            return static_cast<double>(n) / len;
        case Reduction::Sum:
        case Reduction::SumPerTime:
        case Reduction::Mean: {
            double sum = 0;
            for (auto it = first; it != last; ++it) sum += it->value;
            if (r == Reduction::Sum) return sum;
            if (r == Reduction::SumPerTime) return sum / len;
            if (n == 0) return fail(Errc::Statistic, "no sample inside the measurement window: mean undefined");
            return sum / static_cast<double>(n);
        }
        case Reduction::Min:
        case Reduction::Max: {
            if (n == 0) return fail(Errc::Statistic, "no sample inside the measurement window");
            double v = first->value;
            for (auto it = first; it != last; ++it) v = r == Reduction::Min ? std::min(v, it->value) : std::max(v, it->value);
            return v;
        }
        case Reduction::FirstTime: {
            if (n == 0) return fail(Errc::Statistic, "no sample inside the measurement window: no first instant");
            return first->time.seconds();
        }
        case Reduction::Last: {
            if (last_closed == samples.begin())
                return fail(Errc::Statistic, "no sample at or before the end of the window");
            return (last_closed - 1)->value;
        }
        case Reduction::TimeAverage: {
            // Piecewise-constant signal. Its level at the window start is the value of the last
            // sample at or before the start, and 0 when there is none (the same convention the
            // netmodel statistics use: the signal is 0 until its first sample).
            if (last_closed == samples.begin())
                return fail(Errc::Statistic, "no sample at or before the end of the window: time average undefined");
            double level = (first == samples.begin()) ? 0.0 : (first - 1)->value;
            double area = 0;
            SimTime t = w.start;
            for (auto it = first; it != last_closed; ++it) {
                // A sample inside the edge tolerance contributes area as if it had been written on
                // the edge, which is also what keeps `it->time - t` from going negative when the
                // tolerance pulled `first` back before `w.start`.
                SimTime ts = it->time;
                if (ts < w.start) ts = w.start;
                if (ts > w.start && w.end > ts && w.end - ts <= tol) ts = w.end;
                area += level * (ts - t).seconds();
                level = it->value;
                t = ts;
            }
            area += level * (w.end - t).seconds();
            return area / len;
        }
    }
    return fail(Errc::InvalidArgument, "unknown reduction");
}

namespace {
// The shortest decimal that reads back as exactly `v`: a window edge is part of a key, and a key
// has to survive a round trip through a reference file unchanged.
std::string shortest(double v) {
    char buf[32];
    const auto r = std::to_chars(buf, buf + sizeof buf, v);
    return std::string(buf, r.ptr);
}
}  // namespace

std::string StatKey::to_string() const {
    std::string s = owner + "|" + name + "|" + std::string(netlab::validate::to_string(reduction));
    if (window) s += "|[" + shortest(window->start_s) + "," + shortest(window->end_s) + ")";
    return s;
}

bool StatKey::operator<(const StatKey& o) const {
    if (owner != o.owner) return owner < o.owner;
    if (name != o.name) return name < o.name;
    if (reduction != o.reduction) return reduction < o.reduction;
    // A key with no window of its own sorts before the same key with one; two windows by start,
    // then by end.
    if (window.has_value() != o.window.has_value()) return !window.has_value();
    if (!window) return false;
    if (window->start_s != o.window->start_s) return window->start_s < o.window->start_s;
    return window->end_s < o.window->end_s;
}

Result<StatKey> stat_key_from_string(std::string_view s) {
    const std::size_t a = s.find('|');
    if (a == std::string_view::npos) return fail(Errc::Parse, "statistic key needs 'owner|name|reduction': '" + std::string(s) + "'");
    const std::size_t b = s.find('|', a + 1);
    if (b == std::string_view::npos) return fail(Errc::Parse, "statistic key needs 'owner|name|reduction': '" + std::string(s) + "'");
    // An optional fourth token is the key's own window, "[start,end)".
    const std::size_t c = s.find('|', b + 1);
    StatKey k;
    if (c != std::string_view::npos) {
        const std::string_view w = s.substr(c + 1);
        const std::size_t comma = w.find(',');
        const auto bad = [&] {
            return fail(Errc::Parse, "statistic key window needs '[start,end)' with start < end: '" + std::string(s) + "'");
        };
        if (w.size() < 5 || w.front() != '[' || w.back() != ')' || comma == std::string_view::npos) return bad();
        StatWindow sw;
        const char* a0 = w.data() + 1;
        const char* a1 = w.data() + comma;
        const char* b0 = a1 + 1;
        const char* b1 = w.data() + w.size() - 1;
        const auto ra = std::from_chars(a0, a1, sw.start_s);
        const auto rb = std::from_chars(b0, b1, sw.end_s);
        if (ra.ec != std::errc{} || ra.ptr != a1 || rb.ec != std::errc{} || rb.ptr != b1) return bad();
        if (!std::isfinite(sw.start_s) || !std::isfinite(sw.end_s) || !(sw.start_s >= 0) || !(sw.end_s > sw.start_s)) return bad();
        k.window = sw;
    }
    auto red = reduction_from_string(s.substr(b + 1, c == std::string_view::npos ? std::string_view::npos : c - b - 1));
    if (!red) return std::unexpected(red.error());
    k.owner = std::string(s.substr(0, a));
    k.name = std::string(s.substr(a + 1, b - a - 1));
    k.reduction = *red;
    if (k.owner.empty() || k.name.empty()) return fail(Errc::Parse, "statistic key has an empty owner or name");
    return k;
}

}  // namespace netlab::validate
