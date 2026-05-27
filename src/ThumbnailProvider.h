#pragma once

#include <windows.h>
#include <thumbcache.h>
#include <propsys.h>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <istream>
#include <vector>

#include <edge3/core/Edge3Exception.h>
#include <edge3/thumbnail/Thumbnailer.h>
#include "IStreamBuf.h"
#include <stb_image_resize2.h>

extern LONG g_cDllRef;

class ThumbnailProvider final : public IThumbnailProvider, public IInitializeWithStream {
public:
	ThumbnailProvider() : refCount_(1) {
		InterlockedIncrement(&g_cDllRef);
	}

	IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
		if (ppv == nullptr) {
			return E_POINTER;
		}
		if (riid == IID_IUnknown || riid == IID_IThumbnailProvider) {
			*ppv = static_cast<IThumbnailProvider*>(this);
			AddRef();
			return S_OK;
		}
		if (riid == IID_IInitializeWithStream) {
			*ppv = static_cast<IInitializeWithStream*>(this);
			AddRef();
			return S_OK;
		}
		*ppv = nullptr;
		return E_NOINTERFACE;
	}

	IFACEMETHODIMP_(ULONG)
	AddRef() override {
		return InterlockedIncrement(&refCount_);
	}

	IFACEMETHODIMP_(ULONG)
	Release() override {
		ULONG count = InterlockedDecrement(&refCount_);
		if (count == 0) {
			delete this;
		}
		return count;
	}

	IFACEMETHODIMP Initialize(IStream* pStream, DWORD) override {
		if (pStream == nullptr) {
			return E_INVALIDARG;
		}

		if (stream_ != nullptr) {
			stream_->Release();
			stream_ = nullptr;
		}

		stream_ = pStream;
		stream_->AddRef();
		return S_OK;
	}

	/**
	 * @brief ストリームからサムネイルを生成して `HBITMAP` として返します。
	 *
	 * サイズ決定ルールは次の通りです。
	 * - サムネイルが等倍保存されている場合は、要求サイズ`cx`に収まる最大の整数倍まで拡大します。
	 * - 要求サイズが元サムネイルより小さい場合は、等倍保存かどうかに関係なく線形縮小します。
	 * - 拡大しない場合は、元のサムネイルサイズをそのまま使います。
	 *
	 * @param cx 要求サムネイルサイズ
	 * @param phbmp 生成した `HBITMAP` の受け取り先
	 * @param pdwAlpha アルファ形式の受け取り先
	 * @return `S_OK` または失敗 HRESULT
	 */
	IFACEMETHODIMP GetThumbnail(UINT cx, HBITMAP* phbmp, WTS_ALPHATYPE* pdwAlpha) override {
		if (phbmp == nullptr || pdwAlpha == nullptr) {
			return E_POINTER;
		}
		if (stream_ == nullptr) {
			return E_FAIL;
		}
		if (cx == 0) {
			return E_INVALIDARG;
		}

		try {
			auto thumbnail = loadThumbnail(stream_);
			auto plan = makeResizePlan(thumbnail, static_cast<int>(cx));
			auto resized = resizeThumbnail(thumbnail, plan);

			BITMAPINFO bmi{};
			bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bmi.bmiHeader.biWidth = plan.dstW;
			bmi.bmiHeader.biHeight = -plan.dstH;  // top-down
			bmi.bmiHeader.biPlanes = 1;
			bmi.bmiHeader.biBitCount = 32;
			bmi.bmiHeader.biCompression = BI_RGB;

			void* bits = nullptr;

			HDC hdc = GetDC(nullptr);
			HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
			ReleaseDC(nullptr, hdc);

			if (hbm == nullptr || bits == nullptr) {
				if (hbm != nullptr) {
					DeleteObject(hbm);
				}
				return E_FAIL;
			}

			premultiplyToDib(resized.data(), plan.dstW, plan.dstH, bits);

			*phbmp = hbm;
			*pdwAlpha = WTSAT_ARGB;
			return S_OK;
		} catch (...) {
			return E_FAIL;
		}
	}

private:
	/** 出力先サイズと拡大方針をまとめた内部計画 */
	struct ResizePlan {
		int dstW = 0;
		int dstH = 0;
		bool upscale = false;
		int integerScale = 1;
	};

	/**
	 * @brief `IStream`からEdge3のサムネイルを抽出します。
	 *
	 * @param stream Edge3ファイルを指すストリーム
	 * @return 抽出済みサムネイル
	 */
	static edge3::thumbnail::ThumbnailImage loadThumbnail(IStream* stream) {
		IStreamBuf streamBuf(stream);
		std::istream iss(&streamBuf);
		return edge3::thumbnail::extract(iss);
	}

	/**
	 * @brief 要求サイズとサムネイルの保存状態からリサイズ方針を決定します。
	 *
	 * @param thumbnail 抽出済みサムネイル
	 * @param cx 要求サイズ
	 * @return リサイズ計画
	 */
	static ResizePlan makeResizePlan(const edge3::thumbnail::ThumbnailImage& thumbnail, int cx) {
		const int srcW = thumbnail.bitmap.width();
		const int srcH = thumbnail.bitmap.height();
		const int maxSrc = std::max(srcW, srcH);
		const bool sameSizeSaved = thumbnail.originalSize.cx == srcW && thumbnail.originalSize.cy == srcH;

		if (sameSizeSaved && cx > maxSrc) {
			const int scale = cx / maxSrc;
			if (scale >= 2) {
				return ResizePlan{
					.dstW = srcW * scale,
					.dstH = srcH * scale,
					.upscale = true,
					.integerScale = scale,
				};
			}
		}

		if (cx < maxSrc) {
			const double scale = static_cast<double>(cx) / static_cast<double>(maxSrc);
			return ResizePlan{
				.dstW = std::max(1, static_cast<int>(srcW * scale)),
				.dstH = std::max(1, static_cast<int>(srcH * scale)),
				.upscale = false,
				.integerScale = 1,
			};
		}

		return ResizePlan{
			.dstW = srcW,
			.dstH = srcH,
			.upscale = false,
			.integerScale = 1,
		};
	}

	/**
	 * @brief 必要に応じて整数倍拡大または線形縮小を行い、BGRAバイト列を返します。
	 *
	 * @param thumbnail 抽出済みサムネイル
	 * @param plan リサイズ計画
	 * @return リサイズ後のBGRAバイト列
	 */
	static std::vector<uint8_t> resizeThumbnail(const edge3::thumbnail::ThumbnailImage& thumbnail, const ResizePlan& plan) {
		const int srcW = thumbnail.bitmap.width();
		const int srcH = thumbnail.bitmap.height();
		const uint8_t* src = reinterpret_cast<const uint8_t*>(thumbnail.bitmap.pixelAddress(0, 0));
		const std::size_t dstBytes = static_cast<std::size_t>(plan.dstW) * static_cast<std::size_t>(plan.dstH) * 4;

		if (plan.dstW == srcW && plan.dstH == srcH) {
			return std::vector<uint8_t>(src, src + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(srcW) * static_cast<std::size_t>(srcH) * 4));
		}

		std::vector<uint8_t> dst(dstBytes);
		if (plan.upscale) {
			nearestNeighborUpscale(src, srcW, srcH, plan.integerScale, dst);
			return dst;
		}

		auto* resized = stbir_resize_uint8_linear(
			src,
			srcW,
			srcH,
			0,
			dst.data(),
			plan.dstW,
			plan.dstH,
			0,
			STBIR_BGRA);

		if (resized == nullptr) {
			throw edge3::core::Edge3Exception(edge3::core::Edge3Exception::ErrorCode::Unknown);
		}

		return dst;
	}

	/**
	 * @brief BGRAピクセル列を整数倍のニアレストネイバーで拡大します。
	 *
	 * @param src 入力 BGRA バッファ
	 * @param srcW 入力幅
	 * @param srcH 入力高さ
	 * @param scale 整数拡大倍率
	 * @param dst 出力バッファ
	 */
	static void nearestNeighborUpscale(const uint8_t* src, int srcW, int srcH, int scale, std::vector<uint8_t>& dst) {
		const int dstW = srcW * scale;
		const int dstH = srcH * scale;
		const std::size_t dstRowBytes = static_cast<std::size_t>(dstW) * 4;
		const std::size_t srcRowBytes = static_cast<std::size_t>(srcW) * 4;

		for (int y = 0; y < dstH; ++y) {
			const uint8_t* srcRow = src + static_cast<std::size_t>(y / scale) * srcRowBytes;
			uint8_t* dstRow = dst.data() + static_cast<std::size_t>(y) * dstRowBytes;

			for (int x = 0; x < dstW; ++x) {
				const uint8_t* srcPixel = srcRow + static_cast<std::size_t>(x / scale) * 4;
				uint8_t* dstPixel = dstRow + static_cast<std::size_t>(x) * 4;
				dstPixel[0] = srcPixel[0];
				dstPixel[1] = srcPixel[1];
				dstPixel[2] = srcPixel[2];
				dstPixel[3] = srcPixel[3];
			}
		}
	}

	/**
	 * @brief Premulへ変換します。
	 *
	 * @param channel 元チャンネル値
	 * @param alpha アルファ値
	 * @return premultiply 後のチャンネル値
	 */
	static uint8_t premultiplyChannel(const uint8_t channel, const uint8_t alpha) {
		return static_cast<uint8_t>((static_cast<unsigned int>(channel) * static_cast<unsigned int>(alpha) + 127U) / 255U);
	}

	/**
	 * @brief BGRAのUnpremulバイト列をPremul ARGBのDIBへ書き込みます。
	 *
	 * @param src 入力 BGRA バッファ
	 * @param width 幅
	 * @param height 高さ
	 * @param bits `CreateDIBSection` で得た書き込み先
	 */
	static void premultiplyToDib(const uint8_t* src, int width, int height, void* bits) {
		auto* pixels = static_cast<uint32_t*>(bits);
		const std::size_t pixelCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

		for (std::size_t i = 0; i < pixelCount; ++i) {
			const uint8_t b = src[i * 4 + 0];
			const uint8_t g = src[i * 4 + 1];
			const uint8_t r = src[i * 4 + 2];
			const uint8_t a = src[i * 4 + 3];

			const uint8_t pb = premultiplyChannel(b, a);
			const uint8_t pg = premultiplyChannel(g, a);
			const uint8_t pr = premultiplyChannel(r, a);

			pixels[i] = (static_cast<uint32_t>(a) << 24) |
						(static_cast<uint32_t>(pr) << 16) |
						(static_cast<uint32_t>(pg) << 8) |
						static_cast<uint32_t>(pb);
		}
	}

	~ThumbnailProvider() {
		if (stream_ != nullptr) {
			stream_->Release();
			stream_ = nullptr;
		}
		InterlockedDecrement(&g_cDllRef);
	}

	IStream* stream_ = nullptr;
	LONG refCount_;
};
