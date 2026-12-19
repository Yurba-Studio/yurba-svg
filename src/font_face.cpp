#include "graphics.h"

#include <d2d1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <unordered_map>

namespace yurba::svg
{

	using Microsoft::WRL::ComPtr;

	namespace
	{
		std::wstring widened(const std::string& text)
		{
			const int size = static_cast<int>(text.size());
			std::wstring out(MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, text.data(), size, out.data(), static_cast<int>(out.size()));
			return out;
		}

		struct DirectWrite
		{
				ComPtr<IDWriteFactory5> factory;
				ComPtr<IDWriteInMemoryFontFileLoader> memory;

				DirectWrite()
				{
					if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), &factory))) return;
					if(SUCCEEDED(factory->CreateInMemoryFontFileLoader(&memory))) factory->RegisterFontFileLoader(memory.Get());
				}
		};

		// kept to the end of the process: faces may outlive any static
		DirectWrite& directWrite()
		{
			static DirectWrite* d = new DirectWrite;
			return *d;
		}

		// tells the owner of a font's bytes when DirectWrite is done with them
		class BytesOwner : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IUnknown>
		{
			public:
				BytesOwner(DestroyFunc destroy, void* closure) : m_destroy(destroy), m_closure(closure) {}

				~BytesOwner() override
				{
					if(m_destroy) m_destroy(m_closure);
				}

			private:
				DestroyFunc m_destroy;
				void* m_closure;
		};

		// a glyph's outline as a path
		class OutlineSink
			: public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IDWriteGeometrySink>
		{
			public:
				explicit OutlineSink(Path& path) : m_path(path) {}

				void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE) override {}

				void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT) override {}

				void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F start, D2D1_FIGURE_BEGIN) override { m_path.moveTo(start.x, start.y); }

				void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F* points, UINT32 count) override
				{
					for(UINT32 i = 0; i < count; ++i)
						m_path.lineTo(points[i].x, points[i].y);
				}

				void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT* beziers, UINT32 count) override
				{
					for(UINT32 i = 0; i < count; ++i)
					{
						const D2D1_BEZIER_SEGMENT& b = beziers[i];
						m_path.cubicTo(b.point1.x, b.point1.y, b.point2.x, b.point2.y, b.point3.x, b.point3.y);
					}
				}

				void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END) override { m_path.close(); }

				HRESULT STDMETHODCALLTYPE Close() override { return S_OK; }

			private:
				Path& m_path;
		};

		// in design units, y down
		struct Glyph
		{
				Path outline;
				float advance = 0;
		};
	} // namespace

	class FontFaceData
	{
		public:
			explicit FontFaceData(ComPtr<IDWriteFontFace> face) : m_face(std::move(face)) { m_face->GetMetrics(&m_metrics); }

			const DWRITE_FONT_METRICS& metrics() const { return m_metrics; }

			float scale(float size) const { return size / m_metrics.designUnitsPerEm; }

			// good as long as the face
			const Glyph& glyph(char32_t c)
			{
				std::lock_guard lock(m_lock);
				const auto [known, added] = m_glyphs.try_emplace(c);
				Glyph& glyph = known->second;
				if(!added) return glyph;

				const UINT32 code = c;
				UINT16 index = 0;
				DWRITE_GLYPH_METRICS metrics{};
				if(FAILED(m_face->GetGlyphIndices(&code, 1, &index)) || FAILED(m_face->GetDesignGlyphMetrics(&index, 1, &metrics)))
					return glyph;

				glyph.advance = static_cast<float>(metrics.advanceWidth);
				const auto sink = Microsoft::WRL::Make<OutlineSink>(glyph.outline);
				m_face->GetGlyphRunOutline(m_metrics.designUnitsPerEm, &index, nullptr, nullptr, 1, FALSE, FALSE, sink.Get());
				return glyph;
			}

		private:
			const ComPtr<IDWriteFontFace> m_face;
			DWRITE_FONT_METRICS m_metrics{};
			std::mutex m_lock;
			std::unordered_map<char32_t, Glyph> m_glyphs;
	};

	static std::shared_ptr<FontFaceData> faceOf(IDWriteFontFile* file)
	{
		BOOL supported = FALSE;
		DWRITE_FONT_FILE_TYPE fileType;
		DWRITE_FONT_FACE_TYPE faceType;
		UINT32 count = 0;
		if(FAILED(file->Analyze(&supported, &fileType, &faceType, &count)) || !supported || count == 0) return nullptr;

		ComPtr<IDWriteFontFace> face;
		if(FAILED(directWrite().factory->CreateFontFace(faceType, 1, &file, 0, DWRITE_FONT_SIMULATIONS_NONE, &face))) return nullptr;

		return std::make_shared<FontFaceData>(std::move(face));
	}

	FontFace::FontFace(std::shared_ptr<FontFaceData> data) : m_data(std::move(data))
	{
	}

	FontFace FontFace::fromFile(const std::string& filename)
	{
		IDWriteFactory5* factory = directWrite().factory.Get();
		ComPtr<IDWriteFontFile> file;
		if(!factory || FAILED(factory->CreateFontFileReference(widened(filename).c_str(), nullptr, &file))) return FontFace();

		return FontFace(faceOf(file.Get()));
	}

	FontFace FontFace::fromData(const void* data, size_t length, DestroyFunc destroy, void* closure)
	{
		const auto owner = Microsoft::WRL::Make<BytesOwner>(destroy, closure);
		const DirectWrite& d = directWrite();
		ComPtr<IDWriteFontFile> file;
		if(!d.memory ||
		   FAILED(d.memory->CreateInMemoryFontFileReference(d.factory.Get(), data, static_cast<UINT32>(length), owner.Get(), &file)))
			return FontFace();

		return FontFace(faceOf(file.Get()));
	}

	// null for a family that isn't installed
	static FontFace systemFace(const std::string& name, bool bold, bool italic)
	{
		IDWriteFactory5* factory = directWrite().factory.Get();
		ComPtr<IDWriteFontCollection> collection;
		if(!factory || FAILED(factory->GetSystemFontCollection(&collection, FALSE))) return FontFace();

		const std::wstring family = widened(name);
		const DWRITE_FONT_WEIGHT weight = bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
		const DWRITE_FONT_STYLE style = italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;

		UINT32 index = 0;
		BOOL exists = FALSE;
		ComPtr<IDWriteFont> font;
		collection->FindFamilyName(family.c_str(), &index, &exists);
		if(exists)
		{
			ComPtr<IDWriteFontFamily> found;
			if(SUCCEEDED(collection->GetFontFamily(index, &found)))
				found->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, style, &font);
		}
		else if(family.size() < LF_FACESIZE)
		{
			// names like Segoe UI Semibold, a weight of another family here
			ComPtr<IDWriteGdiInterop> gdi;
			LOGFONTW wanted{};
			wanted.lfWeight = weight;
			wanted.lfItalic = italic;
			wanted.lfCharSet = DEFAULT_CHARSET;
			family.copy(wanted.lfFaceName, LF_FACESIZE - 1);
			if(SUCCEEDED(factory->GetGdiInterop(&gdi))) gdi->CreateFontFromLOGFONT(&wanted, &font);
		}

		ComPtr<IDWriteFontFace> face;
		if(!font || FAILED(font->CreateFontFace(&face))) return FontFace();

		return FontFace(std::make_shared<FontFaceData>(std::move(face)));
	}

	bool FontFaceCache::addFontFace(const std::string& family, bool bold, bool italic, const FontFace& face)
	{
		if(face.isNull()) return false;

		std::lock_guard lock(m_lock);
		m_added[family].push_back({bold, italic, face});
		return true;
	}

	FontFace FontFaceCache::getFontFace(const std::string& family, bool bold, bool italic)
	{
		std::lock_guard lock(m_lock);
		const FontFace face = find(family, bold, italic);
		if(!face.isNull()) return face;

		static constexpr std::pair<std::string_view, const char*> generic[] = {{"sans-serif", "Arial"},
		                                                                       {"serif", "Times New Roman"},
		                                                                       {"monospace", "Courier New"},
		                                                                       {"cursive", "Comic Sans MS"},
		                                                                       {"fantasy", "Impact"}};
		for(const auto& [name, font] : generic)
			if(family.empty() || family == name) return find(font, bold, italic);

		return FontFace();
	}

	FontFace FontFaceCache::find(const std::string& family, bool bold, bool italic)
	{
		if(const auto added = m_added.find(family); added != m_added.end())
		{
			const auto score = [&](const Added& a)
			{
				return (a.bold == bold) + (a.italic == italic);
			};

			// of equal ones the last added
			const Added* best = &added->second.front();
			for(const Added& a : added->second)
				if(score(a) >= score(*best)) best = &a;

			return best->face;
		}

		if(family.empty()) return FontFace();

		const auto [known, added] = m_system.try_emplace({family, bold, italic});
		if(added) known->second = systemFace(family, bold, italic);
		return known->second;
	}

	FontFaceCache* fontFaceCache()
	{
		static FontFaceCache* cache = new FontFaceCache;
		return cache;
	}

	Font::Font(const FontFace& face, float size) : m_face(face), m_size(size)
	{
		if(isNull()) return;

		const DWRITE_FONT_METRICS& metrics = m_face.data()->metrics();
		const float scale = m_face.data()->scale(size);
		m_ascent = metrics.ascent * scale;
		m_descent = -metrics.descent * scale;
		m_lineGap = metrics.lineGap * scale;
		m_xHeight = metrics.xHeight * scale;
	}

	float Font::measureText(const std::u32string_view& text) const
	{
		if(isNull()) return 0;

		float width = 0;
		for(char32_t c : text)
			width += m_face.data()->glyph(c).advance;

		return width * m_face.data()->scale(m_size);
	}

	void Path::addText(const std::u32string_view& text, const Font& font, const Point& origin)
	{
		if(font.isNull()) return;

		const float scale = font.face().data()->scale(font.size());
		float x = origin.x;
		for(char32_t c : text)
		{
			const Glyph& glyph = font.face().data()->glyph(c);
			addPath(glyph.outline, Transform(scale, 0, 0, scale, x, origin.y));
			x += glyph.advance * scale;
		}
	}

} // namespace yurba::svg
