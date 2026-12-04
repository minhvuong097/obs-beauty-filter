#!/bin/sh
# Download, build and run the two face-detection spike benchmarks.
#
# Usage: run-linux.sh [image] [width] [iterations]
#
# Requires a C++ compiler, CMake, OpenCV development headers and pkg-config.
# Alpine: apk add build-base cmake opencv-dev
# Debian: apt install build-essential cmake libopencv-dev pkg-config
set -eu

image=${1:-assets/demo/source-photo.jpg}
width=${2:-256}
iters=${3:-30}

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
case $image in
/*) image_path=$image ;;
*) image_path=$root/$image ;;
esac

work=${TMPDIR:-/tmp}/beauty-face-spike
fdt_sha=acf7b254121927e7dced30e233a2e03119f28ea2
fdt_tar_sha=40c3a642922a8d0220a68527772e3346fddcd3c5fa03b8a4613db93a4e22e9bf
yunet_sha=8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4
fdt_dir="$work/libfacedetection-$fdt_sha"

mkdir -p "$work"
cd "$work"

fetch() {
	url=$1
	file=$2
	want=$3
	if [ ! -f "$file" ]; then
		curl -sSL --retry 5 -o "$file" "$url"
	fi
	echo "$want  $file" | sha256sum -c -
}

fetch "https://github.com/ShiqiYu/libfacedetection/archive/$fdt_sha.tar.gz" \
	"libfacedetection-$fdt_sha.tar.gz" "$fdt_tar_sha"
[ -d "$fdt_dir" ] || tar xzf "libfacedetection-$fdt_sha.tar.gz"

fetch "https://github.com/opencv/opencv_zoo/raw/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx" \
	"yunet.onnx" "$yunet_sha"

case $(uname -m) in
aarch64 | arm64)
	simd="-DENABLE_NEON=ON -DENABLE_AVX2=OFF"
	define="-D_ENABLE_NEON"
	;;
x86_64 | amd64)
	simd="-DENABLE_NEON=OFF -DENABLE_AVX2=ON"
	define="-D_ENABLE_AVX2"
	;;
*)
	simd="-DENABLE_NEON=OFF -DENABLE_AVX2=OFF"
	define=""
	;;
esac

# shellcheck disable=SC2086
cmake -S "$fdt_dir" -B "$fdt_dir/build" -DCMAKE_BUILD_TYPE=Release \
	-DBUILD_SHARED_LIBS=OFF $simd >/dev/null
cmake --build "$fdt_dir/build" -j"$(nproc)" >/dev/null

# shellcheck disable=SC2086
g++ -O2 -fopenmp $define -I"$fdt_dir/src" -I"$fdt_dir/build" \
	"$root/tools/face-spike/bench-fdt.cpp" "$fdt_dir/build/libfacedetection.a" \
	$(pkg-config --cflags --libs opencv4) -o bench-fdt
g++ -O2 "$root/tools/face-spike/bench-yunet.cpp" \
	$(pkg-config --cflags --libs opencv4) -o bench-yunet

# Small images are fastest with one OpenMP thread; more threads add overhead.
echo "== libfacedetection (1 thread)"
OMP_NUM_THREADS=1 ./bench-fdt "$image_path" "$iters" "$width"
echo "== YuNet / OpenCV DNN"
OPENCV_FOR_THREADS_NUM=1 ./bench-yunet yunet.onnx "$image_path" "$iters" "$width"
