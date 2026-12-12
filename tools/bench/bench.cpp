// Parsing and range microbenchmark. Fixed portable corpora, so checksums compare across compilers.
// Usage: bench [--filter <text>] [--reps <n>] [--min-ms <n>] [--csv <file>] [--baseline <file>] [--check] [--list]
#include <semver.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

std::size_t allocations = 0;

} // namespace

// Counts allocations. GCC flags free() in the inlined replacement delete as mismatched with new.
#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
void* operator new(std::size_t size) {
  ++allocations;
  if (void* p = std::malloc(size ? size : 1))
    return p;
  throw std::bad_alloc{};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
  ++allocations;
  return std::malloc(size ? size : 1);
}
void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept { return ::operator new(size, tag); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif

namespace {

using version = semver::version<>;
using range_set = semver::range_set<>;

constexpr std::size_t corpus_size = 256;
constexpr std::size_t mask = corpus_size - 1;
static_assert((corpus_size & mask) == 0, "corpus_size must be a power of two");

// splitmix64: std distributions are implementation-defined and would change the corpus between STLs.
struct generator {
  std::uint64_t state;

  std::uint64_t next() {
    auto z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  }
  unsigned below(unsigned n) { return static_cast<unsigned>(next() % n); }
  template <typename T, std::size_t N>
  const T& pick(const T (&items)[N]) { return items[below(static_cast<unsigned>(N))]; }
};

std::string num(unsigned n) { return std::to_string(n); }

// Each generator call is a separate statement: operand evaluation order is unspecified.
std::string partial(generator& g) {
  const auto major = g.below(20);
  const auto minor = g.below(50);
  return num(major) + "." + num(minor);
}

std::string core(generator& g) {
  auto s = partial(g);
  const auto patch = g.below(100);
  return s + "." + num(patch);
}

std::string long_identifiers(generator& g, std::size_t length) {
  std::string out;
  while (out.size() < length) {
    if (!out.empty())
      out += '.';
    out += g.below(3) == 0 ? num(1 + g.below(9999)) : std::string(7, static_cast<char>('a' + g.below(26)));
  }
  return out;
}

template <typename F>
std::vector<std::string> make_corpus(std::uint64_t seed, F&& make) {
  generator g{seed};
  std::vector<std::string> out;
  for (std::size_t i = 0; i < corpus_size; ++i)
    out.push_back(make(g, i));
  return out;
}

const char* const prerelease_tags[] = {"alpha", "beta", "rc", "alpha.1", "beta.11", "rc.1.2", "0.3.7", "x.7.z.92"};

std::vector<std::string> versions_short() {
  return make_corpus(1, [](generator& g, std::size_t) { return core(g); });
}

std::vector<std::string> versions_prerelease() {
  return make_corpus(2, [](generator& g, std::size_t) {
    auto s = core(g);
    s += "-";
    s += g.pick(prerelease_tags);
    if (g.below(3) == 0)
      s += "+build." + num(g.below(1000));
    return s;
  });
}

// Adjacent pairs share a core and have known prerelease ordering.
std::vector<std::string> comparison_versions() {
  const std::pair<std::string, std::string> tags[] = {
    {"alpha", "beta"}, {"alpha.2", "alpha.11"}, {"alpha", "alpha.0"}, {"9", "10"},
    {"18446744073709551615", "18446744073709551616"}, {"0", "alpha"},
    {std::string(80, 'a') + "1", std::string(80, 'a') + "2"},
    {std::string(80, '9'), "1" + std::string(80, '0')}
  };
  return make_corpus(12, [&](generator&, std::size_t i) {
    const auto& pair = tags[(i / 2) % (sizeof(tags) / sizeof(tags[0]))];
    return "1.2.3-" + (i % 2 == 0 ? pair.first : pair.second);
  });
}

// Prerelease and build metadata longer than any small-string buffer.
std::vector<std::string> versions_long() {
  return make_corpus(3, [](generator& g, std::size_t) {
    const auto c = core(g);
    const auto prerelease = long_identifiers(g, 80);
    const auto build = long_identifiers(g, 40);
    return c + "-" + prerelease + "+" + build;
  });
}

std::vector<std::string> versions_max() {
  const char* const items[] = {"4294967295.4294967295.4294967295", "4294967294.0.4294967295", "0.4294967295.0-rc.4294967295", "4294967295.0.0-alpha.99999999999999999999"};
  return make_corpus(4, [&](generator& g, std::size_t) { return std::string{g.pick(items)}; });
}

std::vector<std::string> versions_invalid() {
  return make_corpus(5, [](generator& g, std::size_t i) {
    const auto c = core(g);
    switch (i % 10) {
      case 0: return "0" + num(1 + g.below(9)) + ".2.3";
      case 1: return partial(g);
      case 2: return c + "-";
      case 3: return c + "-01";
      case 4: return c + "+";
      case 5: return c + "-a..b";
      case 6: return "v" + c;
      case 7: return c + " ";
      case 8: return "4294967296.0." + num(g.below(100));
      default: return c + "-" + std::string(600, 'a');
    }
  });
}

// from_chars succeeds on each input by accepting a strict prefix.
std::vector<std::string> versions_with_suffix() {
  return make_corpus(6, [](generator& g, std::size_t i) {
    const auto c = core(g);
    switch (i % 4) {
      case 0: return c + "-alpha.1 tail";
      case 1: return c + "-01";
      case 2: return c + ".4";
      default: return c + "+build+x";
    }
  });
}

std::vector<std::string> versions_mixed() {
  const auto valid = versions_prerelease();
  const auto invalid = versions_invalid();
  std::vector<std::string> out;
  for (std::size_t i = 0; i < corpus_size; ++i)
    out.push_back(i % 2 == 0 ? valid[i] : invalid[i]);
  return out;
}

std::vector<std::string> coerce_inputs() {
  return make_corpus(7, [](generator& g, std::size_t i) {
    const auto c = core(g);
    switch (i % 6) {
      case 0: return "v" + partial(g);
      case 1: return "  =v" + c + "-beta.2  ";
      case 2: return c + ".4";
      case 3: return num(g.below(20));
      case 4: return "01.002." + num(g.below(100));
      default: return c + "-rc.1+build tail";
    }
  });
}

std::vector<std::string> clean_inputs() {
  return make_corpus(8, [](generator& g, std::size_t i) {
    const auto c = core(g);
    switch (i % 4) {
      case 0: return " =v" + c + " ";
      case 1: return "v" + c + "-beta+b";
      case 2: return "  " + c + "  ";
      default: return "=" + partial(g);
    }
  });
}

std::vector<std::string> ranges_simple() {
  return make_corpus(9, [](generator& g, std::size_t i) {
    const auto major = g.below(20);
    const auto minor = g.below(50);
    const auto patch = g.below(100);
    const auto c = num(major) + "." + num(minor) + "." + num(patch);
    switch (i % 9) {
      case 0: return ">=" + c + " <" + num(major + 1) + ".0.0";
      case 1: return "^" + c;
      case 2: return "~" + num(major) + "." + num(g.below(50));
      case 3: return num(major) + ".x";
      case 4: return std::string{"*"};
      case 5: return "=" + c;
      case 6: return ">" + c;
      case 7: return "<=" + c;
      default: return c;
    }
  });
}

// OR branches, prerelease bounds, and != exclusions.
std::vector<std::string> ranges_complex() {
  return make_corpus(10, [](generator& g, std::size_t) {
    const auto a = g.below(10);
    const auto b = g.below(20);
    return "^" + num(a) + "." + num(b) + ".0 || ~" + num(a + 1) + "." + num(b) + ".3 || >=" + num(a + 2) + ".0.0 <" + num(a + 3) +
           ".0.0 !=" + num(a + 2) + ".1.0 !=" + num(a + 2) + ".2.0 || >=" + num(a) + "." + num(b) + ".1-beta.2 <" + num(a) + "." + num(b + 1) +
           ".0 || " + num(a + 5) + ".x || <0.0." + num(1 + g.below(9));
  });
}

std::vector<std::string> ranges_long_prerelease() {
  return make_corpus(11, [](generator& g, std::size_t) {
    const auto major = g.below(20);
    const auto minor = g.below(50);
    const auto patch = g.below(100);
    const auto base = num(major) + "." + num(minor) + ".";
    return ">=" + base + num(patch) + "-" + long_identifiers(g, 80) + " <" + base + num(patch + 1);
  });
}

// FNV-1a over every corpus. Equal digests mean that two builds measure the same inputs.
std::uint64_t corpus_digest() {
  std::uint64_t h = 0xcbf29ce484222325ULL;
  const auto mix = [&](const std::vector<std::string>& corpus) {
    for (const auto& s : corpus) {
      for (const char c : s)
        h = (h ^ static_cast<unsigned char>(c)) * 0x100000001b3ULL;
      h = (h ^ 0xffU) * 0x100000001b3ULL;
    }
  };
  mix(versions_short());
  mix(versions_prerelease());
  mix(comparison_versions());
  mix(versions_long());
  mix(versions_max());
  mix(versions_invalid());
  mix(versions_with_suffix());
  mix(versions_mixed());
  mix(coerce_inputs());
  mix(clean_inputs());
  mix(ranges_simple());
  mix(ranges_complex());
  mix(ranges_long_prerelease());
  return h;
}

std::vector<version> parse_versions(const std::vector<std::string>& in) {
  std::vector<version> out(in.size());
  for (std::size_t i = 0; i < in.size(); ++i) {
    if (!semver::parse(in[i], out[i]))
      throw std::runtime_error("corpus version does not parse: " + in[i]);
  }
  return out;
}

std::vector<range_set> parse_ranges(const std::vector<std::string>& in) {
  std::vector<range_set> out(in.size());
  for (std::size_t i = 0; i < in.size(); ++i) {
    if (!semver::parse(in[i], out[i]))
      throw std::runtime_error("corpus range does not parse: " + in[i]);
  }
  return out;
}

// sum keeps the work alive. opaque holds platform-dependent results, outside the comparable checksum.
struct outcome {
  std::uint64_t ok = 0;
  std::uint64_t sum = 0;
  std::uint64_t opaque = 0;

  void add(bool success, std::uint64_t value) {
    ok += success;
    sum = sum * 31 + value + success;
  }
};

constexpr std::int64_t no_expectation = -1;

struct bench_case {
  std::string name;
  std::int64_t expected_ok; // successes in one pass over the corpus
  std::function<outcome(std::size_t)> run;
};

std::uint64_t digest(const version& v) {
  return (std::uint64_t{v.major()} << 40) ^ (std::uint64_t{v.minor()} << 20) ^ v.patch() ^ (std::uint64_t{v.prerelease_tag().size()} << 56) ^ (std::uint64_t{v.build_metadata().size()} << 48);
}

std::vector<bench_case> make_cases() {
  std::vector<bench_case> cases;
  const auto n = static_cast<std::int64_t>(corpus_size);

  const auto add_parse = [&](std::string name, std::vector<std::string> corpus, std::int64_t expected) {
    cases.push_back({std::move(name), expected, [corpus = std::move(corpus)](std::size_t iterations) {
      outcome o;
      for (std::size_t i = 0; i < iterations; ++i) {
        version v;
        const auto r = semver::parse(corpus[i & mask], v);
        o.add(static_cast<bool>(r), digest(v) + static_cast<std::uint64_t>(r.ec));
      }
      return o;
    }});
  };
  add_parse("parse/short", versions_short(), n);
  add_parse("parse/prerelease", versions_prerelease(), n);
  add_parse("parse/long", versions_long(), n);
  add_parse("parse/max", versions_max(), n);
  add_parse("parse/invalid", versions_invalid(), 0);

  cases.push_back({"from_chars/suffix", n, [corpus = versions_with_suffix()](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto& s = corpus[i & mask];
      version v;
      const auto r = semver::from_chars(s.data(), s.data() + s.size(), v);
      o.add(static_cast<bool>(r), digest(v) + static_cast<std::uint64_t>(r.ptr - s.data()));
    }
    return o;
  }});

  cases.push_back({"valid/mixed", n / 2, [corpus = versions_mixed()](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto r = semver::valid(corpus[i & mask]);
      o.add(r, r);
    }
    return o;
  }});

  const auto add_coerce = [&](std::string name, std::vector<std::string> corpus, bool coerce) {
    cases.push_back({std::move(name), no_expectation, [corpus = std::move(corpus), coerce](std::size_t iterations) {
      outcome o;
      for (std::size_t i = 0; i < iterations; ++i) {
        const auto r = coerce ? semver::coerce(corpus[i & mask]) : semver::clean(corpus[i & mask]);
        o.add(r.has_value(), r ? digest(*r) : 0);
      }
      return o;
    }});
  };
  add_coerce("coerce/mixed", coerce_inputs(), true);
  add_coerce("clean/mixed", clean_inputs(), false);

  const auto prerelease = parse_versions(versions_prerelease());
  const auto long_versions = parse_versions(versions_long());

  cases.push_back({"to_chars/prerelease", n, [prerelease](std::size_t iterations) {
    outcome o;
    char buffer[1024];
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto r = semver::to_chars(buffer, buffer + sizeof(buffer), prerelease[i & mask]);
      o.add(static_cast<bool>(r), static_cast<std::uint64_t>(r.ptr - buffer) + static_cast<unsigned char>(buffer[0]));
    }
    return o;
  }});

  const auto add_to_string = [&](std::string name, std::vector<version> corpus) {
    cases.push_back({std::move(name), n, [corpus = std::move(corpus)](std::size_t iterations) {
      outcome o;
      for (std::size_t i = 0; i < iterations; ++i) {
        const auto s = corpus[i & mask].to_string();
        o.add(!s.empty(), s.size() + static_cast<unsigned char>(s.back()));
      }
      return o;
    }});
  };
  add_to_string("to_string/prerelease", prerelease);
  add_to_string("to_string/long", long_versions);

  const auto comparisons = parse_versions(comparison_versions());
  for (std::size_t i = 0; i < comparisons.size(); i += 2) {
    const auto& a = comparisons[i];
    const auto& b = comparisons[i + 1];
    if (a.major() != b.major() || a.minor() != b.minor() || a.patch() != b.patch() || !a.is_prerelease() || !b.is_prerelease() || !(a < b))
      throw std::runtime_error("comparison corpus must contain ordered prereleases with equal cores");
  }
  cases.push_back({"compare/prerelease", n / 2, [comparisons](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto c = semver::compare(comparisons[i & mask], comparisons[(i & mask) ^ 1]);
      o.add(c < 0, static_cast<std::uint64_t>(c + 1));
    }
    return o;
  }});

  cases.push_back({"hash/prerelease", n, [prerelease](std::size_t iterations) {
    outcome o;
    const std::hash<version> hasher{};
    for (std::size_t i = 0; i < iterations; ++i) {
      o.add(true, 0);
      o.opaque ^= hasher(prerelease[i & mask]);
    }
    return o;
  }});

  cases.push_back({"inc/prerelease", n, [prerelease](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto r = semver::inc(prerelease[i & mask], semver::version_change::prerelease);
      o.add(r.has_value(), r ? digest(*r) : 0);
    }
    return o;
  }});

  const auto add_range_parse = [&](std::string name, std::vector<std::string> corpus) {
    cases.push_back({std::move(name), n, [corpus = std::move(corpus)](std::size_t iterations) {
      outcome o;
      for (std::size_t i = 0; i < iterations; ++i) {
        range_set rs;
        const auto r = semver::parse(corpus[i & mask], rs);
        o.add(static_cast<bool>(r), static_cast<std::uint64_t>(r.ec));
      }
      return o;
    }});
  };
  add_range_parse("range_parse/simple", ranges_simple());
  add_range_parse("range_parse/complex", ranges_complex());
  add_range_parse("range_parse/long_prerelease", ranges_long_prerelease());

  auto candidates = parse_versions(versions_short());
  candidates.insert(candidates.end(), prerelease.begin(), prerelease.end());
  const auto candidate_mask = candidates.size() - 1;
  const auto simple = parse_ranges(ranges_simple());
  const auto complex = parse_ranges(ranges_complex());

  const auto add_contains = [&](std::string name, std::vector<range_set> ranges, semver::prerelease_policy policy) {
    cases.push_back({std::move(name), no_expectation, [ranges = std::move(ranges), candidates, candidate_mask, policy](std::size_t iterations) {
      outcome o;
      for (std::size_t i = 0; i < iterations; ++i) {
        const auto r = ranges[i & mask].contains(candidates[(i * 7) & candidate_mask], policy);
        o.add(r, r);
      }
      return o;
    }});
  };
  add_contains("contains/simple", simple, semver::prerelease_policy::exclude);
  add_contains("contains/complex", complex, semver::prerelease_policy::exclude);
  add_contains("contains/complex_include", complex, semver::prerelease_policy::include);

  const auto add_satisfies = [&](std::string name, std::vector<std::string> ranges) {
    cases.push_back({std::move(name), no_expectation, [ranges = std::move(ranges), candidates, candidate_mask](std::size_t iterations) {
      outcome o;
      for (std::size_t i = 0; i < iterations; ++i) {
        const auto r = semver::satisfies(candidates[(i * 7) & candidate_mask], ranges[i & mask]);
        o.add(r, r);
      }
      return o;
    }});
  };
  add_satisfies("satisfies/simple", ranges_simple());
  add_satisfies("satisfies/complex", ranges_complex());

  cases.push_back({"min_version/complex", no_expectation, [complex](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto r = semver::min_version(complex[i & mask]);
      o.add(r.has_value(), r ? digest(*r) : 0);
    }
    return o;
  }});

  cases.push_back({"intersects/complex", no_expectation, [complex](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto r = semver::intersects(complex[i & mask], complex[(i * 5 + 1) & mask]);
      o.add(r, r);
    }
    return o;
  }});

  // One operation scans all candidates.
  cases.push_back({"max_satisfying/scan", no_expectation, [simple, candidates](std::size_t iterations) {
    outcome o;
    for (std::size_t i = 0; i < iterations; ++i) {
      const auto it = semver::max_satisfying(candidates.begin(), candidates.end(), simple[i & mask]);
      o.add(it != candidates.end(), static_cast<std::uint64_t>(it - candidates.begin()));
    }
    return o;
  }});

  return cases;
}

struct measurement {
  double median_ns = 0;
  double min_ns = 0;
  double spread_pct = 0;
  double allocations_per_op = 0;
  std::uint64_t ok = 0;
  std::uint64_t sum = 0;
};

volatile std::uint64_t sink = 0;

double run_batch(const bench_case& c, std::size_t iterations) {
  const auto start = std::chrono::steady_clock::now();
  const auto o = c.run(iterations);
  const auto stop = std::chrono::steady_clock::now();
  sink = sink + o.sum + o.opaque;
  return std::chrono::duration<double, std::nano>(stop - start).count();
}

double percentile(std::vector<double> values, double p) {
  std::sort(values.begin(), values.end());
  const auto index = static_cast<std::size_t>(p * static_cast<double>(values.size() - 1) + 0.5);
  return values[index];
}

// One pass over the corpus gives the checksum and allocation count, then timed batches follow.
measurement measure(const bench_case& c, int reps, double min_ns, bool timed) {
  measurement m;
  const auto before = allocations;
  const auto pass = c.run(corpus_size);
  m.allocations_per_op = static_cast<double>(allocations - before) / static_cast<double>(corpus_size);
  m.ok = pass.ok;
  m.sum = pass.sum;
  if (!timed)
    return m;

  std::size_t iterations = corpus_size;
  while (run_batch(c, iterations) < min_ns && iterations < (std::numeric_limits<std::size_t>::max)() / 4)
    iterations *= 2;

  std::vector<double> per_op;
  for (int r = 0; r < reps; ++r)
    per_op.push_back(run_batch(c, iterations) / static_cast<double>(iterations));
  m.median_ns = percentile(per_op, 0.5);
  m.min_ns = *std::min_element(per_op.begin(), per_op.end());
  m.spread_pct = m.median_ns > 0 ? 100.0 * (percentile(per_op, 0.75) - percentile(per_op, 0.25)) / m.median_ns : 0;
  return m;
}

std::string environment() {
  std::ostringstream out;
#if defined(__clang__)
  out << "clang " << __clang_major__ << "." << __clang_minor__ << "." << __clang_patchlevel__;
#elif defined(__GNUC__)
  out << "gcc " << __GNUC__ << "." << __GNUC_MINOR__ << "." << __GNUC_PATCHLEVEL__;
#endif
#if defined(_MSC_FULL_VER)
  out << " msvc " << _MSC_FULL_VER;
#endif
#if defined(_LIBCPP_VERSION)
  out << ", libc++ " << _LIBCPP_VERSION;
#elif defined(_GLIBCXX_RELEASE)
  out << ", libstdc++ " << _GLIBCXX_RELEASE;
#elif defined(_MSVC_STL_VERSION)
  out << ", msvc stl " << _MSVC_STL_VERSION;
#endif
#if defined(_MSVC_LANG)
  out << ", c++ " << _MSVC_LANG;
#else
  out << ", c++ " << __cplusplus;
#endif
  out << ", " << sizeof(void*) * 8 << "-bit, semver " << SEMVER_VERSION_MAJOR << "." << SEMVER_VERSION_MINOR << "." << SEMVER_VERSION_PATCH;
#if !defined(NDEBUG)
  out << ", WARNING: NDEBUG is not defined";
#endif
#if defined(_GLIBCXX_DEBUG) || defined(_GLIBCXX_ASSERTIONS) || (defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL > 0)
  out << ", WARNING: checked standard library";
#endif
  return out.str();
}

struct baseline_row {
  double median_ns;
  std::uint64_t ok;
  std::uint64_t sum;
};

std::map<std::string, baseline_row> read_baseline(const std::string& path) {
  std::ifstream in(path);
  if (!in)
    throw std::runtime_error("cannot read baseline: " + path);
  std::map<std::string, baseline_row> rows;
  std::string line;
  std::getline(in, line);
  while (std::getline(in, line)) {
    std::istringstream fields(line);
    std::string name, median, min, spread, allocs, ok, sum;
    if (std::getline(fields, name, ',') && std::getline(fields, median, ',') && std::getline(fields, min, ',') && std::getline(fields, spread, ',') &&
        std::getline(fields, allocs, ',') && std::getline(fields, ok, ',') && std::getline(fields, sum, ','))
      rows[name] = {std::stod(median), std::stoull(ok), std::stoull(sum)};
  }
  return rows;
}

int usage() {
  std::cerr << "usage: bench [--filter <text>] [--reps <n>] [--min-ms <n>] [--csv <file>] [--baseline <file>] [--check] [--list]\n";
  return 2;
}

} // namespace

int main(int argc, char** argv) {
  std::string filter, csv_path, baseline_path;
  int reps = 15;
  double min_ms = 20;
  bool check = false;
  bool list = false;
  try {
    for (int i = 1; i < argc; ++i) {
      const std::string arg = argv[i];
      const auto value = [&]() -> std::string {
        if (i + 1 >= argc)
          throw std::invalid_argument(arg + " requires a value");
        return argv[++i];
      };
      if (arg == "--filter") filter = value();
      else if (arg == "--reps") reps = std::stoi(value());
      else if (arg == "--min-ms") min_ms = std::stod(value());
      else if (arg == "--csv") csv_path = value();
      else if (arg == "--baseline") baseline_path = value();
      else if (arg == "--check") check = true;
      else if (arg == "--list") list = true;
      else return usage();
    }
    if (reps < 1 || min_ms <= 0)
      return usage();

    const auto cases = make_cases();
    if (list) {
      for (const auto& c : cases)
        std::cout << c.name << "\n";
      return 0;
    }

    const auto matches = [&filter](const bench_case& c) { return c.name.find(filter) != std::string::npos; };
    if (std::none_of(cases.begin(), cases.end(), matches))
      throw std::invalid_argument("no cases match filter: " + filter);

    // Positive control: a dynamically linked standard library can allocate outside this replacement.
    const auto control_before = allocations;
    { std::string control(200, 'x'); sink = sink + static_cast<unsigned char>(control[100]); }
    const bool counting = allocations != control_before;

    const auto baseline = baseline_path.empty() ? std::map<std::string, baseline_row>{} : read_baseline(baseline_path);
    std::ofstream csv;
    const auto digest = corpus_digest();
    if (!csv_path.empty()) {
      csv.open(csv_path);
      if (!csv)
        throw std::runtime_error("cannot write csv: " + csv_path);
      csv << "name,median_ns,min_ns,spread_pct,allocs_per_op,ok,checksum\n";
      csv << "corpus,0,0,0,0,0," << digest << "\n";
    }

    char digest_hex[32];
    std::snprintf(digest_hex, sizeof(digest_hex), "%016llx", static_cast<unsigned long long>(digest));
    std::cout << environment() << ", corpus " << digest_hex << "\n";
    if (const auto it = baseline.find("corpus"); it != baseline.end() && it->second.sum != digest)
      std::cout << "WARNING: the baseline was measured on a different corpus\n";
    if (!counting)
      std::cout << "allocation counting unavailable (link the standard library statically)\n";
    std::printf("%-30s %12s %12s %8s %10s %6s %s\n", "case", "median ns", "min ns", "iqr %", "allocs/op", "ok", baseline.empty() ? "" : "vs baseline");

    int failures = 0;
    for (const auto& c : cases) {
      if (!matches(c))
        continue;
      const auto m = measure(c, reps, min_ms * 1e6, !check);
      std::string note;
      if (c.expected_ok != no_expectation && m.ok != static_cast<std::uint64_t>(c.expected_ok)) {
        note = "FAIL: expected ok " + std::to_string(c.expected_ok);
        ++failures;
      }
      if (const auto it = baseline.find(c.name); it != baseline.end()) {
        if (it->second.ok != m.ok || it->second.sum != m.sum)
          note += (note.empty() ? "" : ", ") + std::string{"results differ"};
        if (!check && it->second.median_ns > 0) {
          char ratio[32];
          std::snprintf(ratio, sizeof(ratio), "%.3fx", m.median_ns / it->second.median_ns);
          note = ratio + (note.empty() ? "" : ", " + note);
        }
      }
      char allocs[32] = "n/a";
      if (counting)
        std::snprintf(allocs, sizeof(allocs), "%.2f", m.allocations_per_op);
      char median[32] = "-", min[32] = "-", spread[32] = "-";
      if (!check) {
        std::snprintf(median, sizeof(median), "%.1f", m.median_ns);
        std::snprintf(min, sizeof(min), "%.1f", m.min_ns);
        std::snprintf(spread, sizeof(spread), "%.1f", m.spread_pct);
      }
      std::printf("%-30s %12s %12s %8s %10s %6llu %s\n", c.name.c_str(), median, min, spread, allocs, static_cast<unsigned long long>(m.ok), note.c_str());
      if (csv.is_open())
        csv << c.name << "," << m.median_ns << "," << m.min_ns << "," << m.spread_pct << "," << (counting ? m.allocations_per_op : -1) << "," << m.ok << "," << m.sum << "\n";
    }
    if (csv.is_open()) {
      csv.close();
      if (!csv)
        throw std::runtime_error("cannot write csv: " + csv_path);
    }
    return failures == 0 ? 0 : 1;
  } catch (const std::exception& e) {
    std::cerr << "bench: " << e.what() << "\n";
    return 2;
  }
}
