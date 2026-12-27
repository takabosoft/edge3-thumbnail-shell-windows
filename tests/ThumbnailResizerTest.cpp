#include "ThumbnailResizer.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

edge3thumbnail::ThumbnailImage makeThumbnail(const int width, const int height, const edge3thumbnail::PixelAspectRatio ratio) {
	edge3thumbnail::ThumbnailImage thumbnail;
	thumbnail.bitmap.create(width, height, true);
	thumbnail.originalSize = edge3thumbnail::Size{width, height};
	thumbnail.pixelAspectRatio = ratio;
	return thumbnail;
}

void assertPlan(const edge3::thumbnail_shell::ThumbnailResizePlan& plan, const int expectedWidth, const int expectedHeight, const bool expectedNearest, const int expectedScaleX, const int expectedScaleY) {
	if (plan.dstW != expectedWidth || plan.dstH != expectedHeight || plan.nearestNeighbor != expectedNearest || plan.nearestScaleX != expectedScaleX || plan.nearestScaleY != expectedScaleY) {
		throw std::runtime_error("unexpected resize plan");
	}
}

void assertBufferSize(const std::vector<uint8_t>& buffer, const int width, const int height) {
	if (buffer.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4) {
		throw std::runtime_error("unexpected resized buffer size");
	}
}

void testExtractedPixelAspectRatio(const std::filesystem::path& samplePath) {
	std::ifstream file(samplePath, std::ios::binary);
	if (!file) {
		throw std::runtime_error("failed to open sample_ratio.edg3");
	}

	const auto thumbnail = edge3thumbnail::extract(file);
	if (thumbnail.originalSize.cx != 32 || thumbnail.originalSize.cy != 16 || thumbnail.pixelAspectRatio != edge3thumbnail::PixelAspectRatio{.width = 1, .height = 2}) {
		throw std::runtime_error("unexpected extracted thumbnail metadata");
	}
	assertPlan(edge3::thumbnail_shell::makeThumbnailResizePlan(thumbnail, 32), 32, 32, true, 1, 2);
}

}  // namespace

int main(int argc, char* argv[]) {
	try {
		const auto thumbnail = makeThumbnail(32, 16, {1, 2});
		assertPlan(edge3::thumbnail_shell::makeThumbnailResizePlan(thumbnail, 16), 16, 16, false, 1, 1);
		assertPlan(edge3::thumbnail_shell::makeThumbnailResizePlan(thumbnail, 32), 32, 32, true, 1, 2);
		assertPlan(edge3::thumbnail_shell::makeThumbnailResizePlan(thumbnail, 64), 64, 64, true, 2, 4);
		assertBufferSize(edge3::thumbnail_shell::resizeThumbnail(thumbnail, edge3::thumbnail_shell::makeThumbnailResizePlan(thumbnail, 32)), 32, 32);

		const auto squareThumbnail = makeThumbnail(32, 16, {});
		assertPlan(edge3::thumbnail_shell::makeThumbnailResizePlan(squareThumbnail, 64), 64, 32, true, 2, 2);

		const auto ratioThumbnail = makeThumbnail(32, 16, {3, 4});
		assertPlan(edge3::thumbnail_shell::makeThumbnailResizePlan(ratioThumbnail, 96), 96, 64, true, 3, 4);

		const auto exeDir = argc > 0 ? std::filesystem::path(argv[0]).parent_path() : std::filesystem::current_path();
		testExtractedPixelAspectRatio(exeDir / "sample_ratio.edg3");

		std::cout << "TEST OK!" << std::endl;
		return 0;
	} catch (const std::exception& e) {
		std::cerr << e.what() << std::endl;
		return 1;
	}
}
