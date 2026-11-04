// Answers check.cjs queries against include/semver.hpp.
// Input lines (tab-separated):
//   V <range>               -> <errc>
//   M <range> <version>     -> <exclude 0/1> <include 0/1>     (range and version must parse)
//   N <range>               -> <min exclude> <min include>      ("-" when none)
//   I <range> <range>       -> <exclude 0/1> <include 0/1>
#include <semver.hpp>
#include <iostream>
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
    } else {
      return 2;
    }
  }
}
