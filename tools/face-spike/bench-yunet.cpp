// Spike benchmark: OpenCV YuNet (ONNX) on a still image.
// Build: g++ -O2 bench-yunet.cpp $(pkg-config --cflags --libs opencv4)
#include <opencv2/opencv.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
	if (argc < 3) {
		std::fprintf(stderr, "usage: %s <model.onnx> <image> [iters] [width]\n", argv[0]);
		return 2;
	}
	int iters = argc > 3 ? std::atoi(argv[3]) : 100;
	int target_w = argc > 4 ? std::atoi(argv[4]) : 0;

	cv::Mat image = cv::imread(argv[2], cv::IMREAD_COLOR);
	if (image.empty()) {
		std::fprintf(stderr, "cannot load %s\n", argv[2]);
		return 1;
	}
	if (target_w > 0 && target_w < image.cols) {
		int target_h = image.rows * target_w / image.cols;
		cv::resize(image, image, cv::Size(target_w, target_h), 0, 0, cv::INTER_AREA);
	}

	cv::Ptr<cv::FaceDetectorYN> detector = cv::FaceDetectorYN::create(
		argv[1], "", cv::Size(image.cols, image.rows), 0.6f, 0.3f, 5000);
	if (detector.empty()) {
		std::fprintf(stderr, "cannot create YuNet detector\n");
		return 1;
	}
	detector->setInputSize(cv::Size(image.cols, image.rows));

	cv::Mat faces;
	for (int i = 0; i < 5; i++)
		detector->detect(image, faces);

	auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < iters; i++)
		detector->detect(image, faces);
	auto end = std::chrono::steady_clock::now();

	double ms = std::chrono::duration<double, std::milli>(end - start).count() / iters;
	std::printf("image=%dx%d iterations=%d avg_ms=%.2f fps=%.1f faces=%d\n", image.cols,
		    image.rows, iters, ms, 1000.0 / ms, faces.rows);
	for (int i = 0; i < faces.rows; i++) {
		const float *f = faces.ptr<float>(i);
		std::printf("face %d: score=%.3f box=(%.0f,%.0f %.0fx%.0f) landmarks=", i, f[14],
			    f[0], f[1], f[2], f[3]);
		for (int k = 0; k < 5; k++)
			std::printf("(%.0f,%.0f)", f[4 + k * 2], f[5 + k * 2]);
		std::printf("\n");
	}
	return 0;
}
