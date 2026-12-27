#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <edge3thumbnail/core/Edge3Exception.h>
#include <edge3thumbnail/thumbnail/Thumbnailer.h>
#include <stb_image_resize2.h>

namespace edge3::thumbnail_shell {

/** サムネイルの最終出力サイズと拡大方法をまとめた内部計画です。 */
struct ThumbnailResizePlan {
	int dstW = 0;
	int dstH = 0;
	bool nearestNeighbor = false;
	int nearestScaleX = 1;
	int nearestScaleY = 1;
};

namespace detail {

/** 32bitの出力先サイズへ安全に変換します。 */
[[nodiscard]] inline int checkedDimension(const int64_t value) {
	if (value <= 0 || value > std::numeric_limits<int>::max()) {
		throw edge3thumbnail::Edge3Exception(edge3thumbnail::Edge3Exception::ErrorCode::InvalidCanvasSizeError);
	}
	return static_cast<int>(value);
}

/** 元画像の各ドットを指定倍率で複製する計画を作成します。 */
[[nodiscard]] inline ThumbnailResizePlan makeNearestPlan(const int outputW, const int outputH, const int scaleX, const int scaleY) {
	return ThumbnailResizePlan{
		.dstW = outputW,
		.dstH = outputH,
		.nearestNeighbor = true,
		.nearestScaleX = scaleX,
		.nearestScaleY = scaleY,
	};
}

}  // namespace detail

/** アスペクト比適用後の表示サイズを基準に、リサイズ計画を作成します。 */
[[nodiscard]] inline ThumbnailResizePlan makeThumbnailResizePlan(const edge3thumbnail::ThumbnailImage& thumbnail, const int cx) {
	if (cx <= 0 || !thumbnail.pixelAspectRatio.isValid()) {
		throw edge3thumbnail::Edge3Exception(edge3thumbnail::Edge3Exception::ErrorCode::InvalidCanvasSizeError);
	}

	const int srcW = thumbnail.bitmap.width();
	const int srcH = thumbnail.bitmap.height();
	const auto& ratio = thumbnail.pixelAspectRatio;
	const int displayW = detail::checkedDimension(static_cast<int64_t>(srcW) * ratio.width);
	const int displayH = detail::checkedDimension(static_cast<int64_t>(srcH) * ratio.height);
	const int displayMax = std::max(displayW, displayH);
	const bool sameSizeSaved = thumbnail.originalSize.cx == srcW && thumbnail.originalSize.cy == srcH;

	if (cx < displayMax) {
		const double scale = static_cast<double>(cx) / static_cast<double>(displayMax);
		return ThumbnailResizePlan{
			.dstW = std::max(1, static_cast<int>(displayW * scale)),
			.dstH = std::max(1, static_cast<int>(displayH * scale)),
		};
	}

	if (sameSizeSaved) {
		const int integerScale = cx / displayMax;
		if (integerScale >= 2) {
			return detail::makeNearestPlan(
				detail::checkedDimension(static_cast<int64_t>(displayW) * integerScale),
				detail::checkedDimension(static_cast<int64_t>(displayH) * integerScale),
				detail::checkedDimension(static_cast<int64_t>(ratio.width) * integerScale),
				detail::checkedDimension(static_cast<int64_t>(ratio.height) * integerScale));
		}
	}

	if (ratio == edge3thumbnail::PixelAspectRatio{}) {
		return ThumbnailResizePlan{
			.dstW = srcW,
			.dstH = srcH,
		};
	}

	return detail::makeNearestPlan(displayW, displayH, ratio.width, ratio.height);
}

/** リサイズ計画に従い、BGRAピクセル列を生成します。 */
[[nodiscard]] inline std::vector<uint8_t> resizeThumbnail(const edge3thumbnail::ThumbnailImage& thumbnail, const ThumbnailResizePlan& plan) {
	const int srcW = thumbnail.bitmap.width();
	const int srcH = thumbnail.bitmap.height();
	const uint8_t* src = reinterpret_cast<const uint8_t*>(thumbnail.bitmap.pixelAddress(0, 0));
	const std::size_t dstBytes = static_cast<std::size_t>(plan.dstW) * static_cast<std::size_t>(plan.dstH) * 4;

	if (plan.dstW == srcW && plan.dstH == srcH) {
		return std::vector<uint8_t>(src, src + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(srcW) * static_cast<std::size_t>(srcH) * 4));
	}

	std::vector<uint8_t> dst(dstBytes);
	if (plan.nearestNeighbor) {
		const std::size_t dstRowBytes = static_cast<std::size_t>(plan.dstW) * 4;
		const std::size_t srcRowBytes = static_cast<std::size_t>(srcW) * 4;
		for (int y = 0; y < plan.dstH; ++y) {
			const uint8_t* srcRow = src + static_cast<std::size_t>(y / plan.nearestScaleY) * srcRowBytes;
			uint8_t* dstRow = dst.data() + static_cast<std::size_t>(y) * dstRowBytes;
			for (int x = 0; x < plan.dstW; ++x) {
				const uint8_t* srcPixel = srcRow + static_cast<std::size_t>(x / plan.nearestScaleX) * 4;
				uint8_t* dstPixel = dstRow + static_cast<std::size_t>(x) * 4;
				dstPixel[0] = srcPixel[0];
				dstPixel[1] = srcPixel[1];
				dstPixel[2] = srcPixel[2];
				dstPixel[3] = srcPixel[3];
			}
		}
		return dst;
	}

	if (stbir_resize_uint8_linear(src, srcW, srcH, 0, dst.data(), plan.dstW, plan.dstH, 0, STBIR_BGRA) == nullptr) {
		throw edge3thumbnail::Edge3Exception(edge3thumbnail::Edge3Exception::ErrorCode::Unknown);
	}

	return dst;
}

};	// namespace edge3::thumbnail_shell
