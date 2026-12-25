//
// Created by asingingbird.cb on 2021/10/8.
//

#define CAP_ENABLE_DEBUG
#include "cap.hpp"
#define CATCH_CONFIG_MAIN
#include <vector>

#include "catch.hpp"

using namespace std;
using namespace cap;

#define SHOULD_NOT_THROW(expr) \
  REQUIRE_NOTHROW([&]() {      \
    expr;                      \
  }())

#define SHOULD_THROW_EXCEPTION(expr, exception) \
  REQUIRE_THROWS_WITH(                          \
      [&]() {                                   \
        expr;                                   \
      }(),                                      \
      (exception).what())

bool all_present(const arg_matches &matches, const vector<string> &args) {
  return all_of((args).begin(), (args).end(), [&](const string &arg) {
    return (matches).is_present(arg);
  });
}

bool all_not_present(const arg_matches &matches, const vector<string> &args) {
  return all_of((args).begin(), (args).end(), [&](const string &arg) {
    return !(matches).is_present(arg);
  });
}

#define SHOULD_ALL_PRESENT(matches, ...) REQUIRE(all_present(matches, {__VA_ARGS__}))
#define SHOULD_NOT_PRESENT(matches, ...) REQUIRE(all_not_present(matches, {__VA_ARGS__}))

app_builder default_builder() {
  return app::build("test")
      .version("1.0.0")
      .add_flag(flag::build("flag_name_a").arg_short('a').arg_long("flag_a").help("flag a"))
      .add_option(option::build("option_name_b").arg_short('b').arg_long("option_b").help("option b"))
      .add_positional(positional::build("arg_name_c").value_name("vale_name_c").help("arg c"))
      .add_subcommand(subcommand::build("subcommand_name_d"));
}

TEST_CASE("empty name", "build") {
  app_builder builder = default_builder();

  SECTION("flag name empty") {
    SHOULD_THROW_EXCEPTION({ app app_ = builder.add_flag(flag::build("").arg_short('Z')); }, argument_name_empty());
  }

  SECTION("option name empty") {
    SHOULD_THROW_EXCEPTION({ app app_ = builder.add_option(option::build("").arg_short('Z')); }, argument_name_empty());
  }

  SECTION("positional name empty") {
    SHOULD_THROW_EXCEPTION({ app app_ = builder.add_positional(positional::build("")); }, argument_name_empty());
  }

  SECTION("subcommand name empty") {
    SHOULD_THROW_EXCEPTION({ app app_ = builder.add_subcommand(subcommand::build("")); }, subcommand_name_empty());
  }
}

TEST_CASE("argument components duplication", "build") {
  app_builder builder = default_builder();

  SECTION("arg name already in use") {
    SECTION("flag name already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_flag(flag::build("flag_name_a").arg_short('A').arg_long("flag_A")); },
          argument_name_already_exists("flag_name_a"));
    }

    SECTION("option name already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_option(option::build("option_name_b").arg_short('B').arg_long("option_B")); },
          argument_name_already_exists("option_name_b"));
    }

    SECTION("positional argument name already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_positional(positional::build("arg_name_c").value_name("value_name_C")); },
          argument_name_already_exists("arg_name_c"));
    }

    SECTION("subcommand name already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_subcommand(subcommand::build("subcommand_name_d")); },
          subcommand_already_exists("subcommand_name_d"));
    }

    SECTION("subcommand alias collides with another subcommand name") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_subcommand(subcommand::build("brand_new").alias("subcommand_name_d")); },
          subcommand_alias_already_exists("subcommand_name_d"));
    }

    SECTION("two subcommands cannot share an alias") {
      SHOULD_THROW_EXCEPTION(
          {
            app app_ = builder.add_subcommand(subcommand::build("first_new").alias("shared"))
                           .add_subcommand(subcommand::build("second_new").alias("shared"));
          },
          subcommand_alias_already_exists("shared"));
    }

    SECTION("a subcommand cannot repeat its own alias") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_subcommand(subcommand::build("dup_alias").aliases({"a1", "a1"})); },
          subcommand_alias_already_exists("a1"));
    }
  }

  SECTION("arg short already in use") {
    SECTION("flag short already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_flag(flag::build("flag_name_A").arg_short('a').arg_long("flag_A")); },
          argument_short_already_exists("flag_name_A", "flag_name_a", 'a'));
    }

    SECTION("option short already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_option(option::build("option_name_B").arg_short('b').arg_long("option_B")); },
          argument_short_already_exists("option_name_B", "option_name_b", 'b'));
    }
  }

  SECTION("arg long already in use") {
    SECTION("flag long already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_flag(flag::build("flag_name_A").arg_short('A').arg_long("flag_a")); },
          argument_long_already_exists("flag_name_A", "flag_name_a", "flag_a"));
    }

    SECTION("option long already in use") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_option(option::build("option_name_B").arg_short('B').arg_long("option_b")); },
          argument_long_already_exists("option_name_B", "option_name_b", "option_b"));
    }
  }
}

TEST_CASE("invalid argument parameters", "build") {
  app_builder builder = default_builder();

  SECTION("argument short invalid") {
    SECTION("valid") {
      SHOULD_NOT_THROW({
        app app_ = builder.add_flag(flag::build("flag_name_m").arg_short('m'))
                       .add_option(option::build("option_name_N").arg_short('N'))
                       .add_flag(flag::build("flag_name_0").arg_short('0'));
      });
    }
    SECTION("invalid") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_flag(flag::build("flag_name_A").arg_short('-')); },
          argument_short_invalid("flag_name_A", '-'));
    }
  }

  SECTION("argument long too short") {
    SHOULD_THROW_EXCEPTION(
        { app app_ = builder.add_flag(flag::build("flag_name_A").arg_long("Z")); },
        argument_long_too_short("flag_name_A", "Z"));
  }

  SECTION("check argument long characters") {
    SECTION("valid") {
      SHOULD_NOT_THROW({
        app app_ = builder.add_flag(flag::build("flag_name_A").arg_long("aBc"))
                       .add_flag(flag::build("flag_name_B").arg_long("a_b_c"))
                       .add_option(option::build("option_name_C").arg_long("a-b.c"));
      });
    }
    SECTION("invalid") {
      SHOULD_THROW_EXCEPTION(
          { app app_ = builder.add_flag(flag::build("flag_name_A").arg_long("Z+")); },
          argument_long_contains_special_characters("flag_name_A", "Z+"));
    }
  }

  SECTION("argument long with leading hyphens") {
    SHOULD_THROW_EXCEPTION(
        { app app_ = builder.add_flag(flag::build("flag_name_A").arg_long("--ZYX")); },
        argument_long_with_leading_hyphens("flag_name_A", "--ZYX"));
  }

  SECTION("argument short long both missing") {
    SHOULD_THROW_EXCEPTION(
        { app app_ = builder.add_flag(flag::build("flag_name_A")); }, argument_short_long_not_defined("flag_name_A"));
  }

  SECTION("positional argument missing value name") {
    SHOULD_THROW_EXCEPTION(
        { app app_ = builder.add_positional(positional::build("arg_name_C")); },
        argument_value_name_not_defined("arg_name_C"));
  }

  SECTION("undefined argument reference") {
    SECTION("ok") {
      SHOULD_NOT_THROW({
        app app_ = builder.add_option(option::build("option_name_B").arg_short('Z').conflict_with("flag_name_a"));
      });
    }

    SECTION("required rule undefined") {
      SECTION("required unless") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ =
                  builder.add_option(option::build("option_name_B").arg_short('Z').required_unless("option_name_c"));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
      SECTION("required unless any") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ =
                  builder.add_option(option::build("option_name_B")
                                         .arg_short('Z')
                                         .required_unless_any_of({"flag_name_a", "option_name_c", "option_name_b"}));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
      SECTION("required unless all") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ =
                  builder.add_option(option::build("option_name_B")
                                         .arg_short('Z')
                                         .required_unless_all({"flag_name_a", "option_name_c", "option_name_b"}));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
    }

    SECTION("requires rule undefined") {
      SECTION("requires") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ =
                  builder.add_option(option::build("option_name_B").arg_short('Z').requires_arg("option_name_c"));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
      SECTION("requires any") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ = builder.add_option(option::build("option_name_B")
                                                .arg_short('Z')
                                                .requires_any_of({"flag_name_a", "option_name_c", "option_name_b"}));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
      SECTION("required unless all") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ = builder.add_option(option::build("option_name_B")
                                                .arg_short('Z')
                                                .requires_all({"flag_name_a", "option_name_c", "option_name_b"}));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
    }

    SECTION("conflict rule undefined") {
      SECTION("conflict with") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ =
                  builder.add_option(option::build("option_name_B").arg_short('Z').conflict_with("option_name_c"));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
      SECTION("conflict with all") {
        SHOULD_THROW_EXCEPTION(
            {
              app app_ = builder.add_option(option::build("option_name_B")
                                                .arg_short('Z')
                                                .conflict_with_all({"flag_name_a", "option_name_c", "option_name_b"}));
            },
            argument_not_defined("option_name_c", "option_name_B"));
      }
    }
  }

  SECTION("terminal width too short") {
    SHOULD_THROW_EXCEPTION({ app app_ = builder.term_width(20); }, terminal_width_too_short(20));
  }
}

TEST_CASE("positional argument multiple but not last", "build") {
  app_builder builder = default_builder();

  SECTION("last positional argument can be multiple") {
    SHOULD_NOT_THROW(
        { app app_ = builder.add_positional(positional::build("arg_name_C").value_name("arg_C").multiple()); });
  }

  SECTION("multiple but not last") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder.add_positional(positional::build("arg_name_C").value_name("arg_C").multiple())
                         .add_positional(positional::build("arg_name_D").value_name("arg_D"));
        },
        positional_allow_multiple_but_not_last("arg_name_C"));
  }
}

TEST_CASE("subcommand arguments cannot be global", "build") {
  app_builder builder = default_builder();

  SECTION("app arguments can be global") {
    SHOULD_NOT_THROW({
      app app_ = builder.add_flag(flag::build("flag_name_A").arg_short('A').global())
                     .add_option(option::build("option_name_B").arg_short('B').global());
    });
  }

  SECTION("subcommand arguments cannot be global") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder.add_subcommand(subcommand::build("subcommand_name_D")
                                                .add_option(option::build("option_name_B").arg_short('B').global()));
        },
        subcommand_argument_global("option_name_B"));
  }
}

TEST_CASE("required positional argument before all optional positional arguments", "build") {
  app_builder builder = default_builder();

  SECTION("define required positional arguments first") {
    SHOULD_NOT_THROW({
      app app_ = app::build("test")
                     .version("1.0.0")
                     .add_flag(flag::build("flag_name_a").arg_short('a').arg_long("flag_a").help("flag a"))
                     .add_option(option::build("option_name_b").arg_short('b').arg_long("option_b").help("option b"))
                     .add_positional(positional::build("arg_name_C").value_name("arg_C").required())
                     .add_positional(positional::build("arg_name_D").value_name("arg_D"));
    });
  }

  SECTION("do not define required positional argument after optional positional arguments") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder.add_positional(positional::build("arg_name_C").value_name("arg_C"))
                         .add_positional(positional::build("arg_name_D").value_name("arg_D").required());
        },
        required_positional_argument_bad_position("arg_name_D"));
  }
}

TEST_CASE("cannot hide required arguments", "build") {
  SECTION("hide arguments that are not required") {
    SHOULD_NOT_THROW({
      app app_ =
          app::build("test")
              .version("1.0.0")
              .add_flag(flag::build("flag_name_a").arg_short('a').arg_long("flag_a").help("flag a").hide())
              .add_option(option::build("option_name_b").arg_short('b').arg_long("option_b").help("option b").hide());
    });
  }

  SECTION("hide required arguments") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = app::build("test")
                         .version("1.0.0")
                         .add_flag(flag::build("flag_name_a").arg_short('a').arg_long("flag_a").help("flag a").hide())
                         .add_option(option::build("option_name_b")
                                         .arg_short('b')
                                         .arg_long("option_b")
                                         .help("option b")
                                         .required()
                                         .hide());
        },
        cannot_hide_required_arguments("option_name_b"));
  }
}

TEST_CASE("a required option cannot also have a default value", "build") {
  SHOULD_THROW_EXCEPTION(
      {
        app app_ = app::build("test").version("1.0.0").add_option(
            option::build("out").arg_short('o').arg_long("out").value_name("F").required().default_value("d.txt"));
      },
      required_argument_cannot_have_default_value("out"));
}

TEST_CASE("test app arguments presence", "parse") {
  app_builder builder = default_builder();

  SECTION("no arguments") {
    app app_ = builder;
    arg_matches matches = app_.parse_list({"test_app"});
    SHOULD_NOT_PRESENT(matches, "flag_name_a", "option_name_b", "arg_name_c");
    REQUIRE_FALSE(matches.is_subcommand());
  }

  SECTION("flag argument") {
    app app_ = builder;
    arg_matches matches = app_.parse_list({"test_app", "-a"});
    SHOULD_ALL_PRESENT(matches, "flag_name_a");
    SHOULD_NOT_PRESENT(matches, "option_name_b", "arg_name_c");
    REQUIRE_FALSE(matches.is_subcommand());
  }

  SECTION("no option value") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-a", "-b"});
        },
        argument_value_not_provided('b'));
  }

  SECTION("flag and option") {
    app app_ = builder;
    arg_matches matches = app_.parse_list({"test_app", "--flag_a", "-b", "value_b"});
    SHOULD_ALL_PRESENT(matches, "flag_name_a", "option_name_b");
    SHOULD_NOT_PRESENT(matches, "arg_name_c");
    REQUIRE_FALSE(matches.is_subcommand());
  }

  SECTION("flag, option and positional argument") {
    app app_ = builder;
    arg_matches matches = app_.parse_list({"test_app", "--flag_a", "-b", "value_b", "value_c"});
    SHOULD_ALL_PRESENT(matches, "flag_name_a", "option_name_b", "arg_name_c");
    REQUIRE_FALSE(matches.is_subcommand());
  }

  SECTION("subcommand") {
    app app_ = builder;
    arg_matches matches = app_.parse_list({"test_app", "subcommand_name_d"});
    SHOULD_NOT_PRESENT(matches, "flag_name_a", "option_name_b", "arg_name_c");
    REQUIRE(matches.is_subcommand("subcommand_name_d"));
  }
}

TEST_CASE("a positional closes the subcommand window", "parse") {
  app_builder builder = default_builder();

  SECTION("subcommand name before any positional selects the subcommand") {
    app app_ = builder;
    arg_matches matches = app_.parse_list({"test_app", "subcommand_name_d"});
    REQUIRE(matches.is_subcommand("subcommand_name_d"));
  }

  SECTION("a subcommand-named token after a positional is treated as a positional, not a subcommand") {
    app app_ = builder;
    // "value_c" fills the single positional arg_name_c, closing the subcommand window; the following
    // "subcommand_name_d" is then a surplus positional rather than a subcommand.
    SHOULD_THROW_EXCEPTION(
        {
          app inner = default_builder();
          inner.parse_list({"test_app", "value_c", "subcommand_name_d"});
        },
        unexpected_positional_argument("subcommand_name_d"));
    REQUIRE_FALSE(app_.parse_list({"test_app", "value_c"}).is_subcommand());
  }
}

TEST_CASE("unknown arguments", "parse") {
  app_builder builder = default_builder();

  SECTION("unknown flag") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-u"});
        },
        unknown_argument('u'));
  }

  SECTION("unknown option") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "--unknown"});
        },
        unknown_argument("unknown"));
  }

  SECTION("unknown positional argument") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-a", "value_c", "unknown"});
        },
        unexpected_positional_argument("unknown"));
  }

  SECTION("bare hyphen reports itself, not ---") {
    REQUIRE_THROWS_WITH(
        [&]() {
          app app_ = builder;
          app_.parse_list({"test_app", "-"});
        }(),
        "unknown argument: -");
  }
}

TEST_CASE("text helpers", "common") {
  SECTION("filename without separator returns the whole name") {
    REQUIRE(filename("abc", '/') == "abc");
    REQUIRE(filename("/usr/bin/calc", '/') == "calc");
    REQUIRE(filename("trailing/", '/') == "");
    REQUIRE(filename("", '/') == "");
  }

  SECTION("wrap_text leaves blank and trailing lines clean") {
    REQUIRE(wrap_text("hello\n", 4, 40) == "hello\n");
    REQUIRE(wrap_text("example 1\n\nexample 2", 4, 40) == "example 1\n\n    example 2");
  }

  SECTION("wrap_text breaks a long line and indents continuations") {
    REQUIRE(wrap_text("the quick brown fox jumps", 4, 14) == "the quick\n    brown fox\n    jumps");
  }

  SECTION("wrap_line degrades safely when the window is non-positive") {
    std::string equal_window = "content";
    SHOULD_NOT_THROW(wrap_line(&equal_window, 5, 5, false));
    REQUIRE(equal_window == "content");

    std::string inverted_window = "content";
    SHOULD_NOT_THROW(wrap_line(&inverted_window, 70, 60, false));
    REQUIRE(inverted_window == "content");
  }
}

TEST_CASE("argument wrong value", "parse") {
  app_builder builder = default_builder();

  SECTION("no option value") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-b"});
        },
        argument_value_not_provided('b'));
  }

  SECTION("option requires equal sign") {
    SECTION("use argument long") {
      SHOULD_THROW_EXCEPTION(
          {
            app app_ = builder.add_option(
                option::build("option_name_B").arg_short('B').arg_long("option_B").requires_equal_sign());
            app_.parse_list({"test_app", "--option_B", "value_B"});
          },
          argument_requires_equal_sign_but_not_found("option_B"));
    }

    SECTION("option use argument short") {
      SHOULD_NOT_THROW({
        app app_ = builder.add_option(
            option::build("option_name_B").arg_short('B').arg_long("option_B").requires_equal_sign());
        arg_matches matches = app_.parse_list({"test_app", "-Bvalue_B"});
        REQUIRE(matches.value_of("option_name_B") == "value_B");
      });
    }
  }

  SECTION("option with possible values") {
    SECTION("option value not valid") {
      vector<string> valid_values{"value_B1", "value_B2", "value_B3"};
      SHOULD_THROW_EXCEPTION(
          {
            app app_ = builder.add_option(
                option::build("option_name_B").arg_short('B').arg_long("option_B").possible_values(valid_values));
            app_.parse_list({"test_app", "-B", "value_B4"});
          },
          invalid_option_value('B', "value_B4", join(valid_values, ", ")));
    }

    SECTION("option value valid") {
      vector<string> valid_values{"value_B1", "value_B2", "value_B3"};
      SHOULD_NOT_THROW({
        app app_ = builder.add_option(
            option::build("option_name_B").arg_short('B').arg_long("option_B").possible_values(valid_values));
        arg_matches matches = app_.parse_list({"test_app", "-B", "value_B3"});
        REQUIRE(matches.value_of("option_name_B") == "value_B3");
      });
    }
  }
}

TEST_CASE("arguments present multiple times", "parse") {
  app_builder builder = default_builder();

  SECTION("flag present multiple times (short then long)") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-a", "--flag_a"});
        },
        argument_provided_multiple_times("flag_a"));
  }

  SECTION("flag present multiple times (long then short)") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "--flag_a", "-a"});
        },
        argument_provided_multiple_times('a'));
  }

  SECTION("option present multiple times") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-b", "value_b1", "--option_b", "value_b2"});
        },
        argument_provided_multiple_times("option_b"));
  }

  SECTION("option present multiple times") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "--option_b", "value_b1", "-b", "value_b2"});
        },
        argument_provided_multiple_times('b'));
  }
}

TEST_CASE("arguments required but not present", "parse") {
  app_builder builder =
      app::build("test")
          .version("1.0.0")
          .add_flag(flag::build("flag_name_a").arg_short('a').arg_long("flag_a").help("flag a"))
          .add_option(option::build("option_name_b").arg_short('b').arg_long("option_b").help("option b"))
          .add_option(option::build("option_name_B").arg_short('B').arg_long("option_B").required())
          .add_positional(positional::build("arg_name_C").value_name("arg_C").required())
          .add_subcommand(subcommand::build("subcommand_name_d"));

  SECTION("required option not provided") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-b", "value_b1", "value_C"});
        },
        argument_required_but_not_provided("--option_B"));
  }

  SECTION("required positional argument not provided") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder;
          app_.parse_list({"test_app", "-b", "value_b", "--option_B", "value_B"});
        },
        argument_required_but_not_provided("arg_C"));
  }

  SECTION("subcommand is required") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = builder.subcommand_required();
          app_.parse_list({"test_app", "-b", "value_b", "--option_B", "value_B", "value_C"});
        },
        subcommand_required_but_not_provided());
  }

  SECTION("all required arguments provided") {
    SHOULD_NOT_THROW({
      app app_ = builder;
      app_.parse_list({"test_app", "-b", "value_b", "--option_B", "value_B", "value_C"});
    });
  }
}

TEST_CASE("validation state does not leak across repeated parses on the same app", "parse") {
  SECTION("required rule still fires on the second parse") {
    app app_ =
        app::build("test").add_option(option::build("out").arg_short('o').arg_long("out").value_name("F").required());
    SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-o", "a.txt"}); });
    SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app"}); }, argument_required_but_not_provided("--out"));
  }

  SECTION("conflict from a prior parse does not leak into a later parse") {
    app app_ = app::build("test")
                   .add_flag(flag::build("a").arg_short('a').conflict_with("b"))
                   .add_flag(flag::build("b").arg_short('b'));
    SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-b"}); });
  }

  SECTION("requires-any rule is re-evaluated on each parse") {
    app app_ = app::build("test")
                   .add_flag(flag::build("a").arg_short('a').arg_long("flag_a").requires_any_of({"b"}))
                   .add_flag(flag::build("b").arg_short('b').arg_long("flag_b"));
    SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a", "-b"}); });
    SHOULD_THROW_EXCEPTION(
        { app_.parse_list({"test_app", "-a"}); }, required_at_least_one_but_none_provided("--flag_b", "--flag_a"));
  }

  SECTION("subcommand positionals map to the same slots on a repeated parse") {
    app app_ =
        app::build("prog").add_subcommand(subcommand::build("run")
                                              .add_positional(positional::build("src").value_name("SRC").required())
                                              .add_positional(positional::build("dst").value_name("DST").required()));
    SHOULD_NOT_THROW({
      arg_matches m = app_.parse_list({"prog", "run", "a.txt", "b.txt"});
      REQUIRE(m.value_of("src") == "a.txt");
      REQUIRE(m.value_of("dst") == "b.txt");
    });
    SHOULD_NOT_THROW({
      arg_matches m = app_.parse_list({"prog", "run", "x.txt", "y.txt"});
      REQUIRE(m.value_of("src") == "x.txt");
      REQUIRE(m.value_of("dst") == "y.txt");
    });
  }

  SECTION("global args are not re-propagated into a subcommand on a repeated parse") {
    app app_ = app::build("prog")
                   .add_option(option::build("workspace").arg_short('C').value_name("PATH").global())
                   .add_subcommand(subcommand::build("status"));
    SHOULD_NOT_THROW({
      arg_matches m = app_.parse_list({"prog", "-C", "/repo", "status"});
      REQUIRE(m.value_of("workspace") == "/repo");
    });
    SHOULD_NOT_THROW({
      arg_matches m = app_.parse_list({"prog", "status", "-C", "/other"});
      REQUIRE(m.value_of("workspace") == "/other");
    });
  }
}

TEST_CASE("matched_sequence preserves command-line order of pre-subcommand app args", "parse") {
  // Enough options to perturb the unordered args_ map's bucket order; the carried app-level args
  // must still appear in command-line order ahead of the subcommand's own matched args.
  app app_ = app::build("prog")
                 .add_option(option::build("alpha").arg_long("alpha").value_name("V"))
                 .add_option(option::build("beta").arg_long("beta").value_name("V"))
                 .add_option(option::build("gamma").arg_long("gamma").value_name("V"))
                 .add_option(option::build("delta").arg_long("delta").value_name("V"))
                 .add_option(option::build("epsilon").arg_long("epsilon").value_name("V"))
                 .add_option(option::build("zeta").arg_long("zeta").value_name("V"))
                 .add_option(option::build("eta").arg_long("eta").value_name("V"))
                 .add_option(option::build("theta").arg_long("theta").value_name("V"))
                 .add_subcommand(subcommand::build("run"));
  arg_matches m = app_.parse_list({"prog", "--alpha", "1", "--beta", "2", "--gamma", "3", "--delta", "4", "--epsilon",
                                   "5", "--zeta", "6", "--eta", "7", "--theta", "8", "run"});
  std::vector<std::string> expected = {"alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta"};
  REQUIRE(m.matched_sequence() == expected);
}

TEST_CASE("a user-defined help flag is honored and not duplicated", "build") {
  // The conflict detection that defers to the user's flag must hold in both debug and release
  // builds; in release the auto -h previously hijacked parsing and a duplicate flag was emitted.
  app app_ =
      app::build("prog").add_flag(flag::build("help").arg_short('h').arg_long("help").help("MY custom help flag"));
  arg_matches m = app_.parse_list({"prog", "-h"});
  REQUIRE(m.is_present("help"));
  std::string help = app_.help();
  size_t count = 0, pos = 0;
  while ((pos = help.find("--help", pos)) != std::string::npos) {
    ++count;
    pos += 6;
  }
  REQUIRE(count == 1);
}

TEST_CASE("required unless rules", "parse") {
  app_builder builder = default_builder();

  SECTION("required unless one") {
    app app_ =
        builder.add_flag(flag::build("flag_name_A").arg_short('A').arg_long("flag_A").required_unless("flag_name_a"));

    SECTION("a provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    }

    SECTION("A provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A", "-b", "value_b"}); });
    }

    SECTION("not provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "-b", "value_b"}); }, argument_required_but_not_provided("--flag_A"));
    }
  }

  SECTION("required unless any") {
    app app_ = builder.add_flag(flag::build("flag_name_A")
                                    .arg_short('A')
                                    .arg_long("flag_A")
                                    .required_unless_any_of({"flag_name_a", "option_name_b"}));

    SECTION("a provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    }

    SECTION("b provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-b", "value_b"}); });
    }

    SECTION("A provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A"}); });
    }

    SECTION("none provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "value_c"}); }, argument_required_but_not_provided("--flag_A"));
    }
  }

  SECTION("required unless all") {
    app app_ = builder.add_flag(flag::build("flag_name_A")
                                    .arg_short('A')
                                    .arg_long("flag_A")
                                    .required_unless_all({"flag_name_a", "option_name_b"}));

    SECTION("a and b provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a", "-b", "value_b"}); });
    }

    SECTION("A provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A"}); });
    }

    SECTION("a not provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "-b", "value_b"}); }, argument_required_but_not_provided("--flag_A"));
    }

    SECTION("b not provided") {
      SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app", "-a"}); }, argument_required_but_not_provided("--flag_A"));
    }
  }
}

TEST_CASE("require rules", "parse") {
  app_builder builder = default_builder();

  SECTION("requires one") {
    app app_ =
        builder.add_flag(flag::build("flag_name_A").arg_short('A').arg_long("flag_A").requires_arg("flag_name_a"));

    SECTION("A not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    }

    SECTION("a and A provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a", "-A"}); });
    }

    SECTION("A provided but a not provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "-A"}); }, argument_required_but_not_provided(join({"--flag_a"}, ", ")));
    }
  }

  SECTION("requires any") {
    app app_ = builder.add_flag(
        flag::build("flag_name_A").arg_short('A').arg_long("flag_A").requires_any_of({"flag_name_a", "option_name_b"}));

    SECTION("a provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A", "-a"}); });
    }

    SECTION("b provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A", "-b", "value_b"}); });
    }

    SECTION("A not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    }

    SECTION("none provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "-A", "value_c"}); },
          required_at_least_one_but_none_provided(join({"--flag_a", "--option_b"}, ", "), "--flag_A"));
    }
  }

  SECTION("requires all") {
    app app_ = builder.add_flag(
        flag::build("flag_name_A").arg_short('A').arg_long("flag_A").requires_all({"flag_name_a", "option_name_b"}));

    SECTION("a and b provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A", "-a", "-b", "value_b"}); });
    }

    SECTION("A not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    }

    SECTION("a not provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "-A", "-b", "value_b"}); },
          argument_required_but_not_provided(join({"--flag_a"}, ", ")));
    }

    SECTION("b not provided") {
      SHOULD_THROW_EXCEPTION(
          { app_.parse_list({"test_app", "-A", "-a"}); },
          argument_required_but_not_provided(join({"--option_b"}, ", ")));
    }
  }
}

TEST_CASE("conflict rules", "parse") {
  app_builder builder = default_builder();

  SECTION("conflict with") {
    app app_ =
        builder.add_flag(flag::build("flag_name_A").arg_short('A').arg_long("flag_A").conflict_with("flag_name_a"));

    SECTION("A not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a"}); });
    }

    SECTION("a not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A"}); });
    }

    SECTION("a and A provided") {
      SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app", "-A", "-a"}); }, arguments_conflict("-A", "-a"));
    }
  }

  SECTION("conflict with all") {
    app app_ = builder.add_flag(flag::build("flag_name_A")
                                    .arg_short('A')
                                    .arg_long("flag_A")
                                    .conflict_with_all({"flag_name_a", "option_name_b"}));

    SECTION("A not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-a", "-b", "value_b"}); });
    }

    SECTION("a and b not provided") {
      SHOULD_NOT_THROW({ app_.parse_list({"test_app", "-A"}); });
    }

    SECTION("a and A provided") {
      SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app", "-A", "-a"}); }, arguments_conflict("-A", "-a"));
    }

    SECTION("b and A provided") {
      SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app", "-A", "-b", "value_b"}); }, arguments_conflict("-A", "-b"));
    }
  }
}

TEST_CASE("reverse options", "parse") {
  app_builder builder = default_builder();
  app app_ =
      builder.add_option(option::build("option_name_B").arg_short('B').arg_long("option_B").can_be_reversed(true));

  SECTION("flag cannot be reversed") {
    SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app", "!", "-a"}); }, argument_cannot_be_reversed('a'));
  }

  SECTION("option can be reversed") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-a", "!", "-B", "value_B", "-b", "value_b"});
      REQUIRE(matches["option_name_B"].is_reversed());
    });

    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-a", "-B", "value_B", "-b", "value_b"});
      REQUIRE_FALSE(matches["option_name_B"].is_reversed());
    });
  }

  SECTION("option not allowed be reversed") {
    SHOULD_THROW_EXCEPTION({ app_.parse_list({"test_app", "-a", "!", "-b"}); }, argument_cannot_be_reversed('b'));
  }
}

TEST_CASE("per-occurrence reversal on a repeatable option", "parse") {
  auto make = []() {
    return app::build("grep").version("1.0.0").add_option(
        option::build("include").arg_long("include").value_name("PAT").multiple().can_be_reversed());
  };

  SECTION("each occurrence carries its own reversal state") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"grep", "--include", "abc*", "!", "--include", "def*"});
      REQUIRE(matches.values_of("include") == std::vector<std::string>{"abc*", "def*"});
      std::vector<bool> rev = matches.reversed_of("include");
      REQUIRE(rev.size() == 2);
      REQUIRE_FALSE(rev[0]);
      REQUIRE(rev[1]);
      REQUIRE_FALSE(matches["include"].is_reversed(0));
      REQUIRE(matches["include"].is_reversed(1));
      // is_reversed() with no index reports the last occurrence.
      REQUIRE(matches["include"].is_reversed());
    });
  }

  SECTION("reversal can appear on the first occurrence only") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"grep", "!", "--include", "abc*", "--include", "def*"});
      std::vector<bool> rev = matches.reversed_of("include");
      REQUIRE(rev.size() == 2);
      REQUIRE(rev[0]);
      REQUIRE_FALSE(rev[1]);
      // Last occurrence not reversed.
      REQUIRE_FALSE(matches["include"].is_reversed());
    });
  }

  SECTION("a reverse mark on a repeat occurrence does not leak into the next argument") {
    // Regression: previously the '!' before a second occurrence was ignored and arg_reversed_
    // leaked, spuriously erroring on the following flag.
    SHOULD_NOT_THROW({
      app app_ =
          app::build("tool")
              .version("1.0.0")
              .add_option(option::build("output").arg_long("output").value_name("F").multiple().can_be_reversed())
              .add_flag(flag::build("flag").arg_long("flag"));
      arg_matches matches = app_.parse_list({"tool", "--output", "a", "!", "--output", "b", "--flag"});
      REQUIRE(matches.is_present("flag"));
      std::vector<bool> rev = matches.reversed_of("output");
      REQUIRE(rev == std::vector<bool>{false, true});
    });
  }
}

TEST_CASE("access undefined arguments", "access") {
  app_builder builder = default_builder();
  app app_ = builder;

  SECTION("argument not defined") {
    SHOULD_THROW_EXCEPTION(
        {
          arg_matches matches = app_.parse_list({"test_app", "-a", "-b", "value_b"});
          matches.is_present("flag_name_A");
        },
        access_undefined_argument("flag_name_A"));
  }
}

TEST_CASE("access absent arguments", "access") {
  app_builder builder = default_builder();
  app app_ = builder;

  SECTION("indexed argument not present") {
    SHOULD_THROW_EXCEPTION(
        {
          arg_matches matches = app_.parse_list({"test_app", "-a"});
          REQUIRE_FALSE(matches.is_present("option_name_b"));
          matched_arg option_b = matches["option_name_b"];
        },
        access_absent_argument("option_name_b"));
  }

  SECTION("check argument presence first") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-a"});
      if (matches.is_present("option_name_b")) {
        matched_arg option_b = matches["option_name_b"];
      }
    });
  }
}

TEST_CASE("argument is short or long", "access") {
  app_builder builder = default_builder();
  app app_ = builder;

  SECTION("argument short or long") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-a", "--option_b", "value_b"});
      REQUIRE(matches["flag_name_a"].is_short());
      REQUIRE(matches["option_name_b"].is_long());
    });
  }
}

TEST_CASE("access arguments", "access") {
  app_builder builder = default_builder();
  app app_ = builder.add_flag(flag::build("flag_name_A").arg_short('A').arg_long("flag_A").multiple());

  SECTION("argument presence") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-a", "-A", "-b", "value_b", "arg_c"});
      REQUIRE(matches.is_present("flag_name_a"));
      REQUIRE(matches.is_present("flag_name_A"));
      REQUIRE(matches.is_present("option_name_b"));
      REQUIRE(matches.is_present("arg_name_c"));
    });

    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app"});
      REQUIRE_FALSE(matches.is_present("flag_name_a"));
      REQUIRE_FALSE(matches.is_present("flag_name_A"));
      REQUIRE_FALSE(matches.is_present("option_name_b"));
      REQUIRE_FALSE(matches.is_present("arg_name_c"));
    });
  }

  SECTION("argument occurrence") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-a", "-A", "--flag_A", "-A", "--flag_A"});
      REQUIRE(matches.occurrences_of("flag_name_a") == 1);
      REQUIRE(matches.occurrences_of("flag_name_A") == 4);
      REQUIRE(matches.occurrences_of("option_name_b") == 0);
      REQUIRE(matches.occurrences_of("arg_name_c") == 0);
    });
  }
}

TEST_CASE("integer option values are parsed as decimal", "parse") {
  app app_ = default_builder();

  SECTION("leading zero is decimal, not octal") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-b", "010"});
      REQUIRE(matches["option_name_b"].as<int>() == 10);
    });
  }

  SECTION("plain decimal") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-b", "42"});
      REQUIRE(matches["option_name_b"].as<int>() == 42);
    });
  }

  SECTION("values invalid as octal are still valid decimal") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-b", "08"});
      REQUIRE(matches["option_name_b"].as<int>() == 8);
    });
  }
}

TEST_CASE("reverse mark cannot precede a positional argument", "parse") {
  app app_ = default_builder();

  SECTION("! before a positional panics with a clear message") {
    SHOULD_THROW_EXCEPTION(
        {
          app a = app_;
          a.parse_list({"test_app", "!", "value_c"});
        },
        positional_cannot_be_reversed("value_c"));
  }
}

TEST_CASE("dangling reverse mark does not leak into the next parse", "parse") {
  SHOULD_NOT_THROW({
    app app_ = app::build("test").version("1.0.0").add_flag(flag::build("verbose").arg_short('v').arg_long("verbose"));
    // A trailing '!' leaves the reverse state set; a second parse on the same app must not inherit it.
    app_.parse_list({"test_app", "!"});
    arg_matches matches = app_.parse_list({"test_app", "--verbose"});
    REQUIRE(matches.is_present("verbose"));
  });
}

TEST_CASE("double dash ends option parsing", "parse") {
  SECTION("tokens after -- are treated as positionals") {
    SHOULD_NOT_THROW({
      app app_ = app::build("test")
                     .version("1.0.0")
                     .add_flag(flag::build("verbose").arg_short('v').arg_long("verbose"))
                     .add_positional(positional::build("files").value_name("files").multiple());
      arg_matches matches = app_.parse_list({"test_app", "--verbose", "--", "--weird-name", "-x"});
      REQUIRE(matches.is_present("verbose"));
      vector<string> files = matches.values_of("files");
      REQUIRE(files.size() == 2);
      REQUIRE(files[0] == "--weird-name");
      REQUIRE(files[1] == "-x");
    });
  }

  SECTION("a flag after -- is not parsed as a flag") {
    SHOULD_NOT_THROW({
      app app_ = app::build("test")
                     .version("1.0.0")
                     .add_flag(flag::build("verbose").arg_short('v').arg_long("verbose"))
                     .add_positional(positional::build("files").value_name("files").multiple());
      arg_matches matches = app_.parse_list({"test_app", "--", "-v"});
      REQUIRE_FALSE(matches.is_present("verbose"));
      REQUIRE(matches.values_of("files").size() == 1);
      REQUIRE(matches.values_of("files")[0] == "-v");
    });
  }
}

TEST_CASE("allow_hyphen_values lets a positional take hyphen-leading tokens", "parse") {
  auto make = []() {
    return app::build("test")
        .version("1.0.0")
        .add_flag(flag::build("verbose").arg_short('v').arg_long("verbose"))
        .add_option(option::build("name").arg_long("name").value_name("name"))
        .add_positional(positional::build("nums").value_name("nums").multiple().allow_hyphen_values());
  };

  SECTION("negative-number tokens become positional values") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-10", "-4.5", "6"});
      vector<string> nums = matches.values_of("nums");
      REQUIRE(nums.size() == 3);
      REQUIRE(nums[0] == "-10");
      REQUIRE(nums[1] == "-4.5");
      REQUIRE(nums[2] == "6");
    });
  }

  SECTION("an arbitrary hyphen-leading token becomes a value when not a known option") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-(1+2)", "--unknown"});
      vector<string> nums = matches.values_of("nums");
      REQUIRE(nums.size() == 2);
      REQUIRE(nums[0] == "-(1+2)");
      REQUIRE(nums[1] == "--unknown");
    });
  }

  SECTION("known options still take precedence over the positional") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-v", "--name", "x", "-3"});
      REQUIRE(matches.is_present("verbose"));
      REQUIRE(matches.value_of("name") == "x");
      vector<string> nums = matches.values_of("nums");
      REQUIRE(nums.size() == 1);
      REQUIRE(nums[0] == "-3");
    });
  }

  SECTION("without allow_hyphen_values a hyphen token is parsed as an option") {
    app app_ =
        app::build("test").version("1.0.0").add_positional(positional::build("nums").value_name("nums").multiple());
    REQUIRE_THROWS_AS(app_.parse_list({"test_app", "-10"}), cap_parse_exception);
  }
}

TEST_CASE("global arguments may precede the subcommand", "parse") {
  auto make = []() {
    return app::build("git")
        .version("1.0.0")
        .add_flag(flag::build("verbose").arg_short('v').arg_long("verbose").global())
        .add_option(option::build("workspace").arg_short('C').arg_long("workspace").value_name("path").global())
        .add_subcommand(subcommand::build("status"))
        .add_subcommand(subcommand::build("log"));
  };

  SECTION("global flag before subcommand") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "-v", "status"});
      REQUIRE(matches.subcommand() == "status");
      REQUIRE(matches.is_present("verbose"));
    });
  }

  SECTION("global option with separate value before subcommand") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "-C", "/p", "status"});
      REQUIRE(matches.subcommand() == "status");
      REQUIRE(matches["workspace"].as<std::string>() == "/p");
    });
  }

  SECTION("global flag after subcommand still works") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "status", "-v"});
      REQUIRE(matches.subcommand() == "status");
      REQUIRE(matches.is_present("verbose"));
    });
  }

  SECTION("global option with a default: explicit value before subcommand overrides the default") {
    SHOULD_NOT_THROW({
      app app_ =
          app::build("git")
              .version("1.0.0")
              .add_option(option::build("color").arg_long("color").value_name("WHEN").default_value("auto").global())
              .add_subcommand(subcommand::build("status"));
      // Provided before the subcommand, the explicit value must win over the
      // default that the subcommand parser fills in.
      arg_matches matches = app_.parse_list({"git", "--color", "always", "status"});
      REQUIRE(matches.subcommand() == "status");
      REQUIRE(matches.value_of("color") == "always");
    });
  }

  SECTION("global option default still applies when not provided") {
    SHOULD_NOT_THROW({
      app app_ =
          app::build("git")
              .version("1.0.0")
              .add_option(option::build("color").arg_long("color").value_name("WHEN").default_value("auto").global())
              .add_subcommand(subcommand::build("status"));
      arg_matches matches = app_.parse_list({"git", "status"});
      REQUIRE(matches.value_of("color") == "auto");
    });
  }

  SECTION("option value is not mistaken for the subcommand") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "-C", "status", "log"});
      REQUIRE(matches.subcommand() == "log");
      REQUIRE(matches["workspace"].as<std::string>() == "status");
    });
  }

  SECTION("a non-multiple global provided on both sides is rejected") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          app_.parse_list({"git", "-v", "status", "-v"});
        },
        argument_provided_multiple_times('v'));
  }
}

TEST_CASE("multiple global args combine across the subcommand boundary", "parse") {
  auto make = []() {
    return app::build("git")
        .version("1.0.0")
        .add_flag(flag::build("verbose").arg_short('v').arg_long("verbose").multiple().global())
        .add_option(option::build("define").arg_short('D').arg_long("define").value_name("KV").multiple().global())
        .add_subcommand(subcommand::build("status"));
  };

  SECTION("multiple flag occurrences sum across the boundary") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "-v", "-v", "status", "-v"});
      REQUIRE(matches.occurrences_of("verbose") == 3);
      REQUIRE(matches.matched_sequence().size() == 3);
    });
  }

  SECTION("multiple option values concatenate in command-line order") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "-D", "a", "status", "-D", "b"});
      REQUIRE(matches.values_of("define") == std::vector<std::string>{"a", "b"});
      REQUIRE(matches.occurrences_of("define") == 2);
    });
  }

  SECTION("before-only and after-only remain correct") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"git", "-v", "-v", "status"}).occurrences_of("verbose") == 2);
    });
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"git", "status", "-v"}).occurrences_of("verbose") == 1);
    });
  }
}

TEST_CASE("app-level args reconcile across the subcommand boundary", "parse") {
  auto make_nonglobal = []() {
    return app::build("tool")
        .version("1.0.0")
        .add_option(option::build("config").arg_short('c').arg_long("config").value_name("F"))
        .add_subcommand(subcommand::build("run"));
  };
  auto make_nonglobal_required = []() {
    return app::build("tool")
        .version("1.0.0")
        .add_option(option::build("config").arg_short('c').arg_long("config").value_name("F").required())
        .add_subcommand(subcommand::build("run"));
  };
  auto make_global_required = []() {
    return app::build("git")
        .version("1.0.0")
        .add_option(option::build("ws").arg_short('C').value_name("path").required().global())
        .add_subcommand(subcommand::build("status"));
  };

  SECTION("non-global app option before the subcommand is carried into the result") {
    SHOULD_NOT_THROW({
      app app_ = make_nonglobal();
      arg_matches matches = app_.parse_list({"tool", "--config", "x.cfg", "run"});
      REQUIRE(matches.is_subcommand("run"));
      REQUIRE(matches.is_present("config"));
      REQUIRE(matches.value_of("config") == "x.cfg");
    });
  }

  SECTION("non-global app option is not available after the subcommand") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make_nonglobal();
          app_.parse_list({"tool", "run", "--config", "x.cfg"});
        },
        unknown_argument("config"));
  }

  SECTION("required non-global app option is enforced when a subcommand is used") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make_nonglobal_required();
          app_.parse_list({"tool", "run"});
        },
        argument_required_but_not_provided("--config"));
  }

  SECTION("required non-global app option satisfied before the subcommand") {
    SHOULD_NOT_THROW({
      app app_ = make_nonglobal_required();
      arg_matches matches = app_.parse_list({"tool", "--config", "x.cfg", "run"});
      REQUIRE(matches.value_of("config") == "x.cfg");
    });
  }

  SECTION("required global before the subcommand satisfies the requirement") {
    SHOULD_NOT_THROW({
      app app_ = make_global_required();
      arg_matches matches = app_.parse_list({"git", "-C", "/repo", "status"});
      REQUIRE(matches.is_present("ws"));
      REQUIRE(matches.value_of("ws") == "/repo");
    });
  }

  SECTION("required global after the subcommand satisfies the requirement") {
    SHOULD_NOT_THROW({
      app app_ = make_global_required();
      arg_matches matches = app_.parse_list({"git", "status", "-C", "/repo"});
      REQUIRE(matches.value_of("ws") == "/repo");
    });
  }

  SECTION("required global truly omitted still errors") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make_global_required();
          app_.parse_list({"git", "status"});
        },
        argument_required_but_not_provided("-C"));
  }
}

TEST_CASE("typed value conversion with as<T>", "access") {
  auto make = []() {
    return app::build("test").version("1.0.0").add_option(
        option::build("num").arg_short('n').arg_long("num").value_name("N"));
  };

  SECTION("integer conversion") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-n", "42"});
      REQUIRE(matches["num"].as<int>() == 42);
      REQUIRE(matches["num"].as<long>() == 42L);
      REQUIRE(matches["num"].as<long long>() == 42LL);
      REQUIRE(matches["num"].as<unsigned int>() == 42u);
    });
  }

  SECTION("negative integer conversion") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-n", "-7"});
      REQUIRE(matches["num"].as<int>() == -7);
    });
  }

  SECTION("floating point conversion") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-n", "3.5"});
      REQUIRE(matches["num"].as<double>() == 3.5);
      REQUIRE(matches["num"].as<float>() == 3.5f);
    });
  }

  SECTION("non-numeric string throws illegal cast") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          arg_matches matches = app_.parse_list({"test_app", "-n", "abc"});
          matches["num"].as<int>();
        },
        argument_illegal_cast("-n=abc", "abc", "int"));
  }

  SECTION("value out of range throws") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          arg_matches matches = app_.parse_list({"test_app", "-n", "99999"});
          matches["num"].as<char>();
        },
        argument_out_of_range("-n=99999", "99999", "char"));
  }

  SECTION("trailing garbage is rejected") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          arg_matches matches = app_.parse_list({"test_app", "-n", "42x"});
          matches["num"].as<int>();
        },
        argument_illegal_cast("-n=42x", "42x", "int"));
  }

  SECTION("negative value is rejected for every unsigned type") {
    // std::stoul/stoull would silently wrap "-1" to the type max; conversion must reject it instead.
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          arg_matches matches = app_.parse_list({"test_app", "-n", "-1"});
          matches["num"].as<unsigned long>();
        },
        argument_out_of_range("-n=-1", "-1", "unsigned long"));
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          arg_matches matches = app_.parse_list({"test_app", "-n", "-1"});
          matches["num"].as<unsigned long long>();
        },
        argument_out_of_range("-n=-1", "-1", "unsigned long long"));
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          arg_matches matches = app_.parse_list({"test_app", "-n", "-1"});
          matches["num"].as<unsigned int>();
        },
        argument_out_of_range("-n=-1", "-1", "unsigned int"));
  }

  SECTION("unsigned type accepts its maximum value") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-n", "4294967295"});
      REQUIRE(matches["num"].as<unsigned int>() == 4294967295u);
    });
  }
}

TEST_CASE("as_or returns fallback on failure", "access") {
  auto make = []() {
    return app::build("test").version("1.0.0").add_option(
        option::build("num").arg_short('n').arg_long("num").value_name("N"));
  };

  SECTION("fallback used on bad conversion") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-n", "abc"});
      bool ok = true;
      int v = matches["num"].as_or(99, &ok);
      REQUIRE(v == 99);
      REQUIRE_FALSE(ok);
    });
  }

  SECTION("value used on good conversion") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "-n", "5"});
      bool ok = false;
      int v = matches["num"].as_or(99, &ok);
      REQUIRE(v == 5);
      REQUIRE(ok);
    });
  }
}

TEST_CASE("flag occurrences and conversion", "access") {
  app app_ = app::build("test").version("1.0.0").add_flag(
      flag::build("verbose").arg_short('v').arg_long("verbose").multiple());

  SECTION("repeated flag counts occurrences") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-v", "-v", "-v"});
      REQUIRE(matches.occurrences_of("verbose") == 3);
      REQUIRE(matches.is_present("verbose"));
    });
  }

  SECTION("flag converts to 1 regardless of occurrences") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-vv"});
      REQUIRE(matches.occurrences_of("verbose") == 2);
      // A flag holds no value; numeric as<T>() must yield 1 without dereferencing an empty value list.
      REQUIRE(matches["verbose"].as<int>() == 1);
      REQUIRE(matches["verbose"].as<long>() == 1);
      REQUIRE(matches["verbose"].as<unsigned int>() == 1u);
      REQUIRE(matches["verbose"].as<double>() == Approx(1.0));
      REQUIRE(matches.value_of("verbose") == "true");
    });
  }

  SECTION("absent flag has zero occurrences") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app"});
      REQUIRE(matches.occurrences_of("verbose") == 0);
      REQUIRE_FALSE(matches.is_present("verbose"));
    });
  }
}

TEST_CASE("multiple value options", "access") {
  app app_ = app::build("test").version("1.0.0").add_option(
      option::build("inc").arg_short('I').arg_long("include").value_name("DIR").multiple());

  SECTION("collects all values as a string vector") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-I", "a", "-I", "b", "-I", "c"});
      REQUIRE(matches.occurrences_of("inc") == 3);
      std::vector<std::string> vals = matches.values_of("inc");
      REQUIRE(vals.size() == 3);
      REQUIRE(vals[0] == "a");
      REQUIRE(vals[1] == "b");
      REQUIRE(vals[2] == "c");
    });
  }

  SECTION("converts all values via as<vector<T>>") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-I", "1", "-I", "2", "-I", "3"});
      std::vector<int> nums = matches["inc"].as<std::vector<int>>();
      REQUIRE(nums.size() == 3);
      REQUIRE(nums[0] == 1);
      REQUIRE(nums[2] == 3);
    });
  }

  SECTION("scalar value_of returns the last value") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-I", "first", "-I", "last"});
      REQUIRE(matches.value_of("inc") == "last");
    });
  }
}

TEST_CASE("default option values", "parse") {
  app app_ = app::build("test").version("1.0.0").add_option(
      option::build("out").arg_short('o').arg_long("output").value_name("F").default_value("out.txt"));

  SECTION("default applied when option absent") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app"});
      REQUIRE(matches.value_of("out") == "out.txt");
    });
  }

  SECTION("user value overrides default") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-o", "custom.txt"});
      REQUIRE(matches.value_of("out") == "custom.txt");
    });
  }
}

TEST_CASE("possible values restriction", "parse") {
  SECTION("valid value accepted, invalid rejected") {
    SHOULD_NOT_THROW({
      app app_ = app::build("test").version("1.0.0").add_option(
          option::build("mode").arg_long("mode").value_name("M").possible_values({"fast", "slow"}));
      arg_matches matches = app_.parse_list({"test_app", "--mode", "fast"});
      REQUIRE(matches.value_of("mode") == "fast");
    });

    SHOULD_THROW_EXCEPTION(
        {
          app app_ = app::build("test").version("1.0.0").add_option(
              option::build("mode").arg_long("mode").value_name("M").possible_values({"fast", "slow"}));
          app_.parse_list({"test_app", "--mode", "turbo"});
        },
        invalid_option_value("mode", "turbo", "fast, slow"));
  }

  SECTION("positional value accepted when valid, rejected when invalid") {
    SHOULD_NOT_THROW({
      app app_ = app::build("test").version("1.0.0").add_positional(
          positional::build("mode").value_name("M").possible_values({"fast", "slow"}));
      arg_matches matches = app_.parse_list({"test_app", "fast"});
      REQUIRE(matches.value_of("mode") == "fast");
    });

    SHOULD_THROW_EXCEPTION(
        {
          app app_ = app::build("test").version("1.0.0").add_positional(
              positional::build("mode").value_name("M").possible_values({"fast", "slow"}));
          app_.parse_list({"test_app", "turbo"});
        },
        invalid_positional_argument_value("M", "turbo", "fast, slow"));
  }

  SECTION("case-insensitive matching normalizes to canonical value") {
    SHOULD_NOT_THROW({
      app app_ = app::build("test").version("1.0.0").add_option(
          option::build("mode").arg_long("mode").value_name("M").possible_values({"fast", "slow"}, true));
      arg_matches matches = app_.parse_list({"test_app", "--mode", "FAST"});
      REQUIRE(matches.value_of("mode") == "fast");
    });
  }
}

TEST_CASE("option value syntax forms", "parse") {
  auto make = []() {
    return app::build("test").version("1.0.0").add_option(
        option::build("out").arg_short('o').arg_long("output").value_name("F"));
  };

  SECTION("long with separate token") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"test_app", "--output", "f.txt"}).value_of("out") == "f.txt");
    });
  }

  SECTION("long with equals") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"test_app", "--output=f.txt"}).value_of("out") == "f.txt");
    });
  }

  SECTION("short with separate token") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"test_app", "-o", "f.txt"}).value_of("out") == "f.txt");
    });
  }

  SECTION("short with attached value") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"test_app", "-of.txt"}).value_of("out") == "f.txt");
    });
  }

  SECTION("explicit empty value via long equals") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"test_app", "--output="});
      REQUIRE(matches.is_present("out"));
      REQUIRE(matches.value_of("out").empty());
    });
  }
}

TEST_CASE("a flag rejects an attached value", "parse") {
  auto make = []() {
    return app::build("test").version("1.0.0").add_flag(flag::build("verbose").arg_short('v').arg_long("verbose"));
  };

  SECTION("--flag=value is an error, not a silently-ignored value") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = make();
          app_.parse_list({"test_app", "--verbose=false"});
        },
        flag_cannot_have_value("verbose"));
  }

  SECTION("the plain flag still works") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"test_app", "--verbose"}).is_present("verbose"));
    });
  }
}

TEST_CASE("short option clustering", "parse") {
  app app_ = app::build("test")
                 .version("1.0.0")
                 .add_flag(flag::build("a_flag").arg_short('a'))
                 .add_flag(flag::build("b_flag").arg_short('b'))
                 .add_flag(flag::build("c_flag").arg_short('c'));

  SECTION("clustered flags are all set") {
    SHOULD_NOT_THROW({
      arg_matches matches = app_.parse_list({"test_app", "-abc"});
      REQUIRE(matches.is_present("a_flag"));
      REQUIRE(matches.is_present("b_flag"));
      REQUIRE(matches.is_present("c_flag"));
    });
  }
}

TEST_CASE("subcommand value retrieval", "parse") {
  auto make = []() {
    return app::build("git").version("1.0.0").add_subcommand(
        subcommand::build("clone")
            .add_flag(flag::build("recursive").arg_short('r').arg_long("recursive"))
            .add_option(option::build("depth").arg_long("depth").value_name("N"))
            .add_positional(positional::build("repo").value_name("REPO").required()));
  };

  SECTION("reads subcommand flag, option, and positional") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git", "clone", "-r", "--depth", "1", "git://example/repo"});
      REQUIRE(matches.is_subcommand());
      REQUIRE(matches.is_subcommand("clone"));
      REQUIRE(matches.subcommand() == "clone");
      REQUIRE(matches.is_present("recursive"));
      REQUIRE(matches["depth"].as<int>() == 1);
      REQUIRE(matches.value_of("repo") == "git://example/repo");
    });
  }

  SECTION("no subcommand used") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"git"});
      REQUIRE_FALSE(matches.is_subcommand());
      REQUIRE(matches.subcommand().empty());
    });
  }
}

TEST_CASE("subcommand aliases select the subcommand", "parse") {
  auto make = []() {
    return app::build("calc")
        .version("1.0.0")
        .add_subcommand(subcommand::build("convert")
                            .aliases({"conv", "cvt"})
                            .add_positional(positional::build("value").value_name("V").required()))
        .add_subcommand(subcommand::build("sequence").alias("seq"));
  };

  SECTION("an alias routes to the subcommand and reports the canonical name") {
    SHOULD_NOT_THROW({
      app app_ = make();
      arg_matches matches = app_.parse_list({"calc", "conv", "100"});
      REQUIRE(matches.is_subcommand("convert"));
      REQUIRE(matches.subcommand() == "convert");
      REQUIRE(matches.value_of("value") == "100");
    });
  }

  SECTION("every alias of a subcommand works") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"calc", "cvt", "1"}).subcommand() == "convert");
    });
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"calc", "seq"}).subcommand() == "sequence");
    });
  }

  SECTION("the canonical name still works") {
    SHOULD_NOT_THROW({
      app app_ = make();
      REQUIRE(app_.parse_list({"calc", "convert", "5"}).subcommand() == "convert");
    });
  }
}

TEST_CASE("help text documents possible values and defaults", "build") {
  SHOULD_NOT_THROW({
    app app_ =
        app::build("demo")
            .version("1.0.0")
            .add_option(option::build("format")
                            .arg_short('f')
                            .arg_long("format")
                            .value_name("FMT")
                            .possible_values({"text", "csv", "json"})
                            .default_value("text")
                            .help("Output format."))
            .add_option(option::build("level").arg_short('l').arg_long("level").value_name("N").default_value("3"));
    std::string help = app_.help();
    // The choices and default are appended automatically from the builder data.
    REQUIRE(help.find("possible values: [text, csv, json]") != std::string::npos);
    REQUIRE(help.find("default: [text]") != std::string::npos);
    // An option with only a default gets just the default note.
    REQUIRE(help.find("default: [3]") != std::string::npos);
  });
}

TEST_CASE("help text omits notes when not applicable", "build") {
  SHOULD_NOT_THROW({
    app app_ = app::build("demo").version("1.0.0").add_option(
        option::build("name").arg_long("name").value_name("NAME").help("Your name."));
    std::string help = app_.help();
    REQUIRE(help.find("possible values:") == std::string::npos);
    REQUIRE(help.find("default:") == std::string::npos);
  });
}

TEST_CASE("help text shows subcommand aliases", "build") {
  SHOULD_NOT_THROW({
    app app_ = app::build("calc")
                   .version("1.0.0")
                   .add_subcommand(subcommand::build("convert").aliases({"conv", "cvt"}).description("Convert units."))
                   .add_subcommand(subcommand::build("stats").description("Statistics."));

    std::string help = app_.help();
    // Aliases appear on their own line under the subcommand, not trailing the description.
    REQUIRE(help.find("aliases: conv, cvt") != std::string::npos);
    // Exactly one alias line exists (only "convert" has aliases; "stats" does not).
    REQUIRE(help.find("aliases:") != std::string::npos);
    REQUIRE(help.find("aliases:", help.find("aliases:") + 1) == std::string::npos);

    std::string sub_help = app_.subcommand_help("convert");
    REQUIRE(sub_help.find("ALIASES:") != std::string::npos);
    REQUIRE(sub_help.find("conv, cvt") != std::string::npos);

    // The help accessors resolve aliases too, not just the canonical name.
    REQUIRE(app_.subcommand_help("conv") == sub_help);
    REQUIRE(app_.subcommand_long_help("cvt") == app_.subcommand_long_help("convert"));
  });
}

TEST_CASE("subcommand help accessor rejects an unknown name", "build") {
  app app_ = app::build("calc").version("1.0.0").add_subcommand(
      subcommand::build("convert").alias("conv").description("Convert units."));
  SHOULD_THROW_EXCEPTION(app_.subcommand_help("nope"), subcommand_not_defined("nope"));
}

TEST_CASE("subcommand_required is enforced for 0 and 1 token invocations", "parse") {
  auto make = []() -> app {
    return app::build("tool").version("1.0.0").subcommand_required().add_subcommand(subcommand::build("run"));
  };

  SHOULD_THROW_EXCEPTION({ make().parse_list({"tool"}); }, subcommand_required_but_not_provided());
  SHOULD_THROW_EXCEPTION({ make().parse_list({}); }, subcommand_required_but_not_provided());
  SHOULD_THROW_EXCEPTION({ make().parse_string(""); }, subcommand_required_but_not_provided());
}

TEST_CASE("cross-boundary rules involving global arguments", "parse") {
  SECTION("subcommand conflict_with global catches global before subcommand") {
    app app_ = app::build("prog")
                   .version("1.0.0")
                   .add_flag(flag::build("global_f").arg_short('g').global())
                   .add_subcommand(subcommand::build("sub").add_flag(
                       flag::build("local_x").arg_short('x').conflict_with("global_f")));
    SHOULD_THROW_EXCEPTION({ app_.parse_list({"prog", "-g", "sub", "-x"}); }, arguments_conflict("-g", "-x"));
  }

  SECTION("subcommand requires_arg global is satisfied by global before subcommand") {
    app app_ = app::build("prog")
                   .version("1.0.0")
                   .add_flag(flag::build("global_f").arg_short('g').global())
                   .add_subcommand(subcommand::build("sub").add_flag(
                       flag::build("local_x").arg_short('x').requires_arg("global_f")));
    SHOULD_NOT_THROW({
      arg_matches m = app_.parse_list({"prog", "-g", "sub", "-x"});
      REQUIRE(m.is_present("global_f"));
      REQUIRE(m.is_present("local_x"));
    });
  }

  SECTION("subcommand required_unless global is satisfied by global before subcommand") {
    app app_ = app::build("prog")
                   .version("1.0.0")
                   .add_flag(flag::build("global_f").arg_short('g').global())
                   .add_subcommand(subcommand::build("sub").add_flag(
                       flag::build("local_x").arg_short('x').required_unless("global_f")));
    SHOULD_NOT_THROW({ app_.parse_list({"prog", "-g", "sub"}); });
    SHOULD_THROW_EXCEPTION({ app_.parse_list({"prog", "sub"}); }, argument_required_but_not_provided("-x"));
  }

  SECTION("two conflicting globals placed on opposite sides of subcommand fail") {
    app app_ = app::build("prog")
                   .version("1.0.0")
                   .add_flag(flag::build("g1").arg_short('a').global().conflict_with("g2"))
                   .add_flag(flag::build("g2").arg_short('b').global())
                   .add_subcommand(subcommand::build("sub"));
    SHOULD_THROW_EXCEPTION({ app_.parse_list({"prog", "-b", "sub", "-a"}); }, arguments_conflict("-a", "-b"));
  }

  SECTION("subcommand rule referencing a defaulted global option is rejected in debug") {
    SHOULD_THROW_EXCEPTION(
        {
          app app_ = app::build("prog")
                         .version("1.0.0")
                         .add_option(option::build("cfg").arg_short('c').default_value("a").global())
                         .add_subcommand(
                             subcommand::build("sub").add_flag(flag::build("x").arg_short('x').conflict_with("cfg")));
        },
        argument_cannot_have_default_value("cfg", "x"));
  }
}

TEST_CASE("defaulted options preserve multiple and reversible flags without claiming CLI form", "parse") {
  app app_ =
      app::build("prog")
          .version("1.0.0")
          .add_option(option::build("tags").arg_short('t').arg_long("tag").multiple().default_value("default_tag"))
          .add_option(
              option::build("filt").arg_short('f').arg_long("filter").can_be_reversed().default_value("default_f"));
  arg_matches m = app_.parse_list({"prog"});
  REQUIRE(m.is_present("tags"));
  REQUIRE(m.values_of("tags") == std::vector<std::string>{"default_tag"});
  REQUIRE(m["tags"].as<std::vector<std::string>>() == std::vector<std::string>{"default_tag"});
  REQUIRE_FALSE(m["tags"].is_short());
  REQUIRE_FALSE(m["tags"].is_long());

  REQUIRE(m.is_present("filt"));
  REQUIRE_FALSE(m["filt"].is_reversed());
  REQUIRE(m.reversed_of("filt") == std::vector<bool>{false});
}

TEST_CASE("empty string positional arguments are preserved", "parse") {
  app app_ = app::build("prog").version("1.0.0").add_positional(positional::build("p").value_name("P"));

  arg_matches m1 = app_.parse_list({"prog", "--", ""});
  REQUIRE(m1.is_present("p"));
  REQUIRE(m1.value_of("p").empty());

  arg_matches m2 = app_.parse_list({"prog", ""});
  REQUIRE(m2.is_present("p"));
  REQUIRE(m2.value_of("p").empty());
}

TEST_CASE("bool and signed char conversions and unsigned non-numeric errors", "access") {
  app app_ = app::build("prog")
                 .version("1.0.0")
                 .add_flag(flag::build("flag").arg_short('f'))
                 .add_option(option::build("val").arg_short('v').value_name("V"))
                 .add_option(option::build("list").arg_short('l').value_name("L").multiple());

  arg_matches m_true = app_.parse_list({"prog", "-f", "-v", "TRUE", "-l", "1", "-l", "false"});
  REQUIRE(m_true["flag"].as<bool>());
  REQUIRE(m_true["val"].as<bool>());
  REQUIRE(m_true["list"].as<std::vector<bool>>() == std::vector<bool>{true, false});

  arg_matches m_false = app_.parse_list({"prog", "-v", "0"});
  REQUIRE_FALSE(m_false["val"].as<bool>());

  arg_matches m_bad_bool = app_.parse_list({"prog", "-v", "maybe"});
  SHOULD_THROW_EXCEPTION(m_bad_bool["val"].as<bool>(), argument_illegal_cast("-v=maybe", "maybe", "bool"));

  arg_matches m_i8 = app_.parse_list({"prog", "-v", "-128"});
  REQUIRE(m_i8["val"].as<signed char>() == -128);

  arg_matches m_i8_oob = app_.parse_list({"prog", "-v", "128"});
  SHOULD_THROW_EXCEPTION(m_i8_oob["val"].as<signed char>(), argument_out_of_range("-v=128", "128", "signed char"));

  arg_matches m_bad_uint = app_.parse_list({"prog", "-v", "-abc"});
  SHOULD_THROW_EXCEPTION(m_bad_uint["val"].as<unsigned int>(),
                         argument_illegal_cast("-v=-abc", "-abc", "unsigned int"));
}

TEST_CASE("cap_exception::who is const noexcept", "access") {
  try {
    app app_ = app::build("prog").version("1.0.0");
    app_.parse_list({"prog", "--nope"});
  } catch (const cap_exception &e) {
    REQUIRE(std::string(e.who()) == "--nope");
  }
}

TEST_CASE("default-constructed arg_matches fails cleanly under debug", "access") {
  arg_matches empty;
  SHOULD_THROW_EXCEPTION(empty.is_present("missing"), access_undefined_argument("missing"));
}

TEST_CASE("wrap_text edge cases", "common") {
  SECTION("large margin does not emit bogus blank line") {
    std::string w = wrap_text("first\nhello", 30, 60);
    REQUIRE(w == "first\n" + std::string(30, ' ') + "hello");
  }

  SECTION("first line wraps at spaces inside the margin column") {
    std::string w = wrap_text("a bcdefghijklmn", 6, 12);
    REQUIRE(w == "a\n      bcdefg\n      hijklm\n      n");
  }

  SECTION("exact-width line followed by newline does not double-break") {
    std::string w = wrap_text("abcd\nefgh", 4, 8);
    REQUIRE(w == "abcd\n    efgh");
  }
}

TEST_CASE("help formatting fixes", "build") {
  SECTION("short-only flag has 4-space gap before help text") {
    app app_ =
        app::build("prog").no_help_flag().no_version_flag().add_flag(flag::build("a").arg_short('a').help("desc"));
    REQUIRE(app_.help().find("    -a    desc") != std::string::npos);
  }

  SECTION("long-only flag and option have 4-space gap before help text") {
    app app_ = app::build("prog")
                   .no_help_flag()
                   .no_version_flag()
                   .add_flag(flag::build("alpha").arg_long("alpha").help("alpha flag"))
                   .add_option(option::build("beta").arg_long("beta").value_name("B").help("beta opt"));
    std::string h = app_.help();
    REQUIRE(h.find("        --alpha    alpha flag") != std::string::npos);
    REQUIRE(h.find("        --beta <B>    beta opt") != std::string::npos);
  }

  SECTION("calling help before parse uses app name in USAGE") {
    app app_ = app::build("myapp").version("1.0");
    REQUIRE(app_.help().find("USAGE:\n    myapp ") != std::string::npos);
  }

  SECTION("subcommand usage shows ellipsis for multiple positional and no blank line without descriptions") {
    app app_ = app::build("prog").version("1.0").add_subcommand(
        subcommand::build("cp").add_positional(positional::build("files").value_name("FILE").multiple()));
    std::string sh = app_.subcommand_help("cp");
    REQUIRE(sh.find("prog cp [FILE ...]") != std::string::npos);
    REQUIRE(sh.find("prog-cp\n\n\nUSAGE:") == std::string::npos);
  }

  SECTION("hidden flags omit [FLAGS] from usage") {
    app app_ =
        app::build("prog").no_help_flag().no_version_flag().add_flag(flag::build("secret").arg_short('s').hide());
    REQUIRE(app_.help().find("[FLAGS]") == std::string::npos);
  }

  SECTION("hidden subcommand does not skew visible subcommand alignment") {
    app app_ = app::build("prog")
                   .no_help_flag()
                   .no_version_flag()
                   .add_subcommand(subcommand::build("go").description("run"))
                   .add_subcommand(subcommand::build("very_long_hidden_subcommand").hide());
    REQUIRE(app_.help().find("    go    run") != std::string::npos);
  }

  SECTION("no version flag is auto-added when version is unset") {
    app app_ = app::build("prog");
    REQUIRE(app_.help().find("--version") == std::string::npos);
  }

  SECTION("colored help, sorting, before/after help, and custom help") {
    app app_ = app::build("prog")
                   .version("1.0")
                   .colored_help()
                   .sort_help_message()
                   .before_help("HEADER")
                   .after_help("FOOTER")
                   .add_flag(flag::build("zeta").arg_short('z').help("last"))
                   .add_flag(flag::build("alpha").arg_short('a').help("first"));
    std::string h = app_.help();
    REQUIRE(h.find("HEADER") == 0);
    REQUIRE(h.find("FOOTER") != std::string::npos);
    REQUIRE(h.find("\x1b[") != std::string::npos);
    REQUIRE(h.find("-a") < h.find("-z"));

    app custom = app::build("prog").custom_short_help("CUSTOM").custom_long_help("LONG").custom_usage("u");
    REQUIRE(custom.help() == "CUSTOM");
    REQUIRE(custom.long_help() == "LONG");
  }
}

TEST_CASE("allow_hyphen_values checks full short cluster", "parse") {
  app app_ = app::build("calc")
                 .version("1.0.0")
                 .add_flag(flag::build("verbose").arg_short('v'))
                 .add_positional(positional::build("expr").value_name("EXPR").multiple().allow_hyphen_values());
  arg_matches m = app_.parse_list({"calc", "-variance(1,2)", "-v"});
  REQUIRE(m.is_present("verbose"));
  REQUIRE(m.values_of("expr") == std::vector<std::string>{"-variance(1,2)"});
}

TEST_CASE("parse(argc, argv) and parse_string", "parse") {
  app app_ = app::build("prog")
                 .version("1.0.0")
                 .add_flag(flag::build("verbose").arg_short('v'))
                 .add_option(option::build("name").arg_long("name").value_name("N"));

  const char *argv[] = {"prog", "-v", "--name", "alice"};
  arg_matches m1 = app_.parse(4, argv);
  REQUIRE(m1.is_present("verbose"));
  REQUIRE(m1.value_of("name") == "alice");

  arg_matches m2 = app_.parse_string("prog -v --name bob");
  REQUIRE(m2.is_present("verbose"));
  REQUIRE(m2.value_of("name") == "bob");
}

TEST_CASE("disable_help_capture and disable_version_capture", "parse") {
  app app_ = app::build("prog").version("1.0.0").disable_help_capture().disable_version_capture();
  arg_matches m = app_.parse_list({"prog", "--help", "--version"});
  REQUIRE(m.is_present("help"));
  REQUIRE(m.is_present("version"));
}

TEST_CASE("default_value must belong to possible_values in debug builds", "build") {
  SHOULD_THROW_EXCEPTION(
      {
        app app_ = app::build("prog").add_option(
            option::build("mode").arg_long("mode").possible_values({"fast", "slow"}).default_value("turbo"));
      },
      default_value_not_in_possible_values("mode", "turbo", "fast, slow"));
}

TEST_CASE("app_builder can be converted multiple times", "build") {
  app_builder b = app::build("prog").version("1.0").add_flag(flag::build("verbose").arg_short('v'));
  app first = b;
  app second = b;
  REQUIRE(first.parse_list({"prog", "-v"}).is_present("verbose"));
  REQUIRE_FALSE(second.parse_list({"prog"}).is_present("verbose"));
}

TEST_CASE("non-ASCII bytes in case-insensitive matching do not invoke UB", "parse") {
  app app_ = app::build("prog").add_option(
      option::build("mode").arg_long("mode").possible_values({"caf\xc3\xa9", "th\xc3\xa9"}, true));
  arg_matches m = app_.parse_list({"prog", "--mode", "caf\xc3\xa9"});
  REQUIRE(m.value_of("mode") == "caf\xc3\xa9");
}
