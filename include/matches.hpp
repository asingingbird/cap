#ifndef CAP_MATCHES_H
#define CAP_MATCHES_H

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <unordered_map>

#include "args.hpp"
#include "common.hpp"
#include "exceptions.hpp"

namespace cap {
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
} // namespace cap
#endif // CAP_MATCHES_H
