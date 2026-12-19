#include "graphics.h"
#include <yurba/svg/svg.h>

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

	Transform::Transform()
	{
		plutovg_matrix_init_identity(&m_matrix);
	}

	Transform::Transform(float a, float b, float c, float d, float e, float f)
	{
		plutovg_matrix_init(&m_matrix, a, b, c, d, e, f);
	}

	Transform::Transform(const Matrix& matrix) : Transform(matrix.a, matrix.b, matrix.c, matrix.d, matrix.e, matrix.f)
	{
	}

	Transform Transform::operator*(const Transform& transform) const
	{
		plutovg_matrix_t result;
		plutovg_matrix_multiply(&result, &transform.m_matrix, &m_matrix);
		return result;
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

	Transform Transform::inverse() const
	{
		plutovg_matrix_t inverse;
		plutovg_matrix_invert(&m_matrix, &inverse);
		return inverse;
	}

	Transform& Transform::invert()
	{
		plutovg_matrix_invert(&m_matrix, &m_matrix);
		return *this;
	}

	void Transform::reset()
	{
		plutovg_matrix_init_identity(&m_matrix);
	}

	Point Transform::mapPoint(float x, float y) const
	{
		plutovg_matrix_map(&m_matrix, x, y, &x, &y);
		return Point(x, y);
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

		plutovg_rect_t result = {rect.x, rect.y, rect.w, rect.h};
		plutovg_matrix_map_rect(&m_matrix, &result, &result);
		return result;
	}

	float Transform::xScale() const
	{
		return std::sqrt(m_matrix.a * m_matrix.a + m_matrix.b * m_matrix.b);
	}

	float Transform::yScale() const
	{
		return std::sqrt(m_matrix.c * m_matrix.c + m_matrix.d * m_matrix.d);
	}

	bool Transform::parse(const char* data, size_t length)
	{
		return plutovg_matrix_parse(&m_matrix, data, length);
	}

	Transform Transform::rotated(float angle, float cx, float cy)
	{
		plutovg_matrix_t matrix;
		if(cx == 0.f && cy == 0.f)
		{
			plutovg_matrix_init_rotate(&matrix, PLUTOVG_DEG2RAD(angle));
		}
		else
		{
			plutovg_matrix_init_translate(&matrix, cx, cy);
			plutovg_matrix_rotate(&matrix, PLUTOVG_DEG2RAD(angle));
			plutovg_matrix_translate(&matrix, -cx, -cy);
		}

		return matrix;
	}

	Transform Transform::scaled(float sx, float sy)
	{
		plutovg_matrix_t matrix;
		plutovg_matrix_init_scale(&matrix, sx, sy);
		return matrix;
	}

	Transform Transform::sheared(float shx, float shy)
	{
		plutovg_matrix_t matrix;
		plutovg_matrix_init_shear(&matrix, PLUTOVG_DEG2RAD(shx), PLUTOVG_DEG2RAD(shy));
		return matrix;
	}

	Transform Transform::translated(float tx, float ty)
	{
		plutovg_matrix_t matrix;
		plutovg_matrix_init_translate(&matrix, tx, ty);
		return matrix;
	}

	Path::Path(const Path& path) : m_data(plutovg_path_reference(path.data()))
	{
	}

	Path::Path(Path&& path) : m_data(path.release())
	{
	}

	Path::~Path()
	{
		plutovg_path_destroy(m_data);
	}

	Path& Path::operator=(const Path& path)
	{
		Path(path).swap(*this);
		return *this;
	}

	Path& Path::operator=(Path&& path)
	{
		Path(std::move(path)).swap(*this);
		return *this;
	}

	void Path::moveTo(float x, float y)
	{
		plutovg_path_move_to(ensure(), x, y);
	}

	void Path::lineTo(float x, float y)
	{
		plutovg_path_line_to(ensure(), x, y);
	}

	void Path::quadTo(float x1, float y1, float x2, float y2)
	{
		plutovg_path_quad_to(ensure(), x1, y1, x2, y2);
	}

	void Path::cubicTo(float x1, float y1, float x2, float y2, float x3, float y3)
	{
		plutovg_path_cubic_to(ensure(), x1, y1, x2, y2, x3, y3);
	}

	void Path::arcTo(float rx, float ry, float xAxisRotation, bool largeArcFlag, bool sweepFlag, float x, float y)
	{
		plutovg_path_arc_to(ensure(), rx, ry, PLUTOVG_DEG2RAD(xAxisRotation), largeArcFlag, sweepFlag, x, y);
	}

	void Path::close()
	{
		plutovg_path_close(ensure());
	}

	void Path::addEllipse(float cx, float cy, float rx, float ry)
	{
		plutovg_path_add_ellipse(ensure(), cx, cy, rx, ry);
	}

	void Path::addRoundRect(float x, float y, float w, float h, float rx, float ry)
	{
		plutovg_path_add_round_rect(ensure(), x, y, w, h, rx, ry);
	}

	void Path::addRect(float x, float y, float w, float h)
	{
		plutovg_path_add_rect(ensure(), x, y, w, h);
	}

	void Path::addEllipse(const Point& center, const Size& radii)
	{
		addEllipse(center.x, center.y, radii.w, radii.h);
	}

	void Path::addRoundRect(const Rect& rect, const Size& radii)
	{
		addRoundRect(rect.x, rect.y, rect.w, rect.h, radii.w, radii.h);
	}

	void Path::addRect(const Rect& rect)
	{
		addRect(rect.x, rect.y, rect.w, rect.h);
	}

	void Path::reset()
	{
		if(m_data == nullptr) return;

		if(isUnique())
		{
			plutovg_path_reset(m_data);
		}
		else
		{
			plutovg_path_destroy(m_data);
			m_data = nullptr;
		}
	}

	Rect Path::boundingRect() const
	{
		if(m_data == nullptr) return Rect::Empty;

		plutovg_rect_t extents;
		plutovg_path_extents(m_data, &extents, false);
		return extents;
	}

	bool Path::isEmpty() const
	{
		if(m_data) return plutovg_path_get_elements(m_data, nullptr) == 0;
		return true;
	}

	bool Path::isUnique() const
	{
		return plutovg_path_get_reference_count(m_data) == 1;
	}

	bool Path::parse(const char* data, size_t length)
	{
		plutovg_path_reset(ensure());
		return plutovg_path_parse(m_data, data, length);
	}

	plutovg_path_t* Path::ensure()
	{
		if(isNull())
		{
			m_data = plutovg_path_create();
		}
		else if(!isUnique())
		{
			plutovg_path_destroy(m_data);
			m_data = plutovg_path_clone(m_data);
		}

		return m_data;
	}

	PathIterator::PathIterator(const Path& path) : m_size(plutovg_path_get_elements(path.data(), &m_elements)), m_index(0)
	{
	}

	PathCommand PathIterator::currentSegment(std::array<Point, 3>& points) const
	{
		auto command = m_elements[m_index].header.command;

		switch(command)
		{
		case PLUTOVG_PATH_COMMAND_MOVE_TO:
			points[0] = m_elements[m_index + 1].point;
			break;

		case PLUTOVG_PATH_COMMAND_LINE_TO:
			points[0] = m_elements[m_index + 1].point;
			break;

		case PLUTOVG_PATH_COMMAND_CUBIC_TO:
			points[0] = m_elements[m_index + 1].point;
			points[1] = m_elements[m_index + 2].point;
			points[2] = m_elements[m_index + 3].point;
			break;

		case PLUTOVG_PATH_COMMAND_CLOSE:
			points[0] = m_elements[m_index + 1].point;
			break;
		}

		return PathCommand(command);
	}

	void PathIterator::next()
	{
		m_index += m_elements[m_index].header.length;
	}

	FontFace::FontFace(plutovg_font_face_t* face) : m_face(plutovg_font_face_reference(face))
	{
	}

	FontFace::FontFace(const void* data, size_t length, plutovg_destroy_func_t destroy_func, void* closure)
		: m_face(plutovg_font_face_load_from_data(data, length, 0, destroy_func, closure))
	{
	}

	FontFace::FontFace(const char* filename) : m_face(plutovg_font_face_load_from_file(filename, 0))
	{
	}

	FontFace::FontFace(const FontFace& face) : m_face(plutovg_font_face_reference(face.get()))
	{
	}

	FontFace::FontFace(FontFace&& face) : m_face(face.release())
	{
	}

	FontFace::~FontFace()
	{
		plutovg_font_face_destroy(m_face);
	}

	FontFace& FontFace::operator=(const FontFace& face)
	{
		FontFace(face).swap(*this);
		return *this;
	}

	FontFace& FontFace::operator=(FontFace&& face)
	{
		FontFace(std::move(face)).swap(*this);
		return *this;
	}

	void FontFace::swap(FontFace& face)
	{
		std::swap(m_face, face.m_face);
	}

	plutovg_font_face_t* FontFace::release()
	{
		return std::exchange(m_face, nullptr);
	}

	bool FontFaceCache::addFontFace(const std::string& family, bool bold, bool italic, const FontFace& face)
	{
		std::unique_lock<std::shared_mutex> lock(m_lock);
		if(!face.isNull()) plutovg_font_face_cache_add(m_cache, family.data(), bold, italic, face.get());
		return !face.isNull();
	}

	FontFace FontFaceCache::getFontFace(const std::string& family, bool bold, bool italic) const
	{
		{
			std::shared_lock<std::shared_mutex> lock(m_lock);
			FontFace face = findFontFace(family, bold, italic);
			if(!face.isNull()) return face;
		}

#ifndef YURBA_SVG_DISABLE_LOAD_SYSTEM_FONTS
		std::call_once(m_system_fonts,
		               [this]
		               {
						   std::unique_lock<std::shared_mutex> lock(m_lock);
						   plutovg_font_face_cache_load_sys(m_cache);
					   });

		std::shared_lock<std::shared_mutex> lock(m_lock);
		return findFontFace(family, bold, italic);
#else
		return FontFace();
#endif
	}

	FontFace FontFaceCache::findFontFace(const std::string& family, bool bold, bool italic) const
	{
		if(auto face = plutovg_font_face_cache_get(m_cache, family.data(), bold, italic))
		{
			return FontFace(face);
		}

		static const struct
		{
				const char* generic;
				const char* fallback;
		} generic_fallbacks[] = {
#if defined(__linux__)
			{"sans-serif", "DejaVu Sans"},
			{"serif", "DejaVu Serif"},
			{"monospace", "DejaVu Sans Mono"},
#else
			{"sans-serif", "Arial"},
			{"serif", "Times New Roman"},
			{"monospace", "Courier New"},
#endif
			{"cursive", "Comic Sans MS"},
			{"fantasy", "Impact"}};

		for(auto value : generic_fallbacks)
		{
			if(value.generic == family || family.empty())
			{
				return FontFace(plutovg_font_face_cache_get(m_cache, value.fallback, bold, italic));
			}
		}

		return FontFace();
	}

	FontFaceCache::FontFaceCache() : m_cache(plutovg_font_face_cache_create())
	{
	}

	FontFaceCache* fontFaceCache()
	{
		static FontFaceCache cache;
		return &cache;
	}

	Font::Font(const FontFace& face, float size) : m_face(face), m_size(size)
	{
		if(m_size > 0.f && !m_face.isNull())
		{
			plutovg_font_face_get_metrics(m_face.get(), m_size, &m_ascent, &m_descent, &m_lineGap, nullptr);
		}
	}

	float Font::xHeight() const
	{
		plutovg_rect_t extents = {0};
		if(m_size > 0.f && !m_face.isNull()) plutovg_font_face_get_glyph_metrics(m_face.get(), m_size, 'x', nullptr, nullptr, &extents);

		return extents.h;
	}

	float Font::measureText(const std::u32string_view& text) const
	{
		if(m_size > 0.f && !m_face.isNull())
			return plutovg_font_face_text_extents(m_face.get(), m_size, text.data(), text.length(), PLUTOVG_TEXT_ENCODING_UTF32, nullptr);
		return 0;
	}

	void Path::addText(const std::u32string_view& text, const Font& font, const Point& origin)
	{
		if(font.face().isNull() || font.size() <= 0.f) return;

		float x = origin.x;
		for(char32_t c : text)
			x += plutovg_font_face_get_glyph_path(font.face().get(), font.size(), x, origin.y, c, ensure());
	}

	std::shared_ptr<Canvas> Canvas::create(const Bitmap& bitmap)
	{
		return std::shared_ptr<Canvas>(new Canvas(bitmap));
	}

	static thread_local int t_recording = 0;

	Canvas::RecordingScope::RecordingScope()
	{
		++t_recording;
	}

	Canvas::RecordingScope::~RecordingScope()
	{
		--t_recording;
	}

	std::shared_ptr<Canvas> Canvas::createRecording(const Rect& extents)
	{
		return std::shared_ptr<Canvas>(new Canvas(RecordingTag(), extents));
	}

	Canvas::Canvas(RecordingTag, const Rect& extents)
		: m_record(std::make_shared<record::List>()),
		  m_recordExtents(extents),
		  m_surface(nullptr),
		  m_canvas(nullptr),
		  m_translation({1, 0, 0, 1, 0, 0}),
		  m_x(0),
		  m_y(0)
	{
	}

	record::Command& Canvas::addCommand(int type, const Transform* transform)
	{
		m_record->commands.emplace_back();
		m_record->count++;

		auto& command = m_record->commands.back();
		command.type = static_cast<record::Command::Type>(type);

		if(transform)
		{
			const auto& m = transform->matrix();
			command.matrix[0] = m.a;
			command.matrix[1] = m.b;
			command.matrix[2] = m.c;
			command.matrix[3] = m.d;
			command.matrix[4] = m.e;
			command.matrix[5] = m.f;
		}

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
		PathIterator it(path);
		std::array<Point, 3> p;
		while(!it.isDone())
		{
			switch(it.currentSegment(p))
			{
			case PathCommand::MoveTo:
				command.verbs.push_back(0);
				command.points.insert(command.points.end(), {p[0].x, p[0].y});
				break;

			case PathCommand::LineTo:
				command.verbs.push_back(1);
				command.points.insert(command.points.end(), {p[0].x, p[0].y});
				break;

			case PathCommand::CubicTo:
				command.verbs.push_back(2);
				command.points.insert(command.points.end(), {p[0].x, p[0].y, p[1].x, p[1].y, p[2].x, p[2].y});
				break;

			case PathCommand::Close:
				command.verbs.push_back(3);
				break;
			}

			it.next();
		}

		m_record->points += command.points.size() / 2;
	}

	void Canvas::addCounts(const record::List& list)
	{
		m_record->points += list.points;
		m_record->count += list.count;
	}

	static void setMatrix(record::Paint& paint, const Transform& transform)
	{
		const auto& m = transform.matrix();
		paint.matrix[0] = m.a;
		paint.matrix[1] = m.b;
		paint.matrix[2] = m.c;
		paint.matrix[3] = m.d;
		paint.matrix[4] = m.e;
		paint.matrix[5] = m.f;
	}

	static void recordGradient(record::Paint& paint, SpreadMethod spread, const GradientStops& stops, const Transform& transform)
	{
		paint.spread = spread == SpreadMethod::Reflect ? 1 : spread == SpreadMethod::Repeat ? 2 : 0;

		for(const auto& stop : stops)
		{
			paint.stops.insert(paint.stops.end(), {stop.offset, stop.color.r, stop.color.g, stop.color.b, stop.color.a});
		}

		setMatrix(paint, transform);
	}

	std::shared_ptr<Canvas> Canvas::create(float x, float y, float width, float height)
	{
		if(t_recording > 0) return createRecording(Rect(x, y, width, height));

		constexpr int kMaxSize = 1 << 15;
		if(width <= 0 || height <= 0 || width >= kMaxSize || height >= kMaxSize) return std::shared_ptr<Canvas>(new Canvas(0, 0, 1, 1));

		auto l = static_cast<int>(std::floor(x));
		auto t = static_cast<int>(std::floor(y));
		auto r = static_cast<int>(std::ceil(x + width));
		auto b = static_cast<int>(std::ceil(y + height));

		return std::shared_ptr<Canvas>(new Canvas(l, t, r - l, b - t));
	}

	std::shared_ptr<Canvas> Canvas::create(const Rect& extents)
	{
		return create(extents.x, extents.y, extents.w, extents.h);
	}

	void Canvas::setColor(const Color& color)
	{
		setColor(color.redF(), color.greenF(), color.blueF(), color.alphaF());
	}

	void Canvas::setColor(float r, float g, float b, float a)
	{
		if(m_record)
		{
			m_paint = std::make_shared<record::Paint>();
			m_paint->color[0] = r;
			m_paint->color[1] = g;
			m_paint->color[2] = b;
			m_paint->color[3] = a;
			return;
		}

		plutovg_canvas_set_rgba(m_canvas, r, g, b, a);
	}

	void Canvas::setLinearGradient(float x1, float y1, float x2, float y2, SpreadMethod spread, const GradientStops& stops,
	                               const Transform& transform)
	{
		if(m_record)
		{
			m_paint = std::make_shared<record::Paint>();
			m_paint->type = record::Paint::Linear;
			m_paint->values[0] = x1;
			m_paint->values[1] = y1;
			m_paint->values[2] = x2;
			m_paint->values[3] = y2;
			recordGradient(*m_paint, spread, stops, transform);
			return;
		}

		plutovg_canvas_set_linear_gradient(m_canvas, x1, y1, x2, y2, static_cast<plutovg_spread_method_t>(spread), stops.data(),
		                                   stops.size(), &transform.matrix());
	}

	void Canvas::setRadialGradient(float cx, float cy, float r, float fx, float fy, SpreadMethod spread, const GradientStops& stops,
	                               const Transform& transform)
	{
		if(m_record)
		{
			m_paint = std::make_shared<record::Paint>();
			m_paint->type = record::Paint::Radial;
			m_paint->values[0] = cx;
			m_paint->values[1] = cy;
			m_paint->values[2] = r;
			m_paint->values[3] = fx;
			m_paint->values[4] = fy;
			recordGradient(*m_paint, spread, stops, transform);
			return;
		}

		plutovg_canvas_set_radial_gradient(m_canvas, cx, cy, r, fx, fy, 0.f, static_cast<plutovg_spread_method_t>(spread), stops.data(),
		                                   stops.size(), &transform.matrix());
	}

	void Canvas::setTexture(const Canvas& source, TextureType type, float opacity, const Transform& transform)
	{
		plutovg_canvas_set_texture(m_canvas, source.surface(), static_cast<plutovg_texture_type_t>(type), opacity, &transform.matrix());
	}

	void Canvas::setPattern(Canvas& content, const Size& tile, float opacity, const Transform& transform)
	{
		m_paint = std::make_shared<record::Paint>();
		m_paint->type = record::Paint::Pattern;
		m_paint->values[0] = tile.w;
		m_paint->values[1] = tile.h;
		m_paint->opacity = opacity;
		m_paint->tile = content.takeRecord();
		setMatrix(*m_paint, transform);

		addCounts(*m_paint->tile);
	}

	void Canvas::applyFilter(std::shared_ptr<const record::Filter> filter)
	{
		addCommand(record::Command::ApplyFilter, nullptr).filter = std::move(filter);
	}

	void Canvas::fillPath(const Path& path, FillRule fillRule, const Transform& transform)
	{
		if(m_record)
		{
			auto& command = addCommand(record::Command::Fill, &transform);
			command.rule = fillRule == FillRule::EvenOdd ? 1 : 0;
			command.paint = m_paint ? m_paint : std::make_shared<record::Paint>();
			setPath(command, path);
			return;
		}

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_set_fill_rule(m_canvas, static_cast<plutovg_fill_rule_t>(fillRule));
		plutovg_canvas_set_operator(m_canvas, PLUTOVG_OPERATOR_SRC_OVER);

		plutovg_canvas_fill_path(m_canvas, path.data());
	}

	void Canvas::strokePath(const Path& path, const StrokeData& strokeData, const Transform& transform)
	{
		if(m_record)
		{
			auto& command = addCommand(record::Command::Stroke, &transform);
			command.paint = m_paint ? m_paint : std::make_shared<record::Paint>();
			command.width = strokeData.lineWidth();
			command.miter = strokeData.miterLimit();
			command.dashOffset = strokeData.dashOffset();
			command.dashes = strokeData.dashArray();
			command.cap = strokeData.lineCap() == LineCap::Round ? 1 : strokeData.lineCap() == LineCap::Square ? 2 : 0;
			command.join = strokeData.lineJoin() == LineJoin::Round ? 1 : strokeData.lineJoin() == LineJoin::Bevel ? 2 : 0;
			setPath(command, path);
			return;
		}

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_set_line_width(m_canvas, strokeData.lineWidth());
		plutovg_canvas_set_miter_limit(m_canvas, strokeData.miterLimit());
		plutovg_canvas_set_line_cap(m_canvas, static_cast<plutovg_line_cap_t>(strokeData.lineCap()));
		plutovg_canvas_set_line_join(m_canvas, static_cast<plutovg_line_join_t>(strokeData.lineJoin()));
		plutovg_canvas_set_dash_offset(m_canvas, strokeData.dashOffset());
		plutovg_canvas_set_dash_array(m_canvas, strokeData.dashArray().data(), strokeData.dashArray().size());
		plutovg_canvas_set_operator(m_canvas, PLUTOVG_OPERATOR_SRC_OVER);

		plutovg_canvas_stroke_path(m_canvas, path.data());
	}

	void Canvas::fillText(const std::u32string_view& text, const Font& font, const Point& origin, const Transform& transform)
	{
		if(m_record)
		{
			Path path;
			path.addText(text, font, origin);
			fillPath(path, FillRule::NonZero, transform);
			return;
		}

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_set_fill_rule(m_canvas, PLUTOVG_FILL_RULE_NON_ZERO);
		plutovg_canvas_set_operator(m_canvas, PLUTOVG_OPERATOR_SRC_OVER);
		plutovg_canvas_set_font(m_canvas, font.face().get(), font.size());

		plutovg_canvas_fill_text(m_canvas, text.data(), text.length(), PLUTOVG_TEXT_ENCODING_UTF32, origin.x, origin.y);
	}

	void Canvas::strokeText(const std::u32string_view& text, float strokeWidth, const Font& font, const Point& origin,
	                        const Transform& transform)
	{
		if(m_record)
		{
			Path path;
			path.addText(text, font, origin);
			strokePath(path, StrokeData(strokeWidth), transform);
			return;
		}

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_set_line_width(m_canvas, strokeWidth);
		plutovg_canvas_set_miter_limit(m_canvas, 4.f);
		plutovg_canvas_set_line_cap(m_canvas, PLUTOVG_LINE_CAP_BUTT);
		plutovg_canvas_set_line_join(m_canvas, PLUTOVG_LINE_JOIN_MITER);
		plutovg_canvas_set_dash_offset(m_canvas, 0.f);
		plutovg_canvas_set_dash_array(m_canvas, nullptr, 0);
		plutovg_canvas_set_operator(m_canvas, PLUTOVG_OPERATOR_SRC_OVER);
		plutovg_canvas_set_font(m_canvas, font.face().get(), font.size());

		plutovg_canvas_stroke_text(m_canvas, text.data(), text.length(), PLUTOVG_TEXT_ENCODING_UTF32, origin.x, origin.y);
	}

	void Canvas::clipPath(const Path& path, FillRule clipRule, const Transform& transform)
	{
		if(m_record)
		{
			auto& command = addCommand(record::Command::ClipPath, &transform);
			command.rule = clipRule == FillRule::EvenOdd ? 1 : 0;
			setPath(command, path);
			return;
		}

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_set_fill_rule(m_canvas, static_cast<plutovg_fill_rule_t>(clipRule));

		plutovg_canvas_clip_path(m_canvas, path.data());
	}

	void Canvas::clipRect(const Rect& rect, FillRule clipRule, const Transform& transform)
	{
		if(m_record)
		{
			auto& command = addCommand(record::Command::ClipRect, &transform);
			setRect(command.rect, rect);
			return;
		}

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_set_fill_rule(m_canvas, static_cast<plutovg_fill_rule_t>(clipRule));

		plutovg_canvas_clip_rect(m_canvas, rect.x, rect.y, rect.w, rect.h);
	}

	void Canvas::drawImage(const Picture& picture, const Rect& dstRect, const Rect& srcRect, const Transform& transform)
	{
		if(m_record)
		{
			auto& command = addCommand(record::Command::DrawImage, &transform);
			setRect(command.rect, dstRect);
			setRect(command.source, srcRect);
			command.image = picture.recorded;
			return;
		}

		auto xScale = dstRect.w / srcRect.w;
		auto yScale = dstRect.h / srcRect.h;
		plutovg_matrix_t matrix = {xScale, 0, 0, yScale, -srcRect.x * xScale, -srcRect.y * yScale};

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_transform(m_canvas, &transform.matrix());
		plutovg_canvas_translate(m_canvas, dstRect.x, dstRect.y);
		plutovg_canvas_set_fill_rule(m_canvas, PLUTOVG_FILL_RULE_NON_ZERO);
		plutovg_canvas_set_operator(m_canvas, PLUTOVG_OPERATOR_SRC_OVER);
		plutovg_canvas_set_texture(m_canvas, picture.bitmap->surface(), PLUTOVG_TEXTURE_TYPE_PLAIN, 1.f, &matrix);

		plutovg_canvas_fill_rect(m_canvas, 0, 0, dstRect.w, dstRect.h);
	}

	void Canvas::blendCanvas(const Canvas& canvas, BlendMode blendMode, float opacity)
	{
		if(m_record)
		{
			// Src_Over: a group; Dst_In: a mask or a complex clip, an empty one hides everything
			const bool mask = blendMode == BlendMode::Dst_In;
			if(canvas.m_record->commands.empty() && !mask) return;

			auto& command = addCommand(mask ? record::Command::ApplyMask : record::Command::Group, nullptr);
			command.group = canvas.m_record;
			command.opacity = opacity;
			command.luminance = canvas.m_luminance;
			setRect(command.rect, canvas.m_recordExtents);

			addCounts(*canvas.m_record);
			return;
		}

		plutovg_matrix_t matrix = {1, 0, 0, 1, static_cast<float>(canvas.x()), static_cast<float>(canvas.y())};

		plutovg_canvas_set_matrix(m_canvas, &m_translation);
		plutovg_canvas_set_operator(m_canvas, static_cast<plutovg_operator_t>(blendMode));
		plutovg_canvas_set_texture(m_canvas, canvas.surface(), PLUTOVG_TEXTURE_TYPE_PLAIN, opacity, &matrix);

		plutovg_canvas_paint(m_canvas);
	}

	void Canvas::save()
	{
		if(m_record)
		{
			addCommand(record::Command::Save, nullptr);
			return;
		}

		plutovg_canvas_save(m_canvas);
	}

	void Canvas::restore()
	{
		if(m_record)
		{
			addCommand(record::Command::Restore, nullptr);
			return;
		}

		plutovg_canvas_restore(m_canvas);
	}

	int Canvas::width() const
	{
		if(m_record) return std::max(1, static_cast<int>(std::ceil(m_recordExtents.w)));
		return plutovg_surface_get_width(m_surface);
	}

	int Canvas::height() const
	{
		if(m_record) return std::max(1, static_cast<int>(std::ceil(m_recordExtents.h)));
		return plutovg_surface_get_height(m_surface);
	}

	void Canvas::convertToLuminanceMask()
	{
		if(m_record)
		{
			m_luminance = true;
			return;
		}

		auto width = plutovg_surface_get_width(m_surface);
		auto height = plutovg_surface_get_height(m_surface);
		auto stride = plutovg_surface_get_stride(m_surface);
		auto data = plutovg_surface_get_data(m_surface);

		for(int y = 0; y < height; y++)
		{
			auto pixels = reinterpret_cast<uint32_t*>(data + stride * y);
			for(int x = 0; x < width; x++)
			{
				auto pixel = pixels[x];
				auto a = (pixel >> 24) & 0xFF;
				auto r = (pixel >> 16) & 0xFF;
				auto g = (pixel >> 8) & 0xFF;
				auto b = (pixel >> 0) & 0xFF;

				if(a)
				{
					r = (r * 255) / a;
					g = (g * 255) / a;
					b = (b * 255) / a;
				}

				auto l = (r * 0.2125 + g * 0.7154 + b * 0.0721);
				pixels[x] = static_cast<uint32_t>(l * (a / 255.0)) << 24;
			}
		}
	}

	Canvas::~Canvas()
	{
		if(m_canvas) plutovg_canvas_destroy(m_canvas);
		if(m_surface) plutovg_surface_destroy(m_surface);
	}

	Canvas::Canvas(const Bitmap& bitmap)
		: m_surface(plutovg_surface_reference(bitmap.surface())),
		  m_canvas(plutovg_canvas_create(m_surface)),
		  m_translation({1, 0, 0, 1, 0, 0}),
		  m_x(0),
		  m_y(0)
	{
	}

	Canvas::Canvas(int x, int y, int width, int height)
		: m_surface(plutovg_surface_create(width, height)),
		  m_canvas(plutovg_canvas_create(m_surface)),
		  m_translation({1, 0, 0, 1, -static_cast<float>(x), -static_cast<float>(y)}),
		  m_x(x),
		  m_y(y)
	{
	}

} // namespace yurba::svg
