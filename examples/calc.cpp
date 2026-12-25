// calc — a command line calculator built with cap.
//
// This example is a fully working tool, not just an argument-parsing demo: it
// evaluates real arithmetic/scientific expressions, computes statistics, and
// generates numeric sequences. Along the way it exercises essentially every
// cap feature (flags, options, positionals, subcommands, global arguments,
// defaults, possible-values, validation rules, reversible options, typed value
// access, stdin handling and error reporting).
//
// Build:
//   g++ -std=c++11 -I ../include calc.cpp -o calc
//
// Try:
//   calc "2 + 3 * (4 - 1)"                # 11
//   calc "2 ** 10"                        # 1024
//   calc "10 // 3"                        # 3
//   calc "sin(pi/4)**2 + cos(pi/4)**2"    # 1
//   calc "sin(radians(30))"              # 0.5
//   calc -p 6 "pi"                       # 3.141593
//   echo "sqrt(2)" | calc                # reads the expression from stdin
//   calc stats "1+1" 4 "2*2" 5           # mean/median/stddev over expressions
//   calc seq --from 0 --to "2*pi" --step "pi/2"
//   calc --format json "1/3"             # machine-readable output

#include <iostream>
#include <string>
#include <vector>

// calc.hpp provides build_app() and (via calc_engine.hpp) the expression engine.
#include "calc.hpp"

using namespace std;
using namespace cap;

// ---------------------------------------------------------------------------
// Subcommand handlers — each turns parsed arguments into real work.
// ---------------------------------------------------------------------------

int run_eval(const arg_matches &m, int precision, const string &format) {
  vector<string> parts;
  if (m.is_present("expression")) {
    parts = m.values_of("expression");
  } else {
    parts = read_tokens_from_stdin();
  }
  if (parts.empty()) {
    cerr << "calc: no expression given" << endl;
    return 2;
  }

  // Join all operands into a single expression (so `calc 1 + 2` also works).
  string expr;
  for (size_t i = 0; i < parts.size(); ++i) {
    expr += (i ? " " : "") + parts[i];
  }

  evaluator ev;
  double result = ev.eval(expr);
  print_result(format, {{"result", result}}, precision);
  return 0;
}

int run_stats(const arg_matches &m, int precision, const string &format) {
  vector<string> parts;
  if (m.is_present("values")) {
    parts = m.values_of("values");
  } else {
    parts = read_tokens_from_stdin();
  }
  // Accept lists written as separate args or one comma/space-separated arg.
  parts = split_values(parts);
  if (parts.empty()) {
    cerr << "calc stats: no values given" << endl;
    return 2;
  }

  evaluator ev;
  vector<double> values;
  values.reserve(parts.size());
  for (const auto &part : parts) {
    values.push_back(ev.eval(part));
  }

  const string order = m.value_of("sort");
  if (order == "asc") {
    std::sort(values.begin(), values.end());
  } else if (order == "desc") {
    std::sort(values.begin(), values.end(), std::greater<double>());
  }

  double sum = 0.0;
  double min_v = values[0];
  double max_v = values[0];
  for (double v : values) {
    sum += v;
    min_v = std::min(min_v, v);
    max_v = std::max(max_v, v);
  }
  double mean = sum / values.size();

  vector<double> sorted = values;
  std::sort(sorted.begin(), sorted.end());
  double median = (sorted.size() % 2 == 1) ? sorted[sorted.size() / 2]
                                           : (sorted[sorted.size() / 2 - 1] + sorted[sorted.size() / 2]) / 2.0;

  double variance = 0.0;
  for (double v : values) {
    variance += (v - mean) * (v - mean);
  }
  variance /= values.size();
  double stddev = std::sqrt(variance);

  if (!order.empty() && format == "text") {
    cout << "values =";
    for (double v : values) {
      cout << ' ' << format_number(v, precision);
    }
    cout << endl;
  }

  print_result(format,
               {{"count", static_cast<double>(values.size())},
                {"sum", sum},
                {"min", min_v},
                {"max", max_v},
                {"mean", mean},
                {"median", median},
                {"stddev", stddev}},
               precision);
  return 0;
}

int run_seq(const arg_matches &m, int precision, const string &format) {
  evaluator ev;
  double from = ev.eval(m.value_of("from"));
  double to = ev.eval(m.value_of("to"));

  // Upper bound on how many values `seq` will materialize, so a mistyped huge --count or a tiny
  // --step fails fast instead of exhausting time and memory.
  static const long kMaxSeqValues = 10000000; // 10 million

  vector<double> values;
  if (m.is_present("count")) {
    long count = m["count"].as<long>();
    if (count <= 0) {
      cerr << "calc seq: --count must be positive" << endl;
      return 2;
    }
    if (count > kMaxSeqValues) {
      cerr << "calc seq: --count too large (maximum is " << kMaxSeqValues << ")" << endl;
      return 2;
    }
    if (count == 1) {
      values.push_back(from);
    } else {
      double step = (to - from) / static_cast<double>(count - 1);
      for (long i = 0; i < count; ++i) {
        // The final point is the inclusive endpoint by construction; pin it to `to` so FP drift in
        // from + step*i never lands just off the documented-inclusive bound.
        double v = (i == count - 1) ? to : from + step * static_cast<double>(i);
        values.push_back(finite_or_throw(v));
      }
    }
  } else {
    // --step has no cap-level default (it participates in rules), so default here.
    double step = m.is_present("step") ? ev.eval(m.value_of("step")) : 1.0;
    // '! --step S' reverses the sign, so the sequence counts downward.
    if (m.is_present("step") && m["step"].is_reversed()) {
      step = -step;
    }
    if (step == 0.0) {
      cerr << "calc seq: --step must not be zero" << endl;
      return 2;
    }
    // A step whose sign disagrees with the from->to direction can never reach `to`.
    // This is almost always a mistake (use `! --step` or a negative step to descend).
    if ((to > from && step < 0.0) || (to < from && step > 0.0)) {
      cerr << "calc seq: --step direction is inconsistent with the range "
              "(use '! --step' or a negative step to count down)"
           << endl;
      return 2;
    }
    // Index with an integer counter (computing from + i*step) to avoid the
    // floating-point drift of repeatedly adding step to an accumulator.
    double span = std::floor((to - from) / step + 1e-9);
    // Reject a non-finite or out-of-range span before the cast below; static_cast<long> of such a
    // value is undefined behavior. A negative span (descending range) is left to produce no output.
    if (std::isnan(span) || std::abs(span) >= static_cast<double>(kMaxSeqValues)) {
      cerr << "calc seq: range is too large" << endl;
      return 2;
    }
    long n = static_cast<long>(span) + 1;
    for (long i = 0; i < n; ++i) {
      double v = from + step * static_cast<double>(i);
      // When the range divides evenly the last point is the inclusive endpoint; pin it to `to` so FP
      // drift never overshoots it. A sequence that legitimately stops short of `to` is left as-is.
      if (i == n - 1 && std::abs(v - to) <= std::abs(step) * 1e-9) {
        v = to;
      }
      values.push_back(finite_or_throw(v));
    }
  }

  if (format == "text") {
    for (size_t i = 0; i < values.size(); ++i) {
      cout << (i ? " " : "") << format_number(values[i], precision);
    }
    cout << endl;
  } else {
    vector<pair<string, double>> items;
    for (size_t i = 0; i < values.size(); ++i) {
      items.push_back({std::to_string(i), values[i]});
    }
    print_result(format, items, precision);
  }
  return 0;
}

int run_convert(const arg_matches &m, int precision, const string &format) {
  evaluator ev;
  double value = ev.eval(m.value_of("value"));
  const string from_raw = m.value_of("from");

  if (!m.is_present("to")) {
    vector<pair<string, double>> conversions = convert_to_family(value, from_raw);
    string from = canonical_unit(from_raw);
    if (format == "text") {
      for (const auto &entry : conversions) {
        cout << format_number(value, precision) << ' ' << from << " = " << format_number(entry.second, precision) << ' '
             << entry.first << endl;
      }
    } else {
      print_result(format, conversions, precision);
    }
    return 0;
  }

  const string to_raw = m.value_of("to");
  double result = convert_units(value, from_raw, to_raw);
  string from = canonical_unit(from_raw);
  string to = canonical_unit(to_raw);
  if (format == "text") {
    cout << format_number(value, precision) << ' ' << from << " = " << format_number(result, precision) << ' ' << to
         << endl;
  } else {
    print_result(format, {{"value", value}, {"result", result}}, precision);
  }
  return 0;
}

// Prints what cap parsed; demonstrates the introspection accessors under -vv.
void print_diagnostics(const arg_matches &m) {
  cerr << "--- parsed arguments ---" << endl;
  if (m.is_subcommand()) {
    cerr << "subcommand: " << m.subcommand() << endl;
  }
  cerr << "present:";
  for (const auto &name : m.arg_list()) {
    cerr << ' ' << name;
  }
  cerr << endl;
  cerr << "in order:";
  for (const auto &name : m.matched_sequence()) {
    cerr << ' ' << name;
  }
  cerr << endl;
  if (m.is_present("precision")) {
    // Show how the same matched argument can be inspected for short vs long use.
    cerr << "precision given via short=" << m["precision"].is_short() << " long=" << m["precision"].is_long() << endl;
  }
  cerr << "------------------------" << endl;
}

int main(int argc, const char **argv) {
  app calc = build_app();
  try {
    arg_matches m = calc.parse(argc, argv);

    // Global options are readable regardless of which subcommand (if any) ran.
    uint64_t verbosity = m.occurrences_of("verbose");
    // Read precision defensively: warn and fall back to 4 if invalid or out of bounds.
    static const int kMaxPrecision = 50;
    bool ok = false;
    int precision = m["precision"].as_or(4, &ok);
    if (!ok || precision < 0 || precision > kMaxPrecision) {
      cerr << "calc: invalid precision '" << m.value_of("precision") << "', using 4 (valid range: 0.." << kMaxPrecision
           << ")" << endl;
      precision = 4;
    }
    const string format = m.value_of("format");

    // The hidden --debug-tokens flag is accepted even though it never shows in help.
    if (m.is_present("debug-tokens")) {
      cerr << "[debug] tokens:";
      for (int i = 0; i < argc; ++i) {
        cerr << " [" << argv[i] << "]";
      }
      cerr << endl;
    }

    if (verbosity == 1) {
      cerr << "[info] subcommand=" << (m.is_subcommand() ? m.subcommand() : "eval") << " format=" << format
           << " precision=" << precision << endl;
    } else if (verbosity >= 2) {
      print_diagnostics(m);
    }

    if (m.is_subcommand("stats")) {
      return run_stats(m, precision, format);
    }
    if (m.is_subcommand("sequence")) {
      return run_seq(m, precision, format);
    }
    if (m.is_subcommand("convert")) {
      return run_convert(m, precision, format);
    }
    // No subcommand: evaluate the expression (the default path).
    return run_eval(m, precision, format);
  } catch (const eval_error &e) {
    cerr << "calc: " << e.what() << endl;
    return 1;
  } catch (const cap::cap_exception &e) {
    cerr << "calc: " << e.what() << endl;
    return 1;
  }
}
