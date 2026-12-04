// Spike benchmark: libfacedetection CNN on a still image.
// Build: g++ -O2 -fopenmp -D_ENABLE_NEON bench-fdt.cpp libfacedetection.a $(pkg-config --cflags
// --libs opencv4)
#include <opencv2/opencv.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "facedetectcnn.h"

int main(int argc, char **argv)
{
	if (argc < 2) {
		std::fprintf(stderr, "usage: %s <image> [iters] [width]\n", argv[0]);
		return 2;
	}
	int iters = argc > 2 ? std::atoi(argv[2]) : 100;
	int target_w = argc > 3 ? std::atoi(argv[3]) : 0;

	cv::Mat image = cv::imread(argv[1], cv::IMREAD_COLOR);
	if (image.empty()) {
		std::fprintf(stderr, "cannot load %s\n", argv[1]);
		return 1;
	}
	if (target_w > 0 && target_w < image.cols) {
		int target_h = image.rows * target_w / image.cols;
		cv::resize(image, image, cv::Size(target_w, target_h), 0, 0, cv::INTER_AREA);
	}

	std::vector<unsigned char> buffer(FACEDETECTION_RESULT_BUFFER_SIZE);

	auto run = [&]() {
		return facedetect_cnn(buffer.data(), image.data, image.cols, image.rows,
				      (int)image.step);
	};

	for (int i = 0; i < 5; i++)
		run();

	auto start = std::chrono::steady_clock::now();
	int *result = nullptr;
	for (int i = 0; i < iters; i++)
		result = run();
	auto end = std::chrono::steady_clock::now();

	double ms = std::chrono::duration<double, std::milli>(end - start).count() / iters;
	int count = result ? result[0] : 0;

	std::printf("image=%dx%d iterations=%d avg_ms=%.2f fps=%.1f faces=%d\n", image.cols,
		    image.rows, iters, ms, 1000.0 / ms, count);
	for (int i = 0; i < count; i++) {
		short *p = ((short *)(result + 1)) + FACEDETECTION_RESULT_STRIDE_SHORTS * i;
		std::printf("face %d: score=%d box=(%d,%d %dx%d) landmarks=", i, p[0], p[1], p[2],
			    p[3], p[4]);
		for (int k = 0; k < 5; k++)
			std::printf("(%d,%d)", p[5 + k * 2], p[6 + k * 2]);
		std::printf("\n");
	}
	return 0;
}
