#!/usr/bin/env bash
# Tests of the code that needs no phone. The feed test needs Qt 5 (qtbase5-dev)
# and is skipped when it is not installed; CI installs it.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
flags="-Wall -Wextra -Werror -Iapp/src"
g++ -std=c++98 $flags tests/test_util.cpp app/src/PlayUtil.cpp -o "$out/util"
"$out/util"
g++ -std=c++98 $flags -Wno-long-long tests/test_http.cpp app/src/HttpUtil.cpp -o "$out/http"
"$out/http"
if pkg-config --exists Qt5Core 2>/dev/null; then
  g++ -std=c++11 $flags -Wno-deprecated-declarations -fPIC tests/test_feed.cpp app/src/Feed.cpp \
    app/src/HttpUtil.cpp app/src/PlayUtil.cpp $(pkg-config --cflags --libs Qt5Core) -o "$out/feed"
  "$out/feed"
else
  echo "feed test skipped (no Qt 5)"
fi
