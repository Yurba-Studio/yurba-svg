#ifndef YURBA_SVG_DRAW_SHAPES_H
#define YURBA_SVG_DRAW_SHAPES_H

#include <yurba/display/draw.h>
#include <yurba/svg/record.h>

namespace yurba::svg
{

	namespace draw = display::draw;

	// A command's path, made once for every context and thread.
	struct Shape
	{
			draw::path path;
			draw::stroke stroke;
			// the path is this rectangle, its sides along the axes
			bool isRect = false;
			draw::rect rect;
	};

	const Shape& shapeOf(const record::Command& command);

	// a color or a gradient; false when there is nothing to paint
	bool paintOf(const record::Paint& paint, draw::paint& out);

	// null when it can't be made
	draw::bitmap_ptr bitmapOf(draw::context& context, const record::Image& image);

	inline draw::matrix matrixOf(const float (&m)[6])
	{
		return {m[0], m[1], m[2], m[3], m[4], m[5]};
	}

	// What a renderer keeps in a cache field, of one generation of the drawing device.
	std::shared_ptr<void> cached(const std::shared_ptr<void>& field);
	void setCached(std::shared_ptr<void>& field, std::shared_ptr<void> value);

} // namespace yurba::svg

#endif // YURBA_SVG_DRAW_SHAPES_H
