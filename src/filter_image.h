#ifndef YURBA_SVG_FILTERIMAGE_H
#define YURBA_SVG_FILTERIMAGE_H

#include <yurba/svg/record.h>

#include <cstdint>
#include <vector>

namespace yurba::svg
{

	// premultiplied ARGB, no row padding
	struct FilterImage
	{
			int width = 0;
			int height = 0;
			std::vector<uint32_t> pixels;
			bool linear = false;

			FilterImage() = default;

			FilterImage(int w, int h) : width(w), height(h), pixels(static_cast<size_t>(w) * h, 0) {}
	};

	// The filter's result on source, its lengths in pixels.
	FilterImage runFilter(const record::Filter& filter, const FilterImage& source);

} // namespace yurba::svg

#endif // YURBA_SVG_FILTERIMAGE_H
