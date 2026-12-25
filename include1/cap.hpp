#ifndef CAP_H
#define CAP_H

// If `CAP_ENABLE_DEBUG` is defined, cap will run some extra checks when building, parsing and accessing arguments.
// Disable `CAP_ENABLE_DEBUG` to achieve the best performance.
#ifndef NDEBUG
#define CAP_ENABLE_DEBUG
#endif

// `CAP_NO_EXCEPTIONS` controls whether cap should throw an exception or print a message when an error occurs.
// #define CAP_NO_EXCEPTIONS

// `CAP_COLORED_LOG` controls whether cap should print colored logs.
// Note:
// 1. Colors error logs when `CAP_NO_EXCEPTIONS` is defined, and also colors
//    `warning()` messages regardless of `CAP_NO_EXCEPTIONS`.
// #define CAP_COLORED_LOG

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace cap {

  /********** common.hpp **********/

  namespace detail {
    // Return codes.
    constexpr int kCodeForHelp = 110;
    constexpr int kCodeForVersion = 111;
    constexpr int kCodeForSubcommand = 112;

    // Terminal colors.
    constexpr const char *kSgrReset = "\x1b[0m";
    constexpr const char *kColorBlack = "\x1b[30m";
    constexpr const char *kColorRed = "\x1b[31m";
    constexpr const char *kColorGreen = "\x1b[32m";
    constexpr const char *kColorYellow = "\x1b[33m";
    constexpr const char *kColorBlue = "\x1b[34m";
    constexpr const char *kColorMagenta = "\x1b[35m";
    constexpr const char *kColorCyan = "\x1b[36m";
    constexpr const char *kColorWhite = "\x1b[37m";

    constexpr const char *kStyleBold = "\x1b[1m";
    constexpr const char *kStyleDim = "\x1b[2m";
    constexpr const char *kStyleUnderlined = "\x1b[4m";

    constexpr const char *kProgramNameColor = kColorGreen;
    constexpr const char *kHelpTypeColor = kColorYellow;
    constexpr const char *kRegularArgumentColor = kColorGreen;
    constexpr const char *kRequiredArgumentColor = kColorBlue;
    constexpr const char *kMultipleArgumentColor = kStyleBold;

    // Adds color and style to a string.
    inline std::string decorate(const std::string &text, const char *color) {
      return std::string(color) + text + kSgrReset;
    }

    inline const char *error_level() {
#ifdef CAP_COLORED_LOG
      return "\x1b[31merror: \x1b[0m";
#else
      return "error: ";
#endif
    }

    inline const char *warning_level() {
#ifdef CAP_COLORED_LOG
      return "\x1b[33mwarning: \x1b[0m";
#else
      return "warning: ";
#endif
    }
  } // namespace detail

  // Terminal width settings.
  const size_t TERM_WIDTH_MIN = 60;
  const size_t DEFAULT_TERM_WIDTH = 120;
  const size_t HELP_MAX_ALIGN_WIDTH = 50;
  const size_t HELP_MIN_ALIGN_WIDTH = 12;

  // Prints a string to stdout.
  inline void print(const std::string &text) {
    std::fwrite(text.c_str(), sizeof(char), text.size(), stdout);
  }

  // Prints a string to stdout and start a newline.
  inline void println(const std::string &text) {
    std::fwrite((text + "\n").c_str(), sizeof(char), text.size() + 1, stdout);
  }

  // Get the filename from the full path, delim should be `\` on Windows, '/' on unix-like systems.
  inline std::string filename(const std::string &full_path, char delim) {
    std::string::size_type pos = full_path.find_last_of(delim);
    return pos == std::string::npos ? full_path : full_path.substr(pos + 1);
  }

  // Get the filename from the full path, accepting any separator character in `delims`.
  inline std::string filename(const std::string &full_path, const char *delims) {
    std::string::size_type pos = full_path.find_last_of(delims);
    return pos == std::string::npos ? full_path : full_path.substr(pos + 1);
  }

  inline std::string join(const std::vector<std::string> &strings, const std::string &delim) {
    std::string delimited_string;
    if (strings.empty()) {
      return delimited_string;
    }
    auto it = strings.begin();
    delimited_string += *it++;

    for (; it != strings.end(); ++it) {
      delimited_string += delim + *it;
    }

    return delimited_string;
  }

  inline bool is_one_of(std::string *target, const std::vector<std::string> &candidates, bool ignore_case = false) {
    if (ignore_case) {
      for (const auto &candidate : candidates) {
        if (candidate.size() == target->size()
            && std::equal(candidate.begin(), candidate.end(), target->begin(), [](char c1, char c2) {
                 return std::tolower(static_cast<unsigned char>(c1)) == std::tolower(static_cast<unsigned char>(c2));
               })) {
          *target = candidate;
          return true;
        }
      }
      return false;
    } else {
      return std::find(candidates.begin(), candidates.end(), *target) != candidates.end();
    }
  }

  // Wrap *one line* of text (words separated by spaces), the string after being
  // wrapped could be split into multiple lines. `wrap_at` should be larger than
  // `margin`.
  inline void wrap_line(std::string *text, size_t margin, size_t wrap_at, bool add_margin) {
    // Guard the documented precondition: a non-positive wrap window would underflow
    // `max_len` and spin forever, so degrade to "no wrapping" instead.
    if (wrap_at <= margin) {
      if (add_margin) {
        text->insert(0, std::string(margin, ' '));
      }
      return;
    }
    size_t last_pos = 0;
    size_t max_len = wrap_at - margin;
    const std::string margin_string(margin, ' ');
    const std::string wrap_string = "\n" + margin_string;
    if (add_margin) {
      text->insert(0, margin_string);
      last_pos = margin;
      max_len = wrap_at;
    }

    while (max_len < text->size()) {
      std::string::iterator it_start, it_end;
      std::string::size_type last_space_idx = text->find_last_of(' ', max_len);

      // If no space was found, this might be a very long word, cut it off.
      if (last_space_idx == std::string::npos || last_space_idx < last_pos) {
        it_start = text->begin() + static_cast<std::string::difference_type>(max_len);
        it_end = it_start;
        last_space_idx = max_len;
        // If found, replace the space with a newline and some padding space.
      } else {
        it_start = text->begin() + static_cast<std::string::difference_type>(last_space_idx);
        it_end = it_start + 1;
      }

      last_pos = last_space_idx + margin + 1;
      max_len = last_space_idx + wrap_at + 1;
      text->replace(it_start, it_end, wrap_string);
    }
  }

  // Wrap *any line* of text. `wrap_at` should be larger than `margin`.
  inline std::string wrap_text(const std::string &text, size_t margin, size_t wrap_at) {
    size_t i = 0, j = 0;
    size_t len = text.size();
    std::string wrapped_text;
    while (i <= len) {
      j = text.find('\n', i);
      size_t content_len = (j == std::string::npos ? len : j) - i;
      if (i == len && content_len == 0) {
        break;
      }
      std::string line = text.substr(i, content_len);
      bool is_blank_or_trailing_segment = content_len == 0;
      wrap_line(&line, margin, wrap_at, i != 0 && !is_blank_or_trailing_segment);
      wrapped_text += line;
      if (j == std::string::npos) {
        break;
      }
      wrapped_text += '\n';
      i = j + 1;
    }
    return wrapped_text;
  }

  /********** common.hpp **********/

  /********** exceptions.hpp **********/

  class cap_exception : public std::exception {
   public:
    cap_exception() = default;

    const char *what() const noexcept override {
      return msg_.c_str();
    }

    const char *who() const noexcept {
      return arg_.c_str();
    }

   protected:
    std::string arg_;
    std::string msg_;
  };

  template<typename exp_t, typename std::enable_if<std::is_base_of<std::exception, exp_t>::value>::type * = nullptr>
  [[noreturn]] inline void panic(const exp_t &exp) {
#ifdef CAP_NO_EXCEPTIONS
    std::string log_msg = std::string(detail::error_level()) + exp.what() + "\n";
    std::fwrite(log_msg.c_str(), sizeof(char), log_msg.size(), stderr);
    std::exit(EXIT_FAILURE);
#else
    throw exp;
#endif
  }

  inline void warning(const std::string &msg) {
    std::string log_msg = std::string(detail::warning_level()) + msg + "\n";
    std::fwrite(log_msg.c_str(), sizeof(char), log_msg.size(), stderr);
  }

  class cap_build_exception : public cap_exception {
   public:
    cap_build_exception() = default;
  };

  class subcommand_name_empty : public cap_build_exception {
   public:
    subcommand_name_empty() {
      msg_ = "subcommand name cannot be empty";
    }
  };

  class argument_name_empty : public cap_build_exception {
   public:
    argument_name_empty() {
      msg_ = "argument name cannot be empty";
    }
  };

  class argument_not_defined : public cap_build_exception {
   public:
    argument_not_defined(const std::string &arg, const std::string &referred_by) {
      arg_ = arg;
      msg_ = "argument '" + arg + "' is not defined when building: " + referred_by;
    }
  };

  class argument_name_already_exists : public cap_build_exception {
   public:
    explicit argument_name_already_exists(const std::string &arg) {
      arg_ = arg;
      msg_ = "argument name is already in use: " + arg;
    }
  };

  class argument_short_invalid : public cap_build_exception {
   public:
    explicit argument_short_invalid(const std::string &arg, char sht) {
      arg_ = arg;
      msg_ = "argument short '" + std::string(1, sht) + "' is not valid for argument '" + arg
          + "': argument short must be a single letter or number ([A-Za-z0-9])";
    }
  };

  class argument_short_already_exists : public cap_build_exception {
   public:
    argument_short_already_exists(const std::string &arg, const std::string &occupied_by, char sht) {
      arg_ = arg;
      msg_ = "argument short '" + std::string(1, sht) + "' is already used by argument: " + occupied_by;
    }
  };

  class argument_long_too_short : public cap_build_exception {
   public:
    explicit argument_long_too_short(const std::string &arg, const std::string &lng) {
      arg_ = arg;
      msg_ = "argument long '" + lng + "' is not valid for argument '" + arg
          + "': argument long should at least contain two characters";
    }
  };

  class argument_long_contains_special_characters : public cap_build_exception {
   public:
    explicit argument_long_contains_special_characters(const std::string &arg, const std::string &lng) {
      arg_ = arg;
      msg_ = "argument long '" + lng + "' is not valid for argument '" + arg
          + "': argument long contains special characters";
    }
  };

  class argument_long_with_leading_hyphens : public cap_build_exception {
   public:
    explicit argument_long_with_leading_hyphens(const std::string &arg, const std::string &lng) {
      arg_ = arg;
      msg_ = "argument long '" + lng + "' is not valid for argument '" + arg
          + "': no need to use leading hyphens (`--`) when building an argument";
    }
  };

  class argument_long_already_exists : public cap_build_exception {
   public:
    argument_long_already_exists(const std::string &arg, const std::string &occupied_by, const std::string &lng) {
      arg_ = arg;
      msg_ = "argument long '" + lng + "' is already used by argument: " + occupied_by;
    }
  };

  class subcommand_already_exists : public cap_build_exception {
   public:
    explicit subcommand_already_exists(const std::string &sub) {
      arg_ = "";
      msg_ = "subcommand is already defined: " + sub;
    }
  };

  class subcommand_alias_already_exists : public cap_build_exception {
   public:
    explicit subcommand_alias_already_exists(const std::string &alias) {
      arg_ = "";
      msg_ = "subcommand name or alias is already in use: " + alias;
    }
  };

  class positional_allow_multiple_but_not_last : public cap_build_exception {
   public:
    explicit positional_allow_multiple_but_not_last(const std::string &arg) {
      arg_ = arg;
      msg_ = "only the last positional argument can accept multiple values: " + arg;
    }
  };

  class argument_cannot_have_default_value : public cap_build_exception {
   public:
    explicit argument_cannot_have_default_value(const std::string &arg_name, const std::string &referred_by) {
      arg_ = arg_name;
      msg_ = "argument might conflict with / be required by " + referred_by
          + ", it cannot have default value: " + arg_name;
    }
  };

  class required_argument_cannot_have_default_value : public cap_build_exception {
   public:
    explicit required_argument_cannot_have_default_value(const std::string &arg_name) {
      arg_ = arg_name;
      msg_ = "a required argument cannot also have a default value: " + arg_name;
    }
  };

  class argument_short_long_not_defined : public cap_build_exception {
   public:
    explicit argument_short_long_not_defined(const std::string &arg_name) {
      arg_ = arg_name;
      msg_ = "argument short or long at least one should be defined: " + arg_name;
    }
  };

  class argument_value_name_not_defined : public cap_build_exception {
   public:
    explicit argument_value_name_not_defined(const std::string &arg_name) {
      arg_ = arg_name;
      msg_ = "value name is not defined for positional argument: " + arg_name;
    }
  };

  class subcommand_argument_global : public cap_build_exception {
   public:
    explicit subcommand_argument_global(const std::string &arg_name) {
      arg_ = arg_name;
      msg_ = "subcommand arguments cannot be global: " + arg_name;
    }
  };

  class required_positional_argument_bad_position : public cap_build_exception {
   public:
    explicit required_positional_argument_bad_position(const std::string &arg_name) {
      arg_ = arg_name;
      msg_ = "required positional argument should be defined before all optional positional arguments: " + arg_name;
    }
  };

  class terminal_width_too_short : public cap_build_exception {
   public:
    explicit terminal_width_too_short(size_t width) {
      msg_ = "terminal width should be at least " + std::to_string(TERM_WIDTH_MIN) + ", was set to "
          + std::to_string(width);
    }
  };

  class cannot_hide_required_arguments : public cap_build_exception {
   public:
    explicit cannot_hide_required_arguments(const std::string &arg_name) {
      msg_ = "required arguments cannot be hidden from help text " + arg_name;
    }
  };

  class default_value_not_in_possible_values : public cap_build_exception {
   public:
    default_value_not_in_possible_values(const std::string &arg_name, const std::string &default_val,
                                         const std::string &possible_values) {
      arg_ = arg_name;
      msg_ = "default value '" + default_val + "' is not valid for argument '" + arg_name + "': it should be one of ["
          + possible_values + "]";
    }
  };

  // This exception is triggered by program users, use argument long or short instead of argument name.
  class cap_parse_exception : public cap_exception {
   public:
    cap_parse_exception() = default;

   protected:
    inline void set_arg(const std::string &arg_long) {
      // `arg_long` is a long name with its "--" stripped, except a bare "-" arrives whole.
      if (arg_long == "-") {
        arg_ = arg_long;
      } else {
        arg_ = "--";
        arg_ += arg_long;
      }
    }
    inline void set_arg(char arg_short) {
      arg_ = "-";
      arg_.push_back(arg_short);
    }
  };

  class unknown_argument : public cap_parse_exception {
   public:
    explicit unknown_argument(const std::string &arg_long) {
      set_arg(arg_long);
      msg_ = "unknown argument: " + arg_;
    }

    explicit unknown_argument(char arg_short) {
      set_arg(arg_short);
      msg_ = "unknown argument: " + arg_;
    }
  };

  class unexpected_positional_argument : public cap_parse_exception {
   public:
    explicit unexpected_positional_argument(const std::string &arg) {
      arg_ = arg;
      msg_ = "unexpected positional argument: " + arg;
    }
  };

  class argument_required_but_not_provided : public cap_parse_exception {
   public:
    explicit argument_required_but_not_provided(const std::string &args) {
      arg_ = args;
      msg_ = "argument is required but not provided: " + args;
    }
  };

  class required_at_least_one_but_none_provided : public cap_parse_exception {
   public:
    explicit required_at_least_one_but_none_provided(const std::string &args, const std::string &required_by) {
      arg_ = args;
      msg_ = "at least one of these arguments should be provided: [" + args + "]";
      if (!required_by.empty()) {
        msg_ += ", required by: " + required_by;
      }
    }
  };

  class subcommand_required_but_not_provided : public cap_parse_exception {
   public:
    subcommand_required_but_not_provided() {
      msg_ = "subcommand is required but not provided";
    }
  };

  class argument_provided_multiple_times : public cap_parse_exception {
   public:
    explicit argument_provided_multiple_times(const std::string &arg_long) {
      set_arg(arg_long);
      msg_ = "argument cannot be used multiple times: " + arg_;
    }

    explicit argument_provided_multiple_times(char arg_short) {
      set_arg(arg_short);
      msg_ = "argument cannot be used multiple times: " + arg_;
    }
  };

  class argument_value_not_provided : public cap_parse_exception {
   public:
    explicit argument_value_not_provided(const std::string &arg_long) {
      set_arg(arg_long);
      msg_ = "argument expects a value but not provided: " + arg_;
    }

    explicit argument_value_not_provided(char arg_short) {
      set_arg(arg_short);
      msg_ = "argument expects a value but not provided: " + arg_;
    }
  };

  class argument_requires_equal_sign_but_not_found : public cap_parse_exception {
   public:
    explicit argument_requires_equal_sign_but_not_found(const std::string &arg_long) {
      set_arg(arg_long);
      msg_ = "argument requires an equal sign (`=`) to specify a value: " + arg_;
    }
  };

  class flag_cannot_have_value : public cap_parse_exception {
   public:
    explicit flag_cannot_have_value(const std::string &arg_long) {
      set_arg(arg_long);
      msg_ = "flag does not take a value: " + arg_;
    }
  };

  class arguments_conflict : public cap_parse_exception {
   public:
    arguments_conflict(const std::string &arg, const std::string &conflict_with) {
      // Just to keep consistent in error messages.
      if (arg > conflict_with) {
        msg_ = "argument '" + arg + "' is conflict with: " + conflict_with;
      } else {
        msg_ = "argument '" + conflict_with + "' is conflict with: " + arg;
      }
    }
  };

  class invalid_option_value : public cap_parse_exception {
   public:
    invalid_option_value(const std::string &arg_long, const std::string &arg_value,
                         const std::string &possible_values) {
      set_arg(arg_long);
      msg_ = "value '" + arg_value + "' is not valid for argument '" + arg_ + "': it should be one of ["
          + possible_values + "]";
    }

    invalid_option_value(char arg_short, const std::string &arg_value, const std::string &possible_values) {
      set_arg(arg_short);
      msg_ = "value '" + arg_value + "' is not valid for argument '" + arg_ + "': it should be one of ["
          + possible_values + "]";
    }
  };

  class invalid_positional_argument_value : public cap_parse_exception {
   public:
    invalid_positional_argument_value(const std::string &arg_name, const std::string &arg_value,
                                      const std::string &possible_values) {
      arg_ = arg_name;
      msg_ = "value '" + arg_value + "' is not valid for positional argument '" + arg_name + "': it should be one of ["
          + possible_values + "]";
    }
  };

  class argument_cannot_be_reversed : public cap_parse_exception {
   public:
    explicit argument_cannot_be_reversed(const std::string &arg_long) {
      set_arg(arg_long);
      msg_ = "argument cannot be reversed: " + arg_;
    }

    explicit argument_cannot_be_reversed(char arg_short) {
      set_arg(arg_short);
      msg_ = "argument cannot be reversed: " + arg_;
    }
  };

  class positional_cannot_be_reversed : public cap_parse_exception {
   public:
    explicit positional_cannot_be_reversed(const std::string &value) {
      arg_ = value;
      msg_ = "reverse mark '!' cannot precede a positional argument: " + value;
    }
  };

  class cap_access_exception : public cap_exception {
   public:
    cap_access_exception() = default;
  };

  class access_absent_argument : public cap_access_exception {
   public:
    explicit access_absent_argument(const std::string &arg) {
      arg_ = arg;
      msg_ = "accessing an argument which is not present: " + arg;
    }
  };

  class access_undefined_argument : public cap_access_exception {
   public:
    explicit access_undefined_argument(const std::string &arg) {
      arg_ = arg;
      msg_ = "accessing an argument which is not defined: " + arg;
    }
  };

  class argument_illegal_cast : public cap_access_exception {
   public:
    argument_illegal_cast(const std::string &arg, const std::string &value, const std::string &type_name) {
      arg_ = arg;
      msg_ = "cannot cast argument value '" + value + "' to " + type_name + ": " + arg;
    }
  };

  class argument_out_of_range : public cap_access_exception {
   public:
    argument_out_of_range(const std::string &arg, const std::string &value, const std::string &type_name) {
      arg_ = arg;
      msg_ = "argument value '" + value + "' is out of range for " + type_name + ": " + arg;
    }
  };

  class argument_cannot_access_multiple_values : public cap_access_exception {
   public:
    explicit argument_cannot_access_multiple_values(const std::string &arg) {
      arg_ = arg;
      msg_ = "argument does not have multiple values: " + arg;
    }
  };

  class subcommand_not_defined : public cap_access_exception {
   public:
    explicit subcommand_not_defined(const std::string &sub_name) {
      msg_ = "attempt to access undefined subcommand: " + sub_name;
    }
  };

  class argument_not_reversible : public cap_access_exception {
   public:
    explicit argument_not_reversible(const std::string &arg_name) {
      msg_ = "attempt to call 'is_reversed' on an argument that cannot be reversed: " + arg_name;
    }
  };

  /********** exceptions.hpp **********/

  /********** args.hpp **********/

  class parser;
  class app;
  class app_builder;
  class subcommand;
  class subcommand_builder;

#define CAP_MAKE_FRIENDS    \
  friend class parser;      \
  friend class app;         \
  friend class app_builder; \
  friend class subcommand;  \
  friend class subcommand_builder;

  // In cap, command line arguments are in three different types: [`flag`, `option`, `positional`].
  enum arg_type {
    FLAG,
    OPTION,
    POSITIONAL,
  };

  // Only flags and options can be global.
  struct global_args {
    std::string name;
    arg_type argument_type;
  };

  // The representation of a command line argument.
  class arg_base {
    CAP_MAKE_FRIENDS

   protected:
    arg_base() = default;

    // The name of this argument.
    std::string name_;

    // A single character which allows using this argument via a single hyphen (`-`), such as `-a`.
    char short_ = 0;

    // A world which allows using this argument via a double hyphen (`--`), such as `--all`.
    std::string long_;

    // The help message for this argument. This message will get displayed if flag `-h` is provided. If this field is
    // not set, it will try to display the long help text, if long help text is also not set, this will be no help
    // message for this argument.
    std::string help_;

    // The long help text for this argument. This text will get displayed if flag `--help` is provided. If long help
    // text is not set, the short version help message will be displayed instead.
    std::string long_help_;

    // This argument can be provided multiple times.
    bool allow_multiple_ = false;

    // Whether this argument can be matched to all subcommands.
    bool is_global_ = false;

    // Whether this argument is required.
    bool required_ = false;

    // If set to true, this argument will not get displayed in the help text.
    bool is_hidden_ = false;

    // This argument is required unless any argument in this list is provided.
    std::unordered_set<std::string> required_unless_any_;

    // This argument is required unless all arguments in this list are provided.
    std::unordered_set<std::string> required_unless_all_;

    // If this argument is provided, at least one argument in this list should also be provided.
    std::unordered_set<std::string> requires_any_;

    // If this argument is provided, arguments in this list should all be provided.
    std::unordered_set<std::string> requires_all_;

    // This argument should not be used if any argument in this list is present.
    // Note:
    // 1. Conflict rules goes both ways, that means if argument A conflicts with B, then B also conflicts with A. And
    // if the conflict rule is defined in A, there is no need to define it again in B.
    std::unordered_set<std::string> conflict_list_;
  };

  class arg_with_value : public arg_base {
    CAP_MAKE_FRIENDS

   protected:
    arg_with_value() = default;

    // The value name of this argument. This name will be displayed in the help message, such as `--arg value_name`.
    std::string value_name_;

    // A list of possible values for this argument, values that are not in this list will be considered invalid, and
    // cause an exception when parsing.
    // Note:
    // 1. This only applies to string typed arguments, if an argument takes an integer/double value, you should always
    // validate this value in the program logic, not the parsing step.
    std::vector<std::string> possible_values_;
    // If case_insensitive_ is set, it allows the argument value to pass the check of the possible values, even when
    // the case differs from the specified possible values.
    bool case_insensitive_ = false;
  };

  class flag_builder;

  class flag : public arg_base {
    friend class flag_builder;
    CAP_MAKE_FRIENDS

   public:
    // Builds a `flag` with a specific flag name, the name cannot be empty.
    static flag_builder build(std::string name);

    friend bool operator<(const flag &f1, const flag &f2) {
      std::string s1;
      if (f1.short_ != 0) {
        s1.push_back(f1.short_);
      } else {
        s1 = f1.long_;
      }

      std::string s2;
      if (f2.short_ != 0) {
        s2.push_back(f2.short_);
      } else {
        s2 = f2.long_;
      }
      return s1 < s2;
    }

   private:
    flag() = default;
  };

  class flag_builder {
   public:
    explicit flag_builder(std::string name) {
      arg_ = flag();
      arg_.name_ = std::move(name);
    }

    operator flag &&() {
      return std::move(arg_);
    }

    // Sets the argument short for this flag.
    inline flag_builder &arg_short(char sht) {
      arg_.short_ = sht;
      return *this;
    }

    // Sets the argument long for this flag.
    flag_builder &arg_long(const std::string &lng) {
      arg_.long_ = lng;
      return *this;
    }

    // Sets the short help message for this flag.
    flag_builder &help(const std::string &msg) {
      arg_.help_ = msg;
      return *this;
    }

    // Sets the long help text for this flag.
    flag_builder &long_help(const std::string &text) {
      arg_.long_help_ = text;
      return *this;
    }

    // Sets whether this flag is allowed to be used multiple times.
    flag_builder &multiple(bool allow = true) {
      arg_.allow_multiple_ = allow;
      return *this;
    }

    // Sets whether this flag is global.
    // Note:
    // 1. Global argument means this argument can be used in all subcommands.
    // 2. Global arguments can only be passed down, not up. That is, a program can have global arguments, these
    // arguments will also be available in all subcommands, but global arguments in subcommands cannot be passed to the
    // program, instead, you will receive an exception.
    flag_builder &global(bool is_global = true) {
      arg_.is_global_ = is_global;
      return *this;
    }

    // Sets whether this flag should be hidden from the help text.
    flag_builder &hide(bool hidden = true) {
      arg_.is_hidden_ = hidden;
      return *this;
    }

    // This argument must be provided unless the argument named `arg_name` is provided.
    flag_builder &required_unless(const std::string &arg_name) {
      arg_.required_unless_any_.insert(arg_name);
      return *this;
    }

    // This argument must be provided unless at least one of the arguments in `arg_names` is provided.
    flag_builder &required_unless_any_of(const std::vector<std::string> &arg_names) {
      arg_.required_unless_any_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // This argument must be provided unless all the arguments in `arg_names` are provided.
    flag_builder &required_unless_all(const std::vector<std::string> &arg_names) {
      arg_.required_unless_all_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, the argument named `arg_name` should also be provided.
    flag_builder &requires_arg(const std::string &arg_name) {
      arg_.requires_all_.insert(arg_name);
      return *this;
    }

    // If this argument is provided, at least one of the argument in `arg_names` should also be provided.
    flag_builder &requires_any_of(const std::vector<std::string> &arg_names) {
      arg_.requires_any_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, all argument in `arg_names` should also be provided.
    flag_builder &requires_all(const std::vector<std::string> &arg_names) {
      arg_.requires_all_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, the argument named `arg_name` should not be provided.
    flag_builder &conflict_with(const std::string &arg_name) {
      arg_.conflict_list_.insert(arg_name);
      return *this;
    }

    // If this argument is provided, none of the arguments in `arg_names` can be provided.
    flag_builder &conflict_with_all(const std::vector<std::string> &arg_names) {
      arg_.conflict_list_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

   private:
    flag arg_;
  };

  // Builds a `flag` with a specific flag name, the name cannot be empty.
  inline flag_builder flag::build(std::string name) {
    return flag_builder(std::move(name));
  }

  class option_builder;

  class option : public arg_with_value {
    friend class option_builder;
    CAP_MAKE_FRIENDS

   public:
    // Builds an `option` with a specific option name, the name cannot be empty.
    static option_builder build(std::string name);

    friend bool operator<(const option &o1, const option &o2) {
      std::string s1;
      if (o1.short_ != 0) {
        s1.push_back(o1.short_);
      } else {
        s1 = o1.long_;
      }

      std::string s2;
      if (o2.short_ != 0) {
        s2.push_back(o2.short_);
      } else {
        s2 = o2.long_;
      }
      return s1 < s2;
    }

   private:
    option() = default;

    // The default value of this argument.
    std::string default_value_;
    bool has_default_ = false;

    // Requires the option has an equal sign (`=`) between it and the argument value, such as `--file=/some/file/path`.
    bool requires_equal_sign_ = false;

    // If set to `true`, this option can be reversed with `!`.
    // For example: /path/to/my_app --normal_option value1 ! --reverse_option value2
    bool can_be_reversed_ = false;
  };

  class option_builder {
   public:
    explicit option_builder(std::string name) {
      arg_ = option();
      arg_.name_ = std::move(name);
    }

    operator option &&() {
      return std::move(arg_);
    }

    // Sets the value name for this option.
    option_builder &value_name(const std::string &value) {
      arg_.value_name_ = value;
      return *this;
    }

    // Sets the argument short for this option.
    option_builder &arg_short(char sht) {
      arg_.short_ = sht;
      return *this;
    }

    // Sets the argument long for this option.
    option_builder &arg_long(const std::string &lng) {
      arg_.long_ = lng;
      return *this;
    }

    // Sets the short help message for this option.
    option_builder &help(const std::string &msg) {
      arg_.help_ = msg;
      return *this;
    }

    // Sets the long help text for this option.
    option_builder &long_help(const std::string &text) {
      arg_.long_help_ = text;
      return *this;
    }

    // Sets whether this option is allowed to be used multiple times.
    option_builder &multiple(bool allow = true) {
      arg_.allow_multiple_ = allow;
      return *this;
    }

    // Sets whether this option is global.
    // Note:
    // 1. Global argument means this argument can be used in all subcommands.
    // 2. Global arguments can only be passed down, not up. That is, a program can have global arguments, these
    // arguments will also be available in all subcommands, but global arguments in subcommands cannot be passed to the
    // program, instead, you will receive an exception.
    option_builder &global(bool is_global = true) {
      arg_.is_global_ = is_global;
      return *this;
    }

    // Sets whether this option is required.
    option_builder &required(bool is_required = true) {
      arg_.required_ = is_required;
      return *this;
    }

    // Sets whether this option should be hidden from the help text.
    // Note:
    // 1. Required arguments can not be hidden.
    option_builder &hide(bool hidden = true) {
      arg_.is_hidden_ = hidden;
      return *this;
    }

    // This argument must be provided unless the argument named `arg_name` is provided.
    option_builder &required_unless(const std::string &arg_name) {
      arg_.required_unless_any_.insert(arg_name);
      return *this;
    }

    // This argument must be provided unless at least one of the arguments in `arg_names` is provided.
    option_builder &required_unless_any_of(const std::vector<std::string> &arg_names) {
      arg_.required_unless_any_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // This argument must be provided unless all the arguments in `arg_names` are provided.
    option_builder &required_unless_all(const std::vector<std::string> &arg_names) {
      arg_.required_unless_all_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, the argument named `arg_name` should also be provided.
    option_builder &requires_arg(const std::string &arg_name) {
      arg_.requires_all_.insert(arg_name);
      return *this;
    }

    // If this argument is provided, at least one of the argument in `arg_names` should also be provided.
    option_builder &requires_any_of(const std::vector<std::string> &arg_names) {
      arg_.requires_any_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, all argument in `arg_names` should also be provided.
    option_builder &requires_all(const std::vector<std::string> &arg_names) {
      arg_.requires_all_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, the argument named `arg_name` should not be provided.
    option_builder &conflict_with(const std::string &arg_name) {
      arg_.conflict_list_.insert(arg_name);
      return *this;
    }

    // If this argument is provided, none of the arguments in `arg_names` can be provided.
    option_builder &conflict_with_all(const std::vector<std::string> &arg_names) {
      arg_.conflict_list_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // Sets the possible values for this option.
    option_builder &possible_values(const std::vector<std::string> &values, bool ignore_case = false) {
      arg_.possible_values_.insert(arg_.possible_values_.end(), values.begin(), values.end());
      arg_.case_insensitive_ = ignore_case;
      return *this;
    }

    // If sets to `true`, this option must use an equal sign (`=`) to specify the option value, such as
    // `--file=/some/file/path`.
    // Note:
    // 1. The equal sign will only be needed when providing an argument value with argument long.
    // 2. When using argument short to provide a value for this option, equal sign is not necessary. Such as, for an
    // option like `option::build("file_path").arg_short('f').arg_long("file")`, you can use `-f/some/file/path`,
    // however `-f=/some/file/path` will not work, because cap will consider `=/some/file/path` as the option value.
    option_builder &requires_equal_sign(bool is_required = true) {
      arg_.requires_equal_sign_ = is_required;
      return *this;
    }

    // Sets the default value for this option.
    option_builder &default_value(const std::string &value) {
      arg_.default_value_ = value;
      arg_.has_default_ = true;
      return *this;
    }

    // Sets whether this option can be reverse.
    // If set to true, this option can be reversed with `!`.
    // For example:
    // /path/to/my_app --normal_option value1 ! --reverse_option value2
    option_builder &can_be_reversed(bool allow_reverse = true) {
      arg_.can_be_reversed_ = allow_reverse;
      return *this;
    }

   private:
    option arg_;
  };

  // Builds an `option` with a specific option name, the name cannot be empty.
  inline option_builder option::build(std::string name) {
    return option_builder(std::move(name));
  }

  class positional_builder;

  class positional : public arg_with_value {
    friend class positional_builder;
    CAP_MAKE_FRIENDS

   public:
    // Builds a `positional` with a specific positional argument name, the name cannot be empty.
    static positional_builder build(std::string name);

   private:
    positional() = default;

    // If set, a token starting with `-` is accepted as this positional's value (e.g. a negative number or a
    // `-`-prefixed expression) instead of being parsed as an option, as long as it is not a known option.
    bool allow_hyphen_values_ = false;
  };

  class positional_builder {
   public:
    explicit positional_builder(std::string name) {
      arg_ = positional();
      arg_.name_ = std::move(name);
    }

    operator positional &&() {
      return std::move(arg_);
    }

    // Sets the value name for this positional argument.
    positional_builder &value_name(const std::string &value) {
      arg_.value_name_ = value;
      return *this;
    }

    // Sets the short help string for this positional argument.
    positional_builder &help(const std::string &msg) {
      arg_.help_ = msg;
      return *this;
    }

    // Sets the long help text for this positional argument.
    positional_builder &long_help(const std::string &text) {
      arg_.long_help_ = text;
      return *this;
    }

    // Sets whether this positional argument is allowed to be used multiple times.
    // Note:
    // 1. For positional arguments, only the last positional argument can allow multiple values.
    positional_builder &multiple(bool allow = true) {
      arg_.allow_multiple_ = allow;
      return *this;
    }

    // Sets whether this positional argument is required.
    positional_builder &required(bool is_required = true) {
      arg_.required_ = is_required;
      return *this;
    }

    // This argument must be provided unless the argument named `arg_name` is provided.
    positional_builder &required_unless(const std::string &arg_name) {
      arg_.required_unless_any_.insert(arg_name);
      return *this;
    }

    // This argument must be provided unless at least one of the arguments in `arg_names` is provided.
    positional_builder &required_unless_any_of(const std::vector<std::string> &arg_names) {
      arg_.required_unless_any_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // This argument must be provided unless all the arguments in `arg_names` are provided.
    positional_builder &required_unless_all(const std::vector<std::string> &arg_names) {
      arg_.required_unless_all_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, the argument named `arg_name` should also be provided.
    positional_builder &requires_arg(const std::string &arg_name) {
      arg_.requires_all_.insert(arg_name);
      return *this;
    }

    // If this argument is provided, at least one of the argument in `arg_names` should also be provided.
    positional_builder &requires_any_of(const std::vector<std::string> &arg_names) {
      arg_.requires_any_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, all argument in `arg_names` should also be provided.
    positional_builder &requires_all(const std::vector<std::string> &arg_names) {
      arg_.requires_all_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // If this argument is provided, the argument named `arg_name` should not be provided.
    positional_builder &conflict_with(const std::string &arg_name) {
      arg_.conflict_list_.insert(arg_name);
      return *this;
    }

    // If this argument is provided, none of the arguments in `arg_names` can be provided.
    positional_builder &conflict_with_all(const std::vector<std::string> &arg_names) {
      arg_.conflict_list_.insert(arg_names.begin(), arg_names.end());
      return *this;
    }

    // Sets the possible values for this positional argument.
    positional_builder &possible_values(const std::vector<std::string> &values, bool ignore_case = false) {
      arg_.possible_values_.insert(arg_.possible_values_.end(), values.begin(), values.end());
      arg_.case_insensitive_ = ignore_case;
      return *this;
    }

    // Accepts any token starting with `-` as this positional's value (e.g. a negative number like -10 or
    // a `-`-prefixed expression) when this positional is the one being filled, unless the token names a
    // known option. On a multiple() last positional this claims all following unknown `-` tokens.
    positional_builder &allow_hyphen_values(bool allow = true) {
      arg_.allow_hyphen_values_ = allow;
      return *this;
    }

   private:
    positional arg_;
  };

  // Builds a `positional` with a specific positional argument name, the name cannot be empty.
  inline positional_builder positional::build(std::string name) {
    return positional_builder(std::move(name));
  }

#undef CAP_MAKE_FRIENDS

  /********** args.hpp **********/

  /********** matches.hpp **********/

#define CAP_DEFINE_CONVERT_SIGNED(num_type, type_min, type_max)                                                        \
  bool convert_value(const std::string &value, const arg_type &arg_type, num_type *result, convert_error *err) const { \
    if (arg_type == arg_type::FLAG) {                                                                                  \
      /* Flags hold no value; presence converts to 1. Use occurrences_of() for the count. */                           \
      *result = 1;                                                                                                     \
      return true;                                                                                                     \
    }                                                                                                                  \
                                                                                                                       \
    const std::string arg_string = get_arg() + "=" + value;                                                            \
    const char *begin = value.c_str();                                                                                 \
    char *end = nullptr;                                                                                               \
    errno = 0;                                                                                                         \
    const long long parsed = std::strtoll(begin, &end, 10);                                                            \
                                                                                                                       \
    if (end == begin || static_cast<size_t>(end - begin) != value.size()) {                                            \
      err->status = convert_status::illegal_cast;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    if (errno == ERANGE || parsed < static_cast<long long>(type_min) || parsed > static_cast<long long>(type_max)) {   \
      err->status = convert_status::out_of_range;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    *result = static_cast<num_type>(parsed);                                                                           \
    return true;                                                                                                       \
  }

#define CAP_DEFINE_CONVERT_UNSIGNED(num_type, type_max)                                                                \
  bool convert_value(const std::string &value, const arg_type &arg_type, num_type *result, convert_error *err) const { \
    if (arg_type == arg_type::FLAG) {                                                                                  \
      /* Flags hold no value; presence converts to 1. Use occurrences_of() for the count. */                           \
      *result = 1;                                                                                                     \
      return true;                                                                                                     \
    }                                                                                                                  \
                                                                                                                       \
    const std::string arg_string = get_arg() + "=" + value;                                                            \
    const char *begin = value.c_str();                                                                                 \
    char *end = nullptr;                                                                                               \
    errno = 0;                                                                                                         \
    const unsigned long long parsed = std::strtoull(begin, &end, 10);                                                  \
                                                                                                                       \
    if (end == begin || static_cast<size_t>(end - begin) != value.size()) {                                            \
      err->status = convert_status::illegal_cast;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    /* strtoull silently wraps a leading '-' (e.g. "-1" -> max); reject negatives as out of range. */                  \
    size_t sign_pos = value.find_first_not_of(" \t\n\r\f\v");                                                          \
    if (sign_pos != std::string::npos && value[sign_pos] == '-') {                                                     \
      err->status = convert_status::out_of_range;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    if (errno == ERANGE || parsed > static_cast<unsigned long long>(type_max)) {                                       \
      err->status = convert_status::out_of_range;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    *result = static_cast<num_type>(parsed);                                                                           \
    return true;                                                                                                       \
  }

#define CAP_DEFINE_CONVERT_FLOAT_POINT(num_type, func)                                                                 \
  bool convert_value(const std::string &value, const arg_type &arg_type, num_type *result, convert_error *err) const { \
    if (arg_type == arg_type::FLAG) {                                                                                  \
      /* Flags hold no value; presence converts to 1. Use occurrences_of() for the count. */                           \
      *result = 1;                                                                                                     \
      return true;                                                                                                     \
    }                                                                                                                  \
                                                                                                                       \
    const std::string arg_string = get_arg() + "=" + value;                                                            \
    const char *begin = value.c_str();                                                                                 \
    char *end = nullptr;                                                                                               \
    errno = 0;                                                                                                         \
    const num_type parsed = func(begin, &end);                                                                         \
                                                                                                                       \
    if (end == begin || static_cast<size_t>(end - begin) != value.size()) {                                            \
      err->status = convert_status::illegal_cast;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    if (errno == ERANGE) {                                                                                             \
      err->status = convert_status::out_of_range;                                                                      \
      err->arg = arg_string;                                                                                           \
      err->value = value;                                                                                              \
      err->type_name = #num_type;                                                                                      \
      return false;                                                                                                    \
    }                                                                                                                  \
    *result = parsed;                                                                                                  \
    return true;                                                                                                       \
  }

#define CAP_DEFINE_CONVERT(num_type)                                                \
  bool convert(num_type *result, convert_error *err) const {                        \
    if (arg_type_ == arg_type::FLAG) {                                              \
      *result = 1;                                                                  \
      return true;                                                                  \
    }                                                                               \
    return convert_value(values_.back(), arg_type_, result, err);                   \
  }                                                                                 \
                                                                                    \
  bool convert(std::vector<num_type> *list, convert_error *err) const {             \
    if (!check_multiple(err)) {                                                     \
      return false;                                                                 \
    }                                                                               \
                                                                                    \
    list->clear();                                                                  \
    list->reserve(arg_type_ == arg_type::FLAG ? (size_t) occurs_ : values_.size()); \
    if (arg_type_ == arg_type::FLAG) {                                              \
      for (uint64_t i = 0; i < occurs_; ++i) {                                      \
        list->push_back(static_cast<num_type>(1));                                  \
      }                                                                             \
      return true;                                                                  \
    }                                                                               \
    for (auto const &value : values_) {                                             \
      num_type v;                                                                   \
      if (!convert_value(value, arg_type_, &v, err)) {                              \
        return false;                                                               \
      }                                                                             \
      list->push_back(v);                                                           \
    }                                                                               \
    return true;                                                                    \
  }

  class app;
  class arg_matches;

  class matched_arg {
    friend class parser;
    friend class app;
    friend class subcommand;
    friend class arg_matches;

   public:
    // Converts the string-typed value into another type, raises an exception (or exits under
    // CAP_NO_EXCEPTIONS) if the conversion cannot be performed.
    template<typename Rt>
    Rt as() const {
      Rt t{};
      convert_error err;
      if (!convert(&t, &err)) {
        panic_for_error(err);
      }
      return t;
    }

    // Converts the string-typed value into another type, returns the fallback value if the conversion cannot be
    // performed. If `is_ok` is not `NULL`, it will be set to `true/false` on success/failure. Any failure yields
    // the fallback, including API misuse such as requesting a vector from a non-multiple() argument.
    template<typename Rt>
    Rt as_or(Rt fallback, bool *is_ok = nullptr) const {
      Rt t{};
      convert_error err;
      if (!convert(&t, &err)) {
        if (is_ok != nullptr) {
          *is_ok = false;
        }
        return fallback;
      }
      if (is_ok != nullptr) {
        *is_ok = true;
      }
      return t;
    }

    // Returns `true` if this argument was used by argument long.
    // Note:
    // 1. `is_long` and `is_short` may both return `true` if this argument was provided multiple times and both
    // argument short and long were used.
    inline bool is_long() const {
      return !long_.empty();
    }

    // Returns `true` if this argument was used by argument short.
    // Note:
    // 1. `is_long` and `is_short` may both return `true` if this argument was provided multiple times and both
    // argument short and long were used.
    inline bool is_short() const {
      return short_ != 0;
    }

    // Returns `true` if this argument was reversed. For an argument provided multiple times, this
    // reports the reversal state of the LAST occurrence, mirroring value_of()'s last-wins semantics.
    inline bool is_reversed() const {
#ifdef CAP_ENABLE_DEBUG
      if (!can_be_reversed_) {
        panic(argument_not_reversible(name_));
      }
#endif
      return !values_reversed_.empty() && values_reversed_.back();
    }

    // Returns `true` if the occurrence at `index` was reversed. `index` follows the same order as the
    // values returned by `arg_matches::values_of`.
    inline bool is_reversed(size_t index) const {
#ifdef CAP_ENABLE_DEBUG
      if (!can_be_reversed_) {
        panic(argument_not_reversible(name_));
      }
#endif
      return index < values_reversed_.size() && values_reversed_[index];
    }

   private:
    enum class convert_status {
      ok,
      illegal_cast,
      out_of_range,
      not_multiple,
    };

    struct convert_error {
      convert_status status = convert_status::ok;
      std::string arg;
      std::string value;
      std::string type_name;
    };

    [[noreturn]] static void panic_for_error(const convert_error &err) {
      if (err.status == convert_status::out_of_range) {
        panic(argument_out_of_range(err.arg, err.value, err.type_name));
      }
      if (err.status == convert_status::not_multiple) {
        panic(argument_cannot_access_multiple_values(err.arg));
      }
      panic(argument_illegal_cast(err.arg, err.value, err.type_name));
    }

    bool convert_value(const std::string &value, const arg_type &arg_type, bool *result, convert_error *err) const {
      if (arg_type == arg_type::FLAG) {
        *result = true;
        return true;
      }
      std::string lower;
      lower.reserve(value.size());
      for (char c : value) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
      }
      if (lower == "true" || lower == "1") {
        *result = true;
        return true;
      }
      if (lower == "false" || lower == "0") {
        *result = false;
        return true;
      }
      err->status = convert_status::illegal_cast;
      err->arg = get_arg() + "=" + value;
      err->value = value;
      err->type_name = "bool";
      return false;
    }

#if CHAR_MIN < 0
    CAP_DEFINE_CONVERT_SIGNED(char, CHAR_MIN, CHAR_MAX);
#else
    CAP_DEFINE_CONVERT_UNSIGNED(char, CHAR_MAX);
#endif

    CAP_DEFINE_CONVERT_SIGNED(signed char, SCHAR_MIN, SCHAR_MAX);

    CAP_DEFINE_CONVERT_SIGNED(short, SHRT_MIN, SHRT_MAX);

    CAP_DEFINE_CONVERT_SIGNED(int, INT_MIN, INT_MAX);

    CAP_DEFINE_CONVERT_SIGNED(long, LONG_MIN, LONG_MAX);

    CAP_DEFINE_CONVERT_SIGNED(long long, LLONG_MIN, LLONG_MAX);

    CAP_DEFINE_CONVERT_UNSIGNED(unsigned char, UCHAR_MAX);

    CAP_DEFINE_CONVERT_UNSIGNED(unsigned short, USHRT_MAX);

    CAP_DEFINE_CONVERT_UNSIGNED(unsigned int, UINT_MAX);

    CAP_DEFINE_CONVERT_UNSIGNED(unsigned long, ULONG_MAX);

    CAP_DEFINE_CONVERT_UNSIGNED(unsigned long long, ULLONG_MAX);

    CAP_DEFINE_CONVERT_FLOAT_POINT(float, std::strtof);

    CAP_DEFINE_CONVERT_FLOAT_POINT(double, std::strtod);

    CAP_DEFINE_CONVERT_FLOAT_POINT(long double, std::strtold);

    bool convert(std::string *result, convert_error *err) const {
      (void) err;
      if (arg_type_ == arg_type::FLAG) {
        *result = "true";
        return true;
      }
      *result = values_.back();
      return true;
    }

    bool convert(std::vector<std::string> *list, convert_error *err) const {
      if (!check_multiple(err)) {
        return false;
      }
      if (arg_type_ == arg_type::FLAG) {
        *list = std::vector<std::string>((size_t) occurs_, "true");
      } else {
        *list = values_;
      }
      return true;
    }

    bool convert(bool *result, convert_error *err) const {
      if (arg_type_ == arg_type::FLAG) {
        *result = true;
        return true;
      }
      return convert_value(values_.back(), arg_type_, result, err);
    }

    bool convert(std::vector<bool> *list, convert_error *err) const {
      if (!check_multiple(err)) {
        return false;
      }
      list->clear();
      list->reserve(arg_type_ == arg_type::FLAG ? (size_t) occurs_ : values_.size());
      if (arg_type_ == arg_type::FLAG) {
        for (uint64_t i = 0; i < occurs_; ++i) {
          list->push_back(true);
        }
        return true;
      }
      for (const auto &value : values_) {
        bool v = false;
        if (!convert_value(value, arg_type_, &v, err)) {
          return false;
        }
        list->push_back(v);
      }
      return true;
    }

    CAP_DEFINE_CONVERT(char);

    CAP_DEFINE_CONVERT(signed char);

    CAP_DEFINE_CONVERT(short);

    CAP_DEFINE_CONVERT(int);

    CAP_DEFINE_CONVERT(long);

    CAP_DEFINE_CONVERT(long long);

    CAP_DEFINE_CONVERT(float);

    CAP_DEFINE_CONVERT(double);

    CAP_DEFINE_CONVERT(long double);

    CAP_DEFINE_CONVERT(unsigned char);

    CAP_DEFINE_CONVERT(unsigned short);

    CAP_DEFINE_CONVERT(unsigned int);

    CAP_DEFINE_CONVERT(unsigned long);

    CAP_DEFINE_CONVERT(unsigned long long);

    bool check_multiple(convert_error *err) const {
      if (!allow_multiple_) {
        err->status = convert_status::not_multiple;
        err->arg = name_;
        return false;
      }
      return true;
    }

    std::string get_arg() const {
      if (is_long()) {
        return "--" + long_;
      } else if (is_short()) {
        std::string arg_short = "-";
        arg_short.push_back(short_);
        return arg_short;
      } else if (!value_name_.empty()) {
        return value_name_;
      } else {
        return name_;
      }
    }

    // Name of this argument.
    std::string name_;

    // Argument long.
    std::string long_;

    // Argument short.
    char short_ = 0;

    // Value name of this argument.
    std::string value_name_;

    // Type of this argument.
    arg_type arg_type_ = arg_type::OPTION;

    // How many times this argument appears.
    uint64_t occurs_ = 0;

    // Indicates whether this argument allow multiple values.
    bool allow_multiple_ = false;

    // Indicates whether this argument can be reversed.
    bool can_be_reversed_ = false;

    // Per-occurrence reversal state, aligned index-for-index with values_ (values_reversed_[i]
    // corresponds to values_[i]). Empty for flags (which cannot be reversed). The invariant
    // values_reversed_.size() == values_.size() holds for options at all times.
    std::vector<bool> values_reversed_;

    // Provided values of this argument.
    std::vector<std::string> values_;
  };

  class arg_matches {
    friend class parser;
    friend class app;
    friend class subcommand;

   public:
    // Returns `true` if subcommand is used when running the program.
    bool is_subcommand() const {
      return !subcommand_.empty();
    }

    // Returns `true` if a specific subcommand is used when running the program.
    bool is_subcommand(const std::string &command_name) const {
      return subcommand_ == command_name;
    }

    // Returns the subcommand that was used when running the program, returns an empty string if subcommand is not used.
    std::string subcommand() const {
      return subcommand_;
    }

    // Returns `true` if the argument has a value after parsing: either provided on the command line
    // or supplied via default_value(). Use `occurrences_of() > 0` to detect a user-provided value
    // specifically.
    bool is_present(const std::string &arg_name) const {
      check_arg_name(arg_name);
      return args_.find(arg_name) != args_.end();
    }

    // Returns the number of times this argument was provided when running the program, returns 0 if this argument was
    // not provided at all.
    uint64_t occurrences_of(const std::string &arg_name) const {
      check_arg_name(arg_name);
      auto it = args_.find(arg_name);
      if (it == args_.end()) {
        return 0;
      }

      return it->second.occurs_;
    }

    // Returns the value of the argument when running the program, returns an empty string if this argument was not
    // provided at all.
    // Note:
    // 1. if this argument allows multiple values and was provided multiple times, only last provided value will be
    // returned.
    // 2. if this argument is a flag, the returned value will be empty string or `true`.
    std::string value_of(const std::string &arg_name) const {
      check_arg_name(arg_name);
      auto it = args_.find(arg_name);
      if (it == args_.end()) {
        return "";
      } else if (it->second.arg_type_ == arg_type::FLAG) {
        return "true";
      }
      return it->second.values_.back();
    }

    // Returns all values of the argument when running the program, returns an empty vector if this argument was not
    // provided at all.
    // Note:
    // 1. if this argument is a flag, a vector of `true`s will be returned, the size of the vector is the number of
    // times this argument was provided.
    // 2. if this argument does not allow multiple values, an exception will be raised.
    // Never call this function on an argument which does not allow multiple values!
    std::vector<std::string> values_of(const std::string &arg_name) const {
      check_arg_name(arg_name);
      auto it = args_.find(arg_name);
      if (it == args_.end()) {
        return {};
      }
      if (!it->second.allow_multiple_) {
        panic(argument_cannot_access_multiple_values(arg_name));
      }
      if (it->second.arg_type_ == arg_type::FLAG) {
        return {(size_t) it->second.occurs_, "true"};
      }
      return it->second.values_;
    }

    // Returns the per-occurrence reversal state of the argument, aligned index-for-index with
    // values_of(arg_name): reversed_of(name)[i] tells whether values_of(name)[i] was reversed with
    // `!`. Returns an empty vector if the argument was not provided.
    std::vector<bool> reversed_of(const std::string &arg_name) const {
      check_arg_name(arg_name);
      auto it = args_.find(arg_name);
      if (it == args_.end()) {
        return {};
      }
#ifdef CAP_ENABLE_DEBUG
      if (!it->second.can_be_reversed_) {
        panic(argument_not_reversible(arg_name));
      }
#endif
      return it->second.values_reversed_;
    }

    // Returns a reference to the `matched_arg` object which can be converted into other types afterwards.
    const matched_arg &operator[](const std::string &arg_name) const {
      check_arg_name(arg_name);
      auto it = args_.find(arg_name);
      if (it == args_.end()) {
        panic(access_absent_argument(arg_name));
      }
      return it->second;
    }

    // Returns the name of all present arguments (including options with default values but no subcommand).
    std::unordered_set<std::string> arg_list() const {
      std::unordered_set<std::string> keys;
      keys.reserve(args_.size());
      for (const auto &item : args_) {
        keys.insert(item.first);
      }
      return keys;
    }

    // Returns the name of all matched arguments (not including the subcommand or options with default values), and
    // preserve the order of the arguments.
    std::vector<std::string> matched_sequence() const {
      return sequence_;
    }

   private:
    std::string get_arg(const std::string &arg_name) const {
      const auto it = args_.find(arg_name);
      if (it != args_.end()) {
        return it->second.get_arg();
      }
      return "";
    }

#ifdef CAP_ENABLE_DEBUG
    // All legal argument names in app and all subcommands, including flags, options, positionals.
    std::shared_ptr<std::unordered_set<std::string>> arg_names_;
    // This check is meant to prevent accessing an undefined argument, make it easier to notice when typing a wrong
    // argument name.
    void check_arg_name(const std::string &arg_name) const {
      if (arg_names_ == nullptr || arg_names_->find(arg_name) == arg_names_->end()) {
        panic(access_undefined_argument(arg_name));
      }
    }
#else
    static void check_arg_name(const std::string &arg_name) {
      (void) arg_name;
    }
#endif

    // Program subcommand, empty if not used.
    std::string subcommand_;

    // Args provided in the command line.
    std::unordered_map<std::string, matched_arg> args_;

    std::vector<std::string> sequence_;
  };

#undef CAP_DEFINE_CONVERT_SIGNED
#undef CAP_DEFINE_CONVERT_UNSIGNED
#undef CAP_DEFINE_CONVERT_FLOAT_POINT
#undef CAP_DEFINE_CONVERT

  /********** matches.hpp **********/

  /********** parser.hpp **********/

  // Keep track of whether any flag/option uses argument short, the longest length of argument longs and value names.
  // This information is used to format help text.
  class parser_statistics {
   public:
    parser_statistics() = default;

    bool show_flags = false;
    size_t max_flag_align = 0;

    bool show_options = false;
    bool show_optional_options = false;
    size_t max_option_align = 0;
    std::vector<std::string> required_options;

    size_t max_positional_align = 0;
  };

  class parser {
    friend class app;
    friend class app_builder;
    friend class subcommand;
    friend class subcommand_builder;

   private:
    parser() = default;

    std::string join_args(const std::unordered_set<std::string> &arg_names, const std::string &delim) {
      std::string delimited_args;
      if (arg_names.empty()) {
        return delimited_args;
      }

      // sort these arguments to keep consistent in error messages.
      std::set<std::string> sorted_names(arg_names.begin(), arg_names.end());

      auto it = sorted_names.begin();
      delimited_args += get_arg_by_name(*it++);

      for (; it != sorted_names.end(); ++it) {
        delimited_args += delim + get_arg_by_name(*it);
      }

      return delimited_args;
    }

    template<class T>
    std::string fetch_value_or_panic(const T &arg_short_or_long) {
      if (idx_ >= args_->size()) {
        panic(argument_value_not_provided(arg_short_or_long));
      }
      return args_->at(idx_++);
    }

    std::string get_name_by_long(const std::string &arg_long) {
      const auto arg_it = existing_arg_longs_.find(arg_long);
      if (arg_it == existing_arg_longs_.end()) {
        panic(unknown_argument(arg_long));
      }
      return arg_it->second;
    }

    std::string get_arg_by_name(const std::string &arg_name) {
      const auto flag = find_flag(arg_name);
      if (flag != flags_.end()) {
        if (!flag->long_.empty()) {
          std::string arg_long = "--";
          arg_long += flag->long_;
          return arg_long;
        } else if (flag->short_ != 0) {
          std::string arg_short = "-";
          arg_short.push_back(flag->short_);
          return arg_short;
        } else {
          return arg_name;
        }
      }

      const auto option = find_option(arg_name);
      if (option != options_.end()) {
        if (!option->long_.empty()) {
          std::string arg_long = "--";
          arg_long += option->long_;
          return arg_long;
        } else if (option->short_ != 0) {
          std::string arg_short = "-";
          arg_short.push_back(option->short_);
          return arg_short;
        } else {
          return arg_name;
        }
      }

      for (const auto &positional : positionals_) {
        if (positional.name_ == arg_name) {
          return positional.value_name_;
        }
      }

      // Argument name not found.
      return arg_name;
    }

    void update_present_rules(const arg_base &arg) {
      must_present_.insert(arg.requires_all_.begin(), arg.requires_all_.end());

      for (const auto &conflict_arg : arg.conflict_list_) {
        must_not_present_.insert({conflict_arg, arg.name_});
      }

      if (!arg.requires_any_.empty()) {
        must_present_at_least_one_.insert({arg.name_, arg.requires_any_});
      }
    }

    void check_present_rules() {
      for (const auto &matched : matched_args_.args_) {
        const std::string &arg_name = matched.first;
        const matched_arg &this_arg = matched.second;

        const auto conflict_it = must_not_present_.find(arg_name);
        // This argument conflicts with another.
        if (conflict_it != must_not_present_.end()) {
          panic(arguments_conflict(this_arg.get_arg(), matched_args_.get_arg(conflict_it->second)));
        }

        must_present_.erase(arg_name);
        for (auto set_it = must_present_at_least_one_.begin(); set_it != must_present_at_least_one_.end();) {
          if (set_it->second.find(arg_name) != set_it->second.end()) {
            set_it = must_present_at_least_one_.erase(set_it);
          } else {
            ++set_it;
          }
        }
      }

      if (!must_present_.empty()) {
        panic(argument_required_but_not_provided(join_args(must_present_, ", ")));
      }

      if (!must_present_at_least_one_.empty()) {
        const auto it = must_present_at_least_one_.begin();
        panic(required_at_least_one_but_none_provided(join_args(it->second, ", "), get_arg_by_name(it->first)));
      }

      for (const auto &rule : must_present_if_none_) {
        if (!matched_args_.is_present(rule.first)) {
          bool none_provided = true;
          for (const auto &arg : rule.second) {
            if (matched_args_.is_present(arg)) {
              none_provided = false;
              break;
            }
          }
          if (none_provided) {
            panic(argument_required_but_not_provided(get_arg_by_name(rule.first)));
          }
        }
      }

      for (const auto &rule : must_present_if_not_all_) {
        if (!matched_args_.is_present(rule.first)) {
          bool all_provided = true;
          for (const auto &arg : rule.second) {
            if (!matched_args_.is_present(arg)) {
              all_provided = false;
              break;
            }
          }
          if (!all_provided) {
            panic(argument_required_but_not_provided(get_arg_by_name(rule.first)));
          }
        }
      }
    }

    // Non-destructive variant of check_present_rules used on the subcommand path: it evaluates this
    // (the app) parser's rule sets against an externally reconciled arg_matches, so app-level args
    // provided before the subcommand (and globals merged back from after it) are accounted for. A
    // default-only record (occurs_ == 0) counts as absent so a default cannot satisfy `required`.
    void reconcile_present_rules(const arg_matches &reconciled) {
      auto present = [&reconciled](const std::string &name) {
        const auto it = reconciled.args_.find(name);
        return it != reconciled.args_.end() && it->second.occurs_ != 0;
      };

      std::unordered_set<std::string> required = must_present_;
      auto at_least_one = must_present_at_least_one_;
      for (const auto &matched : reconciled.args_) {
        if (matched.second.occurs_ == 0) {
          continue;
        }
        const std::string &arg_name = matched.first;

        const auto conflict_it = must_not_present_.find(arg_name);
        if (conflict_it != must_not_present_.end() && present(conflict_it->second)) {
          panic(arguments_conflict(matched.second.get_arg(), reconciled.get_arg(conflict_it->second)));
        }

        required.erase(arg_name);
        for (auto set_it = at_least_one.begin(); set_it != at_least_one.end();) {
          if (set_it->second.find(arg_name) != set_it->second.end()) {
            set_it = at_least_one.erase(set_it);
          } else {
            ++set_it;
          }
        }
      }

      if (!required.empty()) {
        panic(argument_required_but_not_provided(join_args(required, ", ")));
      }

      if (!at_least_one.empty()) {
        const auto it = at_least_one.begin();
        panic(required_at_least_one_but_none_provided(join_args(it->second, ", "), get_arg_by_name(it->first)));
      }

      for (const auto &rule : must_present_if_none_) {
        if (!present(rule.first)) {
          bool none_provided = true;
          for (const auto &arg : rule.second) {
            if (present(arg)) {
              none_provided = false;
              break;
            }
          }
          if (none_provided) {
            panic(argument_required_but_not_provided(get_arg_by_name(rule.first)));
          }
        }
      }

      for (const auto &rule : must_present_if_not_all_) {
        if (!present(rule.first)) {
          bool all_provided = true;
          for (const auto &arg : rule.second) {
            if (!present(arg)) {
              all_provided = false;
              break;
            }
          }
          if (!all_provided) {
            panic(argument_required_but_not_provided(get_arg_by_name(rule.first)));
          }
        }
      }
    }

    template<class T>
    void check_option_value(const std::string &arg_name, T arg_short_or_long, std::string *arg_value) {
      const auto option = find_option(arg_name);
      if (option != options_.end()) {
        const std::vector<std::string> &valid_values = option->possible_values_;
        if (valid_values.empty()) {
          return;
        }
        // Not a valid value.
        if (!is_one_of(arg_value, valid_values, option->case_insensitive_)) {
          panic(invalid_option_value(arg_short_or_long, *arg_value, join(valid_values, ", ")));
        }
      }
    }

    void check_positional_value(size_t index, std::string *arg_value) {
      const std::vector<std::string> &valid_values = positionals_[index].possible_values_;
      if (valid_values.empty()) {
        return;
      }

      // Not a valid value.
      if (!is_one_of(arg_value, valid_values, positionals_[index].case_insensitive_)) {
        std::string arg_name;
        if (positionals_[index].value_name_.empty()) {
          arg_name = positionals_[index].name_;
        } else {
          arg_name = positionals_[index].value_name_;
        }
        panic(invalid_positional_argument_value(arg_name, *arg_value, join(valid_values, ", ")));
      }
    }

    // Parse a collection of short arguments, flags or options.
    int parse_short_args(const std::string &short_args) {
      size_t num_of_args = short_args.size();
      for (size_t i = 0; i < num_of_args; ++i) {
        char arg_short = short_args[i];
        const auto arg_it = existing_arg_shorts_.find(arg_short);
        if (arg_it == existing_arg_shorts_.end()) {
          panic(unknown_argument(arg_short));
        }

        std::string arg_name = arg_it->second;
        std::string arg_value;

        auto prev_record = matched_args_.args_.find(arg_name);
        // This argument already existed, reuse the previous record.
        if (prev_record != matched_args_.args_.end()) {
          // Check if this argument allows multiple values.
          if (!prev_record->second.allow_multiple_) {
            // Argument is provided multiple times but not allowed.
            panic(argument_provided_multiple_times(arg_short));
          }

          prev_record->second.occurs_++;
          if (prev_record->second.short_ == 0) {
            prev_record->second.short_ = arg_short;
          }
          // If this argument is not a flag, store its value to the record.
          if (prev_record->second.arg_type_ != arg_type::FLAG) {
            // Honor a pending `!` on this repeat occurrence so the marker is consumed here (and not
            // leaked into the next argument), recording reversal per occurrence.
            bool reversed_this = false;
            if (arg_reversed_) {
              if (prev_record->second.can_be_reversed_) {
                reversed_this = true;
                arg_reversed_ = false;
              } else {
                panic(argument_cannot_be_reversed(arg_short));
              }
            }
            // This argument is the last of the collection, get argument value from the next arg.
            if (i == num_of_args - 1) {
              arg_value = fetch_value_or_panic(arg_short);
            } else {
              arg_value = short_args.substr(i + 1);
            }
            check_option_value(arg_name, arg_short, &arg_value);
            prev_record->second.values_.push_back(arg_value);
            prev_record->second.values_reversed_.push_back(reversed_this);
            matched_args_.sequence_.push_back(arg_name);
            return 0;
          }

          // Flags cannot be reversed; a pending `!` here is an error rather than a silent leak.
          if (arg_reversed_) {
            panic(argument_cannot_be_reversed(arg_short));
          }
          matched_args_.sequence_.push_back(arg_name);
          continue;
        }
        // This argument does not exist yet, create a new record.
        matched_arg matched = matched_arg();
        matched.name_ = arg_name;
        matched.short_ = arg_short;
        matched.occurs_ = 1;

        const auto option = find_option(arg_name);
        // This argument is an option.
        if (option != options_.end()) {
          matched.arg_type_ = arg_type::OPTION;
          matched.allow_multiple_ = option->allow_multiple_;
          matched.can_be_reversed_ = option->can_be_reversed_;
          bool reversed_this = false;
          if (arg_reversed_) {
            if (option->can_be_reversed_) {
              reversed_this = true;
              arg_reversed_ = false;
            } else {
              panic(argument_cannot_be_reversed(arg_short));
            }
          }
          // This argument is the last of the collection, get argument value from the next arg.
          if (i == num_of_args - 1) {
            arg_value = fetch_value_or_panic(arg_short);
          } else {
            arg_value = short_args.substr(i + 1);
          }
          check_option_value(arg_name, arg_short, &arg_value);
          matched.values_.push_back(arg_value);
          matched.values_reversed_.push_back(reversed_this);
          matched_args_.args_.insert({arg_name, matched});
          matched_args_.sequence_.push_back(arg_name);
          update_present_rules(*option);
          return 0;
        }

        // Flag argument cannot be reversed.
        if (arg_reversed_) {
          panic(argument_cannot_be_reversed(arg_short));
        }
        const auto flag = find_flag(arg_name);
        // This argument is a flag.
        if (flag != flags_.end()) {
          matched.arg_type_ = arg_type::FLAG;
          matched.allow_multiple_ = flag->allow_multiple_;
          // flag does not need a value, because its value is always `true`.
          matched.values_ = {};
          matched_args_.args_.insert({arg_name, matched});
          matched_args_.sequence_.push_back(arg_name);
          update_present_rules(*flag);
          if (capture_help_flag_ && arg_short == 'h') {
            // Stop parsing and return.
            return detail::kCodeForHelp;
          } else if (capture_version_flag_ && arg_short == 'V') {
            // Stop parsing and return.
            return detail::kCodeForVersion;
          }
        }
      }
      return 0;
    }

    int parse_long_arg(const std::string &arg) {
      std::string arg_long;
      std::string arg_name;
      std::string arg_value;

      // Assigned in both branches below before it is read.
      decltype(options_.end()) option;

      const auto equal_sign_pos = arg.find('=');
      // Found equal sign, extract name and value
      if (equal_sign_pos != std::string::npos) {
        arg_long = arg.substr(0, equal_sign_pos);
        arg_name = get_name_by_long(arg_long);
        arg_value = arg.substr(equal_sign_pos + 1);
        check_option_value(arg_name, arg_long, &arg_value);
        option = find_option(arg_name);
        // No equal sign used.
      } else {
        arg_long = arg;
        arg_name = get_name_by_long(arg_long);
        option = find_option(arg_name);
        if (option != options_.end()) {
          // This argument requires to use an equal sign (`=`) to specify a value.
          if (option->requires_equal_sign_) {
            panic(argument_requires_equal_sign_but_not_found(arg_long));
          }
          arg_value = fetch_value_or_panic(arg_long);
          check_option_value(arg_name, arg_long, &arg_value);
        }
      }

      auto prev_record = matched_args_.args_.find(arg_name);
      // This argument already existed, reuse the previous record.
      if (prev_record != matched_args_.args_.end()) {
        // This argument allows multiple values.
        if (prev_record->second.allow_multiple_) {
          // A flag takes no value; reject `--flag=value` on repeat occurrences too (the first
          // occurrence is rejected on the new-record path below).
          if (prev_record->second.arg_type_ == arg_type::FLAG && equal_sign_pos != std::string::npos) {
            panic(flag_cannot_have_value(arg_long));
          }
          // If this argument is not a flag, store its value to the record.
          if (prev_record->second.arg_type_ != arg_type::FLAG) {
            // Honor a pending `!` on this repeat occurrence so the marker is consumed here (and not
            // leaked into the next argument), recording reversal per occurrence.
            bool reversed_this = false;
            if (arg_reversed_) {
              if (prev_record->second.can_be_reversed_) {
                reversed_this = true;
                arg_reversed_ = false;
              } else {
                panic(argument_cannot_be_reversed(arg_long));
              }
            }
            prev_record->second.values_.push_back(arg_value);
            prev_record->second.values_reversed_.push_back(reversed_this);
          } else if (arg_reversed_) {
            // Flags cannot be reversed; a pending `!` here is an error rather than a silent leak.
            panic(argument_cannot_be_reversed(arg_long));
          }
          prev_record->second.occurs_++;
          if (prev_record->second.long_.empty()) {
            prev_record->second.long_ = arg_long;
          }
          matched_args_.sequence_.push_back(arg_name);
          return 0;
        } else {
          // Argument is provided multiple times but not allowed.
          panic(argument_provided_multiple_times(arg_long));
        }
      }

      // This argument does not exist yet, create a new record.
      matched_arg matched = matched_arg();
      matched.name_ = arg_name;
      matched.long_ = arg_long;
      matched.occurs_ = 1;

      // This argument is an option.
      if (option != options_.end()) {
        matched.arg_type_ = arg_type::OPTION;
        matched.allow_multiple_ = option->allow_multiple_;
        matched.can_be_reversed_ = option->can_be_reversed_;
        bool reversed_this = false;
        if (arg_reversed_) {
          if (option->can_be_reversed_) {
            reversed_this = true;
            arg_reversed_ = false;
          } else {
            panic(argument_cannot_be_reversed(arg_long));
          }
        }
        matched.values_.push_back(arg_value);
        matched.values_reversed_.push_back(reversed_this);
        matched_args_.args_.insert({arg_name, matched});
        matched_args_.sequence_.push_back(arg_name);
        update_present_rules(*option);
        return 0;
      }

      // Flag argument cannot be reversed.
      if (arg_reversed_) {
        panic(argument_cannot_be_reversed(arg_long));
      }

      const auto flag = find_flag(arg_name);
      // This argument is a flag.
      if (flag != flags_.end()) {
        // A flag is boolean and takes no value; reject `--flag=value`.
        if (equal_sign_pos != std::string::npos) {
          panic(flag_cannot_have_value(arg_long));
        }
        matched.arg_type_ = arg_type::FLAG;
        matched.allow_multiple_ = flag->allow_multiple_;
        // flag does not need a value, because its value is always `true`.
        matched.values_ = {};
        matched_args_.args_.insert({arg_name, matched});
        matched_args_.sequence_.push_back(arg_name);
        update_present_rules(*flag);
        if (capture_help_flag_ && arg_long == "help") {
          return detail::kCodeForHelp;
        } else if (capture_version_flag_ && arg_long == "version") {
          return detail::kCodeForVersion;
        } else {
          return 0;
        }
      }

      return -1;
    }

    // Parse one positional argument.
    int parse_positional(std::string *arg_value) {
      if (arg_reversed_) {
        panic(positional_cannot_be_reversed(*arg_value));
      }
      check_positional_value(positional_idx_, arg_value);

      const positional &positional = positionals_[positional_idx_];
      std::string arg_name = positional.name_;
      auto prev_record = matched_args_.args_.find(arg_name);
      // This argument already existed, reuse the previous record.
      if (prev_record != matched_args_.args_.end()) {
        // The last positional argument allows multiple values.
        if (positional_idx_ == positionals_.size() - 1 && prev_record->second.allow_multiple_) {
          matched_args_.sequence_.push_back(arg_name);
          prev_record->second.values_.push_back(*arg_value);
          prev_record->second.values_reversed_.push_back(false);
          prev_record->second.occurs_++;
          return 0;
        } else {
          // Argument is not allowed to present multiple times.
          panic(unexpected_positional_argument(*arg_value));
        }
      }

      // This positional argument does not exist yet, create a new record.
      matched_arg matched = matched_arg();
      matched.name_ = arg_name;
      matched.value_name_ = positional.value_name_;
      matched.occurs_ = 1;
      matched.arg_type_ = arg_type::POSITIONAL;
      matched.allow_multiple_ = positional.allow_multiple_;
      matched.values_.push_back(*arg_value);
      matched.values_reversed_.push_back(false);
      matched_args_.args_.insert({arg_name, matched});
      matched_args_.sequence_.push_back(arg_name);
      update_present_rules(positional);

      // Advance the positional argument index if it's not the last.
      if (positional_idx_ < positionals_.size() - 1) {
        positional_idx_++;
      }
      return 0;
    }

    void append_default_options() {
      append_default_options_into(&matched_args_);
    }

    // Carry this (app) parser's matched args into `dst` on the subcommand path. Globals are handled
    // separately by merge_global_args, so they are skipped here; default-only records (occurs_ == 0)
    // were never user-supplied and must not be carried. Existing entries in `dst` are never
    // overwritten, preserving the subcommand's own arguments.
    void carry_app_args_into(arg_matches *dst, const std::unordered_set<std::string> &globals) const {
      // Drive the carry from the ordered sequence_ (not the unordered args_ map) so the carried
      // app-level args keep their command-line order in dst->matched_sequence(); collect them as a
      // prefix and splice once at the front, ahead of the subcommand's own matched args.
      std::vector<std::string> prefix;
      for (const auto &name : matched_args_.sequence_) {
        const auto it = matched_args_.args_.find(name);
        if (it == matched_args_.args_.end() || it->second.occurs_ == 0 || globals.find(name) != globals.end()) {
          continue;
        }
        if (dst->args_.find(name) == dst->args_.end()) {
          dst->args_.insert(*it);
          prefix.push_back(name);
        }
      }
      dst->sequence_.insert(dst->sequence_.begin(), prefix.begin(), prefix.end());
    }

    // Fold this parser's defaulted options into `dst` for any option still absent.
    void append_default_options_into(arg_matches *dst) const {
      for (const auto &opt : options_) {
        if (opt.has_default_ && dst->args_.find(opt.name_) == dst->args_.end()) {
          matched_arg matched = matched_arg();
          matched.name_ = opt.name_;
          matched.occurs_ = 0;
          matched.arg_type_ = arg_type::OPTION;
          matched.value_name_ = opt.value_name_;
          matched.allow_multiple_ = opt.allow_multiple_;
          matched.can_be_reversed_ = opt.can_be_reversed_;
          matched.values_.push_back(opt.default_value_);
          matched.values_reversed_.push_back(false);
          dst->args_.insert({opt.name_, matched});
        }
      }
    }

    arg_matches parse(const std::shared_ptr<std::unordered_set<std::string>> &all_args, bool defer_rules = false) {
      size_t num_of_args = args_->size();
      matched_args_ = arg_matches();
      pending_subcommand_.clear();
      arg_reversed_ = false;
      positional_consumed_ = false;
      positional_idx_ = 0;
      // Restore validation state mutated by a previous parse() so the parser can be reused: re-seed
      // must_present_ from the build-time required() baseline (it is drained during parse) and clear
      // the parse-only conflict / requires-any sets. The required-unless sets are read-only here.
      must_present_ = required_baseline_;
      must_present_at_least_one_.clear();
      must_not_present_.clear();

#ifdef CAP_ENABLE_DEBUG
      matched_args_.arg_names_ = all_args;
#else
      (void) all_args;
#endif

      int ret_code = 0;
      bool options_ended = false;
      while (idx_ < num_of_args) {
        std::string arg = args_->at(idx_++);

        // Once `--` is seen, all remaining tokens are positional arguments.
        if (options_ended) {
          if (positional_idx_ >= positionals_.size()) {
            panic(unexpected_positional_argument(arg));
          } else {
            ret_code = parse_positional(&arg);
          }
          if (ret_code != 0) {
            break;
          }
          continue;
        }

        // `--` marks the end of options; subsequent tokens are positionals.
        if (arg == "--") {
          options_ended = true;
          continue;
        }

        // Reverse mark `!`: toggles the pending reversal of the next option, matching the recursive
        // negation of POSIX `find`/`test` (so `! !` cancels out). A token that merely starts with `!`
        // (e.g. `!!`, `!x`) is not a marker and falls through to be treated as a value/positional.
        if (arg == "!") {
          arg_reversed_ = !arg_reversed_;
          continue;
        }

        // This is a flag or option argument.
        if (!arg.empty() && arg[0] == '-') {
          size_t arg_length = arg.size();

          // An allow_hyphen_values positional that is currently expected claims this `-` token as its
          // value, unless the token names a known option (so real options and typo detection still work).
          if (arg_length >= 2 && !arg_reversed_ && positional_idx_ < positionals_.size()
              && positionals_[positional_idx_].allow_hyphen_values_ && !is_known_option_token(arg)) {
            ret_code = parse_positional(&arg);
            // Found a single '-', should panic here.
          } else if (arg_length < 2) {
            panic(unknown_argument(arg));
            // Argument long found.
          } else if (arg[1] == '-') {
            ret_code = parse_long_arg(arg.substr(2));
            // Argument short found.
          } else {
            ret_code = parse_short_args(arg.substr(1));
          }
          // This should be a positional argument.
        } else {
          // A bare token names the subcommand only while the subcommand window is open: that is,
          // before any app-level positional has been consumed. Once a positional is taken, later bare
          // tokens are further positionals, never a subcommand.
          if (!positional_consumed_ && subcommand_names_ != nullptr
              && subcommand_names_->find(arg) != subcommand_names_->end()) {
            if (arg_reversed_) {
              panic(positional_cannot_be_reversed(arg));
            }
            pending_subcommand_ = arg;
            ret_code = detail::kCodeForSubcommand;
            break;
          }
          // Too many positional argument provided.
          if (positional_idx_ >= positionals_.size()) {
            panic(unexpected_positional_argument(arg));
          } else {
            positional_consumed_ = true;
            ret_code = parse_positional(&arg);
          }
        }
        if (ret_code != 0) {
          break;
        }
      }

      if (defer_rules || ret_code == detail::kCodeForHelp || ret_code == detail::kCodeForVersion
          || ret_code == detail::kCodeForSubcommand) {
        return matched_args_;
      }
      check_present_rules();
      append_default_options();
      return matched_args_;
    }

    void update_arg_rules(const arg_base &arg) {
      if (arg.required_) {
        must_present_.insert(arg.name_);
        required_baseline_.insert(arg.name_);
      }

      if (!arg.required_unless_any_.empty()) {
        must_present_if_none_.insert({arg.name_, arg.required_unless_any_});
      }

      if (!arg.required_unless_all_.empty()) {
        must_present_if_not_all_.insert({arg.name_, arg.required_unless_all_});
      }
    }

    void add_flag(const flag &flag, bool register_rules = true) {
      debug_assert(flag);
      pending_to_verify(flag);
      if (register_rules) {
        update_arg_rules(flag);
      }
      flags_.push_back(flag);
    }

    void add_option(const option &option, bool register_rules = true) {
      debug_assert(option);
      pending_to_verify(option);
      if (register_rules) {
        update_arg_rules(option);
      }
      options_.push_back(option);
    }

    void add_positional(const positional &positional) {
      debug_assert(positional);
      pending_to_verify(positional);
      update_arg_rules(positional);
      positionals_.push_back(positional);
    }

    std::vector<flag>::iterator find_flag(const std::string &flag_name) {
      for (auto it = flags_.begin(); it != flags_.end(); ++it) {
        if (it->name_ == flag_name) {
          return it;
        }
      }
      return flags_.end();
    }

    std::vector<option>::iterator find_option(const std::string &flag_name) {
      for (auto it = options_.begin(); it != options_.end(); ++it) {
        if (it->name_ == flag_name) {
          return it;
        }
      }
      return options_.end();
    }

    void collect_statistics() {
      // This function already got called once, just return;
      if (statistics_collected_) {
        return;
      }

      statistics_ = parser_statistics();

      for (const auto &flag : flags_) {
        if (!flag.is_hidden_) {
          statistics_.show_flags = true;
          // |FLAGS:
          // |    -a, --all    some help text about this flag
          size_t flag_align = aligned_short_and_long(flag).size() + 4 /* indent between argument and help */;
          statistics_.max_flag_align = (std::max) (statistics_.max_flag_align, flag_align);
        }
      }

      for (const auto &option : options_) {
        std::string value_name;
        if (option.value_name_.empty()) {
          value_name = "arg";
        } else {
          value_name = option.value_name_;
        }

        if (option.required_) {
          std::string arg;
          if (!option.long_.empty()) {
            arg = "--" + option.long_ + " <" + value_name + ">";
          } else {
            arg = "-" + std::string(1, option.short_) + " <" + value_name + ">";
          }
          statistics_.required_options.push_back(arg);
        }

        if (!option.is_hidden_) {
          statistics_.show_options = true;
          if (!option.required_) {
            statistics_.show_optional_options = true;
          }
          // |OPTIONS:
          // |    -a, --all <value_name>    some help text about this option
          size_t option_align = aligned_short_and_long(option).size() + 3 /* for ` <>` */ + value_name.size()
              + 4 /* indent between argument and help */;
          statistics_.max_option_align = (std::max) (statistics_.max_option_align, option_align);
        }
      }

      for (const auto &positional : positionals_) {
        size_t positional_align = 4 /* for 4 spaces indent */ + 2 /* for `<>` */ + positional.value_name_.size()
            + 4 /* indent between argument and help*/;
        if (positional.allow_multiple_) {
          positional_align += 4;
        }
        // |ARGS:
        // |    <value_name>    some help text about this positional argument
        statistics_.max_positional_align = (std::max) (statistics_.max_positional_align, positional_align);
      }

      statistics_collected_ = true;
    }

    static std::string aligned_short_and_long(const arg_base &base) {
      bool has_short = base.short_ != 0;
      bool has_long = !base.long_.empty();
      if (has_short && has_long) {
        return "    -" + std::string(1, base.short_) + ", --" + base.long_;
      } else if (has_short) {
        return "    -" + std::string(1, base.short_);
      } else if (has_long) {
        return "        --" + base.long_;
      }
      return "";
    }

    std::string create_flag_help(const flag &flag, const std::string &help, size_t align, bool use_color,
                                 bool start_help_at_newline) const {
      std::string arg_no_color = aligned_short_and_long(flag);
      std::string padding_in_middle;
      if (start_help_at_newline) {
        padding_in_middle = "\n" + std::string(align, ' ');
      } else {
        padding_in_middle = std::string(align - arg_no_color.size(), ' ');
      }

      std::string arg;
      if (use_color) {
        arg = detail::decorate(arg_no_color, detail::kRegularArgumentColor);
        if (flag.allow_multiple_) {
          arg = detail::decorate(arg, detail::kMultipleArgumentColor);
        }
      } else {
        arg = std::move(arg_no_color);
      }

      arg += padding_in_middle + wrap_text(help, align, term_width_);

      return arg;
    }

    // Appends a "possible values: [...]" note on its own line when the argument restricts its
    // values, so the choices are documented automatically. Works for any value-taking argument.
    static std::string with_possible_values(const std::string &help, const arg_with_value &arg) {
      if (arg.possible_values_.empty()) {
        return help;
      }
      std::string text = help;
      if (!text.empty()) {
        text += "\n";
      }
      return text + "possible values: [" + join(arg.possible_values_, ", ") + "]";
    }

    // Augments option help with its possible values and default value, each on its own line, e.g.
    //     Output format.
    //     possible values: [text, csv, json]
    //     default: [text]
    static std::string augment_option_help(const std::string &help, const option &opt) {
      std::string text = with_possible_values(help, opt);
      if (opt.has_default_ && !opt.default_value_.empty()) {
        if (!text.empty()) {
          text += "\n";
        }
        text += "default: [" + opt.default_value_ + "]";
      }
      return text;
    }

    std::string create_option_help(const option &option, const std::string &help, size_t align, bool use_color,
                                   bool start_help_at_newline) const {
      std::string arg_no_color = aligned_short_and_long(option);
      if (option.value_name_.empty()) {
        arg_no_color += " <arg>";
      } else {
        arg_no_color += " <" + option.value_name_ + ">";
      }

      std::string padding_in_middle;
      if (start_help_at_newline) {
        padding_in_middle = "\n" + std::string(align, ' ');
      } else {
        padding_in_middle = std::string(align - arg_no_color.size(), ' ');
      }

      std::string arg;
      if (use_color) {
        if (option.required_) {
          arg = detail::decorate(arg_no_color, detail::kRequiredArgumentColor);
        } else {
          arg = detail::decorate(arg_no_color, detail::kRegularArgumentColor);
        }
        if (option.allow_multiple_) {
          arg = detail::decorate(arg, detail::kMultipleArgumentColor);
        }
      } else {
        arg = std::move(arg_no_color);
      }

      arg += padding_in_middle + wrap_text(augment_option_help(help, option), align, term_width_);

      return arg;
    }

    std::string create_positional_help(const positional &positional, const std::string &help, size_t align,
                                       bool use_color, bool start_help_at_newline) const {
      std::string arg_no_color = "    <" + positional.value_name_ + ">";
      if (positional.allow_multiple_) {
        arg_no_color += " ...";
      }

      std::string padding_in_middle;
      if (start_help_at_newline) {
        padding_in_middle = "\n" + std::string(align, ' ');
      } else {
        padding_in_middle = std::string(align - arg_no_color.size(), ' ');
      }

      std::string arg;
      if (use_color) {
        if (positional.required_) {
          arg = detail::decorate(arg_no_color, detail::kRequiredArgumentColor);
        } else {
          arg = detail::decorate(arg_no_color, detail::kRegularArgumentColor);
        }
        if (positional.allow_multiple_) {
          arg = detail::decorate(arg, detail::kMultipleArgumentColor);
        }
      } else {
        arg = std::move(arg_no_color);
      }

      arg += padding_in_middle + wrap_text(with_possible_values(help, positional), align, term_width_);

      return arg;
    }

    std::string create_help(bool use_color, bool use_long_help) {
      // sort flags and options.
      if (sort_args_) {
        std::sort(flags_.begin(), flags_.end());
        std::sort(options_.begin(), options_.end());
      }
      std::string help_text;

      size_t max_width = (std::min) (HELP_MAX_ALIGN_WIDTH, term_width_);

      // Create help text for flag arguments.
      if (!flags_.empty() && statistics_.show_flags) {
        if (use_color) {
          help_text += detail::decorate("\n\nFLAGS:", detail::kHelpTypeColor);
        } else {
          help_text += "\n\nFLAGS:";
        }

        size_t align = statistics_.max_flag_align;
        bool start_help_at_newline = false;
        // If flag short + long is too long, we should display the help message at the next line.
        if (use_long_help || align >= max_width) {
          start_help_at_newline = true;
          align = HELP_MIN_ALIGN_WIDTH;
        }

        // |FLAGS:
        // |    -a, --all    some help text about this flag
        bool first_flag = true;
        for (const auto &flag : flags_) {
          if (flag.is_hidden_) {
            continue;
          }

          if (start_help_at_newline) {
            if (first_flag) {
              help_text += "\n";
            } else {
              help_text += "\n\n";
            }
          } else {
            help_text += "\n";
          }
          if ((use_long_help && !flag.long_help_.empty()) || flag.help_.empty()) {
            help_text += create_flag_help(flag, flag.long_help_, align, use_color, start_help_at_newline);
          } else {
            help_text += create_flag_help(flag, flag.help_, align, use_color, start_help_at_newline);
          }
          first_flag = false;
        }
      }
      // Create help text for option arguments.
      if (!options_.empty() && statistics_.show_options) {
        if (use_color) {
          help_text += detail::decorate("\n\nOPTIONS:", detail::kHelpTypeColor);
        } else {
          help_text += "\n\nOPTIONS:";
        }
        size_t align = statistics_.max_option_align;
        bool start_help_at_newline = false;
        // If option short + long is too long, we should display the help message at the next line.
        if (use_long_help || align >= max_width) {
          start_help_at_newline = true;
          align = HELP_MIN_ALIGN_WIDTH;
        }
        // |OPTIONS:
        // |    -a, --all <value_name>    some help text about this option
        bool first_option = true;
        for (const auto &option : options_) {
          if (option.is_hidden_) {
            continue;
          }

          if (start_help_at_newline) {
            if (first_option) {
              help_text += "\n";
            } else {
              help_text += "\n\n";
            }
          } else {
            help_text += "\n";
          }
          if ((use_long_help && !option.long_help_.empty()) || option.help_.empty()) {
            help_text += create_option_help(option, option.long_help_, align, use_color, start_help_at_newline);
          } else {
            help_text += create_option_help(option, option.help_, align, use_color, start_help_at_newline);
          }
          first_option = false;
        }
      }

      // Create help text for positional arguments.
      if (!positionals_.empty()) {
        if (use_color) {
          help_text += detail::decorate("\n\nARGS:", detail::kHelpTypeColor);
        } else {
          help_text += "\n\nARGS:";
        }

        size_t align = statistics_.max_positional_align;
        bool start_help_at_newline = false;
        // If position argument value name is too long, we should display the help message at the next line.
        if (use_long_help || align >= max_width) {
          start_help_at_newline = true;
          align = HELP_MIN_ALIGN_WIDTH;
        }

        // |ARGS:
        // |    <value_name>    some help text about this positional argument
        bool first_positional = true;
        for (const auto &positional : positionals_) {
          if (start_help_at_newline) {
            if (first_positional) {
              help_text += "\n";
            } else {
              help_text += "\n\n";
            }
          } else {
            help_text += "\n";
          }
          if ((use_long_help && !positional.long_help_.empty()) || positional.help_.empty()) {
            help_text +=
                create_positional_help(positional, positional.long_help_, align, use_color, start_help_at_newline);
          } else {
            help_text += create_positional_help(positional, positional.help_, align, use_color, start_help_at_newline);
          }
          first_positional = false;
        }
      }
      return help_text;
    }

    // flag arguments of this program.
    std::vector<flag> flags_;

    // option arguments of this program.
    std::vector<option> options_;

    // positional arguments of this program.
    std::vector<positional> positionals_;
    // An index used to indicate how many positional arguments have been parsed.
    size_t positional_idx_ = 0;
    // Set once a bare token has been consumed as an app-level positional. After that the subcommand
    // window is closed: later bare tokens are further positionals, never a subcommand.
    bool positional_consumed_ = false;

    // Matched arguments of this program.
    arg_matches matched_args_;

    // The name of all arguments, including flags, options, positionals.
    std::unordered_set<std::string> existing_arg_names_;
    // Argument shorts for flags and options, <arg_short, arg_name>.
    std::unordered_map<char, std::string> existing_arg_shorts_;
    // Argument longs for flags and options, <arg_long, arg_name>.
    std::unordered_map<std::string, std::string> existing_arg_longs_;

    // Arguments that are required.
    std::unordered_set<std::string> must_present_;
    // Build-time snapshot of required() names; restores must_present_ at each parse() so a reused
    // parser enforces the same required rules every call (must_present_ is drained during parse).
    std::unordered_set<std::string> required_baseline_;
    // Arguments that at least one in the set should be provided.
    std::unordered_map<std::string, std::unordered_set<std::string>> must_present_at_least_one_;
    // Arguments that conflict with other arguments, should not be provided.
    std::unordered_map<std::string, std::string> must_not_present_;
    // Arguments that are required if no argument in the set is provided.
    std::unordered_map<std::string, std::unordered_set<std::string>> must_present_if_none_;
    // Arguments that are required if any argument in the set is not provided.
    std::unordered_map<std::string, std::unordered_set<std::string>> must_present_if_not_all_;

    // An argument list to be parsed.
    std::shared_ptr<std::vector<std::string>> args_;
    // An index used to indicate the position we are currently at in args_.
    size_t idx_ = 0;

    // Subcommand names known to the top-level app, used to detect when a bare token starts a subcommand. Only set on
    // the app-level parser; null on subcommand parsers.
    const std::unordered_set<std::string> *subcommand_names_ = nullptr;
    // The subcommand name detected during parsing, empty if none.
    std::string pending_subcommand_;

    // Some statistics for formatting help text.
    parser_statistics statistics_;
    // Indicates whether method `collect_statistics` has been called once.
    bool statistics_collected_ = false;

    // Terminal width, default to `DEFAULT_TERM_WIDTH`.
    size_t term_width_ = DEFAULT_TERM_WIDTH;

    // If set to `false`, won't capture -h/--help flags when parsing.
    bool capture_help_flag_ = true;
    bool capture_version_flag_ = true;

    // Indicates whether all positional arguments are required.
    bool all_positional_argument_required_ = true;

    // Indicates whether this argument that we are parsing is reversed.
    bool arg_reversed_ = false;

    // If set to `true`, arguments in the help text will be sorted in non-descending order, including subcommands, flags
    // and options.
    // However, positional arguments will not be sorted.
    bool sort_args_ = false;

    // True if `arg` (a token starting with `-`) names a flag/option this parser knows about. Used to let
    // an allow_hyphen_values positional claim only UNKNOWN `-` tokens, so real options and typo detection
    // keep working. For a long token the `=value` suffix is ignored; for a short token every flag char
    // must be known (stopping with true as soon as a known short option is hit, since the remainder is
    // that option's attached value).
    bool is_known_option_token(const std::string &arg) const {
      if (arg.size() < 2 || arg[0] != '-') {
        return false;
      }
      if (arg[1] == '-') {
        std::string lng = arg.substr(2);
        const size_t eq = lng.find('=');
        if (eq != std::string::npos) {
          lng.resize(eq);
        }
        return existing_arg_longs_.find(lng) != existing_arg_longs_.end();
      }
      for (size_t i = 1; i < arg.size(); ++i) {
        const auto it = existing_arg_shorts_.find(arg[i]);
        if (it == existing_arg_shorts_.end()) {
          return false;
        }
        for (const auto &opt : options_) {
          if (opt.name_ == it->second) {
            return true;
          }
        }
      }
      return true;
    }

#ifdef CAP_ENABLE_DEBUG
    // Arguments that might conflict with / required by other arguments. <argument, referred_by>
    std::unordered_map<std::string, std::string> args_with_present_rules_;

    inline void add_name_or_panic(const std::string &name) {
      const auto it = existing_arg_names_.insert(name);
      if (!it.second) {
        panic(argument_name_already_exists(name));
      }
    }

    inline void add_short_or_panic(const std::string &name, char sht) {
      if (sht != 0) {
        const auto it = existing_arg_shorts_.insert(make_pair(sht, name));
        if (!it.second) {
          panic(argument_short_already_exists(name, it.first->second, sht));
        }
      }
    }

    inline void add_long_or_panic(const std::string &name, const std::string &lng) {
      if (!lng.empty()) {
        const auto it = existing_arg_longs_.insert(make_pair(lng, name));
        if (!it.second) {
          panic(argument_long_already_exists(name, it.first->second, lng));
        }
      }
    }

    static bool contains_special_characters(const std::string &str) {
      return !std::all_of(str.begin(), str.end(), [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.';
      });
    }

    static void check_name_or_panic(const std::string &name) {
      if (name.empty()) {
        panic(argument_name_empty());
      }
    }

    static void check_short_or_panic(const std::string &name, char sht) {
      if (!std::isalnum(static_cast<unsigned char>(sht))) {
        panic(argument_short_invalid(name, sht));
      }
    }

    static void check_long_or_panic(const std::string &name, const std::string &lng) {
      if (lng.size() < 2) {
        panic(argument_long_too_short(name, lng));
      }
      if (lng[0] == '-') {
        panic(argument_long_with_leading_hyphens(name, lng));
      }
      if (contains_special_characters(lng)) {
        panic(argument_long_contains_special_characters(name, lng));
      }
    }

    void debug_assert_base(const arg_base &arg) {
      check_name_or_panic(arg.name_);
      add_name_or_panic(arg.name_);

      bool has_short_or_long = false;
      if (arg.short_ != 0) {
        check_short_or_panic(arg.name_, arg.short_);
        add_short_or_panic(arg.name_, arg.short_);
        has_short_or_long = true;
      }

      if (!arg.long_.empty()) {
        check_long_or_panic(arg.name_, arg.long_);
        add_long_or_panic(arg.name_, arg.long_);
        has_short_or_long = true;
      }
      if (!has_short_or_long) {
        panic(argument_short_long_not_defined(arg.name_));
      }
    }

    void debug_assert(const flag &arg) {
      debug_assert_base(arg);
    }

    void debug_assert(const option &arg) {
      debug_assert_base(arg);
      if (arg.is_hidden_ && arg.required_) {
        panic(cannot_hide_required_arguments(arg.name_));
      }
      if (arg.required_ && arg.has_default_) {
        panic(required_argument_cannot_have_default_value(arg.name_));
      }
      if (arg.has_default_ && !arg.possible_values_.empty()) {
        std::string default_copy = arg.default_value_;
        if (!is_one_of(&default_copy, arg.possible_values_, arg.case_insensitive_)) {
          panic(default_value_not_in_possible_values(arg.name_, arg.default_value_, join(arg.possible_values_, ", ")));
        }
      }
    }

    void debug_assert(const positional &arg) {
      check_name_or_panic(arg.name_);
      add_name_or_panic(arg.name_);
      if (arg.value_name_.empty()) {
        panic(argument_value_name_not_defined(arg.name_));
      }
      if (arg.required_ && !all_positional_argument_required_) {
        panic(required_positional_argument_bad_position(arg.name_));
      }
      all_positional_argument_required_ = arg.required_;
    }

    void pending_to_verify(const arg_base &arg) {
      for (const auto &a : arg.required_unless_any_) {
        args_with_present_rules_.insert({a, arg.name_});
      }

      for (const auto &a : arg.required_unless_all_) {
        args_with_present_rules_.insert({a, arg.name_});
      }

      for (const auto &a : arg.requires_any_) {
        args_with_present_rules_.insert({a, arg.name_});
      }

      for (const auto &a : arg.requires_all_) {
        args_with_present_rules_.insert({a, arg.name_});
      }

      for (const auto &a : arg.conflict_list_) {
        args_with_present_rules_.insert({a, arg.name_});
      }
    }

    void do_verify() {
      for (const auto &arg : args_with_present_rules_) {
        if (existing_arg_names_.find(arg.first) == existing_arg_names_.end()) {
          panic(argument_not_defined(arg.first, arg.second));
        }
        const auto it = find_option(arg.first);
        if (it != options_.end() && it->has_default_) {
          panic(argument_cannot_have_default_value(arg.first, arg.second));
        }
      }

      if (!positionals_.empty()) {
        for (auto it = positionals_.begin(); it != positionals_.end() - 1; ++it) {
          // Only the last positional argument allows multiple values.
          if (it->allow_multiple_) {
            panic(positional_allow_multiple_but_not_last(it->name_));
          }
        }
      }
    }
#else
    void debug_assert(const arg_base &base) {
      existing_arg_names_.insert(base.name_);
      if (base.short_ != 0) {
        existing_arg_shorts_.insert(make_pair(base.short_, base.name_));
      }
      if (!base.long_.empty()) {
        existing_arg_longs_.insert(make_pair(base.long_, base.name_));
      }
    }

    void debug_assert(const positional &arg) {
      existing_arg_names_.insert(arg.name_);
    }

    static void pending_to_verify(const arg_base &arg) {
      (void) arg;
    }
#endif
  };

  /********** parser.hpp **********/

  /********** app.hpp **********/

  class subcommand_builder;

  class subcommand {
    friend class app;
    friend class app_builder;
    friend class subcommand_builder;

   public:
    // Builds a `subcommand` with a specific subcommand name, the name cannot be empty.
    static subcommand_builder build(const std::string &name);

    friend bool operator<(const subcommand &sub1, const subcommand &sub2) {
      return sub1.name_ < sub2.name_;
    }

   private:
    subcommand() = default;

    inline std::string help() {
      // Generate short help text if it's not already set
      if (short_help_.empty()) {
        create_short_help();
      }
      return short_help_;
    }

    inline std::string long_help() {
      // Generate long help text if it's not already set
      if (long_help_.empty()) {
        create_long_help();
      }
      return long_help_;
    }

    inline void print_help() {
      if (short_help_.empty()) {
        create_short_help();
      }
      print(short_help_);
    }

    inline void print_long_help() {
      if (long_help_.empty()) {
        create_long_help();
      }
      print(long_help_);
    }

    void create_usage() {
      usage_ = app_name_ + " " + name_;

      if (sub_parser_.statistics_.show_flags) {
        usage_ += " [FLAGS]";
      }

      if (sub_parser_.statistics_.show_options) {
        for (const auto &opt : sub_parser_.statistics_.required_options) {
          usage_ += " " + opt;
        }
        if (sub_parser_.statistics_.show_optional_options) {
          usage_ += " [OPTIONS]";
        }
      }

      for (const auto &pos : sub_parser_.positionals_) {
        std::string value_name = pos.value_name_;
        if (pos.allow_multiple_) {
          value_name += " ...";
        }
        if (pos.required_) {
          usage_ += " " + value_name;
        } else {
          usage_ += " [" + value_name + "]";
        }
      }
    }

    void create_short_help() {
      sub_parser_.collect_statistics();

      // Use app name + subcommand name as program name.
      std::string program_name = app_name_ + "-" + name_;
      if (colored_help_) {
        short_help_ += detail::decorate(program_name, detail::kProgramNameColor);
      } else {
        short_help_ += program_name;
      }

      // Add subcommand description, this text describes what this subcommand is
      // for.
      if (!description_.empty()) {
        short_help_ += "\n" + wrap_text(description_, 0, sub_parser_.term_width_);
        // If short description was not set, use long description instead.
      } else if (!long_description_.empty()) {
        short_help_ += "\n" + wrap_text(long_description_, 0, sub_parser_.term_width_);
      }

      // If `usage_` was not set by user, generate one.
      if (usage_.empty()) {
        create_usage();
      }
      // Show subcommand usage.
      if (colored_help_) {
        short_help_ += detail::decorate("\n\nUSAGE:\n    ", detail::kHelpTypeColor)
            + wrap_text(usage_, 4, sub_parser_.term_width_);
      } else {
        short_help_ += "\n\nUSAGE:\n    " + wrap_text(usage_, 4, sub_parser_.term_width_);
      }

      if (!aliases_.empty()) {
        std::string alias_text = wrap_text(join(aliases_, ", "), 4, sub_parser_.term_width_);
        if (colored_help_) {
          short_help_ += detail::decorate("\n\nALIASES:\n    ", detail::kHelpTypeColor) + alias_text;
        } else {
          short_help_ += "\n\nALIASES:\n    " + alias_text;
        }
      }

      short_help_ += sub_parser_.create_help(colored_help_, false);

      // Show subcommand examples
      if (!examples_.empty()) {
        if (colored_help_) {
          short_help_ += detail::decorate("\n\nEXAMPLES:\n    ", detail::kHelpTypeColor)
              + wrap_text(examples_, 4, sub_parser_.term_width_);
        } else {
          short_help_ += "\n\nEXAMPLES:\n    " + wrap_text(examples_, 4, sub_parser_.term_width_);
        }
      }

      short_help_ += "\n";
    }

    void create_long_help() {
      sub_parser_.collect_statistics();

      // Use app name + subcommand name as program name.
      std::string program_name = app_name_ + "-" + name_;
      if (colored_help_) {
        long_help_ += detail::decorate(program_name, detail::kProgramNameColor);
      } else {
        long_help_ += program_name;
      }

      // Add subcommand description, this text describes what this subcommand is for.
      if (!long_description_.empty()) {
        long_help_ += "\n" + wrap_text(long_description_, 0, sub_parser_.term_width_);
        // If long description was not set, use short description instead.
      } else if (!description_.empty()) {
        long_help_ += "\n" + wrap_text(description_, 0, sub_parser_.term_width_);
      }

      if (usage_.empty()) {
        create_usage();
      }
      // Show subcommand usage.
      if (colored_help_) {
        long_help_ += detail::decorate("\n\nUSAGE:\n    ", detail::kHelpTypeColor)
            + wrap_text(usage_, 4, sub_parser_.term_width_);
      } else {
        long_help_ += "\n\nUSAGE:\n    " + wrap_text(usage_, 4, sub_parser_.term_width_);
      }

      if (!aliases_.empty()) {
        std::string alias_text = wrap_text(join(aliases_, ", "), 4, sub_parser_.term_width_);
        if (colored_help_) {
          long_help_ += detail::decorate("\n\nALIASES:\n    ", detail::kHelpTypeColor) + alias_text;
        } else {
          long_help_ += "\n\nALIASES:\n    " + alias_text;
        }
      }

      long_help_ += sub_parser_.create_help(colored_help_, true);

      // Show subcommand examples
      if (!examples_.empty()) {
        if (colored_help_) {
          long_help_ += detail::decorate("\n\nEXAMPLES:\n    ", detail::kHelpTypeColor)
              + wrap_text(examples_, 4, sub_parser_.term_width_);
        } else {
          long_help_ += "\n\nEXAMPLES:\n    " + wrap_text(examples_, 4, sub_parser_.term_width_);
        }
      }

      long_help_ += "\n";
    }

    // Detects if subcommand -h/--help is used.
    void check_for_help(const arg_matches &matches) {
      if (matches.is_present("help")) {
        if (matches["help"].is_long()) {
          print_long_help();
          std::exit(0);
        } else {
          print_help();
          std::exit(0);
        }
      }
    }

    // The app name of this subcommand
    std::string app_name_;

    // The name of this subcommand.
    std::string name_;

    // Alternative names that also select this subcommand (e.g. "seq" for "sequence").
    std::vector<std::string> aliases_;

    // The description of this subcommand. This message will get displayed if `-h` is used.
    std::string description_;

    // The long description text of this subcommand. This text will get displayed if `--help` is used.
    std::string long_description_;

    // The short help message of this subcommand, auto-generated or customized.
    std::string short_help_;

    // The long help text of this subcommand, auto-generated or customized.
    std::string long_help_;

    // The usage of this subcommand, auto-generated or customized.
    std::string usage_;

    // The example of this subcommand.
    std::string examples_;

    // If set to `true`, help message will be formatted with color.
    bool colored_help_ = false;

    // If set to true, this subcommand will not get displayed in the help text.
    bool is_hidden = false;

    // Globals are pushed into sub_parser_ exactly once across the app's lifetime; this guards the
    // per-parse propagate_global_args() call so reusing the app for a second parse does not re-add
    // (and duplicate) the same global flags/options into this subcommand's parser.
    bool globals_propagated_ = false;

    // The subcommand parser.
    parser sub_parser_;
  };

  class subcommand_builder {
   public:
    explicit subcommand_builder(const std::string &name) {
      sub_ = subcommand();
      sub_.name_ = name;
    }

    operator subcommand &&() {
      return std::move(sub_);
    }

    // Sets the short description for this subcommand, this description will get displayed when flag `-h` is used.
    inline subcommand_builder &description(const std::string &desc) {
      sub_.description_ = desc;
      return *this;
    }

    // Sets the long description for this subcommand, this description will get displayed when flag `--help` is used.
    inline subcommand_builder &long_description(const std::string &desc) {
      sub_.long_description_ = desc;
      return *this;
    }

    // Sets a custom usage string for this subcommand. This usage string will get displayed when flag `-h/--help` is
    // used.
    // Note:
    // 1. If the custom usage string is not empty, cap will NOT automatically generate usage for the subcommand.
    inline subcommand_builder &custom_usage(const std::string &usage) {
      sub_.usage_ = usage;
      return *this;
    }

    // Sets a custom concise help string for this subcommand. This help string will get displayed when flag `-h` is
    // used.
    // Note:
    // 1. If the custom help string is not empty, cap will NOT automatically generate short help for the subcommand.
    inline subcommand_builder &custom_short_help(const std::string &msg) {
      sub_.short_help_ = msg;
      return *this;
    }

    // Sets a custom detailed help text for this subcommand. This help string will get displayed when flag `--help` is
    // used.
    // Note:
    // 1. If the custom help text is not empty, cap will NOT automatically generate long help for the subcommand.
    inline subcommand_builder &custom_long_help(const std::string &text) {
      sub_.long_help_ = text;
      return *this;
    }

    // Sets the examples text. The examples text is meant to demonstrate how to use this subcommand, it will get
    // displayed when flag `-h/--help` is used.
    inline subcommand_builder &examples(const std::string &command_examples) {
      sub_.examples_ = command_examples;
      return *this;
    }

    // Adds an alternative name that also selects this subcommand (e.g. "seq" for "sequence").
    inline subcommand_builder &alias(const std::string &name) {
      sub_.aliases_.push_back(name);
      return *this;
    }

    // Adds several alternative names that also select this subcommand.
    inline subcommand_builder &aliases(const std::vector<std::string> &names) {
      sub_.aliases_.insert(sub_.aliases_.end(), names.begin(), names.end());
      return *this;
    }

    // If sets to `true`, this subcommand will be hidden from the help text.
    inline subcommand_builder &hide(bool hide_sub = true) {
      sub_.is_hidden = hide_sub;
      return *this;
    }

    // Adds a flag argument for the subcommand.
    inline subcommand_builder &add_flag(const flag &flag) {
      sub_.sub_parser_.add_flag(flag);
      if (flag.is_global_) {
        panic(subcommand_argument_global(flag.name_));
      }
      return *this;
    }

    // Adds an option argument for the subcommand.
    inline subcommand_builder &add_option(const option &option) {
      sub_.sub_parser_.add_option(option);
      if (option.is_global_) {
        panic(subcommand_argument_global(option.name_));
      }
      return *this;
    }

    // Adds a positional argument for the subcommand.
    inline subcommand_builder &add_positional(const positional &positional) {
      sub_.sub_parser_.add_positional(positional);
      return *this;
    }

   private:
    subcommand sub_;
  };

  // Builds an `subcommand` with a specific subcommand name, the name cannot be empty.
  inline subcommand_builder subcommand::build(const std::string &name) {
    return subcommand_builder(name);
  }

  class app_builder;

  class app {
   public:
    friend class app_builder;

    // Builds an `app` with a specific app name.
    static app_builder build(const std::string &name);

    // Returns the short help of the program as string.
    inline std::string help() {
      if (short_help_.empty()) {
        create_short_help();
      }
      return short_help_;
    }

    // Returns the long help of the program as string.
    inline std::string long_help() {
      if (long_help_.empty()) {
        create_long_help();
      }
      return long_help_;
    }

    // Prints the short help string of the program to `stdout`.
    inline void print_help() {
      if (short_help_.empty()) {
        create_short_help();
      }
      print(short_help_);
    }

    // Prints the long help text of the program to `stdout`.
    inline void print_long_help() {
      if (long_help_.empty()) {
        create_long_help();
      }
      print(long_help_);
    }

    // Prints the short version string of the program to `stdout`.
    inline void print_short_version() {
      if (!version_.empty()) {
        println(version_);
      } else {
        println(long_version_);
      }
    }

    // Prints the long version string of the program to `stdout`.
    inline void print_long_version() {
      if (!long_version_.empty()) {
        println(long_version_);
      } else {
        println(version_);
      }
    }

    // Returns the short help of a specific subcommand as string.
    std::string subcommand_help(const std::string &sub_name) {
      auto it = find_subcommand(sub_name);
      if (it == subcommands_.end()) {
        panic(subcommand_not_defined(sub_name));
      }
      pass_global_settings(it);
      return it->help();
    }

    // Returns the long help of a specific subcommand as string.
    std::string subcommand_long_help(const std::string &sub_name) {
      auto it = find_subcommand(sub_name);
      if (it == subcommands_.end()) {
        panic(subcommand_not_defined(sub_name));
      }
      pass_global_settings(it);
      return it->long_help();
    }

    // Prints the short help of a specific subcommand to `stdout`.
    void print_subcommand_help(const std::string &sub_name) {
      auto it = find_subcommand(sub_name);
      if (it == subcommands_.end()) {
        panic(subcommand_not_defined(sub_name));
      }
      pass_global_settings(it);
      it->print_help();
    }

    // Prints the long help of a specific subcommand to `stdout`.
    void print_subcommand_long_help(const std::string &sub_name) {
      auto it = find_subcommand(sub_name);
      if (it == subcommands_.end()) {
        panic(subcommand_not_defined(sub_name));
      }
      pass_global_settings(it);
      it->print_long_help();
    }

    // Takes `argc` and `argv` as input and starts parsing command line arguments.
    arg_matches parse(int argc, const char *const *argv) {
      app_parser_.args_ = std::make_shared<std::vector<std::string>>();
      for (int i = 0; i < argc; ++i) {
        app_parser_.args_->emplace_back(argv[i]);
      }
      return parse_args();
    }

    // Takes a string as input and starts parsing command line arguments. The string can be something like:
    // "my_program [subcommand] -f --some-flag --some-option option_value some-positional-argument".
    // Note:
    // 1. Since the space between arguments will just be ignored, if you wish to assign an empty value for an option,
    // you should use `--some-option=`.
    arg_matches parse_string(const std::string &args) {
      std::stringstream ss(args);
      std::string token;

      app_parser_.args_ = std::make_shared<std::vector<std::string>>();
      while (ss >> token) {
        app_parser_.args_->push_back(token);
      }

      return parse_args();
    }

    // Takes a list of strings as input and starts parsing command line arguments. The string vector can be something
    // like: {"my_program", "-f", "--some-flag", "--some-option", "option-value", "some-positional-argument"}
    // Note:
    // 1. Since the space between arguments will just be ignored, if you wish to assign an empty value for an option,
    // you should use `--some-option=`.
    inline arg_matches parse_list(const std::vector<std::string> &args) {
      app_parser_.args_ = std::make_shared<std::vector<std::string>>(args);
      return parse_args();
    }

   private:
    // Use app_builder to build an app instance.
    app() = default;

    // Builds the indented "aliases: ..." line shown under a subcommand row in the SUBCOMMANDS help
    // section, or an empty string if the subcommand has no aliases. `align` is the column where the
    // description starts, so the alias line lines up beneath it.
    static std::string subcommand_alias_line(const subcommand &sub, size_t align, bool colored) {
      if (sub.aliases_.empty()) {
        return "";
      }
      std::string line = "\n" + std::string(align, ' ');
      if (colored) {
        line += detail::decorate("aliases: ", detail::kRegularArgumentColor)
            + detail::decorate(join(sub.aliases_, ", "), detail::kRegularArgumentColor);
      } else {
        line += "aliases: " + join(sub.aliases_, ", ");
      }
      return line;
    }

    std::vector<subcommand>::iterator find_subcommand(const std::string &sub_name) {
      for (auto it = subcommands_.begin(); it != subcommands_.end(); ++it) {
        if (it->name_ == sub_name
            || std::find(it->aliases_.begin(), it->aliases_.end(), sub_name) != it->aliases_.end()) {
          return it;
        }
      }
      return subcommands_.end();
    }

    void propagate_global_args(std::vector<subcommand>::iterator sub) {
      if (sub->globals_propagated_) {
        return;
      }
      sub->globals_propagated_ = true;
      for (const auto &arg : global_args_) {
        if (arg.argument_type == arg_type::FLAG) {
          const auto it = app_parser_.find_flag(arg.name);
          if (it != app_parser_.flags_.end()) {
            // Globals are recognized by the subcommand parser for parsing, but their presence-rules
            // are owned by the app parser and enforced post-merge by reconcile_present_rules. Skip
            // rule registration here so a global satisfied before the subcommand is not falsely
            // reported missing by the subcommand's own check.
            sub->sub_parser_.add_flag(*it, false);
          }
        } else if (arg.argument_type == arg_type::OPTION) {
          const auto it = app_parser_.find_option(arg.name);
          if (it != app_parser_.options_.end()) {
            sub->sub_parser_.add_option(*it, false);
          }
        }
      }
    }

    // Merges globals matched before the subcommand (in `app_matches`) into the subcommand result
    // (`matches`). A global may legally appear on either side of the subcommand token, and each parser
    // counted only what it saw, so occurrences/values that straddle the boundary are combined here.
    void merge_global_args(const arg_matches &app_matches, arg_matches *matches) {
      for (const auto &g : global_args_) {
        auto top = app_matches.args_.find(g.name);
        // Skip globals not provided before the subcommand. occurs_ == 0 is a default-only record
        // (append_default_options), never user-supplied, so it must not be merged as if provided.
        if (top == app_matches.args_.end() || top->second.occurs_ == 0) {
          continue;
        }
        const matched_arg &before = top->second;
        auto sub = matches->args_.find(g.name);
        if (sub == matches->args_.end()) {
          matches->args_.insert(*top);
        } else if (sub->second.occurs_ == 0) {
          sub->second = before;
        } else {
          // Provided on both sides.
          matched_arg &after = sub->second;
          if (!after.allow_multiple_) {
            if (!after.long_.empty()) {
              panic(argument_provided_multiple_times(after.long_));
            } else {
              panic(argument_provided_multiple_times(after.short_));
            }
          }
          // Command-line order is before-side then after-side: prepend the before-values.
          if (after.arg_type_ != arg_type::FLAG && !before.values_.empty()) {
            after.values_.insert(after.values_.begin(), before.values_.begin(), before.values_.end());
            // Keep per-occurrence reversal aligned with values_ across the boundary.
            after.values_reversed_.insert(after.values_reversed_.begin(), before.values_reversed_.begin(),
                                          before.values_reversed_.end());
          }
          after.occurs_ += before.occurs_;
          // Backfill identity only if the after record lacks a form the before record has.
          if (after.short_ == 0 && before.short_ != 0) {
            after.short_ = before.short_;
          }
          if (after.long_.empty() && !before.long_.empty()) {
            after.long_ = before.long_;
          }
        }
      }

      // Fold before-subcommand global occurrences into the sequence, ahead of the subcommand's own
      // args, preserving their original command-line order (one entry per occurrence).
      std::vector<std::string> prefix;
      for (const auto &name : app_matches.sequence_) {
        for (const auto &g : global_args_) {
          if (g.name == name) {
            prefix.push_back(name);
            break;
          }
        }
      }
      if (!prefix.empty()) {
        matches->sequence_.insert(matches->sequence_.begin(), prefix.begin(), prefix.end());
      }
    }

    void pass_global_settings(std::vector<subcommand>::iterator sub) {
      // Set `app_name_`, so the subcommand is aware of its caller.
      sub->app_name_ = name_;

      // Set terminal width for subcommand.
      sub->sub_parser_.term_width_ = app_parser_.term_width_;

      sub->colored_help_ = colored_help_;
      sub->sub_parser_.capture_help_flag_ = app_parser_.capture_help_flag_;

      // Subcommand parser should never capture version flag.
      sub->sub_parser_.capture_version_flag_ = false;
      sub->sub_parser_.sort_args_ = app_parser_.sort_args_;
    }

    void capture_version(const arg_matches &matches) {
      if (app_parser_.capture_version_flag_ && matches.is_present("version")) {
        if (matches["version"].is_long()) {
          print_long_version();
          std::exit(0);
        } else {
          print_short_version();
          std::exit(0);
        }
      }
    }

    void capture_help(const arg_matches &matches) {
      if (app_parser_.capture_help_flag_ && matches.is_present("help")) {
        if (matches["help"].is_long()) {
          print_long_help();
          std::exit(0);
        } else {
          print_help();
          std::exit(0);
        }
      }
    }

    void create_usage() {
      usage_ = binary_name_.empty() ? name_ : binary_name_;

      if (!subcommands_.empty()) {
        if (subcommand_required_) {
          usage_ += " SUBCOMMAND";
        } else {
          usage_ += " [SUBCOMMAND]";
        }
      }

      if (app_parser_.statistics_.show_flags) {
        usage_ += " [FLAGS]";
      }

      if (app_parser_.statistics_.show_options) {
        for (const auto &opt : app_parser_.statistics_.required_options) {
          usage_ += " " + opt;
        }
        if (app_parser_.statistics_.show_optional_options) {
          usage_ += " [OPTIONS]";
        }
      }

      for (const auto &pos : app_parser_.positionals_) {
        std::string value_name = pos.value_name_;
        if (pos.allow_multiple_) {
          value_name += " ...";
        }
        if (pos.required_) {
          usage_ += " " + value_name;
        } else {
          usage_ += " [" + value_name + "]";
        }
      }
    }

    void create_short_help() {
      app_parser_.collect_statistics();

      // `before_help_` shows up first.
      if (!before_help_.empty()) {
        short_help_ = before_help_ + "\n";
      }

      std::string name_and_version;
      // Use app name as program name.
      if (colored_help_) {
        name_and_version += detail::decorate(name_, detail::kProgramNameColor);
      } else {
        name_and_version += name_;
      }

      // Add version next to the program name.
      if (!version_.empty()) {
        name_and_version += " " + version_;
      } else if (!long_version_.empty()) {
        name_and_version += " " + long_version_;
      }

      short_help_ += name_and_version;

      // Add program description, this text describes what this program is for.
      if (!description_.empty()) {
        short_help_ += "\n" + wrap_text(description_, 0, app_parser_.term_width_);
        // If short description was not set, use long description instead.
      } else if (!long_description_.empty()) {
        short_help_ += "\n" + wrap_text(long_description_, 0, app_parser_.term_width_);
      }

      // Show the program author on the next line.
      if (!author_.empty()) {
        short_help_ += "\n" + wrap_text("Author(s): " + author_, 0, app_parser_.term_width_);
      }

      if (usage_.empty()) {
        create_usage();
      }
      // Show program usage.
      if (colored_help_) {
        short_help_ += detail::decorate("\n\nUSAGE:\n    ", detail::kHelpTypeColor)
            + wrap_text(usage_, 4, app_parser_.term_width_);
      } else {
        short_help_ += "\n\nUSAGE:\n    " + wrap_text(usage_, 4, app_parser_.term_width_);
      }

      short_help_ += app_parser_.create_help(colored_help_, false);

      // Show subcommands help
      if (!subcommands_.empty() && subcommands_not_all_hidden_) {
        if (colored_help_) {
          short_help_ += detail::decorate("\n\nSUBCOMMANDS:", detail::kHelpTypeColor);
        } else {
          short_help_ += "\n\nSUBCOMMANDS:";
        }

        size_t subcommand_align = 4 /* indent before the subcommand name */ + max_subcommand_name_length_
            + 4 /* indent between subcommand and description */;
        size_t max_width = (std::min) (HELP_MAX_ALIGN_WIDTH, app_parser_.term_width_);

        bool start_help_at_newline = false;
        if (subcommand_align >= max_width) {
          start_help_at_newline = true;
          subcommand_align = HELP_MIN_ALIGN_WIDTH;
        }

        // Sort subcommands.
        if (app_parser_.sort_args_) {
          std::sort(subcommands_.begin(), subcommands_.end());
        }
        for (const auto &sub : subcommands_) {
          if (sub.is_hidden) {
            continue;
          }

          short_help_ += "\n    ";
          if (colored_help_) {
            short_help_ += detail::decorate(sub.name_, detail::kRegularArgumentColor);
          } else {
            short_help_ += sub.name_;
          }

          std::string padding_in_middle;
          if (start_help_at_newline) {
            padding_in_middle = "\n" + std::string(subcommand_align, ' ');
          } else {
            padding_in_middle =
                std::string(subcommand_align - sub.name_.size() - 4 /* indent before the subcommand name */, ' ');
          }
          short_help_ += padding_in_middle;

          std::string sub_desc = sub.description_.empty() ? sub.long_description_ : sub.description_;
          short_help_ += wrap_text(sub_desc, subcommand_align, app_parser_.term_width_);
          short_help_ += subcommand_alias_line(sub, subcommand_align, colored_help_);
        }
      }

      if (!examples_.empty()) {
        if (colored_help_) {
          short_help_ += detail::decorate("\n\nEXAMPLES:\n    ", detail::kHelpTypeColor)
              + wrap_text(examples_, 4, app_parser_.term_width_);
        } else {
          short_help_ += "\n\nEXAMPLES:\n    " + wrap_text(examples_, 4, app_parser_.term_width_);
        }
      }

      // `after_help_` shows up as last.
      if (!after_help_.empty()) {
        short_help_ += "\n" + after_help_;
      }

      short_help_ += "\n";
    }

    void create_long_help() {
      app_parser_.collect_statistics();

      // `before_help_` shows up first.
      if (!before_help_.empty()) {
        long_help_ = before_help_ + "\n";
      }

      std::string name_and_version;
      // Use app name as program name.
      if (colored_help_) {
        name_and_version += detail::decorate(name_, detail::kProgramNameColor);
      } else {
        name_and_version += name_;
      }

      // Add version next to the program name.
      if (!long_version_.empty()) {
        name_and_version += " " + long_version_;
      } else if (!version_.empty()) {
        name_and_version += " " + version_;
      }

      long_help_ += name_and_version;

      // Add program description, this text describes what this program is for.
      if (!long_description_.empty()) {
        long_help_ += "\n" + wrap_text(long_description_, 0, app_parser_.term_width_);
        // If short description was not set, use long description instead.
      } else if (!description_.empty()) {
        long_help_ += "\n" + wrap_text(description_, 0, app_parser_.term_width_);
      }

      // Show the program author on the next line.
      if (!author_.empty()) {
        long_help_ += "\n" + wrap_text("Author(s): " + author_, 0, app_parser_.term_width_);
      }

      // Add program copyright.
      if (!copyright_.empty()) {
        long_help_ += "\n" + wrap_text(copyright_, 0, app_parser_.term_width_);
      }

      // Add program author(s)'s contact information.
      if (!contact_info_.empty()) {
        long_help_ += "\n" + wrap_text(contact_info_, 0, app_parser_.term_width_);
      }

      if (usage_.empty()) {
        create_usage();
      }
      // Show program usage.
      if (colored_help_) {
        long_help_ += detail::decorate("\n\nUSAGE:\n    ", detail::kHelpTypeColor)
            + wrap_text(usage_, 4, app_parser_.term_width_);
      } else {
        long_help_ += "\n\nUSAGE:\n    " + wrap_text(usage_, 4, app_parser_.term_width_);
      }

      long_help_ += app_parser_.create_help(colored_help_, true);

      // Show subcommands help
      if (!subcommands_.empty() && subcommands_not_all_hidden_) {
        if (colored_help_) {
          long_help_ += detail::decorate("\n\nSUBCOMMANDS:", detail::kHelpTypeColor);
        } else {
          long_help_ += "\n\nSUBCOMMANDS:";
        }

        size_t subcommand_align = 4 /* indent before the subcommand name */ + max_subcommand_name_length_
            + 4 /* indent between subcommand and description */;
        size_t max_width = (std::min) (HELP_MAX_ALIGN_WIDTH, app_parser_.term_width_);
        bool start_help_at_newline = false;
        if (subcommand_align >= max_width) {
          start_help_at_newline = true;
          subcommand_align = HELP_MIN_ALIGN_WIDTH;
        }

        // Sort subcommands.
        if (app_parser_.sort_args_) {
          std::sort(subcommands_.begin(), subcommands_.end());
        }
        bool first_subcommand = true;
        for (const auto &sub : subcommands_) {
          if (sub.is_hidden) {
            continue;
          }

          long_help_ += first_subcommand ? "\n    " : "\n\n    ";
          first_subcommand = false;
          if (colored_help_) {
            long_help_ += detail::decorate(sub.name_, detail::kRegularArgumentColor);
          } else {
            long_help_ += sub.name_;
          }

          std::string padding_in_middle;
          if (start_help_at_newline) {
            padding_in_middle = "\n" + std::string(subcommand_align, ' ');
          } else {
            padding_in_middle =
                std::string(subcommand_align - sub.name_.size() - 4 /* indent before the subcommand name */, ' ');
          }
          long_help_ += padding_in_middle;

          // In program help, always trying to display short description of subcommands, long description is supposed
          // to be displayed in subcommand long help text (`program subcommand --help`).
          std::string sub_desc = sub.description_.empty() ? sub.long_description_ : sub.description_;
          long_help_ += wrap_text(sub_desc, subcommand_align, app_parser_.term_width_);
          long_help_ += subcommand_alias_line(sub, subcommand_align, colored_help_);
        }
      }

      if (!examples_.empty()) {
        if (colored_help_) {
          long_help_ += detail::decorate("\n\nEXAMPLES:\n    ", detail::kHelpTypeColor)
              + wrap_text(examples_, 4, app_parser_.term_width_);
        } else {
          long_help_ += "\n\nEXAMPLES:\n    " + wrap_text(examples_, 4, app_parser_.term_width_);
        }
      }

      // `after_help_` shows up as last.
      if (!after_help_.empty()) {
        long_help_ += "\n" + after_help_;
      }

      long_help_ += "\n";
    }

    // Detects if -h/--help/-V/--version is used.
    inline void capture_help_and_version(const arg_matches &matches) {
      capture_version(matches);
      capture_help(matches);
    }

    arg_matches parse_args() {
      size_t num_of_args = app_parser_.args_->size();

      // Start parsing arguments at index 0.
      app_parser_.idx_ = 0;

      // No arguments at all (not even a program name), e.g. parse(0, ...),
      // parse_string(""), or parse_list({}). Parse the empty token list so
      // required-argument rules still fire as cap exceptions, instead of letting
      // at(0) below throw a non-cap std::out_of_range.
      if (num_of_args == 0) {
        arg_matches app_matches = app_parser_.parse(all_arg_names_);
        if (subcommand_required_) {
          panic(subcommand_required_but_not_provided());
        }
        return app_matches;
      }

      // The first argument is the path of this program.
      binary_path_ = app_parser_.args_->at(app_parser_.idx_++);
#ifdef _WIN32
      binary_name_ = filename(binary_path_, "\\/");
#else
      binary_name_ = filename(binary_path_, '/');
#endif
      // If the author did not give a name to the program, use the binary name instead.
      if (name_.empty()) {
        name_ = binary_name_;
      }

      // Let the app parser consume leading tokens (including global args) until it either finishes or detects a
      // subcommand token. The subcommand may therefore be preceded by global flags/options, e.g. `app -v sub`.
      app_parser_.subcommand_names_ = num_of_args > 1 ? &subcommand_names_ : nullptr;
      arg_matches app_matches = app_parser_.parse(all_arg_names_);

      // Help/version requested before any subcommand.
      capture_help_and_version(app_matches);

      if (!app_parser_.pending_subcommand_.empty()) {
        auto it = find_subcommand(app_parser_.pending_subcommand_);
        // Propagate global arguments from app to subcommand.
        propagate_global_args(it);
        pass_global_settings(it);

        // Hand off the remaining tokens to the subcommand parser; idx_ already points past the subcommand name.
        it->sub_parser_.args_ = app_parser_.args_;
        it->sub_parser_.idx_ = app_parser_.idx_;

        // Defer rule checks and default insertion until after help handling and global merge so
        // `prog sub --help` succeeds even when the parent app has required options, and so
        // cross-boundary conflicts/requirements see globals placed on either side of the subcommand.
        arg_matches matches = it->sub_parser_.parse(all_arg_names_, true);
        if (it->sub_parser_.capture_help_flag_) {
          it->check_for_help(matches);
        }
        matches.subcommand_ = it->name_;

        merge_global_args(app_matches, &matches);

        // Carry non-global app args provided before the subcommand into the result, evaluate both
        // parsers' present-rules against the fully reconciled matches, then fold in defaults.
        std::unordered_set<std::string> global_names;
        for (const auto &g : global_args_) {
          global_names.insert(g.name);
        }
        app_parser_.carry_app_args_into(&matches, global_names);
        it->sub_parser_.reconcile_present_rules(matches);
        app_parser_.reconcile_present_rules(matches);
        it->sub_parser_.append_default_options_into(&matches);
        app_parser_.append_default_options_into(&matches);
        return matches;
      }

      if (subcommand_required_) {
        panic(subcommand_required_but_not_provided());
      }

      return app_matches;
    }

    // The author of this program
    std::string author_;

    // The name of this program.
    std::string name_;

    // The description of this program. This message will get displayed if `-h` is used.
    std::string description_;

    // The long description text of this program. This text will get displayed if `--help` is used.
    std::string long_description_;

    // The copyright notice of this program.
    std::string copyright_;

    // The contact information to reach out to the author of this program.
    std::string contact_info_;

    // The actual binary name when executing.
    std::string binary_name_;

    // The full path of this executable.
    std::string binary_path_;

    // The version of a program. This message will get displayed if `-h` is used.
    std::string version_;

    // The long version of a program. This text will get displayed if `--help` is used.
    std::string long_version_;

    // The usage message of a program, auto-generated or customized.
    std::string usage_;

    // The message to display before the help message.
    std::string before_help_;

    // The short help message of a program, auto-generated or customized.
    std::string short_help_;

    // The long help text of a program, auto-generated or customized.
    std::string long_help_;

    // The message to display after the help message.
    std::string after_help_;

    // If set to `true`, help message will be formatted with color.
    bool colored_help_ = false;

    // If set to `true`, won't auto generate help flags (-h/--help).
    bool no_help_flag_ = false;

    // If set to `true`, won't auto generate version flags (-V/--version).
    bool no_version_flag_ = false;

    // The example of this program.
    std::string examples_;

    // If set, this program should always provide a subcommand argument.
    bool subcommand_required_ = false;

    // The subcommands of this program.
    std::vector<subcommand> subcommands_;

    // This is used to format subcommand help text.
    size_t max_subcommand_name_length_ = 0;
    bool subcommands_not_all_hidden_ = false;

    // Global arguments, if an argument is set global, it can be used in all subcommands.
    std::vector<global_args> global_args_;

    parser app_parser_;

    // All arguments that defined in this app, including arguments in subcommands.
    std::shared_ptr<std::unordered_set<std::string>> all_arg_names_;

    // Names of all subcommands, used by the app parser to detect a subcommand token among the arguments.
    std::unordered_set<std::string> subcommand_names_;
  };

  class app_builder {
   public:
    // Constructs an `app_builder` with the app's name as parameter.
    explicit app_builder(const std::string &name) {
      app_ = app();
      app_.name_ = name;
    }

    // Converts the `app_builder` into `app` implicitly without consuming the builder,
    // so a saved `app_builder` can be converted more than once.
    operator app() const {
      app out = app_;
      add_help_and_version(&out);
      for (const auto &sub : out.subcommands_) {
        out.subcommand_names_.insert(sub.name_);
        out.subcommand_names_.insert(sub.aliases_.begin(), sub.aliases_.end());
      }
#ifdef CAP_ENABLE_DEBUG
      out.app_parser_.do_verify();
      verify_subcommands(&out);
      out.all_arg_names_ = std::make_shared<std::unordered_set<std::string>>();
      out.all_arg_names_->insert(out.app_parser_.existing_arg_names_.begin(),
                                 out.app_parser_.existing_arg_names_.end());
      for (const auto &sub : out.subcommands_) {
        out.all_arg_names_->insert(sub.sub_parser_.existing_arg_names_.begin(),
                                   sub.sub_parser_.existing_arg_names_.end());
      }
#endif
      return out;
    }

    // Sets the author for this program.
    inline app_builder &author(const std::string &creator) {
      app_.author_ = creator;
      return *this;
    }

    // Sets the short description for this program, this description will get displayed when flag `-h` is used.
    inline app_builder &description(const std::string &desc) {
      app_.description_ = desc;
      return *this;
    }

    // Sets the long description for this program, this description will get displayed when flag `--help` is used.
    inline app_builder &long_description(const std::string &desc) {
      app_.long_description_ = desc;
      return *this;
    }

    // Sets the copyright for this program, the copyright will get displayed when flag `--help` is used.
    inline app_builder &copyright(const std::string &notice) {
      app_.copyright_ = notice;
      return *this;
    }

    // Sets the contact information for this program, the information will get displayed when flag `--help` is used.
    inline app_builder &contact_info(const std::string &info) {
      app_.contact_info_ = info;
      return *this;
    }

    // Sets the short version number for this program, for example "1.2.3". This will get displayed when flag `-V` is
    // used.
    inline app_builder &version(const std::string &version) {
      app_.version_ = version;
      return *this;
    }

    // Sets the detailed version for this program, for example "1.2.3-stable-b0e8daa2-2021-09-18". This will get
    // displayed when flag `--version` is used.
    inline app_builder &long_version(const std::string &version) {
      app_.long_version_ = version;
      return *this;
    }

    // Sets a custom usage string for this program. This usage string will get displayed when flag `-h/--help` is used.
    // Note:
    // 1. If the custom usage string is not empty, cap will NOT automatically generate usage for the program.
    inline app_builder &custom_usage(const std::string &usage) {
      app_.usage_ = usage;
      return *this;
    }

    // Sets a custom concise help string for this program. This help string will get displayed when flag `-h` is used.
    // Note:
    // 1. If the custom help string is not empty, cap will NOT automatically generate short help for the program.
    inline app_builder &custom_short_help(const std::string &msg) {
      app_.short_help_ = msg;
      return *this;
    }

    // Sets a custom detailed help text for this program. This help string will get displayed when flag `--help` is
    // used.
    // Note:
    // 1. If the custom help text is not empty, cap will NOT automatically generate long help for the program.
    inline app_builder &custom_long_help(const std::string &text) {
      app_.long_help_ = text;
      return *this;
    }

    // Sets a string to display before help text.
    inline app_builder &before_help(const std::string &msg) {
      app_.before_help_ = msg;
      return *this;
    }

    // Sets a string to display after help text.
    inline app_builder &after_help(const std::string &msg) {
      app_.after_help_ = msg;
      return *this;
    }

    // If sets to `true`, the help text will show colors.
    // Note:
    // 1. This setting won't take effect if the custom help text is used.
    inline app_builder &colored_help(bool use_color = true) {
      app_.colored_help_ = use_color;
      return *this;
    }

    // If sets to `true`, cap will not add `-h/--help` flag for the program and subcommands.
    // Note:
    // 1. You should call this method if flag `-h/--help` or argument name `help` is already used by another argument.
    inline app_builder &no_help_flag(bool no_flag = true) {
      app_.no_help_flag_ = no_flag;
      return *this;
    }

    // If sets to `true`, cap will not capture `-h/--help` flag, you should define what happens in your program if
    // these arguments were used.
    // Note:
    // 1. The capture behaviour is: when parsing arguments, if cap encountered flag `-h/--help`, it will stop parsing,
    // print help messages and then exit the program.
    inline app_builder &disable_help_capture(bool no_capture = true) {
      app_.app_parser_.capture_help_flag_ = !no_capture;
      return *this;
    }

    // If sets to `true`, cap will not add `-V/--version` flags for the program.
    // Note:
    // 1. You should call this method if flag `-V/--version` or argument name `version` is already used by another
    // argument.
    inline app_builder &no_version_flag(bool no_flag = true) {
      app_.no_version_flag_ = no_flag;
      return *this;
    }

    // If sets to `true`, cap will not capture `-V/--version` flag, you should define what happens in your program if
    // these arguments were used.
    // Note:
    // 1. The capture behaviour is: when parsing arguments, if cap encountered flag `-V/--version`, it will stop
    // parsing, print program version and then exit the program.
    inline app_builder &disable_version_capture(bool no_capture = true) {
      app_.app_parser_.capture_version_flag_ = !no_capture;
      return *this;
    }

    // Sets the examples text. The examples text is meant to demonstrate how to use this program, it will get displayed
    // when flag `-h/--help` is used.
    inline app_builder &examples(const std::string &app_examples) {
      app_.examples_ = app_examples;
      return *this;
    }

    // Sets the terminal width. This setting will affect how help text is formatted.
    // Note:
    // 1. Terminal width should at least be 60.
    inline app_builder &term_width(size_t width) {
#ifdef CAP_ENABLE_DEBUG
      if (width < TERM_WIDTH_MIN) {
        panic(terminal_width_too_short(width));
      }
#endif
      app_.app_parser_.term_width_ = width;
      return *this;
    }

    // Adds a flag argument for the program.
    inline app_builder &add_flag(const flag &flag) {
      app_.app_parser_.add_flag(flag);
      if (flag.is_global_) {
        app_.global_args_.push_back(global_args{flag.name_, arg_type::FLAG});
      }
      return *this;
    }

    // Adds an option argument for the program.
    inline app_builder &add_option(const option &option) {
      app_.app_parser_.add_option(option);
      if (option.is_global_) {
        app_.global_args_.push_back(global_args{option.name_, arg_type::OPTION});
      }
      return *this;
    }

    // Adds a positional argument for the program.
    inline app_builder &add_positional(const positional &positional) {
      app_.app_parser_.add_positional(positional);
      return *this;
    }

    // Adds a subcommand for the program.
    app_builder &add_subcommand(const subcommand &sub) {
      subcommand_assert(sub);
      if (!sub.is_hidden) {
        app_.max_subcommand_name_length_ = (std::max) (app_.max_subcommand_name_length_, sub.name_.size());
        app_.subcommands_not_all_hidden_ = true;
      }
      app_.subcommands_.push_back(sub);
      return *this;
    }

    // If set to `true`, the program should always use a subcommand.
    inline app_builder &subcommand_required(bool required = true) {
      app_.subcommand_required_ = required;
      return *this;
    }

    // If set to `true`, subcommands, flags and options in the help message will be sorted in non-descending order.
    inline app_builder &sort_help_message(bool sorted = true) {
      app_.app_parser_.sort_args_ = sorted;
      return *this;
    }

   private:
    static void add_help_flag(app *target) {
      flag help_flag = flag::build("help").arg_short('h').arg_long("help").help("Prints help information").global();
      target->global_args_.push_back(global_args{"help", arg_type::FLAG});
      target->app_parser_.add_flag(help_flag);
    }

    static void add_version_flag(app *target) {
      flag version_flag = flag::build("version").arg_short('V').arg_long("version").help("Prints version information");
      target->app_parser_.add_flag(version_flag);
    }

    static inline bool app_already_has_flag(const app &target, const std::string &flag_name, char sht,
                                            const std::string &lng) {
      return target.app_parser_.existing_arg_names_.find(flag_name) != target.app_parser_.existing_arg_names_.end()
          || target.app_parser_.existing_arg_shorts_.find(sht) != target.app_parser_.existing_arg_shorts_.end()
          || target.app_parser_.existing_arg_longs_.find(lng) != target.app_parser_.existing_arg_longs_.end();
    }

    static inline bool sub_already_has_flag(const app &target, const std::string &flag_name, char sht,
                                            const std::string &lng) {
      return std::any_of(
          target.subcommands_.begin(), target.subcommands_.end(), [&flag_name, &sht, &lng](const subcommand &sub) {
            return sub.sub_parser_.existing_arg_names_.find(flag_name) != sub.sub_parser_.existing_arg_names_.end()
                || sub.sub_parser_.existing_arg_shorts_.find(sht) != sub.sub_parser_.existing_arg_shorts_.end()
                || sub.sub_parser_.existing_arg_longs_.find(lng) != sub.sub_parser_.existing_arg_longs_.end();
          });
    }

    // Adds help and version flags. Conflict detection (so a user-defined help/version flag is not
    // duplicated and does not get its -h/-V hijacked by cap's auto-capture) runs in both debug and
    // release builds: the existing_arg_* sets it reads are populated in both. Only subcommand_assert
    // below differs by build mode.
    static void add_help_and_version(app *target) {
      bool no_help_flag = target->no_help_flag_ || app_already_has_flag(*target, "help", 'h', "help")
          || sub_already_has_flag(*target, "help", 'h', "help");
      target->app_parser_.capture_help_flag_ = target->app_parser_.capture_help_flag_ && !no_help_flag;
      if (no_help_flag) {
        if (!target->no_help_flag_) {
          warning(
              "will not generate help flag because it is already defined, "
              "you should call `no_help_flag` explicitly");
          target->no_help_flag_ = no_help_flag;
        }
      } else {
        add_help_flag(target);
      }

      bool version_not_set = target->version_.empty() && target->long_version_.empty();
      bool no_version_flag =
          target->no_version_flag_ || version_not_set || app_already_has_flag(*target, "version", 'V', "version");
      target->app_parser_.capture_version_flag_ = target->app_parser_.capture_version_flag_ && !no_version_flag;
      if (no_version_flag) {
        if (!target->no_version_flag_ && !version_not_set) {
          warning(
              "will not generate version flag because it is already defined, you should call `no_version_flag` "
              "explicitly");
        }
        target->no_version_flag_ = no_version_flag;
      } else {
        add_version_flag(target);
      }
    }

#ifdef CAP_ENABLE_DEBUG
    void subcommand_assert(const subcommand &sub) {
      if (sub.name_.empty()) {
        panic(subcommand_name_empty());
      }
      auto it = existing_subcommands_.insert(sub.name_);
      if (!it.second) {
        panic(subcommand_already_exists(sub.name_));
      }
      for (const auto &alias : sub.aliases_) {
        if (alias.empty()) {
          panic(subcommand_name_empty());
        }
        if (!existing_subcommands_.insert(alias).second) {
          panic(subcommand_alias_already_exists(alias));
        }
      }
    }

    template<class Iter>
    static void check_global_arg(const Iter &it, const subcommand &sub) {
      // Check if the name of a global argument already exists in this subcommand.
      if (sub.sub_parser_.existing_arg_names_.find(it->name_) != sub.sub_parser_.existing_arg_names_.end()) {
        panic(argument_name_already_exists(it->name_));
      }

      // Check if the short of a global argument already exists in this subcommand.
      if (it->short_ != 0) {
        const auto short_it = sub.sub_parser_.existing_arg_shorts_.find(it->short_);
        if (short_it != sub.sub_parser_.existing_arg_shorts_.end()) {
          panic(argument_short_already_exists(it->name_, short_it->second, it->short_));
        }
      }

      // Check if the long of a global argument already exists in
      // subcommand.
      if (!it->long_.empty()) {
        const auto long_it = sub.sub_parser_.existing_arg_longs_.find(it->long_);
        if (long_it != sub.sub_parser_.existing_arg_longs_.end()) {
          panic(argument_long_already_exists(it->name_, long_it->second, it->long_));
        }
      }
    }

    static void verify_subcommands(app *target) {
      for (auto &sub : target->subcommands_) {
        for (const auto &arg : target->global_args_) {
          // Check global option default constraint before erasing the global reference from the subcommand.
          if (arg.argument_type == arg_type::FLAG) {
            const auto it = target->app_parser_.find_flag(arg.name);
            if (it != target->app_parser_.flags_.end()) {
              check_global_arg(it, sub);
            }
          } else if (arg.argument_type == arg_type::OPTION) {
            const auto it = target->app_parser_.find_option(arg.name);
            if (it != target->app_parser_.options_.end()) {
              check_global_arg(it, sub);
              const auto ref_it = sub.sub_parser_.args_with_present_rules_.find(arg.name);
              if (ref_it != sub.sub_parser_.args_with_present_rules_.end() && it->has_default_) {
                panic(argument_cannot_have_default_value(arg.name, ref_it->second));
              }
            }
          }
          // The existence of global arguments are already confirmed, just erase them.
          sub.sub_parser_.args_with_present_rules_.erase(arg.name);
        }
        sub.sub_parser_.do_verify();
      }
    }
#else
    static void subcommand_assert(const subcommand &sub) {
      (void) sub;
    }
#endif

    // The name of all subcommands. This is used to check if the subcommand name is already in use.
    std::unordered_set<std::string> existing_subcommands_;
    app app_;
  };

  // Builds an `app` with a specific app name.
  inline app_builder app::build(const std::string &name) {
    return app_builder(name);
  }

  /********** app.hpp **********/

} // namespace cap

#endif // CAP_H
