#ifndef YURBA_SVG_DRAW_FILTER_H
#define YURBA_SVG_DRAW_FILTER_H

#include <yurba/display/draw.h>
#include <yurba/svg/record.h>

#include <memory>

namespace yurba::svg
{

	// source, width x height pixels from 0, 0, through the filter; scaleX and scaleY take its lengths to pixels.
	// Null when a step can't be made.
	std::shared_ptr<display::draw::image> filteredImage(display::draw::context& context, std::shared_ptr<display::draw::image> source,
	                                                    const record::Filter& filter, float scaleX, float scaleY, uint32_t width,
	                                                    uint32_t height);

	// the image's alpha times its luminance
	std::shared_ptr<display::draw::image> luminanceImage(display::draw::context& context,
	                                                     const std::shared_ptr<display::draw::image>& image);

} // namespace yurba::svg

#endif // YURBA_SVG_DRAW_FILTER_H
