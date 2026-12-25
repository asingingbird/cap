#ifndef CALC_HPP
#define CALC_HPP

// calc — the cap application definition for the calc example. It is split out
// from calc.cpp so the argument parser can be unit-tested (see
// tests/test_calc.cpp) without going through main(). Pulls in the cap-free
// expression engine from calc_engine.hpp.

#include "../include/cap.hpp"
#include "calc_engine.hpp"

inline cap::app build_app() {
  return cap::app::build("calc")
      .version("1.0.0")
      .long_version("calc 1.0.0 — built on cap")
      .author("asingingbird.cb")
      .contact_info("https://github.com/asingingbird/cap")
      .copyright("Public domain example.")
      // Short help (-h): list the expression keywords grouped by category.
      .description(
          "A command line calculator.\n"
          "\n"
          "Constants:    e, pi, tau\n"
          "Powers/logs:  cbrt, exp, expm1, hypot, pow, sqrt, ln, log, log10, log1p, log2\n"
          "Rounding:     ceil, floor, round, trunc, abs, sign, clamp, copysign, fmod\n"
          "Trigonometry: cos, sin, tan, acos, asin, atan, atan2, cosh, sinh, tanh,\n"
          "              acosh, asinh, atanh, degrees, radians\n"
          "Special:      erf, erfc, gamma, lgamma\n"
          "Integer:      gcd, lcm, comb, factorial, perm\n"
          "Aggregates:   max, min, prod, sum, mean, median, stdev, variance\n")
      // Long help (--help): explain each expression keyword.
      .long_description(
          "A command line calculator.\n"
          "\n"
          "OPERATORS:\n"
          "    +  -  *  /     addition, subtraction, multiplication, division\n"
          "    //             floor division (3 // 2 = 1)\n"
          "    %              modulo / remainder (7 % 3 = 1)\n"
          "    **             exponentiation, right-associative (2 ** 3 ** 2 = 512)\n"
          "    ( )            grouping\n"
          "\n"
          "CONSTANTS:\n"
          "    e              2.71828182845905 (base of the natural logarithm)\n"
          "    pi             3.14159265358979 (ratio of circumference to diameter)\n"
          "    tau            6.28318530717959 (2 * pi)\n"
          "\n"
          "POWERS & LOGARITHMS:\n"
          "    cbrt(x)        cube root\n"
          "    exp(x)         e raised to the power x\n"
          "    expm1(x)       exp(x) - 1, accurate for small x\n"
          "    hypot(x, y)    sqrt(x*x + y*y), the Euclidean distance\n"
          "    pow(x, y)      x raised to the power y\n"
          "    sqrt(x)        square root (x >= 0)\n"
          "    ln(x)          natural logarithm (x > 0)\n"
          "    log(x)         natural logarithm (x > 0)\n"
          "    log10(x)       base-10 logarithm (x > 0)\n"
          "    log1p(x)       ln(1 + x), accurate for small x (x > -1)\n"
          "    log2(x)        base-2 logarithm (x > 0)\n"
          "\n"
          "ROUNDING & SIGN:\n"
          "    ceil(x)           smallest integer not less than x\n"
          "    floor(x)          largest integer not greater than x\n"
          "    round(x)          nearest integer\n"
          "    trunc(x)          integer part (toward zero)\n"
          "    abs(x)            absolute value\n"
          "    sign(x)           -1, 0 or 1 according to the sign of x\n"
          "    clamp(x, lo, hi)  x limited to the range [lo, hi]\n"
          "    copysign(x, y)    magnitude of x with the sign of y\n"
          "    fmod(x, y)        floating-point remainder of x / y\n"
          "\n"
          "TRIGONOMETRY (arguments in radians; use radians()/degrees() to convert):\n"
          "    cos(x)         cosine\n"
          "    sin(x)         sine\n"
          "    tan(x)         tangent\n"
          "    acos(x)        inverse cosine\n"
          "    asin(x)        inverse sine\n"
          "    atan(x)        inverse tangent\n"
          "    atan2(y, x)    angle of the point (x, y) from the x-axis\n"
          "    cosh(x)        hyperbolic cosine\n"
          "    sinh(x)        hyperbolic sine\n"
          "    tanh(x)        hyperbolic tangent\n"
          "    acosh(x)       inverse hyperbolic cosine\n"
          "    asinh(x)       inverse hyperbolic sine\n"
          "    atanh(x)       inverse hyperbolic tangent\n"
          "    degrees(x)     convert x radians to degrees\n"
          "    radians(x)     convert x degrees to radians\n"
          "\n"
          "SPECIAL FUNCTIONS:\n"
          "    erf(x)         error function\n"
          "    erfc(x)        complementary error function\n"
          "    gamma(x)       the gamma function (factorial generalisation)\n"
          "    lgamma(x)      natural log of the absolute value of gamma(x)\n"
          "\n"
          "INTEGER & COMBINATORICS:\n"
          "    gcd(a, b)      greatest common divisor\n"
          "    lcm(a, b)      least common multiple\n"
          "    comb(n, k)     number of combinations (n choose k)\n"
          "    factorial(n)   n! for a non-negative integer n\n"
          "    perm(n, k)     number of permutations\n"
          "\n"
          "AGGREGATES (one or more arguments):\n"
          "    max(...)       largest argument\n"
          "    min(...)       smallest argument\n"
          "    prod(...)      product of the arguments\n"
          "    sum(...)       sum of the arguments\n"
          "    mean(...)      average value\n"
          "    median(...)    middle value\n"
          "    stdev(...)     population standard deviation\n"
          "    variance(...)  population variance\n")
      .colored_help()
      .sort_help_message()
      .term_width(80)
      .examples(
          "calc \"2 + 3 * (4 - 1)\"\n"
          "calc \"sin(radians(30))\"\n"
          "calc -p 6 \"pi\"\n"
          "calc stats \"1+1\" 4 \"2*2\" 5\n"
          "calc seq --from 0 --to \"2*pi\" --step \"pi/2\"")
      // -------- global arguments (usable before or after any subcommand) --------
      .add_flag(cap::flag::build("verbose").arg_short('v').arg_long("verbose").multiple().global().help(
          "Show diagnostics; repeat (-vv) for more detail."))
      .add_option(cap::option::build("precision")
                      .arg_short('p')
                      .arg_long("precision")
                      .value_name("N")
                      .default_value("4")
                      .global()
                      .help("Number of decimal places to display. Values smaller than this "
                            "precision display as 0; increase N to see them."))
      .add_option(cap::option::build("format")
                      .arg_short('f')
                      .arg_long("format")
                      .value_name("FMT")
                      .possible_values({"text", "csv", "json"}, true)
                      .default_value("text")
                      .global()
                      .help("Output format."))
      .add_flag(cap::flag::build("debug-tokens")
                    .arg_long("debug-tokens")
                    .global()
                    .hide()
                    .help("Dump the tokenizer output (internal)."))
      // -------- bare invocation evaluates an expression (the default path) --------
      .add_positional(cap::positional::build("expression")
                          .value_name("EXPR")
                          .multiple()
                          .allow_hyphen_values()
                          .help("Expression to evaluate; if omitted, read from stdin.")
                          .long_help("One or more tokens forming an expression to evaluate, e.g. "
                                     "\"2 + 3 * (4 - 1)\". Multiple arguments are joined with spaces, so "
                                     "both calc \"1 + 2\" and calc 1 + 2 work. If no expression is given, "
                                     "it is read from standard input."))
      // -------- subcommands for the non-pure-calculation operations --------
      .add_subcommand(
          cap::subcommand::build("stats")
              .description("Compute statistics over a list of expressions.")
              .examples("calc stats 1 2 3 4\n"
                        "calc stats \"1, 2, 3, 4\"\n"
                        "calc stats \"1+1\" \"2*2\" 5\n"
                        "calc --format json stats --sort desc 3 1 2")
              .add_positional(cap::positional::build("values").value_name("EXPR").multiple().allow_hyphen_values().help(
                  "Values to summarise. Pass each value as a separate argument, or group "
                  "several into one comma- or space-separated argument. An expression "
                  "containing spaces must be a separate argument with no internal spaces "
                  "(e.g. \"1+1\"), since spaces separate values."))
              .add_option(cap::option::build("sort")
                              .arg_long("sort")
                              .value_name("ORDER")
                              .possible_values({"asc", "desc"})
                              .help("Sort the values before reporting; omit to keep input order.")))
      .add_subcommand(
          cap::subcommand::build("sequence")
              .alias("seq")
              .description("Generate a numeric sequence.")
              .examples("calc seq --to 5\n"
                        "calc seq --from 0 --to \"2*pi\" --step \"pi/2\"\n"
                        "calc seq --from 1 --to 10 --count 5\n"
                        "calc seq --from 5 --to 1 ! --step 1")
              .add_option(cap::option::build("from").arg_long("from").value_name("EXPR").default_value("1").help(
                  "Start value, an expression."))
              .add_option(cap::option::build("to").arg_long("to").value_name("EXPR").required().help(
                  "End value, inclusive (required)."))
              .add_option(cap::option::build("step")
                              .arg_long("step")
                              .value_name("EXPR")
                              .requires_arg("to")
                              .conflict_with("count")
                              .can_be_reversed()
                              .help("Increment between values; '! --step S' counts downward. Cannot "
                                    "be combined with --count."))
              .add_option(cap::option::build("count").arg_long("count").value_name("N").conflict_with("step").help(
                  "Number of evenly spaced values to generate. Cannot be combined with --step.")))
      .add_subcommand(
          cap::subcommand::build("convert")
              .aliases({"conv", "cvt"})
              .description("Convert a value between units of the same family (length, mass, data, time, "
                           "speed, volume, area, pressure, energy, temperature). Units are "
                           "case-insensitive; omit TO to convert to the whole family.")
              .examples("calc convert 100 m km\n"
                        "calc convert 100 m\n"
                        "calc convert 32 F C\n"
                        "calc convert 1 GB MB\n"
                        "calc convert \"2*50\" kg lb")
              .long_description("Convert between units of the same family. The value may be an expression, e.g. "
                                "calc convert \"2*50\" m km. If TO is omitted, the value is converted to every "
                                "other unit in FROM's family. Unit names are case-insensitive (GB, Gb and gb are "
                                "equivalent).\n"
                                "\n"
                                "FAMILIES:\n"
                                "    length        mm, cm, in, ft, yd, m, km, mi\n"
                                "    mass          mg, g, oz, lb, kg\n"
                                "    data          B, KB, MB, GB, TB\n"
                                "    time          ms, s, min, h, day, week\n"
                                "    speed         mps, kph, mph, fps\n"
                                "    volume        ml, floz, cup, pt, qt, l, gal, m3\n"
                                "    area          mm2, cm2, m2, ha, acre, km2\n"
                                "    pressure      Pa, mmHg, kPa, psi, bar, atm\n"
                                "    energy        cal, J, kcal, kJ, Wh, kWh\n"
                                "    temperature   C, F, K")
              .add_positional(cap::positional::build("value").value_name("VALUE").required().allow_hyphen_values().help(
                  "Value to convert; may be an expression (required)."))
              .add_positional(cap::positional::build("from").value_name("FROM").required().help(
                  "Source unit, e.g. m, kg, GB, F (required)."))
              .add_positional(cap::positional::build("to").value_name("TO").help(
                  "Target unit, in the same family as FROM; if omitted, convert to every "
                  "other unit in the family.")));
}

#endif // CALC_HPP
