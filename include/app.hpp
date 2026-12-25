#ifndef CAP_APP_H
#define CAP_APP_H

#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

#include "args.hpp"
#include "common.hpp"
#include "exceptions.hpp"
#include "matches.hpp"
#include "parser.hpp"

namespace cap {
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
} // namespace cap
#endif // CAP_APP_H
