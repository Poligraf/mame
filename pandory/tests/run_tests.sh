#!/bin/sh
# PC tests of the CRT display code. sh pandory/tests/run_tests.sh [games.lst]   (games.lst: "name width height hz upright", from -listxml)
cd "$(dirname "$0")" || exit 1; O=$(mktemp -d); R=0; DRM="-isystem /usr/include/libdrm"
# the sanitizer needs the real functions for itself
RN="-Dopen=mock_open -Dioctl=mock_ioctl -Dmmap=mock_mmap -Dmmap64=mock_mmap64"
gcc -O1 -g -fsanitize=address,undefined -o "$O/shrink" crtshrink_test.c && "$O/shrink" || R=1
gcc -O1 -o "$O/timing" crt_timing_test.c -lm && { [ -f "$1" ] && "$O/timing" < "$1" | tail -3 | tee "$O/t"; grep -q "TESTS FAILED" "$O/t" 2>/dev/null && R=1; }
g++ -x c++ -O1 -g -fsanitize=thread -fpermissive -w $RN $DRM -c -o "$O/v.o" ../../src/osd/sdl/crtvideo.c && gcc -O1 -g -fsanitize=thread -w $RN $DRM -c -o "$O/m.o" mock_drm.c &&
g++ -x c++ -O1 -g -fsanitize=thread -c -o "$O/t.o" crt_thread_test.c && g++ -fsanitize=thread -o "$O/thread" "$O/v.o" "$O/m.o" "$O/t.o" -ldl -lpthread || R=1
timeout 50 "$O/thread" > "$O/log" 2>&1; X=$?; grep -v "^crt:\|^MOCK: mode\|^MOCK: SDL\|buffers left" "$O/log" | head -12; [ $X = 0 ] || { echo "drawing thread: FAILED ($X)"; R=1; }
BREAK=1 timeout 50 "$O/thread" > "$O/log2" 2>&1 && { echo "the test did not notice a missing wait: FAILED"; R=1; } || echo "a missing wait is noticed: ok"
rm -rf "$O"; [ $R = 0 ] && echo "ALL OK" || echo "SOMETHING FAILED"; exit $R
