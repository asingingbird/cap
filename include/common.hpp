#ifndef CAP_COMMON_H
#define CAP_COMMON_H

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace cap {
  namespace detail {
    // Return codes.
    constexpr int kCodeForHelp = 110;
    constexpr int kCodeForVersion = 111;
    constexpr int kCodeForSubcommand = 112;

    // Terminal colors.
    constexpr const char *kSgrReset = "\x1b[0m";
    constexpr const char *kColorBlack = "\x1b[30m";
    constexpr const char *kColorRed = "\x1b[31m";
    constexpr const char *kColorGreen = "\x1b[32m";
    constexpr const char *kColorYellow = "\x1b[33m";
    constexpr const char *kColorBlue = "\x1b[34m";
    constexpr const char *kColorMagenta = "\x1b[35m";
    constexpr const char *kColorCyan = "\x1b[36m";
    constexpr const char *kColorWhite = "\x1b[37m";

    constexpr const char *kStyleBold = "\x1b[1m";
    constexpr const char *kStyleDim = "\x1b[2m";
    constexpr const char *kStyleUnderlined = "\x1b[4m";

    constexpr const char *kProgramNameColor = kColorGreen;
    constexpr const char *kHelpTypeColor = kColorYellow;
    constexpr const char *kRegularArgumentColor = kColorGreen;
    constexpr const char *kRequiredArgumentColor = kColorBlue;
    constexpr const char *kMultipleArgumentColor = kStyleBold;

    // Adds color and style to a string.
    inline std::string decorate(const std::string &text, const char *color) {
      return std::string(color) + text + kSgrReset;
    }

    inline const char *error_level() {
#ifdef CAP_COLORED_LOG
      return "\x1b[31merror: \x1b[0m";
#else
      return "error: ";
#endif
    }

    inline const char *warning_level() {
#ifdef CAP_COLORED_LOG
      return "\x1b[33mwarning: \x1b[0m";
#else
      return "warning: ";
#endif
    }
  } // namespace detail

  // Terminal width settings.
  const size_t TERM_WIDTH_MIN = 60;
  const size_t DEFAULT_TERM_WIDTH = 120;
  const size_t HELP_MAX_ALIGN_WIDTH = 50;
  const size_t HELP_MIN_ALIGN_WIDTH = 12;

  // Prints a string to stdout.
  inline void print(const std::string &text) {
    std::fwrite(text.c_str(), sizeof(char), text.size(), stdout);
  }

  // Prints a string to stdout and start a newline.
  inline void println(const std::string &text) {
    std::fwrite((text + "\n").c_str(), sizeof(char), text.size() + 1, stdout);
  }

  // Get the filename from the full path, delim should be `\` on Windows, '/' on unix-like systems.
  inline std::string filename(const std::string &full_path, char delim) {
    std::string::size_type pos = full_path.find_last_of(delim);
    return pos == std::string::npos ? full_path : full_path.substr(pos + 1);
  }

  // Get the filename from the full path, accepting any separator character in `delims`.
  inline std::string filename(const std::string &full_path, const char *delims) {
    std::string::size_type pos = full_path.find_last_of(delims);
    return pos == std::string::npos ? full_path : full_path.substr(pos + 1);
  }

  inline std::string join(const std::vector<std::string> &strings, const std::string &delim) {
    std::string delimited_string;
    if (strings.empty()) {
      return delimited_string;
    }
    auto it = strings.begin();
    delimited_string += *it++;

    for (; it != strings.end(); ++it) {
      delimited_string += delim + *it;
    }

    return delimited_string;
  }

  inline bool is_one_of(std::string *target, const std::vector<std::string> &candidates, bool ignore_case = false) {
    if (ignore_case) {
      for (const auto &candidate : candidates) {
        if (candidate.size() == target->size()
            && std::equal(candidate.begin(), candidate.end(), target->begin(), [](char c1, char c2) {
                 return std::tolower(static_cast<unsigned char>(c1)) == std::tolower(static_cast<unsigned char>(c2));
               })) {
          *target = candidate;
          return true;
        }
      }
      return false;
    } else {
      return std::find(candidates.begin(), candidates.end(), *target) != candidates.end();
    }
  }

  // Wrap *one line* of text (words separated by spaces), the string after being
  // wrapped could be split into multiple lines. `wrap_at` should be larger than
  // `margin`.
  inline void wrap_line(std::string *text, size_t margin, size_t wrap_at, bool add_margin) {
    // Guard the documented precondition: a non-positive wrap window would underflow
    // `max_len` and spin forever, so degrade to "no wrapping" instead.
    if (wrap_at <= margin) {
      if (add_margin) {
        text->insert(0, std::string(margin, ' '));
      }
      return;
    }
    size_t last_pos = 0;
    size_t max_len = wrap_at - margin;
    const std::string margin_string(margin, ' ');
    const std::string wrap_string = "\n" + margin_string;
    if (add_margin) {
      text->insert(0, margin_string);
      last_pos = margin;
      max_len = wrap_at;
    }

    while (max_len < text->size()) {
      std::string::iterator it_start, it_end;
      std::string::size_type last_space_idx = text->find_last_of(' ', max_len);

      // If no space was found, this might be a very long word, cut it off.
      if (last_space_idx == std::string::npos || last_space_idx < last_pos) {
        it_start = text->begin() + static_cast<std::string::difference_type>(max_len);
        it_end = it_start;
        last_space_idx = max_len;
        // If found, replace the space with a newline and some padding space.
      } else {
        it_start = text->begin() + static_cast<std::string::difference_type>(last_space_idx);
        it_end = it_start + 1;
      }

      last_pos = last_space_idx + margin + 1;
      max_len = last_space_idx + wrap_at + 1;
      text->replace(it_start, it_end, wrap_string);
    }
  }

  // Wrap *any line* of text. `wrap_at` should be larger than `margin`.
  inline std::string wrap_text(const std::string &text, size_t margin, size_t wrap_at) {
    size_t i = 0, j = 0;
    size_t len = text.size();
    std::string wrapped_text;
    while (i <= len) {
      j = text.find('\n', i);
      size_t content_len = (j == std::string::npos ? len : j) - i;
      if (i == len && content_len == 0) {
        break;
      }
      std::string line = text.substr(i, content_len);
      bool is_blank_or_trailing_segment = content_len == 0;
      wrap_line(&line, margin, wrap_at, i != 0 && !is_blank_or_trailing_segment);
      wrapped_text += line;
      if (j == std::string::npos) {
        break;
      }
      wrapped_text += '\n';
      i = j + 1;
    }
    return wrapped_text;
  }
} // namespace cap

#endif // CAP_COMMON_H
