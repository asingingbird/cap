#ifndef CAP_EXCEPTIONS_H
#define CAP_EXCEPTIONS_H

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <type_traits>

#include "common.hpp"

namespace cap {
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
} // namespace cap

#endif // CAP_EXCEPTIONS_H
