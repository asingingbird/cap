#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#ifndef CAP_NO_EXCEPTIONS
#define CAP_NO_EXCEPTIONS
#endif
#include "cap.hpp"

int main() {
  cap::app tool = cap::app::build("no_exc_test")
                      .version("1.0.0")
                      .add_flag(cap::flag::build("verbose").arg_short('v').arg_long("verbose"))
                      .add_option(cap::option::build("count").arg_short('c').value_name("N"))
                      .add_option(cap::option::build("ratio").arg_short('r').value_name("R"))
                      .add_option(cap::option::build("enabled").arg_short('e').value_name("B"))
                      .add_option(cap::option::build("byte").arg_short('b').value_name("I8"))
                      .add_option(cap::option::build("nums").arg_short('n').value_name("NUM").multiple());

  cap::arg_matches m =
      tool.parse_list({"no_exc_test", "-v", "-c", "42", "-r", "2.5", "-e", "true", "-b", "-7", "-n", "1", "-n", "2"});

  if (!m.is_present("verbose")) {
    std::cerr << "expected verbose flag" << std::endl;
    return 1;
  }
  if (m["count"].as<int>() != 42) {
    std::cerr << "expected count == 42" << std::endl;
    return 1;
  }
  if (m["ratio"].as<double>() != 2.5) {
    std::cerr << "expected ratio == 2.5" << std::endl;
    return 1;
  }
  if (!m["enabled"].as<bool>()) {
    std::cerr << "expected enabled == true" << std::endl;
    return 1;
  }
  if (m["byte"].as<int8_t>() != -7) {
    std::cerr << "expected byte == -7" << std::endl;
    return 1;
  }
  std::vector<int> nums = m["nums"].as<std::vector<int>>();
  if (nums.size() != 2 || nums[0] != 1 || nums[1] != 2) {
    std::cerr << "expected nums == {1, 2}" << std::endl;
    return 1;
  }

  bool ok = false;
  if (m["count"].as_or(99, &ok) != 42 || !ok) {
    std::cerr << "expected as_or success for count" << std::endl;
    return 1;
  }

  cap::arg_matches bad = tool.parse_list({"no_exc_test", "-c", "not_a_number"});
  ok = true;
  if (bad["count"].as_or(99, &ok) != 99 || ok) {
    std::cerr << "expected as_or fallback for invalid count" << std::endl;
    return 1;
  }

  return 0;
}
