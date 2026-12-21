// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Daniil Goncharov <neargye@gmail.com>.

// Isolated from doctest: only the operation under test may allocate while armed.
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <limits>
#include <new>
#include <string>
#include <vector>
#include <semver.hpp>

namespace {
bool armed = false;
std::size_t calls = 0;
std::size_t fail_at = (std::numeric_limits<std::size_t>::max)();
void* live[512]{};
std::size_t live_count = 0;
const char* current_case = "allocation interception controls";

void require(bool condition, const char* name, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "%s: %s (allocation %zu)\n", name, message, fail_at);
    std::exit(1);
  }
}

void* allocate(std::size_t size) {
  if (armed && calls++ == fail_at)
    throw std::bad_alloc{};
  void* p = std::malloc(size == 0 ? 1 : size);
  if (!p)
    throw std::bad_alloc{};
  if (armed) {
    if (live_count == sizeof(live) / sizeof(live[0]))
      std::abort();
    live[live_count++] = p;
  }
  return p;
}

void deallocate(void* p) noexcept {
  for (std::size_t i = 0; i < live_count; ++i) {
    if (live[i] == p) {
      live[i] = live[--live_count];
      break;
    }
  }
  std::free(p);
}

template <typename Make, typename Operation, typename Unchanged, typename Success>
void exercise(const char* name, Make make, Operation operation, Unchanged unchanged, Success success) {
  current_case = name;
  const auto attempt = [&](std::size_t failure) {
    require(live_count == 0, name, "previous attempt leaked");
    std::size_t observed = 0;
    {
      auto output = make();
      calls = 0;
      fail_at = failure;
      bool threw = false;
      semver::from_chars_result result{};
      armed = true;
      try {
        result = operation(output);
      } catch (const std::bad_alloc&) {
        threw = true;
      } catch (...) {
        armed = false;
        require(false, name, "unexpected exception");
      }
      armed = false;
      observed = calls;
      if (failure == (std::numeric_limits<std::size_t>::max)()) {
        require(!threw && success(result, output), name, "positive control failed");
        require(observed != 0, name, "allocation interception is not active");
      } else {
        require(threw, name, "bad_alloc was not propagated");
        require(observed == failure + 1, name, "wrong allocation failed");
        require(unchanged(output), name, "output changed after bad_alloc");
        // One tag may retain its allocation until output is destroyed.
        require(live_count <= 1, name, "failed parse leaked temporary storage");
      }
    }
    require(live_count == 0, name, "destroyed output leaked storage");
    return observed;
  };
  const auto count = attempt((std::numeric_limits<std::size_t>::max)());
  for (std::size_t i = 0; i < count; ++i)
    attempt(i);
  std::printf("%s: %zu allocation failures checked\n", name, count);
}
} // namespace

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void operator delete(void* p) noexcept { deallocate(p); }
void operator delete[](void* p) noexcept { deallocate(p); }
void operator delete(void* p, std::size_t) noexcept { deallocate(p); }
void operator delete[](void* p, std::size_t) noexcept { deallocate(p); }

int main() {
  std::set_terminate([] {
    armed = false;
    std::fprintf(stderr, "%s: terminate at allocation %zu\n", current_case, fail_at);
    std::_Exit(1);
  });
  // Each STL allocation path used below must reach the replacement operator new.
  calls = 0;
  armed = true;
  {
    const std::string control(80, 'a');
    armed = false;
    require(calls != 0 && control.size() == 80, "string", "allocation interception is not active");
  }
  require(live_count == 0, "string", "positive control leaked");
  calls = 0;
  armed = true;
  {
    const std::vector<int> control(80, 1);
    armed = false;
    require(calls != 0 && control.size() == 80, "vector", "allocation interception is not active");
  }
  require(live_count == 0, "vector", "positive control leaked");

  const std::string tag(80, 'a');
  const std::string meta(80, 'b');
  const std::string text = "1.2.3-" + tag + "+" + meta;
  // Both replacement tags outgrow the sentinel's strings.
  const semver::version<> sentinel{7, 8, 9, "s", "k"};
  const auto original = sentinel.to_string();
  const auto make_version = [&] { return sentinel; };
  const auto unchanged_version = [&](const auto& v) { return v.to_string() == original; };
  const auto full_success = [&](auto result, const auto& v) {
    return result && result.ptr == text.data() + text.size() && v.to_string() == text;
  };
  exercise("parse(version)", make_version,
    [&](auto& v) { return semver::parse(text, v); }, unchanged_version, full_success);
  exercise("from_chars(version)", make_version,
    [&](auto& v) { return semver::from_chars(text.data(), text.data() + text.size(), v); }, unchanged_version, full_success);

  const auto malformed = text + ".";
  exercise("from_chars prefix recovery", make_version,
    [&](auto& v) { return semver::from_chars(malformed.data(), malformed.data() + malformed.size(), v); }, unchanged_version,
    [&](auto result, const auto& v) { return result && result.ptr == malformed.data() + text.size() && v.to_string() == text; });
  current_case = "parse invalid suffix";
  {
    auto v = make_version();
    calls = 0;
    armed = true;
    const auto result = semver::parse(malformed, v);
    armed = false;
    require(calls == 0, current_case, "rejected input allocated");
    require(result.ec == std::errc::invalid_argument && result.ptr == malformed.data() + malformed.size() && unchanged_version(v), current_case, "wrong result");
  }
  // The unshared tag strings have enough capacity for both new values.
  current_case = "reparse into reserved tags";
  {
    semver::version<> v{7, 8, 9, meta, tag};
    calls = 0;
    armed = true;
    const bool parsed = semver::parse(text, v) && semver::from_chars(text.data(), text.data() + text.size(), v) && semver::parse("1.2.3", v);
    armed = false;
    require(calls == 0, current_case, "reparse allocated");
    require(parsed && v.to_string() == "1.2.3", current_case, "wrong result");
  }
  current_case = "valid";
  {
    calls = 0;
    armed = true;
    const bool accepted = semver::valid(text) && !semver::valid(malformed);
    armed = false;
    require(calls == 0, current_case, "validation allocated");
    require(accepted, current_case, "wrong result");
  }
  require(live_count == 0, "no-allocation cases", "leaked storage");

  const auto old_range = "=" + original.substr(0, original.find('+'));
  const auto input = ">=1.2.3-" + tag + " <2.0.0 !=1.5.0 || =3.0.0-" + tag;
  const auto make_range = [&] {
    semver::range_set<> rs;
    require(bool(semver::parse(old_range, rs)), "range setup", "invalid sentinel");
    return rs;
  };
  const std::vector<semver::version<>> witnesses = {
    sentinel, semver::from_string("1.2.3-" + tag), semver::version<>{1, 5, 0},
    semver::version<>{1, 9, 0}, semver::version<>{2, 0, 0}, semver::from_string("3.0.0-" + tag)
  };
  const auto reference = make_range();
  const auto unchanged_range = [&](const auto& rs) {
    for (const auto policy : {semver::prerelease_policy::exclude, semver::prerelease_policy::include}) {
      for (const auto& v : witnesses)
        if (rs.contains(v, policy) != reference.contains(v, policy))
          return false;
      const auto minimum = semver::min_version(rs, policy);
      if (!minimum || minimum->to_string() != old_range.substr(1))
        return false;
    }
    return true;
  };
  exercise("parse(range_set)", make_range,
    [&](auto& rs) { return semver::parse(input, rs); }, unchanged_range,
    [&](auto result, const auto& rs) {
      return result && result.ptr == input.data() + input.size() && !rs.contains(sentinel) &&
        rs.contains(witnesses[1]) && !rs.contains(witnesses[2]) && rs.contains(witnesses[3]) && rs.contains(witnesses[5]);
    });
  // A later invalid branch must still reject an earlier match without allocating.
  current_case = "satisfies";
  {
    const auto long_pre = semver::from_string("1.2.3-" + tag);
    const auto late_invalid = "=1.2.3-" + tag + " || >=1.2.3-" + tag + " <2 || x.y";
    calls = 0;
    armed = true;
    const bool accepted = semver::satisfies(long_pre, input) && !semver::satisfies(sentinel, input) &&
      semver::satisfies(witnesses[3], input, semver::prerelease_policy::include) && !semver::satisfies(long_pre, late_invalid);
    armed = false;
    require(calls == 0, current_case, "satisfies allocated");
    require(accepted, current_case, "wrong result");

    current_case = "valid_range";
    calls = 0;
    armed = true;
    const bool validated = semver::valid_range(input) && !semver::valid_range(late_invalid);
    armed = false;
    require(calls == 0, current_case, "valid_range allocated");
    require(validated, current_case, "wrong result");
  }

  const auto invalid_range = input + " || >=";
  exercise("parse invalid OR branch", make_range,
    [&](auto& rs) { return semver::parse(invalid_range, rs); }, unchanged_range,
    [&](auto result, const auto& rs) { return result.ec == std::errc::invalid_argument && unchanged_range(rs); });
}
