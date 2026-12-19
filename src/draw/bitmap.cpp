#include <yurba/svg/draw.h>

#include <cmath>

namespace yurba::svg
{

	Bitmap renderToBitmap(const Document& document, int width, int height)
	{
		const float w = document.width();
		const float h = document.height();
		if(!(w > 0) || !(h > 0)) return Bitmap();

		if(width <= 0 && height <= 0)
		{
			width = static_cast<int>(std::ceil(w));
			height = static_cast<int>(std::ceil(h));
		}
		else if(height <= 0)
		{
			height = static_cast<int>(std::ceil(width * h / w));
		}
		else if(width <= 0)
		{
			width = static_cast<int>(std::ceil(height * w / h));
		}

		Bitmap bitmap(width, height);
		if(bitmap.isNull()) return bitmap;

		// a recording of its own: what one keeps belongs to the device it was drawn on
		const auto list = document.record();
		const auto draw = [&](display::draw::context& context)
		{
			drawList(context, *list, display::draw::matrix::scale(width / w, height / h), w, h);
		};

		auto* pixels = reinterpret_cast<uint32_t*>(bitmap.data());
		return display::draw::device::software_device().paint_pixels(pixels, width, height, draw) ? bitmap : Bitmap();
	}

} // namespace yurba::svg
