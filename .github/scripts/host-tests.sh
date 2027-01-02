#!/usr/bin/env bash
# Tests of the code that needs no phone. The feed and cover tests need Qt 5
# (qtbase5-dev) and are skipped when it is not installed; CI installs it.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
flags="-Wall -Wextra -Werror -Iapp/src"
g++ -std=c++98 $flags tests/test_util.cpp app/src/PlayUtil.cpp -o "$out/util"
"$out/util"
g++ -std=c++98 $flags -Wno-long-long tests/test_http.cpp app/src/HttpUtil.cpp -o "$out/http"
"$out/http"
g++ -std=c++98 $flags tests/test_connect.cpp app/src/SocketConnect.cpp -o "$out/connect"
"$out/connect"
if pkg-config --exists Qt5Core 2>/dev/null; then
  g++ -std=c++11 $flags -Wno-deprecated-declarations -fPIC tests/test_feed.cpp app/src/Feed.cpp \
    app/src/HttpUtil.cpp app/src/PlayUtil.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/feed"
  "$out/feed"
  g++ -std=c++11 $flags -fPIC tests/test_newepisodes.cpp app/src/NewEpisodes.cpp \
    $(pkg-config --cflags --libs Qt5Core) -o "$out/newepisodes"
  "$out/newepisodes"
  g++ -std=c++11 $flags -Wno-deprecated-declarations -fPIC tests/test_rules.cpp app/src/DownloadRules.cpp app/src/Feed.cpp \
    app/src/HttpUtil.cpp app/src/PlayUtil.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/rules"
  "$out/rules"
  g++ -std=c++11 $flags -fPIC tests/test_shuffle.cpp app/src/Shuffle.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/shuffle"
  "$out/shuffle"
  g++ -std=c++11 $flags -fPIC tests/test_cover.cpp app/src/Cover.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/cover"
  "$out/cover"
  g++ -std=c++11 $flags -fPIC tests/test_opml.cpp app/src/Opml.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/opml"
  "$out/opml"
  if [ -f tests/test_playqueue.cpp ]; then
    g++ -std=c++11 $flags -fPIC tests/test_playqueue.cpp app/src/PlayQueue.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/playqueue"
    "$out/playqueue"
  fi
else
  echo "feed and cover tests skipped (no Qt 5)"
fi

# What a feedback e-mail hides from the log
g++ -std=c++11 -Wall -Wextra -Werror -Wno-format-extra-args tests/test_logscrub.cpp app/src/LogScrub.cpp -o "$out/logscrub"
"$out/logscrub"
