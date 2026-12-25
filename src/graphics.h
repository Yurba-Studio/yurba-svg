#ifndef YURBA_SVG_GRAPHICS_H
#define YURBA_SVG_GRAPHICS_H

#include <yurba/svg/svg.h>

#include <cstdint>
#include <algorithm>
#include <utility>
#include <memory>
#include <vector>
#include <array>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

namespace yurba::svg
{

	constexpr float kPi = 3.14159265358979323846f;
	constexpr float kSqrt2 = 1.41421356237309504880f;

	enum class LineCap : uint8_t
	{
		Butt,
		Round,
		Square
	};

	enum class LineJoin : uint8_t
	{
		Miter,
		Round,
		Bevel
	};

	enum class FillRule : uint8_t
	{
		NonZero,
		EvenOdd
	};

	enum class SpreadMethod : uint8_t
	{
		Pad,
		Reflect,
		Repeat
	};

	class Color
	{
		public:
			constexpr Color() = default;

			constexpr explicit Color(uint32_t value) : m_value(value) {}

			constexpr Color(int r, int g, int b, int a = 255) : m_value(a << 24 | r << 16 | g << 8 | b) {}

			constexpr uint8_t alpha() const { return (m_value >> 24) & 0xff; }

			constexpr uint8_t red() const { return (m_value >> 16) & 0xff; }

			constexpr uint8_t green() const { return (m_value >> 8) & 0xff; }

			constexpr uint8_t blue() const { return (m_value >> 0) & 0xff; }

			constexpr float alphaF() const { return alpha() / 255.f; }

			constexpr float redF() const { return red() / 255.f; }

			constexpr float greenF() const { return green() / 255.f; }

			constexpr float blueF() const { return blue() / 255.f; }

			constexpr uint32_t value() const { return m_value; }

			constexpr bool isOpaque() const { return alpha() == 255; }

			constexpr bool isVisible() const { return alpha() > 0; }

			constexpr Color opaqueColor() const { return Color(m_value | 0xFF000000); }

			constexpr Color colorWithAlpha(float opacity) const;

			static const Color Transparent;
			static const Color Black;
			static const Color White;

		private:
			uint32_t m_value = 0;
	};

	constexpr Color Color::colorWithAlpha(float opacity) const
	{
		auto rgb = m_value & 0x00FFFFFF;
		auto a = static_cast<int>(alpha() * std::clamp(opacity, 0.f, 1.f));
		return Color(rgb | a << 24);
	}

	// not premultiplied
	struct ColorF
	{
			float r = 0;
			float g = 0;
			float b = 0;
			float a = 1;
	};

	// a CSS color at the start of input, which is then what follows it; null leaves input as it was
	std::optional<ColorF> parseCssColor(std::string_view& input);

	class Point
	{
		public:
			constexpr Point() = default;

			constexpr Point(float x, float y) : x(x), y(y) {}

			constexpr void move(float dx, float dy)
			{
				x += dx;
				y += dy;
			}

			constexpr void move(float d) { move(d, d); }

			constexpr void move(const Point& p) { move(p.x, p.y); }

			constexpr void scale(float sx, float sy)
			{
				x *= sx;
				y *= sy;
			}

			constexpr void scale(float s) { scale(s, s); }

			constexpr float dot(const Point& p) const { return x * p.x + y * p.y; }

		public:
			float x{0};
			float y{0};
	};

	constexpr Point operator+(const Point& a, const Point& b)
	{
		return Point(a.x + b.x, a.y + b.y);
	}

	constexpr Point operator-(const Point& a, const Point& b)
	{
		return Point(a.x - b.x, a.y - b.y);
	}

	constexpr Point operator-(const Point& a)
	{
		return Point(-a.x, -a.y);
	}

	constexpr Point& operator+=(Point& a, const Point& b)
	{
		a.move(b);
		return a;
	}

	constexpr Point& operator-=(Point& a, const Point& b)
	{
		a.move(-b);
		return a;
	}

	constexpr float operator*(const Point& a, const Point& b)
	{
		return a.dot(b);
	}

	class Size
	{
		public:
			constexpr Size() = default;

			constexpr Size(float w, float h) : w(w), h(h) {}

			constexpr void expand(float dw, float dh)
			{
				w += dw;
				h += dh;
			}

			constexpr void expand(float d) { expand(d, d); }

			constexpr void expand(const Size& s) { expand(s.w, s.h); }

			constexpr void scale(float sw, float sh)
			{
				w *= sw;
				h *= sh;
			}

			constexpr void scale(float s) { scale(s, s); }

			constexpr bool isEmpty() const { return w <= 0.f || h <= 0.f; }

			constexpr bool isZero() const { return w <= 0.f && h <= 0.f; }

			constexpr bool isValid() const { return w >= 0.f && h >= 0.f; }

		public:
			float w{0};
			float h{0};
	};

	constexpr Size operator+(const Size& a, const Size& b)
	{
		return Size(a.w + b.w, a.h + b.h);
	}

	constexpr Size operator-(const Size& a, const Size& b)
	{
		return Size(a.w - b.w, a.h - b.h);
	}

	constexpr Size operator-(const Size& a)
	{
		return Size(-a.w, -a.h);
	}

	constexpr Size& operator+=(Size& a, const Size& b)
	{
		a.expand(b);
		return a;
	}

	constexpr Size& operator-=(Size& a, const Size& b)
	{
		a.expand(-b);
		return a;
	}

	class Box;

	class Rect
	{
		public:
			constexpr Rect() = default;

			constexpr explicit Rect(const Size& size) : Rect(size.w, size.h) {}

			constexpr Rect(float width, float height) : Rect(0, 0, width, height) {}

			constexpr Rect(const Point& origin, const Size& size) : Rect(origin.x, origin.y, size.w, size.h) {}

			constexpr Rect(float x, float y, float w, float h) : x(x), y(y), w(w), h(h) {}

			Rect(const Box& box);

			constexpr void move(float dx, float dy)
			{
				x += dx;
				y += dy;
			}

			constexpr void move(float d) { move(d, d); }

			constexpr void move(const Point& p) { move(p.x, p.y); }

			constexpr void scale(float sx, float sy)
			{
				x *= sx;
				y *= sy;
				w *= sx;
				h *= sy;
			}

			constexpr void scale(float s) { scale(s, s); }

			constexpr void inflate(float dx, float dy)
			{
				x -= dx;
				y -= dy;
				w += dx * 2.f;
				h += dy * 2.f;
			}

			constexpr void inflate(float d) { inflate(d, d); }

			constexpr bool contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }

			constexpr bool contains(const Point& p) const { return contains(p.x, p.y); }

			constexpr Rect intersected(const Rect& rect) const;
			constexpr Rect united(const Rect& rect) const;

			constexpr Rect& intersect(const Rect& o);
			constexpr Rect& unite(const Rect& o);

			constexpr Point origin() const { return Point(x, y); }

			constexpr Size size() const { return Size(w, h); }

			constexpr float right() const { return x + w; }

			constexpr float bottom() const { return y + h; }

			constexpr bool isEmpty() const { return w <= 0.f || h <= 0.f; }

			constexpr bool isZero() const { return w <= 0.f && h <= 0.f; }

			constexpr bool isValid() const { return w >= 0.f && h >= 0.f; }

			static const Rect Empty;
			static const Rect Invalid;
			static const Rect Infinite;

		public:
			float x{0};
			float y{0};
			float w{0};
			float h{0};
	};

	constexpr Rect Rect::intersected(const Rect& rect) const
	{
		if(!rect.isValid()) return *this;
		if(!isValid()) return rect;

		auto l = std::max(x, rect.x);
		auto t = std::max(y, rect.y);
		auto r = std::min(x + w, rect.x + rect.w);
		auto b = std::min(y + h, rect.y + rect.h);

		if(l >= r || t >= b) return Rect::Empty;
		return Rect(l, t, r - l, b - t);
	}

	constexpr Rect Rect::united(const Rect& rect) const
	{
		if(!rect.isValid()) return *this;
		if(!isValid()) return rect;

		auto l = std::min(x, rect.x);
		auto t = std::min(y, rect.y);
		auto r = std::max(x + w, rect.x + rect.w);
		auto b = std::max(y + h, rect.y + rect.h);
		return Rect(l, t, r - l, b - t);
	}

	constexpr Rect& Rect::intersect(const Rect& o)
	{
		*this = intersected(o);
		return *this;
	}

	constexpr Rect& Rect::unite(const Rect& o)
	{
		*this = united(o);
		return *this;
	}

	class Matrix;

	class Transform
	{
		public:
			Transform() = default;
			Transform(const Matrix& matrix);
			Transform(float a, float b, float c, float d, float e, float f);

			Transform operator*(const Transform& transform) const;
			Transform& operator*=(const Transform& transform);

			Transform& multiply(const Transform& transform);
			Transform& translate(float tx, float ty);
			Transform& scale(float sx, float sy);
			Transform& rotate(float angle, float cx = 0.f, float cy = 0.f);
			Transform& shear(float shx, float shy);

			Transform& postMultiply(const Transform& transform);
			Transform& postTranslate(float tx, float ty);
			Transform& postScale(float sx, float sy);
			Transform& postRotate(float angle, float cx = 0.f, float cy = 0.f);
			Transform& postShear(float shx, float shy);

			Transform inverse() const;
			Transform& invert();

			void reset();

			Point mapPoint(float x, float y) const;
			Point mapPoint(const Point& point) const;
			Rect mapRect(const Rect& rect) const;

			float xScale() const;
			float yScale() const;

			// percentOf: what percentages in translate() are of; without it they are wrong
			bool parse(const char* data, size_t length, const Size* percentOf = nullptr);

			static Transform translated(float tx, float ty);
			static Transform scaled(float sx, float sy);
			static Transform rotated(float angle, float cx, float cy);
			static Transform sheared(float shx, float shy);

			static const Transform Identity;

		public:
			float a{1};
			float b{0};
			float c{0};
			float d{1};
			float e{0};
			float f{0};
	};

	// numbered as in record::Command::verbs
	enum class PathCommand : uint8_t
	{
		MoveTo,
		LineTo,
		CubicTo,
		Close
	};

	class Font;
	struct PathData;

	class Path
	{
		public:
			void moveTo(float x, float y);
			void lineTo(float x, float y);
			void quadTo(float x1, float y1, float x2, float y2);
			void cubicTo(float x1, float y1, float x2, float y2, float x3, float y3);
			void arcTo(float rx, float ry, float xAxisRotation, bool largeArcFlag, bool sweepFlag, float x, float y);
			void close();

			void addEllipse(float cx, float cy, float rx, float ry);
			void addRoundRect(float x, float y, float w, float h, float rx, float ry);
			void addRect(float x, float y, float w, float h);

			void addEllipse(const Point& center, const Size& radii);
			void addRoundRect(const Rect& rect, const Size& radii);
			void addRect(const Rect& rect);

			void addPath(const Path& path, const Transform& transform);
			void addText(const std::u32string_view& text, const Font& font, const Point& origin);

			void reset() { m_data.reset(); }

			Rect boundingRect() const;
			bool isEmpty() const;
			// in points
			size_t size() const;

			bool isNull() const { return m_data == nullptr; }

			// what was parsed before a mistake stays, as browsers draw it
			bool parse(const char* data, size_t length);

			using LineVisitor = std::function<void(PathCommand command, const Point& point)>;

			// the path with its curves as lines: MoveTo, LineTo and Close
			void flatten(const LineVisitor& visit) const;

		private:
			PathData& edit();
			PathData& drawing();
			Point currentPoint() const;

			// shared by copies until one is changed
			std::shared_ptr<PathData> m_data;
			friend class PathIterator;
	};

	// a path's segments as record::Command has them
	void appendPath(const Path& path, std::vector<uint8_t>& verbs, std::vector<float>& points);

	class PathIterator
	{
		public:
			PathIterator(const Path& path);

			PathCommand currentSegment(std::array<Point, 3>& points) const;

			bool isDone() const;
			void next();

		private:
			std::shared_ptr<const PathData> m_data;
			size_t m_index = 0;
			size_t m_point = 0;
	};

	class FontFaceData;

	class FontFace
	{
		public:
			FontFace() = default;
			explicit FontFace(std::shared_ptr<FontFaceData> data);

			static FontFace fromFile(const std::string& filename);
			// destroy(closure) is called when the data isn't needed, at once if it isn't a font
			static FontFace fromData(const void* data, size_t length, DestroyFunc destroy, void* closure);

			bool isNull() const { return m_data == nullptr; }

			FontFaceData* data() const { return m_data.get(); }

		private:
			std::shared_ptr<FontFaceData> m_data;
	};

	// Shared by the documents of all threads.
	class FontFaceCache
	{
		public:
			bool addFontFace(const std::string& family, bool bold, bool italic, const FontFace& face);
			// null for a family that is neither added nor installed
			FontFace getFontFace(const std::string& family, bool bold, bool italic);

		private:
			struct Added
			{
					bool bold = false;
					bool italic = false;
					FontFace face;
			};

			FontFace find(const std::string& family, bool bold, bool italic);

			std::mutex m_lock;
			std::map<std::string, std::vector<Added>> m_added;
			// family, bold, italic; null faces too
			std::map<std::tuple<std::string, bool, bool>, FontFace> m_system;
	};

	FontFaceCache* fontFaceCache();

	class Font
	{
		public:
			Font() = default;
			Font(const FontFace& face, float size);

			float ascent() const { return m_ascent; }

			float descent() const { return m_descent; }

			float height() const { return m_ascent - m_descent; }

			float lineGap() const { return m_lineGap; }

			float xHeight() const { return m_xHeight; }

			float measureText(const std::u32string_view& text) const;

			const FontFace& face() const { return m_face; }

			float size() const { return m_size; }

			bool isNull() const { return m_size <= 0.f || m_face.isNull(); }

		private:
			FontFace m_face;
			float m_size = 0.f;
			float m_ascent = 0.f;
			float m_descent = 0.f;
			float m_lineGap = 0.f;
			float m_xHeight = 0.f;
	};

	enum class BlendMode
	{
		Src_Over,
		Dst_In
	};

	using DashArray = std::vector<float>;

	class StrokeData
	{
		public:
			explicit StrokeData(float lineWidth = 1.f) : m_lineWidth(lineWidth) {}

			void setLineWidth(float lineWidth) { m_lineWidth = lineWidth; }

			float lineWidth() const { return m_lineWidth; }

			void setMiterLimit(float miterLimit) { m_miterLimit = miterLimit; }

			float miterLimit() const { return m_miterLimit; }

			void setDashOffset(float dashOffset) { m_dashOffset = dashOffset; }

			float dashOffset() const { return m_dashOffset; }

			void setDashArray(DashArray dashArray) { m_dashArray = std::move(dashArray); }

			const DashArray& dashArray() const { return m_dashArray; }

			void setLineCap(LineCap lineCap) { m_lineCap = lineCap; }

			LineCap lineCap() const { return m_lineCap; }

			void setLineJoin(LineJoin lineJoin) { m_lineJoin = lineJoin; }

			LineJoin lineJoin() const { return m_lineJoin; }

		private:
			float m_lineWidth;
			float m_miterLimit{4.f};
			float m_dashOffset{0.f};
			LineCap m_lineCap{LineCap::Butt};
			LineJoin m_lineJoin{LineJoin::Miter};
			DashArray m_dashArray;
	};

	struct GradientStop
	{
			float offset = 0;
			ColorF color;
	};

	using GradientStops = std::vector<GradientStop>;

	// Records what is drawn as a list of commands.
	class Canvas
	{
		public:
			// extents: where what is drawn shows
			explicit Canvas(const Rect& extents);

			std::shared_ptr<record::List> takeRecord() { return std::move(m_record); }

			// what was drawn so far through the filter
			void applyFilter(std::shared_ptr<const record::Filter> filter);
			// content repeated as tiles of this size
			void setPattern(Canvas& content, const Size& tile, float opacity, const Transform& transform);

			void setColor(const Color& color);
			void setColor(float r, float g, float b, float a);
			void setLinearGradient(float x1, float y1, float x2, float y2, SpreadMethod spread, const GradientStops& stops,
			                       const Transform& transform);
			void setRadialGradient(float cx, float cy, float r, float fx, float fy, SpreadMethod spread, const GradientStops& stops,
			                       const Transform& transform);

			void fillPath(const Path& path, FillRule fillRule, const Transform& transform);
			void strokePath(const Path& path, const StrokeData& strokeData, const Transform& transform);

			void fillText(const std::u32string_view& text, const Font& font, const Point& origin, const Transform& transform);
			void strokeText(const std::u32string_view& text, float strokeWidth, const Font& font, const Point& origin,
			                const Transform& transform);

			void clipPath(const Path& path, FillRule clipRule, const Transform& transform);
			void clipRect(const Rect& rect, const Transform& transform);

			void drawImage(std::shared_ptr<const record::Image> image, const Rect& dstRect, const Rect& srcRect,
			               const Transform& transform);
			void blendCanvas(const Canvas& canvas, BlendMode blendMode, float opacity);

			void save();
			void restore();

			// as a mask it counts by its luminance too
			void convertToLuminanceMask() { m_luminance = true; }

			// a group's content isn't cut: filters and clips may show any of it
			Rect extents() const { return Rect(-1e7f, -1e7f, 2e7f, 2e7f); }

		private:
			record::Command& addCommand(record::Command::Type type, const Transform* transform);
			void setPath(record::Command& command, const Path& path);
			void addCounts(const record::List& list);

			std::shared_ptr<record::List> m_record = std::make_shared<record::List>();
			std::shared_ptr<record::Paint> m_paint = std::make_shared<record::Paint>();
			const Rect m_extents;
			bool m_luminance = false;
	};

} // namespace yurba::svg

#endif // YURBA_SVG_GRAPHICS_H
