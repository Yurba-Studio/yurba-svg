#include "graphics.h"
#include "parser_utils.h"

#include <cfloat>
#include <cmath>

namespace yurba::svg
{

	const Color Color::Black(0xFF000000);
	const Color Color::White(0xFFFFFFFF);
	const Color Color::Transparent(0x00000000);

	const Rect Rect::Empty(0, 0, 0, 0);
	const Rect Rect::Invalid(0, 0, -1, -1);
	const Rect Rect::Infinite(-FLT_MAX / 2.f, -FLT_MAX / 2.f, FLT_MAX, FLT_MAX);

	Rect::Rect(const Box& box) : x(box.x), y(box.y), w(box.w), h(box.h)
	{
	}

	const Transform Transform::Identity(1, 0, 0, 1, 0, 0);

	Transform::Transform(float a, float b, float c, float d, float e, float f) : a(a), b(b), c(c), d(d), e(e), f(f)
	{
	}

	Transform::Transform(const Matrix& matrix) : Transform(matrix.a, matrix.b, matrix.c, matrix.d, matrix.e, matrix.f)
	{
	}

	Transform Transform::operator*(const Transform& transform) const
	{
		const Transform& t = transform;
		return {t.a * a + t.b * c, t.a * b + t.b * d, t.c * a + t.d * c, t.c * b + t.d * d, t.e * a + t.f * c + e, t.e * b + t.f * d + f};
	}

	Transform& Transform::operator*=(const Transform& transform)
	{
		return (*this = *this * transform);
	}

	Transform& Transform::multiply(const Transform& transform)
	{
		return (*this *= transform);
	}

	Transform& Transform::translate(float tx, float ty)
	{
		return multiply(translated(tx, ty));
	}

	Transform& Transform::scale(float sx, float sy)
	{
		return multiply(scaled(sx, sy));
	}

	Transform& Transform::rotate(float angle, float cx, float cy)
	{
		return multiply(rotated(angle, cx, cy));
	}

	Transform& Transform::shear(float shx, float shy)
	{
		return multiply(sheared(shx, shy));
	}

	Transform& Transform::postMultiply(const Transform& transform)
	{
		return (*this = transform * *this);
	}

	Transform& Transform::postTranslate(float tx, float ty)
	{
		return postMultiply(translated(tx, ty));
	}

	Transform& Transform::postScale(float sx, float sy)
	{
		return postMultiply(scaled(sx, sy));
	}

	Transform& Transform::postRotate(float angle, float cx, float cy)
	{
		return postMultiply(rotated(angle, cx, cy));
	}

	Transform& Transform::postShear(float shx, float shy)
	{
		return postMultiply(sheared(shx, shy));
	}

	// one that can't be inverted stays
	Transform Transform::inverse() const
	{
		const float det = a * d - b * c;
		if(det == 0.f) return *this;

		const float k = 1.f / det;
		return {d * k, -b * k, -c * k, a * k, (c * f - d * e) * k, (b * e - a * f) * k};
	}

	Transform& Transform::invert()
	{
		return (*this = inverse());
	}

	void Transform::reset()
	{
		*this = Transform();
	}

	Point Transform::mapPoint(float x, float y) const
	{
		return Point(x * a + y * c + e, x * b + y * d + f);
	}

	Point Transform::mapPoint(const Point& point) const
	{
		return mapPoint(point.x, point.y);
	}

	Rect Transform::mapRect(const Rect& rect) const
	{
		if(!rect.isValid())
		{
			return Rect::Invalid;
		}

		const Point p[] = {mapPoint(rect.x, rect.y), mapPoint(rect.right(), rect.y), mapPoint(rect.right(), rect.bottom()),
		                   mapPoint(rect.x, rect.bottom())};

		const auto [left, right] = std::minmax({p[0].x, p[1].x, p[2].x, p[3].x});
		const auto [top, bottom] = std::minmax({p[0].y, p[1].y, p[2].y, p[3].y});

		return Rect(left, top, right - left, bottom - top);
	}

	float Transform::xScale() const
	{
		return std::sqrt(a * a + b * b);
	}

	float Transform::yScale() const
	{
		return std::sqrt(c * c + d * d);
	}

	// The values in brackets after a transform's name: required of them, or all. 0 if they are wrong.
	static int parseParameters(std::string_view& input, float (&values)[6], int required, int all, const Size* percentOf = nullptr)
	{
		skipOptionalSpaces(input);
		if(!skipDelimiterAndOptionalSpaces(input, '(')) return 0;

		int count = 0;
		bool comma = false;
		while(count < all && parseNumber(input, values[count]))
		{
			if(percentOf && skipDelimiter(input, '%')) values[count] *= (count == 0 ? percentOf->w : percentOf->h) / 100.f;

			++count;
			skipOptionalSpaces(input);
			comma = skipDelimiterAndOptionalSpaces(input, ',');
		}

		const bool right = !comma && (count == required || count == all) && skipDelimiter(input, ')');
		return right ? count : 0;
	}

	bool Transform::parse(const char* data, size_t length, const Size* percentOf)
	{
		std::string_view input(data, length);
		reset();

		bool comma = false;

		skipOptionalSpaces(input);
		while(!input.empty())
		{
			float v[6] = {};
			if(skipString(input, "matrix"))
			{
				if(!parseParameters(input, v, 6, 6)) return false;

				multiply({v[0], v[1], v[2], v[3], v[4], v[5]});
			}
			else if(skipString(input, "translate"))
			{
				if(!parseParameters(input, v, 1, 2, percentOf)) return false;

				translate(v[0], v[1]);
			}
			else if(skipString(input, "scale"))
			{
				const int count = parseParameters(input, v, 1, 2);
				if(!count) return false;

				scale(v[0], count == 1 ? v[0] : v[1]);
			}
			else if(skipString(input, "rotate"))
			{
				if(!parseParameters(input, v, 1, 3)) return false;

				rotate(v[0], v[1], v[2]);
			}
			else if(skipString(input, "skewX"))
			{
				if(!parseParameters(input, v, 1, 1)) return false;

				shear(v[0], 0);
			}
			else if(skipString(input, "skewY"))
			{
				if(!parseParameters(input, v, 1, 1)) return false;

				shear(0, v[0]);
			}
			else
			{
				return false;
			}

			skipOptionalSpaces(input);
			comma = skipDelimiterAndOptionalSpaces(input, ',');
		}

		return !comma;
	}

	static float radians(float degrees)
	{
		return degrees * (kPi / 180.f);
	}

	Transform Transform::rotated(float angle, float cx, float cy)
	{
		const float cosine = std::cos(radians(angle));
		const float sine = std::sin(radians(angle));
		const Transform turn(cosine, sine, -sine, cosine, 0, 0);

		return cx == 0.f && cy == 0.f ? turn : translated(cx, cy) * turn * translated(-cx, -cy);
	}

	Transform Transform::scaled(float sx, float sy)
	{
		return {sx, 0, 0, sy, 0, 0};
	}

	Transform Transform::sheared(float shx, float shy)
	{
		return {1, std::tan(radians(shy)), std::tan(radians(shx)), 1, 0, 0};
	}

	Transform Transform::translated(float tx, float ty)
	{
		return {1, 0, 0, 1, tx, ty};
	}

	Canvas::Canvas(const Rect& extents) : m_extents(extents)
	{
	}

	static void setMatrix(float (&out)[6], const Transform& t)
	{
		const float values[] = {t.a, t.b, t.c, t.d, t.e, t.f};
		std::copy_n(values, 6, out);
	}

	record::Command& Canvas::addCommand(record::Command::Type type, const Transform* transform)
	{
		m_record->commands.emplace_back();
		m_record->count++;

		auto& command = m_record->commands.back();
		command.type = type;

		if(transform) setMatrix(command.matrix, *transform);

		return command;
	}

	static void setRect(float (&out)[4], const Rect& rect)
	{
		out[0] = rect.x;
		out[1] = rect.y;
		out[2] = rect.w;
		out[3] = rect.h;
	}

	void Canvas::setPath(record::Command& command, const Path& path)
	{
		appendPath(path, command.verbs, command.points);
		m_record->points += command.points.size() / 2;
	}

	void Canvas::addCounts(const record::List& list)
	{
		m_record->points += list.points;
		m_record->count += list.count;
	}

	static void recordGradient(record::Paint& paint, SpreadMethod spread, const GradientStops& stops, const Transform& transform)
	{
		paint.spread = spread == SpreadMethod::Reflect ? 1 : spread == SpreadMethod::Repeat ? 2 : 0;

		for(const auto& stop : stops)
		{
			paint.stops.insert(paint.stops.end(), {stop.offset, stop.color.r, stop.color.g, stop.color.b, stop.color.a});
		}

		setMatrix(paint.matrix, transform);
	}

	void Canvas::setColor(const Color& color)
	{
		setColor(color.redF(), color.greenF(), color.blueF(), color.alphaF());
	}

	void Canvas::setColor(float r, float g, float b, float a)
	{
		m_paint = std::make_shared<record::Paint>();
		m_paint->color[0] = r;
		m_paint->color[1] = g;
		m_paint->color[2] = b;
		m_paint->color[3] = a;
	}

	void Canvas::setLinearGradient(float x1, float y1, float x2, float y2, SpreadMethod spread, const GradientStops& stops,
	                               const Transform& transform)
	{
		m_paint = std::make_shared<record::Paint>();
		m_paint->type = record::Paint::Linear;
		m_paint->values[0] = x1;
		m_paint->values[1] = y1;
		m_paint->values[2] = x2;
		m_paint->values[3] = y2;
		recordGradient(*m_paint, spread, stops, transform);
	}

	void Canvas::setRadialGradient(float cx, float cy, float r, float fx, float fy, SpreadMethod spread, const GradientStops& stops,
	                               const Transform& transform)
	{
		m_paint = std::make_shared<record::Paint>();
		m_paint->type = record::Paint::Radial;
		m_paint->values[0] = cx;
		m_paint->values[1] = cy;
		m_paint->values[2] = r;
		m_paint->values[3] = fx;
		m_paint->values[4] = fy;
		recordGradient(*m_paint, spread, stops, transform);
	}

	void Canvas::setPattern(Canvas& content, const Size& tile, float opacity, const Transform& transform)
	{
		m_paint = std::make_shared<record::Paint>();
		m_paint->type = record::Paint::Pattern;
		m_paint->values[0] = tile.w;
		m_paint->values[1] = tile.h;
		m_paint->opacity = opacity;
		m_paint->tile = content.takeRecord();

		setMatrix(m_paint->matrix, transform);

		addCounts(*m_paint->tile);
	}

	void Canvas::applyFilter(std::shared_ptr<const record::Filter> filter)
	{
		addCommand(record::Command::ApplyFilter, nullptr).filter = std::move(filter);
	}

	void Canvas::fillPath(const Path& path, FillRule fillRule, const Transform& transform)
	{
		auto& command = addCommand(record::Command::Fill, &transform);
		command.rule = fillRule == FillRule::EvenOdd ? 1 : 0;
		command.paint = m_paint;
		setPath(command, path);
	}

	void Canvas::strokePath(const Path& path, const StrokeData& strokeData, const Transform& transform)
	{
		auto& command = addCommand(record::Command::Stroke, &transform);
		command.paint = m_paint;
		command.width = strokeData.lineWidth();
		command.miter = strokeData.miterLimit();
		command.dashOffset = strokeData.dashOffset();
		command.dashes = strokeData.dashArray();
		command.cap = strokeData.lineCap() == LineCap::Round ? 1 : strokeData.lineCap() == LineCap::Square ? 2 : 0;
		command.join = strokeData.lineJoin() == LineJoin::Round ? 1 : strokeData.lineJoin() == LineJoin::Bevel ? 2 : 0;
		setPath(command, path);
	}

	void Canvas::fillText(const std::u32string_view& text, const Font& font, const Point& origin, const Transform& transform)
	{
		Path path;
		path.addText(text, font, origin);
		fillPath(path, FillRule::NonZero, transform);
	}

	void Canvas::strokeText(const std::u32string_view& text, float strokeWidth, const Font& font, const Point& origin,
	                        const Transform& transform)
	{
		Path path;
		path.addText(text, font, origin);
		strokePath(path, StrokeData(strokeWidth), transform);
	}

	void Canvas::clipPath(const Path& path, FillRule clipRule, const Transform& transform)
	{
		auto& command = addCommand(record::Command::ClipPath, &transform);
		command.rule = clipRule == FillRule::EvenOdd ? 1 : 0;
		setPath(command, path);
	}

	void Canvas::clipRect(const Rect& rect, const Transform& transform)
	{
		auto& command = addCommand(record::Command::ClipRect, &transform);
		setRect(command.rect, rect);
	}

	void Canvas::drawImage(std::shared_ptr<const record::Image> image, const Rect& dstRect, const Rect& srcRect, const Transform& transform)
	{
		auto& command = addCommand(record::Command::DrawImage, &transform);
		setRect(command.rect, dstRect);
		setRect(command.source, srcRect);
		command.image = std::move(image);
	}

	void Canvas::blendCanvas(const Canvas& canvas, BlendMode blendMode, float opacity)
	{
		// Src_Over: a group; Dst_In: a mask or a complex clip, an empty one hides everything
		const bool mask = blendMode == BlendMode::Dst_In;
		if(canvas.m_record->commands.empty() && !mask) return;

		auto& command = addCommand(mask ? record::Command::ApplyMask : record::Command::Group, nullptr);
		command.group = canvas.m_record;
		command.opacity = opacity;
		command.luminance = canvas.m_luminance;
		setRect(command.rect, canvas.m_extents);

		addCounts(*canvas.m_record);
	}

	void Canvas::save()
	{
		addCommand(record::Command::Save, nullptr);
	}

	void Canvas::restore()
	{
		addCommand(record::Command::Restore, nullptr);
	}

} // namespace yurba::svg
