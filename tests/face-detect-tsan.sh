#!/bin/sh
# Builds tests/face-detect-test.cpp together with the vendored detector under
# ThreadSanitizer and runs it.  Needs only a C++11 compiler with TSan support
# (clang++ or g++ on glibc); libobs is not involved.  The library is built
# without SIMD so the script works on any CPU.
#
#   CXX=clang++ sh tests/face-detect-tsan.sh
set -eu

CXX="${CXX:-c++}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/src"
TP="$SRC/third_party/libfacedetection"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

FLAGS="-std=c++11 -O1 -g -fsanitize=thread -fno-omit-frame-pointer -I$SRC -I$TP"

# Some toolchains (for example musl) ship no TSan runtime.  Say so loudly
# instead of failing a job that cannot run the check.
cat >"$WORK/probe.cpp" <<'PROBE'
int main() { return 0; }
PROBE
if ! $CXX $FLAGS "$WORK/probe.cpp" -o "$WORK/probe" -pthread >/dev/null 2>&1 ||
	! "$WORK/probe" >/dev/null 2>&1; then
	# CI sets TSAN_REQUIRED so a broken runtime cannot silently turn the
	# check into a no-op.  Without it, a musl host can still run the rest
	# of the suite and skip only this script.
	if [ "${TSAN_REQUIRED:-0}" = "1" ]; then
		echo "ERROR: ThreadSanitizer is required but not usable with $CXX" >&2
		exit 1
	fi
	echo "SKIP: ThreadSanitizer is not usable with $CXX here; run this on a glibc host" >&2
	exit 0
fi

for f in facedetectcnn facedetectcnn-model facedetectcnn-data; do
	$CXX $FLAGS -c "$TP/$f.cpp" -o "$WORK/$f.o" &
done
wait

$CXX $FLAGS "$ROOT/tests/face-detect-test.cpp" "$SRC/face-detect.cpp" \
	"$WORK/facedetectcnn.o" "$WORK/facedetectcnn-model.o" "$WORK/facedetectcnn-data.o" \
	-o "$WORK/face-detect-tsan" -pthread

# halt_on_error makes the first race fail the run with a non-zero status.
TSAN_OPTIONS="halt_on_error=1" "$WORK/face-detect-tsan"
