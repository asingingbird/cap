#ifndef CALC_ENGINE_HPP
#define CALC_ENGINE_HPP

// calc_engine — the expression evaluator, output formatting and unit conversion
// used by the calc example. It is kept free of any cap dependency so it can be
// unit-tested directly (see tests/test_calc.cpp) and reused by calc.hpp.

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Thrown when an expression cannot be parsed or evaluated.
struct eval_error : std::runtime_error {
  explicit eval_error(const std::string &msg) : std::runtime_error(msg) {}
};

// Euclidean gcd on unsigned long long, used by the exact-integer comb() implementation to cancel
// common factors before multiplying so intermediate products stay within range.
inline unsigned long long gcd_ull(unsigned long long a, unsigned long long b) {
  while (b != 0) {
    unsigned long long t = b;
    b = a % b;
    a = t;
  }
  return a;
}

// Rejects a non-finite value (overflow to infinity, or an undefined NaN) with a descriptive error, so
// such results are reported instead of silently produced. Shared by the evaluator and the subcommands
// that compute results outside of eval() (unit conversion, sequence generation).
inline double finite_or_throw(double v) {
  if (std::isinf(v)) {
    throw eval_error("arithmetic overflow (result is infinite)");
  }
  if (std::isnan(v)) {
    throw eval_error("result is undefined (not a number)");
  }
  return v;
}

class evaluator {
 public:
  evaluator() = default;

  double eval(const std::string &source) {
    src_ = source;
    pos_ = 0;
    depth_ = 0;
    double result = check_finite(parse_expr());
    skip_spaces();
    if (pos_ != src_.size()) {
      throw eval_error("unexpected character '" + std::string(1, src_[pos_]) + "' in expression");
    }
    return result;
  }

 private:
  // Caps recursion depth so a pathologically nested expression (deeply nested parentheses, long unary
  // chains, or long `**` chains) yields a clean error instead of overflowing the call stack. The limit
  // counts descent-function frames (≈5 per parenthesis level), so this allows ~200 levels of nesting —
  // far beyond any realistic expression, far below the stack-overflow threshold.
  static const int kMaxDepth = 1024;
  static constexpr double kPi = 3.14159265358979323846;
  static constexpr double kE = 2.71828182845904523536;

  // RAII guard incremented on entry to each recursive descent function and decremented on exit (including
  // during exception unwinding), keeping depth_ consistent across evaluations.
  struct depth_guard {
    evaluator *ev;
    explicit depth_guard(evaluator *e) : ev(e) {
      if (++ev->depth_ > kMaxDepth) {
        --ev->depth_;
        throw eval_error("expression nesting is too deep");
      }
    }
    ~depth_guard() {
      --ev->depth_;
    }
  };

  // Per-operation finiteness guard: stops evaluation as soon as an operation or function produces a
  // non-finite value (overflow to infinity, or an undefined NaN result) instead of propagating it.
  static double check_finite(double v) {
    return finite_or_throw(v);
  }

  const std::string &symbol() const {
    return src_;
  }

  void skip_spaces() {
    while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) {
      ++pos_;
    }
  }

  bool match(const std::string &op) {
    skip_spaces();
    if (src_.compare(pos_, op.size(), op) == 0) {
      pos_ += op.size();
      return true;
    }
    return false;
  }

  char peek() {
    skip_spaces();
    return pos_ < src_.size() ? src_[pos_] : '\0';
  }

  double parse_expr() {
    depth_guard g(this);
    double value = parse_term();
    for (;;) {
      skip_spaces();
      if (match("+")) {
        value = check_finite(value + parse_term());
      } else if (match("-")) {
        value = check_finite(value - parse_term());
      } else {
        return value;
      }
    }
  }

  double parse_term() {
    depth_guard g(this);
    double value = parse_unary();
    for (;;) {
      skip_spaces();
      // `//` must be tested before `/`, `**` is handled in parse_power.
      if (match("//")) {
        double divisor = parse_unary();
        if (divisor == 0.0) {
          throw eval_error("division by zero");
        }
        value = check_finite(std::floor(value / divisor));
      } else if (match("*")) {
        value = check_finite(value * parse_unary());
      } else if (match("/")) {
        double divisor = parse_unary();
        if (divisor == 0.0) {
          throw eval_error("division by zero");
        }
        value = check_finite(value / divisor);
      } else if (match("%")) {
        double divisor = parse_unary();
        if (divisor == 0.0) {
          throw eval_error("modulo by zero");
        }
        value = check_finite(std::fmod(value, divisor));
      } else {
        return value;
      }
    }
  }

  double parse_unary() {
    depth_guard g(this);
    skip_spaces();
    if (match("+")) {
      return parse_unary();
    }
    if (match("-")) {
      return -parse_unary();
    }
    return parse_power();
  }

  double parse_power() {
    depth_guard g(this);
    double base = parse_primary();
    skip_spaces();
    if (match("**")) {
      // Right-associative: exponent may itself be a unary/power expression.
      double exponent = parse_unary();
      return check_finite(std::pow(base, exponent));
    }
    return base;
  }

  double parse_primary() {
    depth_guard g(this);
    skip_spaces();
    char c = peek();
    if (c == '(') {
      ++pos_;
      double value = parse_expr();
      if (!match(")")) {
        throw eval_error("missing closing ')'");
      }
      return value;
    }
    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
      return parse_number();
    }
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      return parse_identifier();
    }
    if (c == '\0') {
      throw eval_error("unexpected end of expression");
    }
    throw eval_error("unexpected character '" + std::string(1, c) + "'");
  }

  double parse_number() {
    size_t start = pos_;
    while (pos_ < src_.size()) {
      char c = src_[pos_];
      if (std::isdigit(static_cast<unsigned char>(c)) || c == '.' || c == 'e' || c == 'E'
          || ((c == '+' || c == '-') && pos_ > start && (src_[pos_ - 1] == 'e' || src_[pos_ - 1] == 'E'))) {
        ++pos_;
      } else {
        break;
      }
    }
    std::string text = src_.substr(start, pos_ - start);
    try {
      size_t consumed = 0;
      double value = std::stod(text, &consumed);
      if (consumed != text.size()) {
        throw eval_error("invalid number '" + text + "'");
      }
      return value;
    } catch (const std::invalid_argument &) {
      throw eval_error("invalid number '" + text + "'");
    } catch (const std::out_of_range &) {
      throw eval_error("number out of range '" + text + "'");
    }
  }

  double parse_identifier() {
    size_t start = pos_;
    while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) {
      ++pos_;
    }
    std::string name = src_.substr(start, pos_ - start);

    skip_spaces();
    if (pos_ < src_.size() && src_[pos_] == '(') {
      ++pos_; // consume '('
      std::vector<double> args;
      if (peek() != ')') {
        args.push_back(parse_expr());
        while (match(",")) {
          args.push_back(parse_expr());
        }
      }
      if (!match(")")) {
        throw eval_error("missing closing ')' in call to '" + name + "'");
      }
      return call_function(name, args);
    }

    return lookup_constant(name);
  }

  double lookup_constant(const std::string &name) {
    if (name == "pi")
      return kPi;
    if (name == "e")
      return kE;
    if (name == "tau")
      return 2.0 * kPi;
    throw eval_error("unknown name '" + name + "'");
  }

  double call_function(const std::string &name, const std::vector<double> &args) {
    return check_finite(call_function_impl(name, args));
  }

  double call_function_impl(const std::string &name, const std::vector<double> &args) {
    // Arity helpers that produce a clear message naming the function.
    auto need = [&](size_t n) {
      if (args.size() != n) {
        throw eval_error("function '" + name + "' expects " + std::to_string(n) + " argument(s), got "
                         + std::to_string(args.size()));
      }
    };
    auto need_at_least = [&](size_t n) {
      if (args.size() < n) {
        throw eval_error("function '" + name + "' expects at least " + std::to_string(n) + " argument(s), got "
                         + std::to_string(args.size()));
      }
    };
    // Domain check: raise a descriptive error instead of silently returning nan.
    auto require = [&](bool ok, const std::string &why) {
      if (!ok) {
        throw eval_error("function '" + name + "': " + why);
      }
    };

    // Trigonometric (arguments are in radians; use radians()/degrees() to convert).
    if (name == "sin") {
      need(1);
      return std::sin(args[0]);
    }
    if (name == "cos") {
      need(1);
      return std::cos(args[0]);
    }
    if (name == "tan") {
      need(1);
      return std::tan(args[0]);
    }
    if (name == "asin") {
      need(1);
      require(args[0] >= -1.0 && args[0] <= 1.0, "argument must be in [-1, 1]");
      return std::asin(args[0]);
    }
    if (name == "acos") {
      need(1);
      require(args[0] >= -1.0 && args[0] <= 1.0, "argument must be in [-1, 1]");
      return std::acos(args[0]);
    }
    if (name == "atan") {
      need(1);
      return std::atan(args[0]);
    }
    if (name == "atan2") {
      need(2);
      return std::atan2(args[0], args[1]);
    }
    if (name == "sinh") {
      need(1);
      return std::sinh(args[0]);
    }
    if (name == "cosh") {
      need(1);
      return std::cosh(args[0]);
    }
    if (name == "tanh") {
      need(1);
      return std::tanh(args[0]);
    }
    if (name == "asinh") {
      need(1);
      return std::asinh(args[0]);
    }
    if (name == "acosh") {
      need(1);
      require(args[0] >= 1.0, "argument must be >= 1");
      return std::acosh(args[0]);
    }
    if (name == "atanh") {
      need(1);
      require(args[0] > -1.0 && args[0] < 1.0, "argument must be in (-1, 1)");
      return std::atanh(args[0]);
    }

    // Angle-unit conversion helpers.
    if (name == "degrees") {
      need(1);
      return args[0] * 180.0 / kPi;
    }
    if (name == "radians") {
      need(1);
      return args[0] * kPi / 180.0;
    }

    // Exponential / logarithmic.
    if (name == "exp") {
      need(1);
      return std::exp(args[0]);
    }
    if (name == "expm1") {
      need(1);
      return std::expm1(args[0]);
    }
    if (name == "ln" || name == "log") {
      need(1);
      require(args[0] > 0.0, "argument must be positive");
      return std::log(args[0]);
    }
    if (name == "log10") {
      need(1);
      require(args[0] > 0.0, "argument must be positive");
      return std::log10(args[0]);
    }
    if (name == "log2") {
      need(1);
      require(args[0] > 0.0, "argument must be positive");
      return std::log2(args[0]);
    }
    if (name == "log1p") {
      need(1);
      require(args[0] > -1.0, "argument must be > -1");
      return std::log1p(args[0]);
    }
    if (name == "sqrt") {
      need(1);
      require(args[0] >= 0.0, "argument must be non-negative");
      return std::sqrt(args[0]);
    }
    if (name == "cbrt") {
      need(1);
      return std::cbrt(args[0]);
    }
    if (name == "pow") {
      need(2);
      return std::pow(args[0], args[1]);
    }
    if (name == "hypot") {
      need(2);
      return std::hypot(args[0], args[1]);
    }

    // Rounding / sign / classification.
    if (name == "abs" || name == "fabs") {
      need(1);
      return std::fabs(args[0]);
    }
    if (name == "floor") {
      need(1);
      return std::floor(args[0]);
    }
    if (name == "ceil") {
      need(1);
      return std::ceil(args[0]);
    }
    if (name == "round") {
      need(1);
      return std::round(args[0]);
    }
    if (name == "trunc") {
      need(1);
      return std::trunc(args[0]);
    }
    if (name == "sign") {
      need(1);
      return (args[0] > 0) - (args[0] < 0);
    }
    if (name == "copysign") {
      need(2);
      return std::copysign(args[0], args[1]);
    }
    if (name == "fmod") {
      need(2);
      require(args[1] != 0.0, "second argument must not be zero");
      return std::fmod(args[0], args[1]);
    }

    // Special functions (C++11).
    if (name == "gamma" || name == "tgamma") {
      need(1);
      require(!(args[0] <= 0.0 && std::floor(args[0]) == args[0]), "gamma is undefined at non-positive integers");
      return std::tgamma(args[0]);
    }
    if (name == "lgamma") {
      need(1);
      require(!(args[0] <= 0.0 && std::floor(args[0]) == args[0]), "lgamma is undefined at non-positive integers");
      return std::lgamma(args[0]);
    }
    if (name == "erf") {
      need(1);
      return std::erf(args[0]);
    }
    if (name == "erfc") {
      need(1);
      return std::erfc(args[0]);
    }

    // Integer / combinatorial helpers.
    if (name == "factorial") {
      need(1);
      require(args[0] >= 0.0 && std::floor(args[0]) == args[0], "argument must be a non-negative integer");
      require(args[0] <= 170.0, "argument too large (factorial would overflow)");
      long long n = static_cast<long long>(args[0]);
      double result = 1.0;
      for (long long i = 2; i <= n; ++i) {
        result *= static_cast<double>(i);
      }
      return result;
    }
    if (name == "gcd" || name == "lcm") {
      need(2);
      require(std::floor(args[0]) == args[0] && std::floor(args[1]) == args[1], "arguments must be integers");
      require(args[0] > -9223372036854775808.0 && args[0] < 9223372036854775808.0 && args[1] > -9223372036854775808.0
                  && args[1] < 9223372036854775808.0,
              "argument too large for integer computation");
      long long a = static_cast<long long>(std::fabs(args[0]));
      long long b = static_cast<long long>(std::fabs(args[1]));
      long long x = a, y = b;
      while (y != 0) {
        long long t = y;
        y = x % y;
        x = t;
      }
      long long g = x;
      if (name == "gcd") {
        return static_cast<double>(g);
      }
      if (g == 0) {
        return 0.0;
      }
      long long q = a / g;
      require(b == 0 || q <= 9223372036854775807LL / b, "result too large for integer computation");
      return static_cast<double>(q * b); // lcm
    }
    if (name == "comb" || name == "perm") {
      need(2);
      require(args[0] >= 0.0 && std::floor(args[0]) == args[0] && args[1] >= 0.0 && std::floor(args[1]) == args[1],
              "arguments must be non-negative integers");
      require(args[0] < 9223372036854775808.0 && args[1] < 9223372036854775808.0,
              "argument too large for integer computation");
      long long n = static_cast<long long>(args[0]);
      long long k = static_cast<long long>(args[1]);
      if (k > n) {
        return 0.0;
      }
      // Exact integer arithmetic with a checked multiply (result > ULLONG_MAX / term means
      // result * term would overflow). comb uses C(n,k) = C(n,n-k) to minimize k; the incremental
      // result * term / i is always an exact division because the running product is itself a
      // binomial coefficient, so its numerator is divisible by i at every step.
      unsigned long long un = static_cast<unsigned long long>(n);
      unsigned long long uk = static_cast<unsigned long long>(k);
      unsigned long long result = 1;
      if (name == "perm") {
        for (unsigned long long i = 0; i < uk; ++i) {
          unsigned long long term = un - i;
          require(result <= ULLONG_MAX / term, "result too large for integer computation");
          result *= term;
        }
      } else {
        if (uk > un - uk) {
          uk = un - uk;
        }
        // Cancel gcd(term, i) before multiplying so the checked multiply guards the value actually
        // kept (result*term/i), not the i-times-larger intermediate product. i/g divides result
        // exactly because term/g and i/g are coprime and result*term is divisible by i; this reaches
        // the full unsigned-long-long range (e.g. comb(67,33)) without a 128-bit intermediate.
        for (unsigned long long i = 1; i <= uk; ++i) {
          unsigned long long term = un - uk + i;
          unsigned long long g = gcd_ull(term, i);
          unsigned long long term_reduced = term / g;
          result /= (i / g);
          require(result <= ULLONG_MAX / term_reduced, "result too large for integer computation");
          result *= term_reduced;
        }
      }
      return static_cast<double>(result);
    }

    // Clamp.
    if (name == "clamp") {
      need(3);
      require(args[1] <= args[2], "lower bound must not exceed upper bound");
      return std::min(std::max(args[0], args[1]), args[2]);
    }

    // Variadic reductions and statistics.
    if (name == "min" || name == "max") {
      need_at_least(1);
      double acc = args[0];
      for (size_t i = 1; i < args.size(); ++i) {
        acc = (name == "min") ? std::min(acc, args[i]) : std::max(acc, args[i]);
      }
      return acc;
    }
    if (name == "sum" || name == "prod" || name == "mean" || name == "median" || name == "variance"
        || name == "stdev") {
      need_at_least(1);
      if (name == "sum" || name == "mean") {
        double total = 0.0;
        for (double v : args) {
          total += v;
        }
        return (name == "sum") ? total : total / static_cast<double>(args.size());
      }
      if (name == "prod") {
        double total = 1.0;
        for (double v : args) {
          total *= v;
        }
        return total;
      }
      if (name == "median") {
        std::vector<double> sorted(args);
        std::sort(sorted.begin(), sorted.end());
        size_t mid = sorted.size() / 2;
        return (sorted.size() % 2 == 1) ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2.0;
      }
      // variance / stdev (population)
      double mean = 0.0;
      for (double v : args) {
        mean += v;
      }
      mean /= static_cast<double>(args.size());
      double var = 0.0;
      for (double v : args) {
        var += (v - mean) * (v - mean);
      }
      var /= static_cast<double>(args.size());
      return (name == "variance") ? var : std::sqrt(var);
    }

    throw eval_error("unknown function '" + name + "'");
  }

  std::string src_;
  size_t pos_ = 0;
  int depth_ = 0;
};

// ---------------------------------------------------------------------------
// Output formatting. The global --format option selects one of these.
// ---------------------------------------------------------------------------

inline std::string format_number(double value, int precision) {
  // Normalize negative zero (e.g. from `0 * -1`) so it prints as "0", not "-0".
  // -0.0 == 0.0 is true per IEEE-754, and assigning the literal drops the sign bit.
  if (value == 0.0) {
    value = 0.0;
  }
  std::ostringstream os;
  os.setf(std::ios::fixed);
  os.precision(precision);
  os << value;
  std::string s = os.str();
  // Trim trailing zeros (and a dangling dot) so "6.00" prints as "6".
  if (s.find('.') != std::string::npos) {
    size_t last = s.find_last_not_of('0');
    if (s[last] == '.') {
      --last;
    }
    s.erase(last + 1);
  }
  // Backstop for any path that still yielded "-0" (e.g. under -ffast-math where the
  // numeric normalization above may be optimized out).
  if (s == "-0") {
    s = "0";
  }
  return s;
}

// Renders a label/value map in the chosen format. `order` fixes the key order.
inline void print_result(const std::string &format, const std::vector<std::pair<std::string, double>> &items,
                         int precision) {
  if (format == "json") {
    std::cout << "{";
    for (size_t i = 0; i < items.size(); ++i) {
      std::cout << (i ? ", " : " ") << '"' << items[i].first << "\": " << format_number(items[i].second, precision);
    }
    std::cout << " }" << std::endl;
  } else if (format == "csv") {
    for (size_t i = 0; i < items.size(); ++i) {
      std::cout << (i ? "," : "") << items[i].first;
    }
    std::cout << std::endl;
    for (size_t i = 0; i < items.size(); ++i) {
      std::cout << (i ? "," : "") << format_number(items[i].second, precision);
    }
    std::cout << std::endl;
  } else { // text
    for (const auto &item : items) {
      if (items.size() == 1 && item.first == "result") {
        std::cout << format_number(item.second, precision) << std::endl;
      } else {
        std::cout << item.first << " = " << format_number(item.second, precision) << std::endl;
      }
    }
  }
}

// Reads whitespace-separated tokens from stdin (used when no operands are given).
inline std::vector<std::string> read_tokens_from_stdin() {
  std::vector<std::string> tokens;
  std::string token;
  while (std::cin >> token) {
    tokens.push_back(token);
  }
  return tokens;
}

// Splits list operands so a list can be written as separate arguments or as a single argument using
// commas and/or whitespace as separators. For example {"1 2", "3,4"} and {"1", "2", "3", "4"} both
// yield {"1", "2", "3", "4"}. Empty fields are dropped.
inline std::vector<std::string> split_values(const std::vector<std::string> &raw) {
  std::vector<std::string> out;
  for (const std::string &item : raw) {
    std::string field;
    for (char c : item) {
      if (c == ',' || std::isspace(static_cast<unsigned char>(c))) {
        if (!field.empty()) {
          out.push_back(field);
          field.clear();
        }
      } else {
        field.push_back(c);
      }
    }
    if (!field.empty()) {
      out.push_back(field);
    }
  }
  return out;
}

// ---------------------------------------------------------------------------
// Unit conversion (used by the `convert` subcommand).
//
// Linear units are described by a family name and a factor to that family's
// base unit (e.g. length base = metre). Temperature is affine (it has an
// offset), so it is handled separately.
// ---------------------------------------------------------------------------

struct linear_unit {
  std::string family;
  double to_base; // multiply a value in this unit by `to_base` to get base units
};

inline const std::map<std::string, linear_unit> &unit_table() {
  static const std::map<std::string, linear_unit> table = {
      // length (base: metre)
      {"m", {"length", 1.0}},
      {"km", {"length", 1000.0}},
      {"cm", {"length", 0.01}},
      {"mm", {"length", 0.001}},
      {"mi", {"length", 1609.344}},
      {"yd", {"length", 0.9144}},
      {"ft", {"length", 0.3048}},
      {"in", {"length", 0.0254}},
      // mass (base: gram)
      {"g", {"mass", 1.0}},
      {"kg", {"mass", 1000.0}},
      {"mg", {"mass", 0.001}},
      {"lb", {"mass", 453.59237}},
      {"oz", {"mass", 28.349523125}},
      // data (base: byte)
      {"B", {"data", 1.0}},
      {"KB", {"data", 1024.0}},
      {"MB", {"data", 1048576.0}},
      {"GB", {"data", 1073741824.0}},
      {"TB", {"data", 1099511627776.0}},
      // time (base: second)
      {"ms", {"time", 0.001}},
      {"s", {"time", 1.0}},
      {"min", {"time", 60.0}},
      {"h", {"time", 3600.0}},
      {"day", {"time", 86400.0}},
      {"week", {"time", 604800.0}},
      // speed (base: metre per second)
      {"mps", {"speed", 1.0}},
      {"kph", {"speed", 1000.0 / 3600.0}},
      {"mph", {"speed", 1609.344 / 3600.0}},
      {"fps", {"speed", 0.3048}},
      // volume (base: litre)
      {"ml", {"volume", 0.001}},
      {"l", {"volume", 1.0}},
      {"m3", {"volume", 1000.0}},
      {"floz", {"volume", 0.0295735295625}},
      {"cup", {"volume", 0.2365882365}},
      {"pt", {"volume", 0.473176473}},
      {"qt", {"volume", 0.946352946}},
      {"gal", {"volume", 3.785411784}},
      // area (base: square metre)
      {"mm2", {"area", 0.000001}},
      {"cm2", {"area", 0.0001}},
      {"m2", {"area", 1.0}},
      {"km2", {"area", 1000000.0}},
      {"ha", {"area", 10000.0}},
      {"acre", {"area", 4046.8564224}},
      // pressure (base: pascal)
      {"Pa", {"pressure", 1.0}},
      {"kPa", {"pressure", 1000.0}},
      {"bar", {"pressure", 100000.0}},
      {"atm", {"pressure", 101325.0}},
      {"psi", {"pressure", 6894.757293168}},
      {"mmHg", {"pressure", 133.322387415}},
      // energy (base: joule)
      {"J", {"energy", 1.0}},
      {"kJ", {"energy", 1000.0}},
      {"cal", {"energy", 4.184}},
      {"kcal", {"energy", 4184.0}},
      {"Wh", {"energy", 3600.0}},
      {"kWh", {"energy", 3600000.0}},
  };
  return table;
}

// Resolves a unit name case-insensitively to its canonical spelling (the form
// used in unit_table() and the temperature units, e.g. "KM" -> "km", "c" ->
// "C"). Returns the canonical name, or "" if no unit matches. The current unit
// set has no case-insensitive collisions, so the mapping is unambiguous.
inline std::string canonical_unit(const std::string &unit) {
  std::string lower;
  lower.reserve(unit.size());
  for (char c : unit) {
    lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  static const std::map<std::string, std::string> lookup = [] {
    std::map<std::string, std::string> map;
    for (const std::string &temp : {std::string("C"), std::string("F"), std::string("K")}) {
      map[std::string(1, static_cast<char>(std::tolower(static_cast<unsigned char>(temp[0]))))] = temp;
    }
    for (const auto &entry : unit_table()) {
      std::string key;
      for (char c : entry.first) {
        key.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
      }
      map[key] = entry.first;
    }
    return map;
  }();
  auto it = lookup.find(lower);
  return it == lookup.end() ? std::string() : it->second;
}

// Converts a temperature between C, F and K. Returns false if a unit is unknown.
inline bool convert_temperature(double value, const std::string &from, const std::string &to, double *out) {
  // Normalise to Celsius first.
  double celsius;
  if (from == "C") {
    celsius = value;
  } else if (from == "F") {
    celsius = (value - 32.0) * 5.0 / 9.0;
  } else if (from == "K") {
    celsius = value - 273.15;
  } else {
    return false;
  }
  if (to == "C") {
    *out = celsius;
  } else if (to == "F") {
    *out = celsius * 9.0 / 5.0 + 32.0;
  } else if (to == "K") {
    *out = celsius + 273.15;
  } else {
    return false;
  }
  return true;
}

// The units of each family in the order they should be displayed (ascending
// unit size). Used when converting to a whole family.
inline const std::vector<std::string> &family_units(const std::string &family) {
  static const std::map<std::string, std::vector<std::string>> units = {
      {"length", {"mm", "cm", "in", "ft", "yd", "m", "km", "mi"}},
      {"mass", {"mg", "g", "oz", "lb", "kg"}},
      {"data", {"B", "KB", "MB", "GB", "TB"}},
      {"temperature", {"C", "F", "K"}},
      {"time", {"ms", "s", "min", "h", "day", "week"}},
      {"speed", {"mps", "kph", "mph", "fps"}},
      {"volume", {"ml", "floz", "cup", "pt", "qt", "l", "gal", "m3"}},
      {"area", {"mm2", "cm2", "m2", "ha", "acre", "km2"}},
      {"pressure", {"Pa", "mmHg", "kPa", "psi", "bar", "atm"}},
      {"energy", {"cal", "J", "kcal", "kJ", "Wh", "kWh"}},
  };
  static const std::vector<std::string> none;
  auto it = units.find(family);
  return it == units.end() ? none : it->second;
}

// Returns the family a unit belongs to (e.g. "length", "mass", "time",
// "temperature"). Throws eval_error if the unit is unknown.
inline std::string family_of(const std::string &unit) {
  std::string canon = canonical_unit(unit);
  if (canon.empty()) {
    throw eval_error("unknown unit '" + unit + "'");
  }
  if (canon == "C" || canon == "F" || canon == "K") {
    return "temperature";
  }
  return unit_table().at(canon).family;
}

// Converts `value` from one unit to another. Throws eval_error on bad units or
// a cross-family conversion.
inline double convert_units(double value, const std::string &from, const std::string &to) {
  std::string from_canon = canonical_unit(from);
  std::string to_canon = canonical_unit(to);
  if (from_canon.empty()) {
    throw eval_error("unknown unit '" + from + "'");
  }
  if (to_canon.empty()) {
    throw eval_error("unknown unit '" + to + "'");
  }
  if (from_canon == to_canon) {
    return value;
  }
  double temp_result;
  bool from_is_temp = (from_canon == "C" || from_canon == "F" || from_canon == "K");
  bool to_is_temp = (to_canon == "C" || to_canon == "F" || to_canon == "K");
  if (from_is_temp || to_is_temp) {
    if (from_is_temp && to_is_temp && convert_temperature(value, from_canon, to_canon, &temp_result)) {
      return finite_or_throw(temp_result);
    }
    throw eval_error("cannot convert between '" + from_canon + "' and '" + to_canon + "'");
  }

  const auto &table = unit_table();
  const linear_unit &from_unit = table.at(from_canon);
  const linear_unit &to_unit = table.at(to_canon);
  if (from_unit.family != to_unit.family) {
    throw eval_error("cannot convert '" + from_canon + "' (" + from_unit.family + ") to '" + to_canon + "' ("
                     + to_unit.family + ")");
  }
  return finite_or_throw(value * from_unit.to_base / to_unit.to_base);
}

// Converts `value` from `from` to every other unit in the same family, in the
// fixed display order from family_units(). Throws eval_error if `from` is
// unknown.
inline std::vector<std::pair<std::string, double>> convert_to_family(double value, const std::string &from) {
  std::vector<std::pair<std::string, double>> out;
  const std::string from_canon = canonical_unit(from);
  const std::string family = family_of(from);
  for (const std::string &unit : family_units(family)) {
    if (unit != from_canon) {
      out.emplace_back(unit, convert_units(value, from_canon, unit));
    }
  }
  return out;
}

#endif // CALC_ENGINE_HPP
