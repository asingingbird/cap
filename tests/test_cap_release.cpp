// Release-mode (-DNDEBUG, CAP_ENABLE_DEBUG off) tests.
//
// The main test_cap.cpp suite hard-defines CAP_ENABLE_DEBUG, so it always exercises the debug
// code paths. This separate translation unit deliberately leaves CAP_ENABLE_DEBUG undefined and
// is compiled with -DNDEBUG to guard behavior that only exists in release builds — in particular
// the help/version conflict detection that must not regress into the debug-only block again.
#include "cap.hpp"
#define CATCH_CONFIG_MAIN
#include <string>

#include "catch.hpp"

using namespace cap;

namespace {
  size_t count_occurrences(const std::string &haystack, const std::string &needle) {
    size_t count = 0, pos = 0;
    while ((pos = haystack.find(needle, pos)) != std::string::npos) {
      ++count;
      pos += needle.size();
    }
    return count;
  }
} // namespace

TEST_CASE("release: a user-defined help flag is honored and not duplicated", "release") {
  app app_ =
      app::build("prog").add_flag(flag::build("help").arg_short('h').arg_long("help").help("MY custom help flag"));
  // Check for the duplicate first: a user-defined -h must not get hijacked by cap's auto-capture,
  // which on the unfixed release path calls print_help()+exit(0) and would mask a later assertion.
  REQUIRE(count_occurrences(app_.help(), "--help") == 1);
  arg_matches m = app_.parse_list({"prog", "-h"});
  REQUIRE(m.is_present("help"));
}

TEST_CASE("release: a user-defined version flag is honored and not duplicated", "release") {
  app app_ = app::build("prog").version("1.0").add_flag(
      flag::build("version").arg_short('V').arg_long("version").help("MY custom version flag"));
  REQUIRE(count_occurrences(app_.help(), "--version") == 1);
  arg_matches m = app_.parse_list({"prog", "-V"});
  REQUIRE(m.is_present("version"));
}

TEST_CASE("release: auto help and version are still added when no conflict exists", "release") {
  app app_ = app::build("prog").version("1.0");
  std::string help = app_.help();
  REQUIRE(count_occurrences(help, "--help") == 1);
  REQUIRE(count_occurrences(help, "--version") == 1);
}

TEST_CASE("release: no version flag is added when version is unset", "release") {
  app app_ = app::build("prog");
  REQUIRE(count_occurrences(app_.help(), "--version") == 0);
}

TEST_CASE("release: values_of rejects non-multiple argument", "release") {
  app app_ = app::build("prog").add_option(option::build("opt").arg_short('o').value_name("V"));
  arg_matches m = app_.parse_list({"prog", "-o", "hello"});
  REQUIRE_THROWS_AS(m.values_of("opt"), argument_cannot_access_multiple_values);
}
