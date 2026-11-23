// Answers check.cjs queries against include/semver.hpp.
// Input lines (tab-separated):
//   V <range>               -> <errc>
//   M <range> <version>     -> <exclude 0/1> <include 0/1>     (range and version must parse)
//   N <range>               -> <min exclude> <min include>      ("-" when none)
//   I <range> <range>       -> <exclude 0/1> <include 0/1>
//   G <range> <version>     -> <gtr exclude> <gtr include> <ltr exclude> <ltr include>
//   S <range> <range>       -> <subset exclude 0/1> <subset include 0/1>
// Queries of versions.cjs, with hex-encoded arguments and std::uint64_t components ("null" when there is no result):
//   X compare <a> <b>            -> -1, 0, or 1
//   X compare_with_build <a> <b> -> -1, 0, or 1
//   X diff <a> <b>               -> name of the version_change
//   X inc <version> <change> <tag> -> <version>
//   X clean <text>, X coerce <text>, X coerce_search <text> -> <version>
#include <semver.hpp>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::vector<std::string> split(const std::string& line) {
  std::vector<std::string> parts;
  std::size_t start = 0;
  for (;;) {
    const auto tab = line.find('\t', start);
    parts.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
    if (tab == std::string::npos)
      return parts;
    start = tab + 1;
  }
}

semver::range_set<> range(const std::string& s) {
  semver::range_set<> rs;
  if (!semver::parse(s, rs))
    throw std::runtime_error("range does not parse: " + s);
  return rs;
}

std::string min_text(const semver::range_set<>& rs, semver::prerelease_policy policy) {
  const auto m = semver::min_version(rs, policy);
  return m ? m->to_string() : "-";
}

using wide_version = semver::version<std::uint64_t>;

std::string unhex(const std::string& hex) {
  std::string out;
  for (std::size_t i = 0; i + 1 < hex.size(); i += 2)
    out.push_back(static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
  return out;
}

wide_version wide(const std::string& s) {
  wide_version v;
  if (!semver::parse(s, v))
    throw std::runtime_error("version does not parse: " + s);
  return v;
}

std::string text(const std::optional<wide_version>& v) {
  return v ? v->to_string() : "null";
}

const char* change_names[] = {"none", "major", "minor", "patch", "premajor", "preminor", "prepatch", "prerelease"};
constexpr semver::version_change changes[] = {semver::version_change::none,     semver::version_change::major,    semver::version_change::minor,
                                              semver::version_change::patch,    semver::version_change::premajor, semver::version_change::preminor,
                                              semver::version_change::prepatch, semver::version_change::prerelease};

std::string change_name(semver::version_change change) {
  for (std::size_t i = 0; i < 8; ++i) {
    if (changes[i] == change)
      return change_names[i];
  }
  throw std::runtime_error("unknown version_change");
}

semver::version_change change_of(const std::string& name) {
  for (std::size_t i = 0; i < 8; ++i) {
    if (name == change_names[i])
      return changes[i];
  }
  throw std::runtime_error("unknown change: " + name);
}

std::string version_query(const std::string& op, const std::vector<std::string>& a) {
  const auto sign = [](int c) { return std::to_string(c < 0 ? -1 : c > 0 ? 1 : 0); };
  if (op == "compare")
    return sign(semver::compare(wide(a.at(0)), wide(a.at(1))));
  if (op == "compare_with_build")
    return sign(semver::compare_with_build(wide(a.at(0)), wide(a.at(1))));
  if (op == "diff")
    return change_name(semver::diff(wide(a.at(0)), wide(a.at(1))));
  if (op == "inc")
    return text(semver::inc(wide(a.at(0)), change_of(a.at(1)), a.at(2)));
  if (op == "clean")
    return text(semver::clean<std::uint64_t>(a.at(0)));
  if (op == "coerce")
    return text(semver::coerce<std::uint64_t>(a.at(0)));
  if (op == "coerce_search")
    return text(semver::coerce<std::uint64_t>(a.at(0), semver::coerce_mode::search));
  throw std::runtime_error("unknown version query: " + op);
}

} // namespace

int main() {
  constexpr auto ex = semver::prerelease_policy::exclude;
  constexpr auto in = semver::prerelease_policy::include;
  std::string line;
  while (std::getline(std::cin, line)) {
    const auto p = split(line);
    if (p[0] == "V") {
      semver::range_set<> rs;
      std::cout << static_cast<int>(semver::parse(p[1], rs).ec) << '\n';
    } else if (p[0] == "M") {
      const auto rs = range(p[1]);
      semver::version<> v;
      if (!semver::parse(p[2], v))
        throw std::runtime_error("version does not parse: " + p[2]);
      std::cout << rs.contains(v, ex) << '\t' << rs.contains(v, in) << '\n';
    } else if (p[0] == "N") {
      const auto rs = range(p[1]);
      std::cout << min_text(rs, ex) << '\t' << min_text(rs, in) << '\n';
    } else if (p[0] == "I") {
      const auto a = range(p[1]);
      const auto b = range(p[2]);
      std::cout << semver::intersects(a, b, ex) << '\t' << semver::intersects(a, b, in) << '\n';
    } else if (p[0] == "G") {
      const auto rs = range(p[1]);
      semver::version<> v;
      if (!semver::parse(p[2], v))
        throw std::runtime_error("version does not parse: " + p[2]);
      std::cout << semver::gtr(v, rs, ex) << '\t' << semver::gtr(v, rs, in) << '\t' << semver::ltr(v, rs, ex) << '\t' << semver::ltr(v, rs, in) << '\n';
    } else if (p[0] == "S") {
      const auto sub = range(p[1]);
      const auto dom = range(p[2]);
      std::cout << semver::subset(sub, dom, ex) << '\t' << semver::subset(sub, dom, in) << '\n';
    } else if (p[0] == "X") {
      std::vector<std::string> a;
      for (std::size_t i = 2; i < p.size(); ++i)
        a.push_back(unhex(p[i]));
      std::cout << version_query(p.at(1), a) << '\n';
    } else {
      return 2;
    }
  }
}
