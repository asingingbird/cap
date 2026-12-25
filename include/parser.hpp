#ifndef CAP_PARSER_H
#define CAP_PARSER_H

#include <algorithm>
#include <cctype>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "args.hpp"
#include "common.hpp"
#include "exceptions.hpp"
#include "matches.hpp"

namespace cap {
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
} // namespace cap

#endif // CAP_PARSER_H
