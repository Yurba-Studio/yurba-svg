#include "shapes.h"

#include <algorithm>
#include <mutex>
#include <vector>

namespace yurba::svg
{

	using record::Command;
	using record::Paint;

	namespace
	{
		// a list's cache fields are shared by the threads that draw it
		std::mutex g_cacheLock;

		// M x y and three or four lines along the axes, closed or not: what <rect> without rounded corners gives
		bool rectOf(const Command& command, draw::rect& out)
		{
			const size_t count = command.points.size() / 2;
			if(count < 4 || count > 5 || command.verbs.empty() || command.verbs[0] != 0) return false;

			size_t lines = 0;
			for(size_t i = 1; i < command.verbs.size(); ++i)
			{
				if(command.verbs[i] == 1)
					++lines;
				else if(command.verbs[i] != 3 || i + 1 != command.verbs.size())
					return false;
			}

			if(lines + 1 != count) return false;

			const float* p = command.points.data();
			if(count == 5 && (p[8] != p[0] || p[9] != p[1])) return false;

			// each side changes one coordinate, and the two kinds alternate
			const bool firstAlongX = p[1] == p[3];
			for(size_t i = 0; i < 4; ++i)
			{
				const float* a = p + i * 2;
				const float* b = p + ((i + 1) % 4) * 2;
				const bool alongX = (i % 2 == 0) == firstAlongX;
				if(alongX ? a[1] != b[1] : a[0] != b[0]) return false;
			}

			out = {std::min(p[0], p[4]), std::min(p[1], p[5]), std::max(p[0], p[4]), std::max(p[1], p[5])};
			return true;
		}

		draw::path makePath(const Command& command)
		{
			draw::path path;
			path.set_fill_rule(command.rule ? draw::fill_rule::even_odd : draw::fill_rule::nonzero);

			const float* p = command.points.data();
			const float* end = p + command.points.size();
			bool open = false;
			draw::point start;

			// after a close the next segment starts a subpath at the closed one's start
			auto begin = [&]
			{
				if(open) return;

				path.move_to(start);
				open = true;
			};

			for(uint8_t verb : command.verbs)
			{
				switch(verb)
				{
				case 0:
					if(p + 2 > end) break;

					open = false;
					start = {p[0], p[1]};
					begin();
					p += 2;
					break;

				case 1:
					if(p + 2 > end) break;

					begin();
					path.line_to({p[0], p[1]});
					p += 2;
					break;

				case 2:
					if(p + 6 > end) break;

					begin();
					path.cubic_to({p[0], p[1]}, {p[2], p[3]}, {p[4], p[5]});
					p += 6;
					break;

				default:
					if(open) path.close();
					open = false;
					break;
				}
			}

			return path;
		}

		draw::stroke makeStroke(const Command& command)
		{
			draw::stroke stroke;
			stroke.start = command.cap == 1 ? draw::cap::round : command.cap == 2 ? draw::cap::square : draw::cap::flat;
			stroke.end = stroke.dash_cap = stroke.start;

			// SVG's miter join becomes a bevel past the limit
			stroke.line_join = command.join == 1 ? draw::join::round : command.join == 2 ? draw::join::bevel : draw::join::miter_or_bevel;
			stroke.miter_limit = std::max(command.miter, 1.0f);

			// dashes are counted in stroke widths
			if(command.width <= 0) return stroke;

			float sum = 0;
			for(float dash : command.dashes)
			{
				stroke.dashes.push_back(std::max(dash, 0.0f) / command.width);
				sum += stroke.dashes.back();
			}

			if(sum <= 0) stroke.dashes.clear();
			if(stroke.dashes.empty()) return stroke;

			// an odd list is used twice, as SVG says
			const std::vector<float> dashes = stroke.dashes;
			if(dashes.size() % 2 == 1) stroke.dashes.insert(stroke.dashes.end(), dashes.begin(), dashes.end());

			stroke.dash_offset = command.dashOffset / command.width;
			return stroke;
		}

		draw::color stopColor(const Paint& paint, size_t index)
		{
			const float* stop = paint.stops.data() + index * 5;
			return {stop[1], stop[2], stop[3], stop[4]};
		}

		struct CachedBitmap
		{
				uint64_t generation = 0;
				draw::bitmap_ptr bitmap;
		};
	} // namespace

	std::shared_ptr<void> cached(const std::shared_ptr<void>& field)
	{
		std::lock_guard lock(g_cacheLock);
		return field;
	}

	void setCached(std::shared_ptr<void>& field, std::shared_ptr<void> value)
	{
		std::lock_guard lock(g_cacheLock);
		field.swap(value);
	}

	const Shape& shapeOf(const Command& command)
	{
		std::lock_guard lock(g_cacheLock);
		if(!command.cache)
		{
			auto shape = std::make_shared<Shape>();
			shape->path = makePath(command);
			if(command.type == Command::Stroke) shape->stroke = makeStroke(command);
			if(command.type != Command::Stroke) shape->isRect = rectOf(command, shape->rect);

			command.cache = shape;
		}

		return *static_cast<const Shape*>(command.cache.get());
	}

	bool paintOf(const Paint& paint, draw::paint& out)
	{
		if(paint.type == Paint::Color)
		{
			out = draw::paint::of({paint.color[0], paint.color[1], paint.color[2], paint.color[3]});
			return true;
		}

		const size_t count = paint.stops.size() / 5;
		if(count == 0) return false;

		// one stop, or no extent: the last stop's color
		const float* v = paint.values;
		const bool linear = paint.type == Paint::Linear;
		const bool flat = count == 1 || (linear ? v[0] == v[2] && v[1] == v[3] : v[2] <= 0);
		if(flat)
		{
			out = draw::paint::of(stopColor(paint, count - 1));
			return true;
		}

		out.stops.resize(count);
		float last = 0;
		for(size_t i = 0; i < count; ++i)
		{
			last = std::clamp(paint.stops[i * 5], last, 1.0f);
			out.stops[i].offset = last;
			out.stops[i].c = stopColor(paint, i);
		}

		out.spread = paint.spread == 1 ? draw::extend::mirror : paint.spread == 2 ? draw::extend::wrap : draw::extend::clamp;
		out.transform = matrixOf(paint.matrix);

		if(linear)
		{
			out.kind = draw::paint::linear;
			out.start = {v[0], v[1]};
			out.end = {v[2], v[3]};
			return true;
		}

		out.kind = draw::paint::radial;
		out.center = {v[0], v[1]};
		out.origin_offset = {v[3] - v[0], v[4] - v[1]};
		out.rx = out.ry = v[2];
		return true;
	}

	draw::bitmap_ptr bitmapOf(draw::context& context, const record::Image& image)
	{
		if(!image.pixels || image.width <= 0 || image.height <= 0) return nullptr;

		const auto kept = std::static_pointer_cast<CachedBitmap>(cached(image.cache));
		if(kept && kept->generation == context.generation()) return kept->bitmap;

		auto made = std::make_shared<CachedBitmap>();
		made->generation = context.generation();
		made->bitmap = context.create_bitmap(static_cast<uint32_t>(image.width), static_cast<uint32_t>(image.height), {}, image.pixels,
		                                     static_cast<uint32_t>(image.stride));

		setCached(image.cache, made);
		return made->bitmap;
	}

} // namespace yurba::svg
