# cap — A C++ Command Line Argument Parser

[![CI](https://github.com/asingingbird/cap/actions/workflows/ci.yml/badge.svg)](https://github.com/asingingbird/cap/actions/workflows/ci.yml)

`cap` is a simple yet powerful **header-only** C++ argument parser, inspired by Rust's
[clap](https://github.com/clap-rs/clap). It uses a fluent builder API to declare flags,
options, positional arguments, and subcommands, then parses `argc`/`argv` (or a string /
vector) into a typed, easy-to-query result — with auto-generated, colorized help.

Header-only, C++11+ (through C++20), and licensed under [MITNC-1.1](LICENSE).

## Table of Contents

1. [Features](#features)
2. [Requirements](#requirements)
3. [Installation](#installation)
4. [Quick Start](#quick-start)
5. [Core Concepts](#core-concepts)
6. [Argument Types](#argument-types)
   - [Flags](#flags)
   - [Options](#options)
   - [Positional Arguments](#positional-arguments)
7. [Reading Parsed Values](#reading-parsed-values)
8. [Validation Rules](#validation-rules)
9. [Subcommands](#subcommands)
10. [Global Arguments](#global-arguments)
11. [Help & Version](#help--version)
12. [Special Parsing Syntax](#special-parsing-syntax)
13. [Configuration Macros](#configuration-macros)
14. [Error Handling](#error-handling)
15. [Building the Examples & Tests](#building-the-examples--tests)
16. [Integrating cap into Your Project](#integrating-cap-into-your-project)
17. [API Reference](#api-reference)
18. [License](#license)

## Features

- **Header-only.** Drop in the headers and `#include "cap.hpp"`. A single-header
  amalgamation is also provided.
- **Fluent builder API.** Declare arguments with chained calls:
  `flag::build("verbose").arg_short('v').arg_long("verbose")`.
- **Three argument kinds:** flags, value-taking options, and positional arguments.
- **Subcommands** (e.g. `git clone`, `git status`), each with their own arguments and help.
- **Global arguments** that work across subcommands and may appear *before or after* the
  subcommand name (like `git -C <path> status`).
- **Typed value access:** `matches["count"].as<int>()`, `as<double>()`, `as<bool>()`,
  `as<std::vector<std::string>>()`, and more — with range and format checking.
- **Rich validation rules:** required, conflicts, requirements, "required unless",
  restricted value sets, default values.
- **Auto-generated help** with optional ANSI colors, word-wrapping, and customizable usage.
- **Standard CLI conventions:** short-option clustering (`-abc`), `--opt=value`,
  `--opt value`, `-oValue`, and the `--` end-of-options marker.
- **Portable C++11 — and compiles cleanly under C++11 through C++20.**

## Requirements

- A C++11 (or newer) compiler. `cap` compiles cleanly with `-std=c++11`, `c++14`,
  `c++17`, and `c++20`.
- No external dependencies.

## Installation

`cap` is header-only. Choose one of two layouts:

**Option A — modular headers (recommended for development):**
Copy the `include/` directory into your project and include the umbrella header:

```cpp
#include "cap.hpp"   // pulls in app.hpp, parser.hpp, matches.hpp, args.hpp, ...
```

**Option B — single header (recommended for vendoring):**
Copy the one file `include1/cap.hpp` and include it directly:

```cpp
#include "cap.hpp"   // the single-file amalgamation
```

Both expose the exact same `cap::` API. The single-header version is generated from the
modular sources by `examples/generate_single_header.cpp`.

## Quick Start

```cpp
#include <iostream>
#include "cap.hpp"

int main(int argc, char** argv) {
  cap::app my_app =
      cap::app::build("simple_example")
          .version("1.0")
          .author("Your Name")
          .description("A simple example application")
          .add_flag(cap::flag::build("verbose")
                        .arg_short('v')
                        .arg_long("verbose")
                        .help("Enable verbose mode"))
          .add_option(cap::option::build("output")
                          .arg_short('o')
                          .arg_long("output")
                          .value_name("output_path")
                          .help("Output file")
                          .default_value("output.txt"))
          .add_positional(cap::positional::build("input")
                              .value_name("input_path")
                              .help("Input file")
                              .required());

  // Parse the command line.
  auto result = my_app.parse(argc, argv);

  // Read the values.
  std::string input  = result.value_of("input");          // required positional
  std::string output = result["output"].as<std::string>(); // option (has a default)
  bool verbose       = result.is_present("verbose");        // flag

  if (verbose) {
    std::cout << "Verbose mode enabled" << std::endl;
  }
  std::cout << "Input file: " << input << std::endl;
  std::cout << "Output file: " << output << std::endl;
  return 0;
}
```

Run it:

```console
$ ./simple_example data.csv --verbose -o result.txt
Verbose mode enabled
Input file: data.csv
Output file: result.txt

$ ./simple_example --help        # auto-generated help
$ ./simple_example --version     # prints "1.0"
```

## Core Concepts

Using `cap` is a three-step flow:

1. **Build** an `app` with `cap::app::build("name")`, then chain metadata
   (`.version()`, `.author()`, …) and arguments (`.add_flag()`, `.add_option()`,
   `.add_positional()`, `.add_subcommand()`).
2. **Parse** the command line with `app.parse(argc, argv)` (or `parse_string`,
   `parse_list`). This returns an `arg_matches` object.
3. **Query** `arg_matches` for presence, values, and the chosen subcommand.

Every argument has an internal **name** (the string you pass to `build("...")`) which is
how you look it up later in `arg_matches` — it is independent of the user-facing short
(`-v`) and long (`--verbose`) forms.

```cpp
auto flag = cap::flag::build("verbose")  // "verbose" is the lookup name
                .arg_short('v')          // user types -v
                .arg_long("verbose");    // ...or --verbose
// later:
bool on = matches.is_present("verbose"); // look up by name
```

## Argument Types

### Flags

A **flag** is a boolean switch that takes no value. Build it with `cap::flag::build`.

```cpp
cap::flag::build("verbose")
    .arg_short('v')                 // -v
    .arg_long("verbose")            // --verbose
    .help("Enable verbose output")  // shown in -h
    .multiple();                    // may be repeated: -vvv
```

| Builder method | Description |
|---|---|
| `arg_short(char)` | Single-character form, used as `-v`. Must be `[A-Za-z0-9]`. |
| `arg_long(std::string)` | Long form, used as `--verbose`. No leading `--` when building. |
| `help(std::string)` | Short help text (shown with `-h`). |
| `long_help(std::string)` | Long help text (shown with `--help`). |
| `multiple(bool=true)` | Allow repetition; count via `occurrences_of()`. |
| `global(bool=true)` | Make the flag available to all subcommands. |
| `hide(bool=true)` | Hide from help text. |
| `required_unless(name)` / `required_unless_any_of({...})` / `required_unless_all({...})` | Conditional requirement. |
| `requires_arg(name)` / `requires_all({...})` / `requires_any_of({...})` | If present, require others. |
| `conflict_with(name)` / `conflict_with_all({...})` | Mutually-exclusive arguments. |

> At least one of `arg_short` or `arg_long` must be set for a flag or option.

Reading a flag:

```cpp
if (matches.is_present("verbose")) { /* ... */ }
uint64_t level = matches.occurrences_of("verbose");  // for .multiple() flags, e.g. -vvv -> 3
```

### Options

An **option** takes a value, e.g. `--output file.txt` or `-o file.txt`. Build it with
`cap::option::build`.

```cpp
cap::option::build("output")
    .arg_short('o')
    .arg_long("output")
    .value_name("FILE")               // shown in help as --output <FILE>
    .help("Write output to <FILE>")
    .default_value("out.txt")         // used when the user omits the option
    .required(false);                 // mark required if needed
```

Options support everything flags do, **plus**:

| Builder method | Description |
|---|---|
| `value_name(std::string)` | Placeholder name shown in help (`<FILE>`). |
| `required(bool=true)` | The option must be provided. |
| `default_value(std::string)` | Value used when the option is absent. |
| `possible_values({...}, ignore_case=false)` | Restrict to a fixed set of valid values. |
| `requires_equal_sign(bool=true)` | Require `--opt=value` form (long form only). |
| `can_be_reversed(bool=true)` | Allow the `!` reverse marker (see below). |

The user may supply an option's value in several conventional ways:

```console
--output file.txt      # long, separate token
--output=file.txt      # long, with equals
-o file.txt            # short, separate token
-ofile.txt             # short, value attached
```

> **Note:** `requires_equal_sign(true)` requires the `--opt=value` form for the *long*
> name only. With the short name, the value still attaches directly (`-ovalue`); `-o=value`
> would treat `=value` as the value.

> **Note:** an explicit empty value is allowed and meaningful via `--opt=` (e.g. to clear a
> setting). A bare space is ignored, so use the `=` form for empty values.

### Positional Arguments

A **positional** argument is matched by position rather than by a `-`/`--` name. Build it
with `cap::positional::build`. A `value_name` is required.

```cpp
cap::positional::build("input")
    .value_name("PATH")    // required for positionals
    .help("Input file")
    .required();           // first positionals may be required

cap::positional::build("extra")
    .value_name("FILES")
    .multiple();           // only the LAST positional may take multiple values
```

Rules for positionals:

- Each positional **must** set `value_name`.
- Only the **last** positional may be `multiple()` (it then collects all remaining values).
- **Required** positionals must be declared **before** any optional ones.

Positionals support `help`, `long_help`, `multiple`, `required`, the `required_unless*` /
`requires*` / `conflict_with*` rules, `possible_values`, and `allow_hyphen_values` (accept
`-`-leading tokens such as negative numbers as values — see
[Special Parsing Syntax](#special-parsing-syntax)).

## Reading Parsed Values

`app.parse(...)` returns an `arg_matches`. Query it by the argument's **name**.

### Presence and counts

```cpp
bool present       = matches.is_present("verbose");
uint64_t how_many  = matches.occurrences_of("verbose");  // 0 if absent
```

### String values

```cpp
std::string out = matches.value_of("output");            // "" if absent (or default)
std::vector<std::string> files = matches.values_of("input");  // for multiple() args
```

### Typed values with `as<T>()`

`operator[]` returns a `matched_arg` whose `as<T>()` converts the stored string to `T`,
throwing on failure (illegal cast or out-of-range):

```cpp
int n        = matches["count"].as<int>();
double ratio = matches["ratio"].as<double>();
unsigned u   = matches["size"].as<unsigned long>();
auto list    = matches["paths"].as<std::vector<int>>();  // for multiple() options
```

Supported `T`: `bool`, `char`, `signed char` (`int8_t`), `short`, `int`, `long`,
`long long`, their `unsigned` counterparts, `float`, `double`, `long double`,
`std::string`, and `std::vector<...>` of any of these.

- Integers are parsed as **decimal** (a leading `0` does *not* mean octal).
- `bool` accepts `true`/`1` and `false`/`0` (case-insensitive).
- For a **flag**, numeric `as<T>()` yields `1` when present (`true` for `as<bool>()`;
  use `occurrences_of()` for the repeat count); `as<std::string>()` yields `"true"`.

### `as_or` — conversion with a fallback

`as_or` never throws on conversion failure; it returns a fallback if converting the
matched value fails, optionally reporting success. Check `is_present()` first, because
`matches["name"]` throws `access_absent_argument` when the argument is absent:

```cpp
int loops = matches.is_present("loop") ? matches["loop"].as_or(1) : 1;
bool ok = false;
int port = matches["port"].as_or(8080, &ok);   // ok == false if conversion failed
```

### Inspecting how an argument was given

```cpp
auto m = matches["verbose"];
m.is_long();      // was --verbose used?
m.is_short();     // was -v used?
m.is_reversed();  // was it reversed with '!'? (only for can_be_reversed options)
```

### Listing everything

```cpp
for (const auto& name : matches.arg_list())        { /* all present argument names */ }
for (const auto& name : matches.matched_sequence()) { /* names in command-line order */ }
```

## Validation Rules

All argument builders share a set of relationship and constraint rules. Names refer to
other arguments' build names.

| Rule | Meaning |
|---|---|
| `required()` | Argument must always be provided (options/positionals). |
| `required_unless(name)` | Required unless `name` is present. |
| `required_unless_any_of({a, b})` | Required unless **any** of these is present. |
| `required_unless_all({a, b})` | Required unless **all** of these are present. |
| `requires_arg(name)` | If this is present, `name` must also be present. |
| `requires_all({a, b})` | If present, **all** listed must be present. |
| `requires_any_of({a, b})` | If present, **at least one** listed must be present. |
| `conflict_with(name)` | This and `name` cannot both be present. |
| `conflict_with_all({a, b})` | This conflicts with each listed argument. |
| `possible_values({...}, ignore_case)` | Restrict an option/positional value to a set. |

Conflict rules are **bidirectional** — declaring `A.conflict_with("B")` is enough; you do
not also need `B.conflict_with("A")`.

```cpp
// "resume" cannot be combined with an explicit start/end time:
cap::flag::build("resume").arg_short('r').arg_long("resume")
    .conflict_with_all({"start_time", "end_time"});

// "--diff-algorithm" only accepts a known set (case-insensitive):
cap::option::build("diff-algorithm").arg_long("diff-algorithm").value_name("ALGO")
    .possible_values({"default", "myers", "minimal", "patience", "histogram"}, true)
    .default_value("myers");
```

> Do not combine `required()` with a `default_value()` on the same option, or place a
> rule on an option that also has a default — these are flagged in debug builds (see
> [Configuration Macros](#configuration-macros)).

## Subcommands

Subcommands let one program expose multiple commands (`git clone`, `git status`). Build a
`cap::subcommand`, give it its own arguments, and add it to the app.

```cpp
cap::app git =
    cap::app::build("git")
        .version("2.17.1")
        .add_subcommand(
            cap::subcommand::build("clone")
                .description("Clone a repository into a new directory.")
                .add_flag(cap::flag::build("verbose").arg_short('v').arg_long("verbose")
                              .multiple().help("Be more verbose."))
                .add_option(cap::option::build("branch_name")
                                .arg_short('b').arg_long("branch").value_name("name")
                                .help("Check out <name> instead of the remote's HEAD."))
                .add_positional(cap::positional::build("source_repo")
                                    .value_name("repository").required()
                                    .help("The repository to clone from."))
                .add_positional(cap::positional::build("target_dir")
                                    .value_name("directory")
                                    .help("The directory to clone into.")))
        .add_subcommand(cap::subcommand::build("status")
                            .description("Show the working tree status."));

auto matches = git.parse(argc, argv);

if (matches.is_subcommand("clone")) {
  std::string repo = matches["source_repo"].as<std::string>();
  std::string dir  = matches.value_of("target_dir");
  auto verbosity   = matches.occurrences_of("verbose");
  // ...
} else if (matches.subcommand() == "status") {
  // ...
}
```

Useful `arg_matches` accessors for subcommands:

```cpp
matches.is_subcommand();            // was any subcommand used?
matches.is_subcommand("clone");     // was this specific one used?
matches.subcommand();               // the used subcommand's name ("" if none)
```

Subcommand builder methods include `description`, `long_description`, `examples`,
`custom_usage`, `custom_short_help`, `custom_long_help`, `hide`, `alias` / `aliases`, and
the `add_flag`/`add_option`/`add_positional` methods.

A subcommand may be given one or more **aliases** with `alias("name")` or
`aliases({"a", "b"})`. The user may invoke the subcommand by its canonical name or any
alias; `arg_matches::subcommand()` always reports the **canonical** name, so your dispatch
code only checks the canonical name:

```cpp
cap::app::build("calc")
    .add_subcommand(cap::subcommand::build("sequence").alias("seq"))
    .add_subcommand(cap::subcommand::build("convert").aliases({"conv", "cvt"}));

// calc seq ... , calc conv ... and calc cvt ... all work:
auto m = app.parse_string("calc conv 100 m km");
m.is_subcommand("convert");   // true — even though the user typed "conv"
```

Aliases are shown in help: in the parent's `SUBCOMMANDS` list each aliased subcommand gets
an `aliases: ...` line beneath its row, and the subcommand's own `--help` lists them under
an `ALIASES:` section.

A name or alias that collides with another subcommand's name or alias is reported at build
time in debug builds (`subcommand name or alias is already in use`).

Require a subcommand with `app_builder::subcommand_required()`:

```cpp
cap::app::build("tool").subcommand_required().add_subcommand(/* ... */);
// parsing with no subcommand now errors: "subcommand is required but not provided"
```

## Global Arguments

A flag or option marked `.global()` on the top-level app is shared with every subcommand,
and the user may place it **before or after** the subcommand name — matching clap and
tools like `git` and `cargo`.

```cpp
cap::app git =
    cap::app::build("git")
        .add_option(cap::option::build("workspace")
                        .arg_short('C').value_name("path")
                        .help("Run as if git was started in <path>.")
                        .global())                       // <-- global
        .add_subcommand(cap::subcommand::build("status"));

// All of these work and put the value in the same place:
git.parse_string("git -C /repo status");   // global option BEFORE the subcommand
git.parse_string("git status -C /repo");    // ...or AFTER it

auto m = git.parse_string("git -C /repo status");
std::string ws = m.value_of("workspace");    // "/repo", regardless of position
```

The parser correctly distinguishes an option's value from the subcommand token: in
`git -C status log`, `status` is the value of `-C` and `log` is the subcommand.

## Help & Version

`cap` generates help and version output automatically.

- By default the app captures `-h`/`--help` and `-V`/`--version`. `-h` prints the short
  help; `--help` prints the long help.
- Metadata that appears in help: `author`, `description` / `long_description`,
  `version` / `long_version`, `copyright`, `contact_info`, `examples`.

```cpp
cap::app::build("video_player")
    .author("Video Player Inc.")
    .version("1.0.0")
    .long_version("1.0.0-a9f2c769")
    .description("Another free video player.")
    .long_description("A free, cross-platform and fast video player ...")
    .colored_help()          // ANSI colors in help output
    .sort_help_message()     // sort flags/options/subcommands alphabetically
    .term_width(80);         // wrap help at 80 columns (min 60)
```

Help/version customization on `app_builder`:

| Method | Description |
|---|---|
| `colored_help(bool=true)` | Enable ANSI-colored help. |
| `sort_help_message(bool=true)` | Sort flags, options, and subcommands in help. |
| `term_width(size_t)` | Wrap width for help text (minimum 60). |
| `custom_usage(std::string)` | Override the auto-generated USAGE line. |
| `custom_short_help` / `custom_long_help` | Replace the whole short/long help. |
| `before_help` / `after_help` | Text shown before/after the body. |
| `examples(std::string)` | An EXAMPLES section. |
| `no_help_flag` / `no_version_flag` | Don't auto-add `-h`/`-V` flags. |
| `disable_help_capture` / `disable_version_capture` | Add the flags but don't auto-handle them. |

You can also print help programmatically:

```cpp
app.print_help();                       // short help
app.print_long_help();                  // long help
app.print_short_version();
app.print_long_version();
app.print_subcommand_help("clone");     // a subcommand's short help
app.print_subcommand_long_help("clone");
std::string h = app.subcommand_help("clone");  // get it as a string
```

## Special Parsing Syntax

- **Short clustering:** `-abc` is equivalent to `-a -b -c` (for flags). If a clustered
  short is an option, the rest of the token is its value: `-ofile` ≡ `-o file`. As with
  `getopt`, a value-taking option should be the **last** short in a cluster.
- **`--` end of options:** everything after a bare `--` is treated as a positional
  argument, even if it looks like an option:

  ```console
  $ myprog -- --not-a-flag -x   # "--not-a-flag" and "-x" become positionals
  ```

- **`!` reverse marker:** for options built with `.can_be_reversed()`, a preceding `!`
  marks the next option as "reversed" (query via `matched_arg::is_reversed()`):

  ```console
  $ myprog --normal value1 ! --reverse-option value2
  ```

  A `!` placed before a positional argument is an error.

- **`allow_hyphen_values` positionals:** a positional built with
  `.allow_hyphen_values()` accepts a token that begins with `-` as its value (e.g. a
  negative number `-10` or a `-`-prefixed expression `-(1+2)`) instead of treating it as
  an option, as long as the token is not a *known* option. Known flags/options still take
  precedence, so real options and typo detection keep working:

  ```console
  $ calc stats -10 -4.6667 6     # the negatives are values, not options
  $ calc stats --sort desc -5 1  # --sort is still parsed as the option
  ```

  On a `multiple()` last positional this claims every following unknown `-` token, so a
  mistyped option after such a positional is swallowed as a value rather than reported.

## Configuration Macros

Define these **before** including `cap.hpp` to change behavior:

| Macro | Effect |
|---|---|
| `CAP_ENABLE_DEBUG` | Enables build-time validation of your argument definitions (duplicate names, invalid shorts, illegal rule combinations, etc.). **On by default** unless `NDEBUG` is defined. |
| `CAP_NO_EXCEPTIONS` | On error, print a message to `stderr` and `std::exit(EXIT_FAILURE)` instead of throwing. Compiles cleanly with `-fno-exceptions`. |
| `CAP_COLORED_LOG` | Colorize error/warning log prefixes (colors error logs under `CAP_NO_EXCEPTIONS`, and colors `warning()` output in all modes). |

`CAP_ENABLE_DEBUG` is a **developer aid**: it catches mistakes in *your* `cap` setup while
you build and test. Release builds (`-DNDEBUG`) drop these checks for performance — so make
sure your CLI definition is validated in a debug build first.

```cpp
// e.g. force debug checks on even in an optimized build:
#define CAP_ENABLE_DEBUG
#include "cap.hpp"
```

## Error Handling

By default `cap` throws exceptions derived from `cap::cap_exception` (which derives from
`std::exception`). There are three families:

- `cap_build_exception` — your CLI definition is invalid (e.g. duplicate argument name,
  invalid short character). Surfaced in debug builds.
- `cap_parse_exception` — the user's input is invalid (unknown argument, missing value,
  conflict, out-of-range, etc.).
- `cap_access_exception` — you queried the results incorrectly (e.g. accessed an
  undefined argument, or an illegal cast in `as<T>()`).

```cpp
try {
  auto matches = app.parse(argc, argv);
  int n = matches["count"].as<int>();
} catch (const cap::cap_exception& e) {
  std::cerr << "error: " << e.what() << std::endl;
  return 1;
}
```

`as<T>()` throws on bad conversions; use `as_or(fallback)` if you prefer a non-throwing
path. Define `CAP_NO_EXCEPTIONS` to make `cap` print and `exit(-1)` instead of throwing.

## Building the Examples & Tests

The simplest way to build and test during development is the provided `Makefile`:

```console
$ make build               # build all example programs into build/
$ make test                # build + run all test suites (modular, single, release, no-exceptions, calc, multi-TU)
$ make single-header       # regenerate include1/cap.hpp from include/
$ make check-single-header # verify include1/cap.hpp matches include/ (CI-friendly)
$ make format              # clang-format sources, then regenerate the single header
$ make format-check        # verify formatting without modifying files (CI-friendly)
$ make lint                # static analysis (clang-tidy)
$ make install             # install the single header cap.hpp, license, and calc
$ make clean               # remove build artifacts
$ make help                # list all targets
```

`format` and `lint` require `clang-format` / `clang-tidy`; if a tool
is missing the target prints a message and stops. Linting is scoped to cap's own headers
and examples and is governed by the project `.clang-tidy` (warnings are treated as errors).

Alternatively, build with CMake:

```console
$ cmake -B build
$ cmake --build build
$ ctest --test-dir build      # runs all 7 test targets
```

When `CAP_BUILD_TESTS` / `CAP_BUILD_EXAMPLES` are enabled (default `ON` when `cap` is
the top-level project), CMake builds:

- `test_cap` — the test suite against the modular headers (`include/`).
- `test_cap_single` — the same suite against the single header (`include1/`).
- `test_cap_release` — release-mode tests (`-DNDEBUG`, `CAP_ENABLE_DEBUG` off) covering the
  release-only code paths the debug suite cannot reach.
- `test_cap_no_exceptions` — standalone test compiled with `-DCAP_NO_EXCEPTIONS` (and
  `-fno-exceptions` on GCC/Clang).
- `test_cap_multi_tu` / `test_cap_single_multi_tu` — two-translation-unit linkage tests
  against modular and single headers.
- `test_calc` — tests for the `calc` example's expression engine.
- `calc` — a command line calculator demonstrating every cap feature.
- `video_player` — a smaller single-command example.
- `generate_single_header` — the tool that regenerates `include1/cap.hpp`.

Or compile directly with any C++11+ compiler:

```console
$ g++ -std=c++11 -I include examples/calc.cpp -o calc
$ g++ -std=c++20 -I include examples/calc.cpp -o calc   # also fine
```

To regenerate the single header after changing the modular headers, prefer
`make single-header` (or run the tool directly):

```console
$ ./build/generate_single_header -i include -o include1
```

## Integrating cap into Your Project

`cap` exports a CMake interface target, so consumers can pull it in two ways.

**Installed package:**

`cmake --install` and `make install_cap` install the single amalgamated header `cap.hpp`
(plus the license and CMake config) so shared include directories are not polluted with
generic header names:

```console
$ cmake --install build --prefix /your/prefix
```

```cmake
find_package(cap CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE cap::cap)
```

**Vendored / subdirectory:**

```cmake
add_subdirectory(cap)
target_link_libraries(my_app PRIVATE cap::cap)
```

Or, since `cap` is header-only, simply add `include/` (or drop in `include1/cap.hpp`)
to your include path and `#include "cap.hpp"`.

## API Reference

### Top level

- `cap::app::build(name) -> app_builder` — start building an app. Chain metadata and
  `add_flag` / `add_option` / `add_positional` / `add_subcommand`, then assign to a
  `cap::app` (implicit conversion).
- `app::parse(argc, argv) -> arg_matches`
- `app::parse_string("prog -v ...") -> arg_matches` (splits on whitespace only; does not interpret shell quotes)
- `app::parse_list({"prog", "-v", ...}) -> arg_matches`
  - For `parse_string` / `parse_list`, the **first** token is treated as the program name
    (like `argv[0]`).

### Builders

- `cap::flag::build(name) -> flag_builder`
- `cap::option::build(name) -> option_builder`
- `cap::positional::build(name) -> positional_builder`
- `cap::subcommand::build(name) -> subcommand_builder`

(See [Argument Types](#argument-types) and [Validation Rules](#validation-rules) for the
full method lists.)

### `arg_matches`

`is_present`, `occurrences_of`, `value_of`, `values_of`, `reversed_of`, `operator[]`,
`arg_list`, `matched_sequence`, `is_subcommand`, `is_subcommand(name)`, `subcommand`.

### `matched_arg` (returned by `operator[]`)

`as<T>()`, `as_or<T>(fallback, *is_ok=nullptr)`, `is_long`, `is_short`, `is_reversed`,
`is_reversed(size_t)`.

## License

`cap` is released under the [MIT + No Capture License (MITNC-1.1)](LICENSE)
(`SPDX-License-Identifier: LicenseRef-MITNC-1.1`) — a source-available license granting
MIT-style rights to use, copy, modify, merge, publish, distribute, sublicense, and sell
(including in closed-source and commercial projects) to everyone except Excluded Parties as
defined in [LICENSE](LICENSE), provided the copyright and license notices are retained.
The Work is provided "as is", without warranty of any kind.

