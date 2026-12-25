#include <iostream>

#include "../include/cap.hpp"

using namespace std;
using namespace cap;

app build_app() {
  app player =
      app::build("video_player")
          .author("Video Player Inc.")
          .contact_info("video_player@mail.com")
          .copyright("copyright@2022-2028 Video Player Inc. All rights reserved.")
          .version("1.0.0")
          .long_version("1.0.0-a9f2c769-2022-03-06")
          .description("Another free video player.")
          .long_description(
              "A free, cross-platform and fast video player, supports mp4, mkv, avi and many other video "
              "formats, plays most codecs without extra codec packs needed.")
          .term_width(80)
          .sort_help_message()
          .add_flag(flag::build("fullscreen_mode")
                        .arg_short('f')
                        .arg_long("fullscreen")
                        .help("Start the video player in fullscreen mode."))
          .add_flag(flag::build("resume")
                        .arg_short('r')
                        .arg_long("resume")
                        .help("Resume playing the video from where you left last time.")
                        .long_help("Resume playing the video from where you left last time.\n"
                                   "If --loop is also used, play from the start since the second time.")
                        .conflict_with_all({"start_time", "end_time"}))
          .add_option(option::build("start_time")
                          .arg_short('s')
                          .arg_long("start-time")
                          .value_name("T")
                          .help("The start of the video to play from (in seconds)."))
          .add_option(option::build("end_time")
                          .arg_short('e')
                          .arg_long("end-time")
                          .value_name("T")
                          .help("The end of the video to play to (in seconds)."))
          .add_option(option::build("loop").arg_short('l').arg_long("loop").value_name("N").help(
              "Play the video in loop for <N> times."))
          .add_positional(
              positional::build("video")
                  .value_name("PATH")
                  .help("The video file to play.")
                  .long_help("The video file to play.\n"
                             "If <PATH> is a directory, add all videos to the play list then start playing.")
                  .required())
          .add_positional(
              positional::build("subtitle").value_name("SUBTITLE").help("The subtitles to the video.").multiple());
  return player;
}

int main(int argc, const char **argv) {
  app player = build_app();
  try {
    arg_matches matches = player.parse(argc, argv);

    string video_to_play = matches.value_of("video");
    cout << "Start playing video " << video_to_play << " ..." << endl;
    if (matches.is_present("subtitle")) {
      cout << "Using subtitles:" << endl;
      for (const auto &sub : matches.values_of("subtitle")) {
        cout << "    " << sub << endl;
      }
    }

    if (matches.is_present("fullscreen_mode")) {
      cout << "Entering fullscreen mode ..." << endl;
    }

    if (matches.is_present("resume")) {
      cout << "Resuming from last break point ..." << endl;
    }

    if (matches.is_present("start_time")) {
      cout << "Start playing from: " << matches["start_time"].as<uint64_t>() << " seconds ..." << endl;
    }

    if (matches.is_present("end_time")) {
      cout << "Stop playing at: " << matches["end_time"].as<uint64_t>() << " seconds ..." << endl;
    }

    if (matches.is_present("loop")) {
      uint64_t t = matches["loop"].as_or<uint64_t>(1);
      if (t > 1) {
        cout << "Will loop for " << t << " times" << endl;
      }
    }

    cout << endl << "All arguments provided: " << endl;
    for (const auto &arg : matches.matched_sequence()) {
      cout << "    " << arg << endl;
    }
  } catch (const cap::cap_exception &e) {
    cerr << "video_player: " << e.what() << endl;
    return 1;
  }
  return 0;
}
