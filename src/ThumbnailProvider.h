#pragma once

#include <windows.h>
#include <thumbcache.h>
#include <propsys.h>
#include <cstdint>
#include <cstring>
#include <istream>

#include <edge3thumbnail/core/Edge3Exception.h>
#include <edge3thumbnail/thumbnail/Thumbnailer.h>
#include "IStreamBuf.h"
#include "ThumbnailResizer.h"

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
	 * - ドットアスペクト比を適用した最終出力サイズの長辺を、要求サイズ`cx`以内に収めます。
	 * - サムネイルが等倍保存されている場合は、要求サイズ`cx`に収まる最大の整数倍まで拡大します。
	 * - 要求サイズが元サムネイルより小さい場合は、等倍保存かどうかに関係なく線形縮小します。
	 * - 拡大しない場合は、ドットアスペクト比を適用したサムネイルサイズを使います。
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
			auto plan = edge3::thumbnail_shell::makeThumbnailResizePlan(thumbnail, static_cast<int>(cx));
			auto resized = edge3::thumbnail_shell::resizeThumbnail(thumbnail, plan);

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

			copyToDib(resized.data(), plan.dstW, plan.dstH, bits);

			*phbmp = hbm;
			*pdwAlpha = WTSAT_ARGB;
			return S_OK;
		} catch (...) {
			return E_FAIL;
		}
	}

private:
	/**
	 * @brief `IStream`からEdge3のサムネイルを抽出します。
	 *
	 * @param stream Edge3ファイルを指すストリーム
	 * @return 抽出済みサムネイル
	 */
	static edge3thumbnail::ThumbnailImage loadThumbnail(IStream* stream) {
		IStreamBuf streamBuf(stream);
		std::istream iss(&streamBuf);
		return edge3thumbnail::extract(iss);
	}

	/**
	 * @brief BGRAのUnpremulバイト列をDIBへ書き込みます。
	 *
	 * @param src 入力 BGRA バッファ
	 * @param width 幅
	 * @param height 高さ
	 * @param bits `CreateDIBSection` で得た書き込み先
	 */
	static void copyToDib(const uint8_t* src, int width, int height, void* bits) {
		const std::size_t byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
		std::memcpy(bits, src, byteCount);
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
