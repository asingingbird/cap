#include <string>
#include <vector>

#include "cap.hpp"

// Exercises cap header definitions in a separate translation unit to verify
// linking succeeds without multiple-definition (ODR) errors.
cap::arg_matches cap_multi_tu_parse_in_a(const std::vector<std::string> &args) {
  cap::app tool =
      cap::app::build("multi_tu_a")
          .description("First translation unit test application exercising wrapping and join helpers.")
          .add_flag(cap::flag::build("verbose").arg_short('v').arg_long("verbose").help("Enable verbose output"))
          .add_option(cap::option::build("mode")
                          .arg_short('m')
                          .arg_long("mode")
                          .value_name("MODE")
                          .possible_values({"fast", "slow"}, true)
                          .default_value("fast")
                          .help("Execution mode"))
          .add_positional(cap::positional::build("input").value_name("INPUT").required().help("Input path"));

  // Force instantiation/use of join, wrap_line, and wrap_text.
  (void) tool.help();

  // Exercise is_one_of via possible_values.
  return tool.parse_list(args);
}
