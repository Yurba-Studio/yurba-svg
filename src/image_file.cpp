#include "image_file.h"
#include "parser_utils.h"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <vector>

namespace yurba::svg
{

	using Microsoft::WRL::ComPtr;

	namespace
	{
		constexpr uint64_t kMaxPixels = 100'000'000;

		// a thread that uses COM another way already has it
		class ComScope
		{
			public:
				ComScope() : m_owned(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {}

				~ComScope()
				{
					if(m_owned) CoUninitialize();
				}

				ComScope(const ComScope&) = delete;
				ComScope& operator=(const ComScope&) = delete;

			private:
				const bool m_owned;
		};

		ComPtr<IWICImagingFactory> imagingFactory()
		{
			ComPtr<IWICImagingFactory> factory;
			CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
			return factory;
		}

		int base64Value(char c)
		{
			if(c >= 'A' && c <= 'Z') return c - 'A';
			if(c >= 'a' && c <= 'z') return c - 'a' + 26;
			if(c >= '0' && c <= '9') return c - '0' + 52;
			if(c == '+' || c == '-') return 62;
			if(c == '/' || c == '_') return 63;

			return -1;
		}

		// of a data: URL, so %2B is a + and %0A a line break; up to the padding, what isn't base64 is skipped
		std::vector<uint8_t> base64Bytes(std::string_view text)
		{
			std::vector<uint8_t> out;
			out.reserve(text.size() / 4 * 3);

			uint32_t bits = 0;
			int count = 0;
			for(size_t i = 0; i < text.size(); ++i)
			{
				char c = text[i];
				if(c == '%' && i + 2 < text.size() && isIntegralDigit(text[i + 1], 16) && isIntegralDigit(text[i + 2], 16))
				{
					c = static_cast<char>(toIntegralDigit(text[i + 1]) * 16 + toIntegralDigit(text[i + 2]));
					i += 2;
				}

				if(c == '=') break;

				const int value = base64Value(c);
				if(value < 0) continue;

				bits = bits << 6 | static_cast<uint32_t>(value);
				count += 6;
				if(count < 8) continue;

				count -= 8;
				out.push_back(static_cast<uint8_t>(bits >> count));
			}

			return out;
		}
	} // namespace

	Bitmap decodeBase64Image(std::string_view text)
	{
		std::vector<uint8_t> bytes = base64Bytes(text);
		if(bytes.empty()) return Bitmap();

		const ComScope com;
		const ComPtr<IWICImagingFactory> factory = imagingFactory();

		ComPtr<IWICStream> stream;
		ComPtr<IWICBitmapDecoder> decoder;
		ComPtr<IWICBitmapFrameDecode> frame;
		ComPtr<IWICBitmapSource> pixels;
		if(!factory || FAILED(factory->CreateStream(&stream)) ||
		   FAILED(stream->InitializeFromMemory(bytes.data(), static_cast<DWORD>(bytes.size()))) ||
		   FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
		   FAILED(decoder->GetFrame(0, &frame)) || FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA, frame.Get(), &pixels)))
			return Bitmap();

		UINT width = 0;
		UINT height = 0;
		if(FAILED(pixels->GetSize(&width, &height)) || uint64_t(width) * height > kMaxPixels) return Bitmap();

		Bitmap bitmap(static_cast<int>(width), static_cast<int>(height));

		const UINT size = static_cast<UINT>(bitmap.stride()) * height;
		if(bitmap.isNull() || FAILED(pixels->CopyPixels(nullptr, static_cast<UINT>(bitmap.stride()), size, bitmap.data()))) return Bitmap();

		return bitmap;
	}

	bool writePng(const Bitmap& bitmap, const std::string& filename)
	{
		const UINT width = static_cast<UINT>(bitmap.width());
		const UINT height = static_cast<UINT>(bitmap.height());
		const UINT stride = static_cast<UINT>(bitmap.stride());

		std::wstring path(MultiByteToWideChar(CP_UTF8, 0, filename.c_str(), -1, nullptr, 0), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, filename.c_str(), -1, path.data(), static_cast<int>(path.size()));

		const ComScope com;
		const ComPtr<IWICImagingFactory> factory = imagingFactory();

		ComPtr<IWICBitmap> source;
		ComPtr<IWICStream> stream;
		ComPtr<IWICBitmapEncoder> encoder;
		ComPtr<IWICBitmapFrameEncode> frame;
		if(!factory ||
		   FAILED(factory->CreateBitmapFromMemory(width, height, GUID_WICPixelFormat32bppPBGRA, stride, stride * height, bitmap.data(),
		                                          &source)) ||
		   FAILED(factory->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) ||
		   FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
		   FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) || FAILED(encoder->CreateNewFrame(&frame, nullptr)) ||
		   FAILED(frame->Initialize(nullptr)))
			return false;

		// PNG's colours are straight
		WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
		ComPtr<IWICBitmapSource> straight;

		return SUCCEEDED(frame->SetSize(width, height)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
		       SUCCEEDED(WICConvertBitmapSource(format, source.Get(), &straight)) &&
		       SUCCEEDED(frame->WriteSource(straight.Get(), nullptr)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
	}

} // namespace yurba::svg
