#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "../include/cap.hpp"

using namespace std;
using namespace cap;

std::string join_path(const std::string &root, const std::string &path) {
#ifdef _WIN32
  const char PATH_SEPARATOR = '\\';
  if (!root.empty() && (root.back() == '\\' || root.back() == '/')) {
    return root + path;
  }
#else
  const char PATH_SEPARATOR = '/';
  if (!root.empty() && root.back() == PATH_SEPARATOR) {
    return root + path;
  }
#endif
  return root + PATH_SEPARATOR + path;
}

bool is_directory(const string &path) {
#ifdef _WIN32
  DWORD attr = GetFileAttributesA(path.c_str());
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
  struct stat path_info{};
  return stat(path.c_str(), &path_info) == 0 && S_ISDIR(path_info.st_mode);
#endif
}

string read_file(const string &path) {
  ifstream file(path);
  if (!file.is_open()) {
    cerr << "Cannot open file " << path << endl;
    return "";
  }
  string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  return content;
}

string get_hdrs_include(const vector<string> &hdrs, const string &include_dir) {
  set<string> sys_includes;

  for (const auto &hdr : hdrs) {
    string path = join_path(include_dir, hdr);
    ifstream file(path);
    if (!file.is_open()) {
      cerr << "Cannot open file " << path << endl;
      return "";
    }
    string line;
    while (getline(file, line)) {
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line == "namespace cap {") {
        break;
        // This is an include-line
      } else {
        const string include_string = "#include ";
        size_t include_len = include_string.size();
        // Only treat a line that *starts* with `#include ` as an include directive, so stray `#include`
        // text inside comments or code is not picked up.
        if (line.rfind(include_string, 0) == 0 && line.size() > include_len) {
          size_t start = include_len;
          // Found system include
          if (line[start] == '<') {
            size_t end = line.find('>', start + 1);
            if (end < line.size()) {
              string include = line.substr(start, end - start + 1);
              sys_includes.insert(include);
            }
          }
        }
      }
    }
  }

  string includes;
  for (const auto &inc : sys_includes) {
    includes += "#include " + inc + "\n";
  }

  return includes;
}

string get_hdrs_content(const vector<string> &hdrs, const string &include_dir) {
  stringstream content;
  content << get_hdrs_include(hdrs, include_dir) << endl;

  const string content_start = "namespace cap {";
  const string content_end = "} // namespace cap";

  content << content_start << endl;

  for (const auto &hdr : hdrs) {
    content << endl << "  /********** " << hdr << " **********/" << endl;
    string path = join_path(include_dir, hdr);
    string hdr_content = read_file(path);
    size_t start = hdr_content.find(content_start);
    size_t end = hdr_content.rfind(content_end);
    if (start == string::npos || end == string::npos) {
      cerr << "Cap namespace not found." << endl;
      return "";
    }
    start += content_start.size();
    content << hdr_content.substr(start, end - start);
    content << endl << "  /********** " << hdr << " **********/" << endl;
  }

  content << endl << content_end;

  return content.str();
}

app build_app() {
  app my_app = app::build("generate_single_header")
                   .description("A tool to merge separated cap headers into a single header file.")
                   .version("1.0.0")
                   .author("asingingbird.cb")
                   .colored_help()
                   .add_option(option::build("include-dir")
                                   .arg_short('i')
                                   .arg_long("include")
                                   .value_name("DIR")
                                   .help("The directory to the separated cap headers.")
                                   .required())
                   .add_option(option::build("output-path")
                                   .arg_short('o')
                                   .arg_long("output")
                                   .value_name("DIR/FILE")
                                   .help("The directory or file to write the single header file")
                                   .required());
  return my_app;
}

int main(int argc, char **argv) {
  app my_app = build_app();
  arg_matches matches;
  try {
    matches = my_app.parse(argc, argv);
  } catch (const cap::cap_exception &e) {
    cerr << "generate_single_header: " << e.what() << endl;
    return 1;
  }

  string include_dir = matches.value_of("include-dir");
  string output_file = matches.value_of("output-path");
  if (is_directory(output_file)) {
    output_file = join_path(output_file, "cap.hpp");
  }

  vector<string> hdr_list = {"common.hpp", "exceptions.hpp", "args.hpp", "matches.hpp", "parser.hpp", "app.hpp"};
  const string hdr_cap = "cap.hpp";
  const string include_cap_hdr = "#include \"app.hpp\"";

  string cap = read_file(join_path(include_dir, hdr_cap));
  if (cap.empty()) {
    return 1;
  }

  size_t content_idx = cap.find(include_cap_hdr);
  if (content_idx == string::npos) {
    cerr << "Cannot find app.hpp in cap.hpp" << endl;
    return 1;
  }

  string hdrs_content = get_hdrs_content(hdr_list, include_dir);
  if (hdrs_content.empty()) {
    cerr << "Failed to generate header content; aborting without writing " << output_file << endl;
    return 1;
  }
  cap.replace(content_idx, include_cap_hdr.size(), hdrs_content);

  ofstream file(output_file);
  if (!file.is_open()) {
    cerr << "Cannot open file " << output_file << endl;
    return 1;
  }
  file.write(cap.c_str(), (streamsize) cap.size());
  file.flush();
  if (!file.good()) {
    cerr << "Failed to write " << output_file << " (disk full or I/O error)" << endl;
    return 1;
  }

  return 0;
}
