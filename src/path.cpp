#include "graphics.h"
#include "parser_utils.h"

#include <cmath>

namespace yurba::svg
{

	struct PathData
	{
			std::vector<PathCommand> commands;
			// 3 for a cubic, 1 for the others: a close has the point it goes back to
			std::vector<Point> points;
			Point start;

			void add(PathCommand command, std::initializer_list<Point> added);
	};

	void PathData::add(PathCommand command, std::initializer_list<Point> added)
	{
		commands.push_back(command);
		points.insert(points.end(), added);
	}

	static size_t pointCount(PathCommand command)
	{
		return command == PathCommand::CubicTo ? 3 : 1;
	}

	PathData& Path::edit()
	{
		if(!m_data)
			m_data = std::make_shared<PathData>();
		else if(m_data.use_count() > 1)
			m_data = std::make_shared<PathData>(*m_data);

		return *m_data;
	}

	// a path that doesn't start with a move starts at 0, 0
	PathData& Path::drawing()
	{
		PathData& data = edit();
		if(data.commands.empty()) data.add(PathCommand::MoveTo, {Point()});
		return data;
	}

	Point Path::currentPoint() const
	{
		return isEmpty() ? Point() : m_data->points.back();
	}

	bool Path::isEmpty() const
	{
		return !m_data || m_data->commands.empty();
	}

	size_t Path::size() const
	{
		return m_data ? m_data->points.size() : 0;
	}

	void Path::moveTo(float x, float y)
	{
		PathData& data = edit();
		data.add(PathCommand::MoveTo, {{x, y}});
		data.start = {x, y};
	}

	void Path::lineTo(float x, float y)
	{
		drawing().add(PathCommand::LineTo, {{x, y}});
	}

	void Path::quadTo(float x1, float y1, float x2, float y2)
	{
		constexpr float third = 1.f / 3.f;
		const Point from = currentPoint();
		cubicTo(2 * third * x1 + third * from.x, 2 * third * y1 + third * from.y, 2 * third * x1 + third * x2, 2 * third * y1 + third * y2,
		        x2, y2);
	}

	void Path::cubicTo(float x1, float y1, float x2, float y2, float x3, float y3)
	{
		drawing().add(PathCommand::CubicTo, {{x1, y1}, {x2, y2}, {x3, y3}});
	}

	// as cubics of at most a quarter turn
	void Path::arcTo(float rx, float ry, float xAxisRotation, bool largeArcFlag, bool sweepFlag, float x, float y)
	{
		const Point from = currentPoint();
		if(rx == 0.f || ry == 0.f || (from.x == x && from.y == y))
		{
			lineTo(x, y);
			return;
		}

		rx = std::abs(rx);
		ry = std::abs(ry);

		// radii too small to reach grow
		const Point half = Transform::rotated(-xAxisRotation, 0, 0).mapPoint((from.x - x) * 0.5f, (from.y - y) * 0.5f);
		const float reach = half.x * half.x / (rx * rx) + half.y * half.y / (ry * ry);
		if(reach > 1.f)
		{
			rx *= std::sqrt(reach);
			ry *= std::sqrt(reach);
		}

		// where the ellipse is a unit circle
		Transform toCircle = Transform::scaled(1.f / rx, 1.f / ry);
		toCircle.rotate(-xAxisRotation);
		const Point p1 = toCircle.mapPoint(from);
		const Point p2 = toCircle.mapPoint(x, y);

		const Point chord = p2 - p1;
		float scale = std::sqrt(std::max(0.f, 1.f / chord.dot(chord) - 0.25f));
		if(sweepFlag == largeArcFlag) scale = -scale;

		const Point center(0.5f * (p1.x + p2.x) - chord.y * scale, 0.5f * (p1.y + p2.y) + chord.x * scale);
		const float start = std::atan2(p1.y - center.y, p1.x - center.x);
		float sweep = std::atan2(p2.y - center.y, p2.x - center.x) - start;
		if(sweep < 0.f && sweepFlag)
			sweep += 2 * kPi;
		else if(sweep > 0.f && !sweepFlag)
			sweep -= 2 * kPi;

		Transform fromCircle = Transform::rotated(xAxisRotation, 0, 0);
		fromCircle.scale(rx, ry);

		const int segments = static_cast<int>(std::ceil(std::abs(sweep / (kPi / 2 + 0.001f))));
		for(int i = 0; i < segments; ++i)
		{
			const float a = start + i * sweep / segments;
			const float b = start + (i + 1) * sweep / segments;
			const float t = 4.f / 3.f * std::tan(0.25f * (b - a));
			const Point end(std::cos(b), std::sin(b));
			const Point c1 = fromCircle.mapPoint(center + Point(std::cos(a) - t * std::sin(a), std::sin(a) + t * std::cos(a)));
			const Point c2 = fromCircle.mapPoint(center + Point(end.x + t * end.y, end.y - t * end.x));
			const Point p = fromCircle.mapPoint(center + end);
			cubicTo(c1.x, c1.y, c2.x, c2.y, p.x, p.y);
		}
	}

	void Path::close()
	{
		if(isEmpty() || m_data->commands.back() == PathCommand::Close) return;

		PathData& data = edit();
		data.add(PathCommand::Close, {data.start});
	}

	// how far the control points of a quarter circle are, in radii
	constexpr float kArc = 0.55228474983079339840f;

	void Path::addEllipse(float cx, float cy, float rx, float ry)
	{
		const float left = cx - rx;
		const float top = cy - ry;
		const float right = cx + rx;
		const float bottom = cy + ry;
		const float ax = rx * kArc;
		const float ay = ry * kArc;

		moveTo(cx, top);
		cubicTo(cx + ax, top, right, cy - ay, right, cy);
		cubicTo(right, cy + ay, cx + ax, bottom, cx, bottom);
		cubicTo(cx - ax, bottom, left, cy + ay, left, cy);
		cubicTo(left, cy - ay, cx - ax, top, cx, top);
		close();
	}

	void Path::addRoundRect(float x, float y, float w, float h, float rx, float ry)
	{
		rx = std::min(rx, w * 0.5f);
		ry = std::min(ry, h * 0.5f);
		if(rx == 0.f && ry == 0.f)
		{
			addRect(x, y, w, h);
			return;
		}

		const float right = x + w;
		const float bottom = y + h;
		const float ax = rx * kArc;
		const float ay = ry * kArc;

		moveTo(x, y + ry);
		cubicTo(x, y + ry - ay, x + rx - ax, y, x + rx, y);
		lineTo(right - rx, y);
		cubicTo(right - rx + ax, y, right, y + ry - ay, right, y + ry);
		lineTo(right, bottom - ry);
		cubicTo(right, bottom - ry + ay, right - rx + ax, bottom, right - rx, bottom);
		lineTo(x + rx, bottom);
		cubicTo(x + rx - ax, bottom, x, bottom - ry + ay, x, bottom - ry);
		lineTo(x, y + ry);
		close();
	}

	void Path::addRect(float x, float y, float w, float h)
	{
		moveTo(x, y);
		lineTo(x + w, y);
		lineTo(x + w, y + h);
		lineTo(x, y + h);
		lineTo(x, y);
		close();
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

	void Path::addPath(const Path& path, const Transform& transform)
	{
		if(path.isEmpty()) return;

		const Path source = path;
		PathData& data = edit();
		data.commands.insert(data.commands.end(), source.m_data->commands.begin(), source.m_data->commands.end());

		for(const Point& p : source.m_data->points)
			data.points.push_back(transform.mapPoint(p));

		data.start = transform.mapPoint(source.m_data->start);
	}

	// Widens low and high by what a cubic curve reaches along one axis between its ends.
	static void addCurve(float p0, float p1, float p2, float p3, float& low, float& high)
	{
		// the curve is within its control points
		if(std::min(p1, p2) >= low && std::max(p1, p2) <= high) return;

		// where the derivative a t^2 + b t + c is 0; without a real root the comparisons below are false
		const float a = p3 - p0 + 3 * (p1 - p2);
		const float b = 2 * (p0 - 2 * p1 + p2);
		const float c = p1 - p0;
		const float root = std::sqrt(b * b - 4 * a * c);
		const float q = -0.5f * (b + (b < 0 ? -root : root));

		for(const float t : {q / a, c / q})
		{
			if(!(t > 0 && t < 1)) continue;

			const float s = 1 - t;
			const float value = s * s * s * p0 + 3 * s * s * t * p1 + 3 * s * t * t * p2 + t * t * t * p3;
			low = std::min(low, value);
			high = std::max(high, value);
		}
	}

	// of what the path draws, not of the control points
	Rect Path::boundingRect() const
	{
		if(isEmpty()) return Rect::Empty;

		const Point* p = m_data->points.data();
		Point from = *p;
		Point low = from;
		Point high = from;

		for(const PathCommand command : m_data->commands)
		{
			const size_t count = pointCount(command);
			const Point to = p[count - 1];
			low = {std::min(low.x, to.x), std::min(low.y, to.y)};
			high = {std::max(high.x, to.x), std::max(high.y, to.y)};

			if(command == PathCommand::CubicTo)
			{
				addCurve(from.x, p[0].x, p[1].x, to.x, low.x, high.x);
				addCurve(from.y, p[0].y, p[1].y, to.y, low.y, high.y);
			}

			from = to;
			p += count;
		}

		return Rect(low.x, low.y, high.x - low.x, high.y - low.y);
	}

	PathIterator::PathIterator(const Path& path) : m_data(path.m_data)
	{
	}

	bool PathIterator::isDone() const
	{
		return !m_data || m_index >= m_data->commands.size();
	}

	PathCommand PathIterator::currentSegment(std::array<Point, 3>& points) const
	{
		const PathCommand command = m_data->commands[m_index];
		std::copy_n(m_data->points.begin() + m_point, pointCount(command), points.begin());
		return command;
	}

	void PathIterator::next()
	{
		m_point += pointCount(m_data->commands[m_index]);
		++m_index;
	}

	using Cubic = std::array<Point, 4>;

	static Point middle(const Point& a, const Point& b)
	{
		return {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
	}

	// how far the control points are from the chord, at most
	static bool isFlat(const Cubic& c)
	{
		constexpr float tolerance = 0.25f;
		const Point chord = c[3] - c[0];
		const float length = std::abs(chord.x) + std::abs(chord.y);

		const auto away = [&](const Point& p)
		{
			const Point d = c[0] - p;
			return length > 1.f ? std::abs(chord.x * d.y - chord.y * d.x) : std::abs(d.x) + std::abs(d.y);
		};

		return away(c[1]) + away(c[2]) < tolerance * std::max(length, 1.f);
	}

	static void flattenCubic(const Cubic& c, int depth, const Path::LineVisitor& visit)
	{
		if(depth == 0 || isFlat(c))
		{
			visit(PathCommand::LineTo, c[3]);
			return;
		}

		const Point center = middle(c[1], c[2]);
		const Point a1 = middle(c[0], c[1]);
		const Point b2 = middle(c[2], c[3]);
		const Point a2 = middle(a1, center);
		const Point b1 = middle(center, b2);
		const Point split = middle(a2, b1);

		flattenCubic({c[0], a1, a2, split}, depth - 1, visit);
		flattenCubic({split, b1, b2, c[3]}, depth - 1, visit);
	}

	void Path::flatten(const LineVisitor& visit) const
	{
		constexpr int maxDepth = 16;
		std::array<Point, 3> points;
		Point current;

		for(PathIterator it(*this); !it.isDone(); it.next())
		{
			const PathCommand command = it.currentSegment(points);
			if(command == PathCommand::CubicTo)
			{
				flattenCubic({current, points[0], points[1], points[2]}, maxDepth, visit);
				current = points[2];
				continue;
			}

			visit(command, points[0]);
			current = points[0];
		}
	}

	static bool parseCoordinates(std::string_view& input, float* values, int count)
	{
		for(int i = 0; i < count; ++i)
		{
			if(!parseNumber(input, values[i])) return false;

			skipOptionalSpacesOrComma(input);
		}

		return true;
	}

	static bool parseArcFlag(std::string_view& input, bool& flag)
	{
		if(input.empty() || (input.front() != '0' && input.front() != '1')) return false;

		flag = input.front() == '1';
		input.remove_prefix(1);
		skipOptionalSpacesOrComma(input);
		return true;
	}

	// Adds the segments of path data to a path, one command's arguments at a time.
	class PathParser
	{
		public:
			explicit PathParser(Path& path) : m_path(path) {}

			bool parse(std::string_view input);

		private:
			bool segment(std::string_view& input, char command);
			bool curve(std::string_view& input, char kind, bool relative);
			bool arc(std::string_view& input, bool relative);

			// the control point of a smooth curve after one of the same kind
			Point reflected(char kind, char smooth) const;

			Path& m_path;
			Point m_start;
			Point m_current;
			Point m_control;
			// upper case
			char m_last = 0;
	};

	bool PathParser::parse(std::string_view input)
	{
		char command = 0;
		skipOptionalSpaces(input);
		while(!input.empty())
		{
			if(IS_ALPHA(input.front()))
			{
				command = input.front();
				input.remove_prefix(1);
				skipOptionalSpaces(input);
			}
			else if(command == 'Z' || command == 'z')
			{
				// a close takes no numbers
				return false;
			}

			if(!m_last && command != 'M' && command != 'm') return false;
			if(!segment(input, command)) return false;

			// more points after a move are lines
			if(command == 'M') command = 'L';
			if(command == 'm') command = 'l';
		}

		return true;
	}

	bool PathParser::segment(std::string_view& input, char command)
	{
		const bool relative = command >= 'a';
		const char kind = relative ? static_cast<char>(command - 'a' + 'A') : command;
		const Point origin = relative ? m_current : Point();
		float v[2];

		switch(kind)
		{
		case 'M':
		case 'L':
			if(!parseCoordinates(input, v, 2)) return false;

			m_current = origin + Point(v[0], v[1]);

			if(kind == 'L')
			{
				m_path.lineTo(m_current.x, m_current.y);
				break;
			}

			m_path.moveTo(m_current.x, m_current.y);
			m_start = m_current;
			break;

		case 'H':
			if(!parseCoordinates(input, v, 1)) return false;

			m_current.x = origin.x + v[0];
			m_path.lineTo(m_current.x, m_current.y);
			break;

		case 'V':
			if(!parseCoordinates(input, v, 1)) return false;

			m_current.y = origin.y + v[0];
			m_path.lineTo(m_current.x, m_current.y);
			break;

		case 'Q':
		case 'T':
		case 'C':
		case 'S':
			if(!curve(input, kind, relative)) return false;
			break;

		case 'A':
			if(!arc(input, relative)) return false;
			break;

		case 'Z':
			m_path.close();
			m_current = m_start;
			break;

		default:
			return false;
		}

		m_last = kind;
		return true;
	}

	Point PathParser::reflected(char kind, char smooth) const
	{
		if(m_last != kind && m_last != smooth) return m_current;

		return {2 * m_current.x - m_control.x, 2 * m_current.y - m_control.y};
	}

	bool PathParser::curve(std::string_view& input, char kind, bool relative)
	{
		const bool quadratic = kind == 'Q' || kind == 'T';
		const bool smooth = kind == 'T' || kind == 'S';
		const int count = quadratic ? 2 : 3;
		const int first = smooth ? 1 : 0;

		float v[6];
		if(!parseCoordinates(input, v + first * 2, (count - first) * 2)) return false;

		Point p[3];
		for(int i = first; i < count; ++i)
			p[i] = (relative ? m_current : Point()) + Point(v[i * 2], v[i * 2 + 1]);

		if(smooth) p[0] = quadratic ? reflected('Q', 'T') : reflected('C', 'S');

		if(quadratic)
			m_path.quadTo(p[0].x, p[0].y, p[1].x, p[1].y);
		else
			m_path.cubicTo(p[0].x, p[0].y, p[1].x, p[1].y, p[2].x, p[2].y);

		m_control = p[count - 2];
		m_current = p[count - 1];
		return true;
	}

	bool PathParser::arc(std::string_view& input, bool relative)
	{
		float v[3];
		float end[2];
		bool large = false;
		bool sweep = false;
		if(!parseCoordinates(input, v, 3) || !parseArcFlag(input, large) || !parseArcFlag(input, sweep) || !parseCoordinates(input, end, 2))
			return false;

		m_current = (relative ? m_current : Point()) + Point(end[0], end[1]);
		m_path.arcTo(v[0], v[1], v[2], large, sweep, m_current.x, m_current.y);
		return true;
	}

	bool Path::parse(const char* data, size_t length)
	{
		reset();
		edit();
		return PathParser(*this).parse({data, length});
	}

	void appendPath(const Path& path, std::vector<uint8_t>& verbs, std::vector<float>& points)
	{
		std::array<Point, 3> p;
		for(PathIterator it(path); !it.isDone(); it.next())
		{
			const PathCommand command = it.currentSegment(p);
			verbs.push_back(static_cast<uint8_t>(command));
			if(command == PathCommand::Close) continue;

			for(size_t i = 0; i < pointCount(command); ++i)
				points.insert(points.end(), {p[i].x, p[i].y});
		}
	}

	bool parsePath(const std::string& data, std::vector<uint8_t>& verbs, std::vector<float>& points)
	{
		Path path;
		const bool parsed = path.parse(data.data(), data.size());
		appendPath(path, verbs, points);
		return parsed;
	}

} // namespace yurba::svg
