// Unit tests for the calc example: the cap-free expression engine and unit
// conversion (examples/calc_engine.hpp) and the cap argument parser
// (examples/calc.hpp, which also pulls in the engine).

#define CATCH_CONFIG_MAIN
#include "../examples/calc.hpp"
#include "catch.hpp"

using std::string;
using std::vector;

// Evaluates an expression in radian mode (the default).
static double evald(const string &expr) {
  evaluator ev;
  return ev.eval(expr);
}

TEST_CASE("arithmetic operators", "calc") {
  REQUIRE(evald("1 + 2") == Approx(3));
  REQUIRE(evald("7 - 3") == Approx(4));
  REQUIRE(evald("6 * 7") == Approx(42));
  REQUIRE(evald("9 / 2") == Approx(4.5));
  REQUIRE(evald("7 // 2") == Approx(3));
  REQUIRE(evald("7 % 3") == Approx(1));
}

TEST_CASE("operator precedence and grouping", "calc") {
  REQUIRE(evald("2 + 3 * 4") == Approx(14));
  REQUIRE(evald("(2 + 3) * 4") == Approx(20));
  REQUIRE(evald("2 + 3 * (4 - 1)") == Approx(11));
  REQUIRE(evald("-2 ** 2") == Approx(-4)); // unary minus binds looser than **
}

TEST_CASE("power is right associative", "calc") {
  REQUIRE(evald("2 ** 10") == Approx(1024));
  REQUIRE(evald("2 ** 3 ** 2") == Approx(512)); // 2 ** (3 ** 2), not (2 ** 3) ** 2
  REQUIRE(evald("2 ** -1") == Approx(0.5));
}

TEST_CASE("unary operators", "calc") {
  REQUIRE(evald("-5") == Approx(-5));
  REQUIRE(evald("--5") == Approx(5));
  REQUIRE(evald("+-+3") == Approx(-3));
}

TEST_CASE("constants", "calc") {
  REQUIRE(evald("pi") == Approx(3.14159265358979));
  REQUIRE(evald("e") == Approx(2.71828182845905));
  REQUIRE(evald("tau") == Approx(2 * 3.14159265358979));
}

TEST_CASE("scientific functions", "calc") {
  REQUIRE(evald("sqrt(16)") == Approx(4));
  REQUIRE(evald("cbrt(27)") == Approx(3));
  REQUIRE(evald("exp(0)") == Approx(1));
  REQUIRE(evald("ln(e)") == Approx(1));
  REQUIRE(evald("log(e)") == Approx(1));
  REQUIRE(evald("log2(8)") == Approx(3));
  REQUIRE(evald("log10(1000)") == Approx(3));
  REQUIRE(evald("pow(2, 5)") == Approx(32));
  REQUIRE(evald("hypot(3, 4)") == Approx(5));
  REQUIRE(evald("abs(-3.5)") == Approx(3.5));
  REQUIRE(evald("floor(2.7)") == Approx(2));
  REQUIRE(evald("ceil(2.1)") == Approx(3));
  REQUIRE(evald("round(2.5)") == Approx(3));
  REQUIRE(evald("trunc(2.9)") == Approx(2));
}

TEST_CASE("trigonometric identity", "calc") {
  REQUIRE(evald("sin(pi/4)**2 + cos(pi/4)**2") == Approx(1));
  REQUIRE(evald("atan2(1, 1)") == Approx(3.14159265358979 / 4));
}

TEST_CASE("angle unit conversion functions", "calc") {
  REQUIRE(evald("sin(radians(30))") == Approx(0.5));
  REQUIRE(evald("cos(radians(60))") == Approx(0.5));
  REQUIRE(evald("tan(radians(45))") == Approx(1));
  REQUIRE(evald("degrees(pi)") == Approx(180));
  REQUIRE(evald("radians(180)") == Approx(3.14159265358979));
}

TEST_CASE("inverse hyperbolic and special functions", "calc") {
  REQUIRE(evald("asinh(0)") == Approx(0));
  REQUIRE(evald("acosh(1)") == Approx(0));
  REQUIRE(evald("atanh(0)") == Approx(0));
  REQUIRE(evald("gamma(5)") == Approx(24));
  REQUIRE(evald("lgamma(1)") == Approx(0));
  REQUIRE(evald("erf(0)") == Approx(0));
  REQUIRE(evald("erfc(0)") == Approx(1));
  REQUIRE(evald("expm1(0)") == Approx(0));
  REQUIRE(evald("log1p(0)") == Approx(0));
  REQUIRE(evald("copysign(3, -1)") == Approx(-3));
  REQUIRE(evald("sign(-5)") == Approx(-1));
}

TEST_CASE("integer and combinatorial functions", "calc") {
  REQUIRE(evald("factorial(5)") == Approx(120));
  REQUIRE(evald("gcd(12, 18)") == Approx(6));
  REQUIRE(evald("lcm(4, 6)") == Approx(12));
  REQUIRE(evald("comb(5, 2)") == Approx(10));
  REQUIRE(evald("perm(5, 2)") == Approx(20));
  REQUIRE(evald("comb(5, 6)") == Approx(0)); // k > n
}

TEST_CASE("clamp", "calc") {
  REQUIRE(evald("clamp(15, 0, 10)") == Approx(10));
  REQUIRE(evald("clamp(-3, 0, 10)") == Approx(0));
  REQUIRE(evald("clamp(5, 0, 10)") == Approx(5));
}

TEST_CASE("aggregate statistics", "calc") {
  REQUIRE(evald("sum(1, 2, 3, 4)") == Approx(10));
  REQUIRE(evald("prod(1, 2, 3, 4)") == Approx(24));
  REQUIRE(evald("mean(2, 4, 6)") == Approx(4));
  REQUIRE(evald("median(3, 1, 2)") == Approx(2));
  REQUIRE(evald("median(1, 2, 3, 4)") == Approx(2.5));
  REQUIRE(evald("variance(2, 4, 4, 4, 5, 5, 7, 9)") == Approx(4));
  REQUIRE(evald("stdev(2, 4, 4, 4, 5, 5, 7, 9)") == Approx(2));
}

TEST_CASE("split_values flattens comma- and space-separated lists", "calc") {
  using V = std::vector<std::string>;
  const V expected = {"1", "2", "3", "4"};
  REQUIRE(split_values({"1", "2", "3", "4"}) == expected);  // already separate
  REQUIRE(split_values({"1 2 3 4"}) == expected);           // one space-separated arg
  REQUIRE(split_values({"1,2,3,4"}) == expected);           // one comma-separated arg
  REQUIRE(split_values({"1, 2,  3 ,4"}) == expected);       // mixed separators / padding
  REQUIRE(split_values({"1,2", "3", "4"}) == expected);     // mixed args
  REQUIRE(split_values({"1+1", "2*2"}) == V{"1+1", "2*2"}); // expressions are preserved
  REQUIRE(split_values({"", " , ", "5"}) == V{"5"});        // empty fields dropped
  REQUIRE(split_values({}).empty());
}

TEST_CASE("domain errors produce a descriptive eval_error", "calc") {
  REQUIRE_THROWS_AS(evald("sqrt(-1)"), eval_error);
  REQUIRE_THROWS_AS(evald("log(0)"), eval_error);
  REQUIRE_THROWS_AS(evald("log(-5)"), eval_error);
  REQUIRE_THROWS_AS(evald("asin(2)"), eval_error);
  REQUIRE_THROWS_AS(evald("acos(-2)"), eval_error);
  REQUIRE_THROWS_AS(evald("acosh(0)"), eval_error);
  REQUIRE_THROWS_AS(evald("atanh(1)"), eval_error);
  REQUIRE_THROWS_AS(evald("factorial(-1)"), eval_error);
  REQUIRE_THROWS_AS(evald("factorial(2.5)"), eval_error);
  REQUIRE_THROWS_AS(evald("gcd(1.5, 2)"), eval_error);
  REQUIRE_THROWS_AS(evald("comb(-1, 2)"), eval_error);
  REQUIRE_THROWS_AS(evald("clamp(5, 10, 0)"), eval_error);
  REQUIRE_THROWS_AS(evald("fmod(1, 0)"), eval_error);
  REQUIRE_THROWS_AS(evald("gamma(-2)"), eval_error);
}

TEST_CASE("wrong argument count produces a descriptive eval_error", "calc") {
  REQUIRE_THROWS_AS(evald("sin()"), eval_error);
  REQUIRE_THROWS_AS(evald("pow(2)"), eval_error);
  REQUIRE_THROWS_AS(evald("sqrt(1, 2, 3)"), eval_error);
  REQUIRE_THROWS_AS(evald("mean()"), eval_error);
  REQUIRE_THROWS_AS(evald("clamp(1, 2)"), eval_error);
}

TEST_CASE("non-finite results are reported as errors", "calc") {
  // Overflow to infinity, at the operation that produces it (per-operation detection).
  REQUIRE_THROWS_AS(evald("2**1024"), eval_error);
  REQUIRE_THROWS_AS(evald("3**1000 + 1/2"), eval_error);
  REQUIRE_THROWS_AS(evald("1 / 3**1000"), eval_error); // overflow at 3**1000 before the division
  REQUIRE_THROWS_AS(evald("atan(3**1000)"), eval_error);
  REQUIRE_THROWS_AS(evald("exp(1000)"), eval_error);
  // NaN-producing operations.
  REQUIRE_THROWS_AS(evald("3**1000 * 0"), eval_error);
  // The // operator guards division by zero like / and %.
  REQUIRE_THROWS_AS(evald("0 // 0"), eval_error);
  REQUIRE_THROWS_AS(evald("5 // 0"), eval_error);
  // There is no way to introduce infinity: `inf` is not a known name.
  REQUIRE_THROWS_AS(evald("inf"), eval_error);
}

TEST_CASE("integer functions reject out-of-range and runaway inputs", "calc") {
  // Would overflow double or spin a huge loop; rejected up front, no UB, no hang.
  REQUIRE_THROWS_AS(evald("factorial(171)"), eval_error);
  REQUIRE_THROWS_AS(evald("factorial(1e18)"), eval_error);
  REQUIRE_THROWS_AS(evald("factorial(1e19)"), eval_error);
  REQUIRE_THROWS_AS(evald("perm(1e15, 1e15)"), eval_error);
  REQUIRE_THROWS_AS(evald("gcd(-9223372036854775808, 1)"), eval_error);
  REQUIRE_THROWS_AS(evald("lcm(2, 9223372036854775807)"), eval_error);
  // Boundary that still works.
  REQUIRE(evald("factorial(170)") > 0);
}

TEST_CASE("deeply nested expressions error instead of overflowing the stack", "calc") {
  // Reasonable nesting still evaluates.
  REQUIRE(evald(string(100, '(') + "7" + string(100, ')')) == Approx(7));

  // Pathological nesting yields a clean error rather than a crash (SIGSEGV).
  REQUIRE_THROWS_AS(evald(string(50000, '(') + "1" + string(50000, ')')), eval_error);
  REQUIRE_THROWS_AS(evald(string(50000, '-') + "1"), eval_error);
}

TEST_CASE("variadic min and max", "calc") {
  REQUIRE(evald("min(3, 1, 2)") == Approx(1));
  REQUIRE(evald("max(3, 1, 2)") == Approx(3));
  REQUIRE(evald("min(42)") == Approx(42));
}

TEST_CASE("scientific notation literals", "calc") {
  REQUIRE(evald("1e3") == Approx(1000));
  REQUIRE(evald("2.5e-2") == Approx(0.025));
}

TEST_CASE("expression errors throw eval_error", "calc") {
  REQUIRE_THROWS_AS(evald("1 +"), eval_error);
  REQUIRE_THROWS_AS(evald("2 +* 3"), eval_error);
  REQUIRE_THROWS_AS(evald("(1 + 2"), eval_error);
  REQUIRE_THROWS_AS(evald("1 / 0"), eval_error);
  REQUIRE_THROWS_AS(evald("1 % 0"), eval_error);
  REQUIRE_THROWS_AS(evald("nope(1)"), eval_error);
  REQUIRE_THROWS_AS(evald("unknown_name"), eval_error);
  REQUIRE_THROWS_AS(evald("sqrt(1, 2)"), eval_error); // wrong arity
}

TEST_CASE("unit conversion: length", "calc") {
  REQUIRE(convert_units(100, "m", "km") == Approx(0.1));
  REQUIRE(convert_units(1, "mi", "m") == Approx(1609.344));
  REQUIRE(convert_units(12, "in", "ft") == Approx(1));
}

TEST_CASE("unit conversion: mass", "calc") {
  REQUIRE(convert_units(1, "kg", "g") == Approx(1000));
  REQUIRE(convert_units(1, "kg", "lb") == Approx(2.2046226));
  // oz is exactly 1/16 lb, so the round-trip must be exact (tight epsilon, not the loose default).
  REQUIRE(convert_units(16, "oz", "lb") == Approx(1.0).epsilon(1e-12));
  REQUIRE(convert_units(1, "lb", "oz") == Approx(16.0).epsilon(1e-12));
}

TEST_CASE("unit conversion: data", "calc") {
  REQUIRE(convert_units(1, "GB", "MB") == Approx(1024));
  REQUIRE(convert_units(1048576, "B", "MB") == Approx(1));
}

TEST_CASE("unit conversion: time", "calc") {
  REQUIRE(convert_units(1, "h", "min") == Approx(60));
  REQUIRE(convert_units(1, "day", "h") == Approx(24));
  REQUIRE(convert_units(1000, "ms", "s") == Approx(1));
  REQUIRE(convert_units(1, "week", "day") == Approx(7));
}

TEST_CASE("unit conversion: speed", "calc") {
  REQUIRE(convert_units(36, "kph", "mps") == Approx(10));
  REQUIRE(convert_units(60, "mph", "kph") == Approx(96.56064));
}

TEST_CASE("unit conversion: volume", "calc") {
  REQUIRE(convert_units(1, "l", "ml") == Approx(1000));
  REQUIRE(convert_units(1, "gal", "qt") == Approx(4));
  REQUIRE(convert_units(1, "m3", "l") == Approx(1000));
}

TEST_CASE("unit conversion: area", "calc") {
  REQUIRE(convert_units(1, "m2", "cm2") == Approx(10000));
  REQUIRE(convert_units(1, "ha", "m2") == Approx(10000));
  REQUIRE(convert_units(1, "km2", "ha") == Approx(100));
}

TEST_CASE("unit conversion: pressure", "calc") {
  REQUIRE(convert_units(1, "bar", "Pa") == Approx(100000));
  REQUIRE(convert_units(1, "atm", "kPa") == Approx(101.325));
}

TEST_CASE("unit conversion: energy", "calc") {
  REQUIRE(convert_units(1, "kcal", "cal") == Approx(1000));
  REQUIRE(convert_units(1, "kWh", "J") == Approx(3600000));
  REQUIRE(convert_units(1, "kJ", "J") == Approx(1000));
}

TEST_CASE("unit conversion: temperature is affine", "calc") {
  REQUIRE(convert_units(32, "F", "C") == Approx(0));
  REQUIRE(convert_units(100, "C", "F") == Approx(212));
  REQUIRE(convert_units(0, "C", "K") == Approx(273.15));
  REQUIRE(convert_units(300, "K", "C") == Approx(26.85));
}

TEST_CASE("unit conversion: identity and errors", "calc") {
  REQUIRE(convert_units(5, "m", "m") == Approx(5));
  REQUIRE_THROWS_AS(convert_units(1, "m", "kg"), eval_error);     // cross-family
  REQUIRE_THROWS_AS(convert_units(1, "m", "C"), eval_error);      // length vs temperature
  REQUIRE_THROWS_AS(convert_units(1, "parsec", "m"), eval_error); // unknown unit
}

TEST_CASE("family_of classifies units", "calc") {
  REQUIRE(family_of("km") == "length");
  REQUIRE(family_of("lb") == "mass");
  REQUIRE(family_of("GB") == "data");
  REQUIRE(family_of("F") == "temperature");
  REQUIRE_THROWS_AS(family_of("parsec"), eval_error);
}

TEST_CASE("unit matching is case-insensitive", "calc") {
  REQUIRE(canonical_unit("GB") == "GB");
  REQUIRE(canonical_unit("Gb") == "GB");
  REQUIRE(canonical_unit("gb") == "GB");
  REQUIRE(canonical_unit("KM") == "km");
  REQUIRE(canonical_unit("c") == "C");
  REQUIRE(canonical_unit("parsec").empty());

  REQUIRE(convert_units(1, "gb", "mb") == Approx(1024));
  REQUIRE(convert_units(100, "f", "c") == Approx(37.7777778));
  REQUIRE(convert_units(100, "M", "KM") == Approx(0.1));
  REQUIRE(family_of("gB") == "data");
}

TEST_CASE("convert_to_family converts to every other unit in the family", "calc") {
  auto temps = convert_to_family(0, "C");
  REQUIRE(temps.size() == 2);
  std::map<string, double> by_unit;
  for (const auto &entry : temps) {
    by_unit[entry.first] = entry.second;
  }
  REQUIRE(by_unit.count("C") == 0); // the source unit is excluded
  REQUIRE(by_unit.at("F") == Approx(32));
  REQUIRE(by_unit.at("K") == Approx(273.15));

  auto lengths = convert_to_family(1000, "m");
  REQUIRE(lengths.size() == 7); // 8 length units minus the source "m"
  std::map<string, double> len;
  for (const auto &entry : lengths) {
    len[entry.first] = entry.second;
  }
  REQUIRE(len.count("m") == 0);
  REQUIRE(len.at("km") == Approx(1));
  REQUIRE(len.at("cm") == Approx(100000));

  vector<string> order;
  for (const auto &entry : lengths) {
    order.push_back(entry.first);
  }
  REQUIRE(order == vector<string>{"mm", "cm", "in", "ft", "yd", "km", "mi"}); // ascending unit size

  auto data = convert_to_family(1, "GB");
  vector<string> data_order;
  for (const auto &entry : data) {
    data_order.push_back(entry.first);
  }
  REQUIRE(data_order == vector<string>{"B", "KB", "MB", "TB"}); // ascending unit size

  REQUIRE_THROWS_AS(convert_to_family(1, "parsec"), eval_error);
}

TEST_CASE("number formatting trims trailing zeros", "calc") {
  REQUIRE(format_number(6.0, 4) == "6");
  REQUIRE(format_number(0.1, 4) == "0.1");
  REQUIRE(format_number(3.14159, 2) == "3.14");
  REQUIRE(format_number(2.5, 0) == "2"); // rounds to even-ish via fixed precision 0
}

TEST_CASE("number formatting normalizes negative zero", "calc") {
  REQUIRE(format_number(-0.0, 4) == "0");
  REQUIRE(format_number(-0.0, 0) == "0");
  REQUIRE(format_number(0.0, 4) == "0");
  // Reached through real expressions, not just the literal.
  REQUIRE(evald("0 * -1") == Approx(0.0));
  REQUIRE(format_number(evald("0 * -1"), 4) == "0");
  // A genuinely negative value keeps its sign.
  REQUIRE(format_number(-0.5, 4) == "-0.5");
}

TEST_CASE("operator associativity and whitespace", "calc") {
  REQUIRE(evald("10 - 3 - 2") == Approx(5));   // left-associative subtraction
  REQUIRE(evald("100 / 5 / 2") == Approx(10)); // left-associative division
  REQUIRE(evald("  2   +\t3 ") == Approx(5));  // arbitrary whitespace
  REQUIRE(evald("((((1+1))))") == Approx(2));  // deep nesting
  REQUIRE(evald("2 * -3") == Approx(-6));      // unary minus after operator
  REQUIRE(evald("-(2 + 3)") == Approx(-5));    // unary minus on a group
}

TEST_CASE("floor division and modulo with negatives", "calc") {
  REQUIRE(evald("7 // 2") == Approx(3));
  REQUIRE(evald("-7 // 2") == Approx(-4)); // floor toward negative infinity
  REQUIRE(evald("7 % 3") == Approx(1));
  REQUIRE(evald("-7 % 3") == Approx(-1)); // fmod keeps sign of dividend
}

TEST_CASE("power edge cases", "calc") {
  REQUIRE(evald("2 ** 0") == Approx(1));
  REQUIRE(evald("0 ** 0") == Approx(1));
  REQUIRE(evald("(-2) ** 3") == Approx(-8));
  REQUIRE(evald("4 ** 0.5") == Approx(2));
  REQUIRE(evald("2 ** 2 ** 3") == Approx(256)); // right-assoc: 2 ** (2 ** 3)
}

TEST_CASE("combinatorics and gcd/lcm edge cases", "calc") {
  REQUIRE(evald("comb(5, 0)") == Approx(1));
  REQUIRE(evald("comb(5, 5)") == Approx(1));
  REQUIRE(evald("perm(5, 0)") == Approx(1));
  REQUIRE(evald("factorial(0)") == Approx(1));
  REQUIRE(evald("factorial(1)") == Approx(1));
  REQUIRE(evald("gcd(0, 5)") == Approx(5));
  REQUIRE(evald("gcd(-12, 18)") == Approx(6)); // operates on magnitudes
  REQUIRE(evald("lcm(0, 5)") == Approx(0));
  REQUIRE(evald("lcm(4, 6)") == Approx(12));
}

TEST_CASE("combinatorics use exact integer arithmetic with symmetry and overflow checks", "calc") {
  // Symmetry C(n,k)=C(n,n-k) keeps the running product small, so a near-edge k no longer
  // overflows the numerator before the division (previously comb(1000,999) reported infinity).
  REQUIRE(evald("comb(1000, 999)") == Approx(1000));
  REQUIRE(evald("comb(1000, 998)") == Approx(499500));
  REQUIRE(evald("comb(100000, 99999)") == Approx(100000));
  // Exact mid-range value that the old double accumulator got wrong by accumulated rounding.
  REQUIRE(evald("comb(50, 25)") == Approx(126410606437752.0));
  // Values that fit in unsigned long long are computed, not rejected: comb(67,33) ~ 1.42e19 is the
  // largest central binomial that fits in 64 bits, and the gcd reduction keeps the intermediate
  // product in range so it is not falsely flagged as overflow.
  REQUIRE(evald("comb(67, 33)") == 14226520737620288370.0);
  // Results that genuinely exceed unsigned long long raise an error instead of returning a wrong
  // finite value: perm(24,20) ~ 2.6e22 and comb(68,34) ~ 2.85e19 both overflow 64 bits.
  REQUIRE_THROWS_AS(evald("perm(24, 20)"), eval_error);
  REQUIRE_THROWS_AS(evald("comb(68, 34)"), eval_error);
}

TEST_CASE("single-argument aggregates", "calc") {
  REQUIRE(evald("min(42)") == Approx(42));
  REQUIRE(evald("max(42)") == Approx(42));
  REQUIRE(evald("mean(7)") == Approx(7));
  REQUIRE(evald("median(7)") == Approx(7));
  REQUIRE(evald("variance(5)") == Approx(0));
  REQUIRE(evald("stdev(5)") == Approx(0));
}

// ---------------------------------------------------------------------------
// CLI argument parsing (examples/calc.hpp). These exercise the cap app
// definition directly via parse_list, without going through main().
// ---------------------------------------------------------------------------

TEST_CASE("CLI: bare expression is a positional, no subcommand", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "1 + 2"});
  REQUIRE_FALSE(m.is_subcommand());
  REQUIRE(m.is_present("expression"));
  REQUIRE(m.values_of("expression")[0] == "1 + 2");
}

TEST_CASE("CLI: multiple expression tokens are collected", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "1", "+", "2"});
  std::vector<std::string> parts = m.values_of("expression");
  REQUIRE(parts.size() == 3);
  REQUIRE(parts[0] == "1");
  REQUIRE(parts[2] == "2");
}

TEST_CASE("CLI: global precision and format defaults", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "pi"});
  REQUIRE(m.value_of("precision") == "4");
  REQUIRE(m.value_of("format") == "text");
}

TEST_CASE("CLI: global options before and after take effect", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "-p", "6", "--format", "json", "pi"});
  REQUIRE(m["precision"].as<int>() == 6);
  REQUIRE(m.value_of("format") == "json");
}

TEST_CASE("CLI: subcommand aliases route to the canonical subcommand", "calc-cli") {
  cap::app app = build_app();
  REQUIRE(app.parse_list({"calc", "conv", "100", "m", "km"}).subcommand() == "convert");

  cap::app app2 = build_app();
  REQUIRE(app2.parse_list({"calc", "cvt", "100", "m", "km"}).subcommand() == "convert");

  cap::app app3 = build_app();
  REQUIRE(app3.parse_list({"calc", "seq", "--to", "5"}).subcommand() == "sequence");

  cap::app app4 = build_app();
  REQUIRE(app4.parse_list({"calc", "sequence", "--to", "5"}).subcommand() == "sequence");
}

TEST_CASE("CLI: format only accepts its possible values", "calc-cli") {
  cap::app app = build_app();
  REQUIRE_THROWS_AS(app.parse_list({"calc", "--format", "xml", "1"}), cap::cap_exception);
}

TEST_CASE("CLI: stats subcommand", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "stats", "1", "2", "3"});
  REQUIRE(m.is_subcommand("stats"));
  REQUIRE(m.values_of("values").size() == 3);
}

TEST_CASE("CLI: stats --sort accepts only valid orders", "calc-cli") {
  cap::app app = build_app();
  REQUIRE_NOTHROW(app.parse_list({"calc", "stats", "--sort", "asc", "1", "2"}));
  cap::app app2 = build_app();
  REQUIRE_NOTHROW(app2.parse_list({"calc", "stats", "--sort", "desc", "1", "2"}));
  cap::app app3 = build_app();
  REQUIRE_THROWS_AS(app3.parse_list({"calc", "stats", "--sort", "sideways", "1"}), cap::cap_exception);
  // "none" is no longer a valid order; omit --sort to keep input order instead.
  cap::app app4 = build_app();
  REQUIRE_THROWS_AS(app4.parse_list({"calc", "stats", "--sort", "none", "1"}), cap::cap_exception);
  // Omitting --sort is valid (values stay in input order).
  cap::app app5 = build_app();
  REQUIRE_NOTHROW(app5.parse_list({"calc", "stats", "1", "2", "3"}));
}

TEST_CASE("CLI: seq requires --to", "calc-cli") {
  cap::app app = build_app();
  REQUIRE_THROWS_AS(app.parse_list({"calc", "seq", "--from", "0"}), cap::cap_exception);
}

TEST_CASE("CLI: seq --step and --count conflict", "calc-cli") {
  cap::app app = build_app();
  REQUIRE_THROWS_AS(app.parse_list({"calc", "seq", "--to", "5", "--step", "1", "--count", "3"}), cap::cap_exception);
}

TEST_CASE("CLI: seq --step reverse marker", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "seq", "--from", "5", "--to", "1", "!", "--step", "1"});
  REQUIRE(m.is_subcommand("sequence"));
  REQUIRE(m["step"].is_reversed());
}

TEST_CASE("CLI: global option before subcommand reaches the subcommand", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "--format", "json", "stats", "1", "2", "3"});
  REQUIRE(m.is_subcommand("stats"));
  REQUIRE(m.value_of("format") == "json");
}

TEST_CASE("CLI: convert accepts value, from and optional to", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "convert", "100", "m", "km"});
  REQUIRE(m.is_subcommand("convert"));
  REQUIRE(m.value_of("value") == "100");
  REQUIRE(m.value_of("from") == "m");
  REQUIRE(m.value_of("to") == "km");

  cap::app app2 = build_app();
  cap::arg_matches m2 = app2.parse_list({"calc", "convert", "100", "m"});
  REQUIRE(m2.is_subcommand("convert"));
  REQUIRE(m2.value_of("value") == "100");
  REQUIRE(m2.value_of("from") == "m");
  REQUIRE_FALSE(m2.is_present("to"));

  cap::app app3 = build_app();
  REQUIRE_THROWS_AS(app3.parse_list({"calc", "convert", "100"}), cap::cap_exception);
}

TEST_CASE("CLI: hidden debug flag is accepted", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "--debug-tokens", "1+1"});
  REQUIRE(m.is_present("debug-tokens"));
}

TEST_CASE("CLI: unknown argument is rejected where hyphen values are not allowed", "calc-cli") {
  cap::app app = build_app();
  REQUIRE_THROWS_AS(app.parse_list({"calc", "seq", "--nonsense", "--to", "5"}), cap::cap_exception);
}

TEST_CASE("CLI: allow_hyphen_values lets positionals take negative numbers and expressions", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "stats", "-10", "-4.6667", "0.6667", "6"});
  REQUIRE(m.is_subcommand("stats"));
  REQUIRE(m.values_of("values") == std::vector<std::string>{"-10", "-4.6667", "0.6667", "6"});

  cap::app app2 = build_app();
  cap::arg_matches m2 = app2.parse_list({"calc", "stats", "-10 -4.6667 0.6667 6"});
  REQUIRE(m2.values_of("values") == std::vector<std::string>{"-10 -4.6667 0.6667 6"});

  cap::app app3 = build_app();
  cap::arg_matches m3 = app3.parse_list({"calc", "-3 + 5"});
  REQUIRE(m3.values_of("expression") == std::vector<std::string>{"-3 + 5"});

  cap::app app4 = build_app();
  cap::arg_matches m4 = app4.parse_list({"calc", "stats", "--sort", "desc", "-5", "1"});
  REQUIRE(m4.value_of("sort") == "desc");
  REQUIRE(m4.values_of("values") == std::vector<std::string>{"-5", "1"});
}

TEST_CASE("CLI: convert accepts negative values via allow_hyphen_values", "calc-cli") {
  cap::app app = build_app();
  cap::arg_matches m = app.parse_list({"calc", "convert", "-40", "F", "C"});
  REQUIRE(m.is_subcommand("convert"));
  REQUIRE(m.value_of("value") == "-40");
  REQUIRE(m.value_of("from") == "F");
  REQUIRE(m.value_of("to") == "C");
}
