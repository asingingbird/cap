#include <iostream>
#include <string>
#include <vector>

#include "cap.hpp"

cap::arg_matches cap_multi_tu_parse_in_a(const std::vector<std::string> &args);

int main() {
  cap::arg_matches a_matches = cap_multi_tu_parse_in_a({"multi_tu_a", "-v", "--mode", "SLOW", "file.txt"});
  if (!a_matches.is_present("verbose") || a_matches.value_of("mode") != "slow"
      || a_matches.value_of("input") != "file.txt") {
    std::cerr << "multi-TU check failed in TU A" << std::endl;
    return 1;
  }

  cap::app tool = cap::app::build("multi_tu_b")
                      .description("Second translation unit test application ensuring inline linkage across TUs.")
                      .add_positional(cap::positional::build("target")
                                          .value_name("TARGET")
                                          .possible_values({"alpha", "beta"})
                                          .required()
                                          .help("Target name"));

  if (tool.help().empty()) {
    std::cerr << "multi-TU help text unexpectedly empty in TU B" << std::endl;
    return 1;
  }

  cap::arg_matches b_matches = tool.parse_list({"multi_tu_b", "beta"});
  if (b_matches.value_of("target") != "beta") {
    std::cerr << "multi-TU check failed in TU B" << std::endl;
    return 1;
  }

  return 0;
}
