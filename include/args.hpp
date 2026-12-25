#ifndef CAP_ARGS_H
#define CAP_ARGS_H

#include <string>
#include <unordered_set>
#include <vector>

#include "common.hpp"
#include "exceptions.hpp"

namespace cap {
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
} // namespace cap

#endif // CAP_ARGS_H
