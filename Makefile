# cap — developer task runner
#
# Common targets:
#   make build           build all example programs
#   make test            build + run all test suites (cap modular, cap single header, cap release, calc)
#   make single-header   regenerate include1/cap.hpp from include/
#   make install_cap     install the cap headers (PREFIX=/usr/local by default)
#   make install_calc    build and install the calc program
#   make install         install both the cap headers and the calc program
#   make uninstall       remove installed cap headers and calc
#   make format          format all sources in place (clang-format) and regenerate the single header
#   make format-check    check formatting without modifying (CI-friendly)
#   make lint            run static analysis (clang-tidy)
#   make clean           remove build artifacts
#   make help            list available targets
#
# On Windows, install via CMake instead:
#   cmake --build build --target install_calc   (or install_cap)

CXX      ?= g++
CXXSTD   ?= c++11
CXXFLAGS ?= -std=$(CXXSTD) -Wall -Wextra

# Install locations (override on the command line, e.g. `make install_calc PREFIX=$HOME/.local`).
PREFIX      ?= /usr/local
BINDIR      ?= $(PREFIX)/bin
INCLUDEDIR  ?= $(PREFIX)/include

BUILD_DIR    := build
INCLUDE_DIR  := include
SINGLE_DIR   := include1
TESTS_DIR    := tests
EXAMPLES_DIR := examples

# Sources
TEST_SRC        := $(TESTS_DIR)/test_cap.cpp
RELEASE_TEST_SRC := $(TESTS_DIR)/test_cap_release.cpp
NO_EXC_TEST_SRC := $(TESTS_DIR)/test_cap_no_exceptions.cpp
CALC_TEST_SRC   := $(TESTS_DIR)/test_calc.cpp
CAP_HDRS        := $(wildcard $(INCLUDE_DIR)/*.hpp)
EXAMPLE_SRCS    := $(wildcard $(EXAMPLES_DIR)/*.cpp)
EXAMPLE_BINS    := $(patsubst $(EXAMPLES_DIR)/%.cpp,$(BUILD_DIR)/%,$(EXAMPLE_SRCS))
ALL_SRCS        := $(shell find $(INCLUDE_DIR) $(TESTS_DIR) $(EXAMPLES_DIR) \
                     -name '*.hpp' -o -name '*.cpp' 2>/dev/null | grep -v catch.hpp)

# Tooling (resolved lazily; targets check before use)
CLANG_FORMAT ?= clang-format
CLANG_TIDY   ?= clang-tidy

# Number of parallel clang-tidy jobs for `make lint` (defaults to the CPU count).
LINT_JOBS    ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)
LINT_PARALLEL := -P $(LINT_JOBS)

# ---- helpers ---------------------------------------------------------------

# $(call require_tool,<tool>)
define require_tool
	@command -v $(1) >/dev/null 2>&1 || { \
		echo "error: required tool '$(1)' was not found; please install it and retry."; \
		exit 1; \
	}
endef

# ---- build & test ----------------------------------------------------------

$(BUILD_DIR)/test_cap: $(TEST_SRC) $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building test suite (modular headers) ..."
	@$(CXX) $(CXXFLAGS) -I$(INCLUDE_DIR) -I$(TESTS_DIR) -o $@ $(TEST_SRC)

$(BUILD_DIR)/test_cap_single: $(TEST_SRC) $(SINGLE_DIR)/cap.hpp
	@mkdir -p $(BUILD_DIR)
	@echo "Building test suite (single header) ..."
	@$(CXX) $(CXXFLAGS) -I$(SINGLE_DIR) -I$(TESTS_DIR) -o $@ $(TEST_SRC)

$(BUILD_DIR)/test_cap_release: $(RELEASE_TEST_SRC) $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building test suite (release mode, NDEBUG) ..."
	@$(CXX) $(CXXFLAGS) -DNDEBUG -I$(INCLUDE_DIR) -I$(TESTS_DIR) -o $@ $(RELEASE_TEST_SRC)

MULTI_TU_SRCS   := $(TESTS_DIR)/test_cap_multi_tu_a.cpp $(TESTS_DIR)/test_cap_multi_tu_b.cpp

$(BUILD_DIR)/test_calc: $(CALC_TEST_SRC) $(EXAMPLES_DIR)/calc.hpp $(EXAMPLES_DIR)/calc_engine.hpp $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building calc tests ..."
	@$(CXX) $(CXXFLAGS) -I$(INCLUDE_DIR) -I$(TESTS_DIR) -o $@ $(CALC_TEST_SRC)

$(BUILD_DIR)/test_cap_no_exceptions: $(NO_EXC_TEST_SRC) $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building no-exceptions test ..."
	@$(CXX) $(CXXFLAGS) -fno-exceptions -DCAP_NO_EXCEPTIONS -I$(INCLUDE_DIR) -o $@ $(NO_EXC_TEST_SRC)

$(BUILD_DIR)/test_cap_multi_tu: $(MULTI_TU_SRCS) $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building multi-TU test (modular headers) ..."
	@$(CXX) $(CXXFLAGS) -I$(INCLUDE_DIR) -o $@ $(MULTI_TU_SRCS)

$(BUILD_DIR)/test_cap_single_multi_tu: $(MULTI_TU_SRCS) $(SINGLE_DIR)/cap.hpp
	@mkdir -p $(BUILD_DIR)
	@echo "Building multi-TU test (single header) ..."
	@$(CXX) $(CXXFLAGS) -I$(SINGLE_DIR) -o $@ $(MULTI_TU_SRCS)

# Build and run every test suite: the cap library against both the modular
# headers and the generated single header, plus release mode, no-exceptions,
# calc example tests, and multi-TU linkage checks.
.PHONY: test
test: $(BUILD_DIR)/test_cap $(BUILD_DIR)/test_cap_single $(BUILD_DIR)/test_cap_release $(BUILD_DIR)/test_cap_no_exceptions $(BUILD_DIR)/test_calc $(BUILD_DIR)/test_cap_multi_tu $(BUILD_DIR)/test_cap_single_multi_tu
	@echo "Running cap tests (modular headers) ..."
	@$(BUILD_DIR)/test_cap
	@echo "Running cap tests (single header) ..."
	@$(BUILD_DIR)/test_cap_single
	@echo "Running cap tests (release mode, NDEBUG) ..."
	@$(BUILD_DIR)/test_cap_release
	@echo "Running cap tests (no exceptions) ..."
	@$(BUILD_DIR)/test_cap_no_exceptions
	@echo "Running calc tests ..."
	@$(BUILD_DIR)/test_calc
	@echo "Running multi-TU test (modular headers) ..."
	@$(BUILD_DIR)/test_cap_multi_tu
	@echo "Running multi-TU test (single header) ..."
	@$(BUILD_DIR)/test_cap_single_multi_tu

# ---- build (example programs; merged from the old examples/Makefile) -------

.PHONY: build
build: $(EXAMPLE_BINS)

$(BUILD_DIR)/%: $(EXAMPLES_DIR)/%.cpp $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building example $< ..."
	@$(CXX) $(CXXFLAGS) -I$(INCLUDE_DIR) -o $@ $<

# ---- single-header generation ----------------------------------------------

.PHONY: single-header
single-header: $(BUILD_DIR)/generate_single_header
	@echo "Regenerating $(SINGLE_DIR)/cap.hpp from $(INCLUDE_DIR)/ ..."
	@$(BUILD_DIR)/generate_single_header -i $(INCLUDE_DIR) -o $(SINGLE_DIR)
	@echo "Done."

# Verify the committed single header matches what the generator produces from include/.
# CI-friendly: fails if include1/cap.hpp is stale (include/ changed without regenerating).
.PHONY: check-single-header
check-single-header: $(BUILD_DIR)/generate_single_header
	@echo "Checking $(SINGLE_DIR)/cap.hpp is up to date ..."
	@tmp=$$(mktemp -d); \
	  $(BUILD_DIR)/generate_single_header -i $(INCLUDE_DIR) -o $$tmp \
	    && diff -u "$(SINGLE_DIR)/cap.hpp" "$$tmp/cap.hpp"; \
	  status=$$?; rm -rf "$$tmp"; \
	  if [ $$status -ne 0 ]; then \
	    echo "ERROR: $(SINGLE_DIR)/cap.hpp is stale; run 'make single-header' and commit the result." >&2; \
	    exit 1; \
	  fi
	@echo "Single header is up to date."

# ---- install / uninstall (Unix; on Windows use the CMake install) ----------

$(BUILD_DIR)/calc: $(EXAMPLES_DIR)/calc.cpp $(EXAMPLES_DIR)/calc.hpp $(EXAMPLES_DIR)/calc_engine.hpp $(CAP_HDRS)
	@mkdir -p $(BUILD_DIR)
	@echo "Building example $< ..."
	@$(CXX) $(CXXFLAGS) -I$(INCLUDE_DIR) -o $@ $(EXAMPLES_DIR)/calc.cpp

# Install the amalgamated single header and license.
.PHONY: install_cap
install_cap:
	@echo "Installing cap single header to $(INCLUDEDIR)/cap.hpp ..."
	@mkdir -p "$(DESTDIR)$(INCLUDEDIR)" "$(DESTDIR)$(PREFIX)/share/licenses/cap"
	@cp $(SINGLE_DIR)/cap.hpp "$(DESTDIR)$(INCLUDEDIR)/cap.hpp"
	@cp LICENSE "$(DESTDIR)$(PREFIX)/share/licenses/cap/LICENSE"
	@echo "Installed cap."

# Build and install the calc program.
.PHONY: install_calc
install_calc: $(BUILD_DIR)/calc
	@echo "Installing calc to $(BINDIR) ..."
	@mkdir -p "$(DESTDIR)$(BINDIR)"
	@cp $(BUILD_DIR)/calc "$(DESTDIR)$(BINDIR)/"
	@echo "Installed calc."

# Install both the cap library and the calc program.
.PHONY: install
install: install_cap install_calc

.PHONY: uninstall
uninstall:
	@echo "Removing cap header, license, and calc from $(PREFIX) ..."
	@rm -f "$(DESTDIR)$(INCLUDEDIR)/cap.hpp"
	@rm -f "$(DESTDIR)$(PREFIX)/share/licenses/cap/LICENSE"
	@rm -f "$(DESTDIR)$(BINDIR)/calc"
	@echo "Uninstalled."

# ---- formatting ------------------------------------------------------------

.PHONY: format
format:
	$(call require_tool,$(CLANG_FORMAT))
	@changed=""; \
	for f in $(ALL_SRCS); do \
		if ! $(CLANG_FORMAT) --dry-run --Werror "$$f" >/dev/null 2>&1; then \
			changed="$$changed $$f"; \
		fi; \
	done; \
	if [ -z "$$changed" ]; then \
		echo "All sources already formatted; nothing to do."; \
	else \
		echo "Formatting:$$changed"; \
		$(CLANG_FORMAT) -i $$changed; \
		case "$$changed" in \
			*$(INCLUDE_DIR)/*) \
				echo "Regenerating single header (modular headers changed) ..."; \
				$(MAKE) --no-print-directory single-header ;; \
			*) \
				echo "No modular header changed; single header left as is." ;; \
		esac; \
	fi

.PHONY: format-check
format-check:
	$(call require_tool,$(CLANG_FORMAT))
	@echo "Checking formatting ..."
	@$(CLANG_FORMAT) --dry-run --Werror $(ALL_SRCS)
	@echo "All files are correctly formatted."

# ---- static analysis -------------------------------------------------------

.PHONY: lint
lint:
	$(call require_tool,$(CLANG_TIDY))
	@mkdir -p $(BUILD_DIR)
	@echo '#include "cap.hpp"' > $(BUILD_DIR)/_lint_tu.cpp
	@echo "Running clang-tidy ..."
	@printf '%s\n' "$(BUILD_DIR)/_lint_tu.cpp" $(EXAMPLE_SRCS) \
		| xargs $(LINT_PARALLEL) -I{} sh -c ' \
			file="$$1"; \
			case "$$file" in *_lint_tu.cpp) label="cap headers";; *) label="$$file";; esac; \
			$(CLANG_TIDY) --quiet --header-filter="$(INCLUDE_DIR)/.*" \
				"$$file" -- -std=$(CXXSTD) -I$(INCLUDE_DIR); \
			rc=$$?; \
			if [ $$rc -eq 0 ]; then echo "  OK      $$label"; else echo "  FAILED  $$label"; fi; \
			exit $$rc' sh {}; \
		status=$$?; \
		rm -f $(BUILD_DIR)/_lint_tu.cpp; \
		if [ $$status -eq 0 ]; then echo "clang-tidy: all clean."; else echo "clang-tidy: issues found."; fi; \
		exit $$status

# ---- housekeeping ----------------------------------------------------------

.PHONY: clean
clean:
	@echo "Cleaning build artifacts ..."
	@rm -rf $(BUILD_DIR)
	@rm -rf $(EXAMPLES_DIR)/target
	@echo "Clean complete."

.PHONY: help
help:
	@echo "cap — available make targets:"
	@echo "  build          build all example programs into $(BUILD_DIR)/"
	@echo "  test           build + run all test suites (cap modular, cap single, cap release, calc)"
	@echo "  single-header  regenerate $(SINGLE_DIR)/cap.hpp from $(INCLUDE_DIR)/"
	@echo "  check-single-header  verify $(SINGLE_DIR)/cap.hpp is up to date (CI-friendly)"
	@echo "  install_cap    install the cap headers (PREFIX=$(PREFIX))"
	@echo "  install_calc   build and install the calc program (BINDIR=$(BINDIR))"
	@echo "  install        install both the cap headers and the calc program"
	@echo "  uninstall      remove installed cap headers and calc"
	@echo "  format         format sources (clang-format) and regenerate the single header"
	@echo "  format-check   verify formatting without modifying files"
	@echo "  lint           run static analysis (clang-tidy)"
	@echo "  clean          remove build artifacts"

.DEFAULT_GOAL := help
