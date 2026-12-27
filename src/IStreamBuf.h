#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <objidl.h>
#include <streambuf>
#include <vector>

#include <edge3thumbnail/core/Edge3Exception.h>

/**
 * @brief `IStream`を`std::streambuf`として扱うための最小ラッパーです。
 *
 * - 読み込みは内部バッファ経由で行い、`seekg`や`tellg`が必要な処理にも対応します。
 */
class IStreamBuf final : public std::streambuf {
public:
	/**
	 * @brief 新しいラッパーを作成します。
	 *
	 * @param stream ラップ対象の `IStream`
	 * @param bufferSize 内部読み取りバッファのサイズ
	 */
	explicit IStreamBuf(IStream* stream, std::size_t bufferSize = 4096)
		: stream_(stream)
		, buffer_(bufferSize == 0 ? 4096 : bufferSize) {
		setg(buffer_.data(), buffer_.data(), buffer_.data());
	}

protected:
	int_type underflow() override {
		if (gptr() != nullptr && gptr() < egptr()) {
			return traits_type::to_int_type(*gptr());
		}

		if (!refill()) {
			return traits_type::eof();
		}

		return traits_type::to_int_type(*gptr());
	}

	int_type uflow() override {
		const int_type ch = underflow();
		if (!traits_type::eq_int_type(ch, traits_type::eof())) {
			gbump(1);
		}
		return ch;
	}

	std::streamsize xsgetn(char_type* s, std::streamsize count) override {
		if (s == nullptr || count <= 0) {
			return 0;
		}

		std::streamsize total = 0;
		while (count > 0) {
			const std::streamsize available = gptr() != nullptr ? static_cast<std::streamsize>(egptr() - gptr()) : 0;
			if (available > 0) {
				const std::streamsize toCopy = std::min(available, count);
				std::memcpy(s, gptr(), static_cast<std::size_t>(toCopy));
				gbump(static_cast<int>(toCopy));
				s += toCopy;
				count -= toCopy;
				total += toCopy;
				continue;
			}

			if (!refill()) {
				break;
			}
		}

		return total;
	}

	std::streampos seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override {
		if ((which & std::ios_base::in) == 0) {
			return pos_type(off_type(-1));
		}

		std::streamoff target = 0;
		switch (dir) {
		case std::ios_base::beg:
			target = off;
			break;
		case std::ios_base::cur:
			target = currentPosition() + off;
			break;
		case std::ios_base::end:
			target = streamLength() + off;
			break;
		default:
			return pos_type(off_type(-1));
		}

		if (target < 0) {
			return pos_type(off_type(-1));
		}

		if (!seekAbsolute(target)) {
			return pos_type(off_type(-1));
		}

		return pos_type(target);
	}

	std::streampos seekpos(pos_type pos, std::ios_base::openmode which) override {
		return seekoff(off_type(pos), std::ios_base::beg, which);
	}

	std::streamsize showmanyc() override {
		if (gptr() == nullptr || egptr() == nullptr) {
			return 0;
		}
		return egptr() - gptr();
	}

private:
	bool seekAbsolute(std::streamoff target) {
		LARGE_INTEGER move{};
		move.QuadPart = target;

		if (FAILED(stream_->Seek(move, STREAM_SEEK_SET, nullptr))) {
			throw edge3thumbnail::Edge3Exception(edge3thumbnail::Edge3Exception::ErrorCode::StreamSeekError);
		}

		bufferStart_ = target;
		setg(buffer_.data(), buffer_.data(), buffer_.data());
		return true;
	}

	std::streamoff currentPosition() const {
		if (gptr() != nullptr && eback() != nullptr) {
			return bufferStart_ + static_cast<std::streamoff>(gptr() - eback());
		}
		return bufferStart_;
	}

	std::streamoff streamLength() {
		LARGE_INTEGER zero{};
		ULARGE_INTEGER endPos{};
		if (FAILED(stream_->Seek(zero, STREAM_SEEK_END, &endPos))) {
			throw edge3thumbnail::Edge3Exception(edge3thumbnail::Edge3Exception::ErrorCode::StreamSeekError);
		}
		return static_cast<std::streamoff>(endPos.QuadPart);
	}

	bool refill() {
		const std::streamoff target = currentPosition();
		if (!seekAbsolute(target)) {
			return false;
		}

		ULONG readBytes = 0;
		if (FAILED(stream_->Read(buffer_.data(), static_cast<ULONG>(buffer_.size()), &readBytes))) {
			throw edge3thumbnail::Edge3Exception(edge3thumbnail::Edge3Exception::ErrorCode::StreamReadError);
		}

		if (readBytes == 0) {
			setg(buffer_.data(), buffer_.data(), buffer_.data());
			return false;
		}

		setg(buffer_.data(), buffer_.data(), buffer_.data() + readBytes);
		return true;
	}

	IStream* stream_ = nullptr;
	std::vector<char> buffer_;
	std::streamoff bufferStart_ = 0;
};
