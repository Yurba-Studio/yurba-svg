#ifndef YURBA_SVG_IMAGEFILE_H
#define YURBA_SVG_IMAGEFILE_H

#include <yurba/svg/svg.h>

#include <string>
#include <string_view>

namespace yurba::svg
{

	// null for what Windows can't decode
	Bitmap decodeBase64Image(std::string_view text);
	bool writePng(const Bitmap& bitmap, const std::string& filename);

} // namespace yurba::svg

#endif // YURBA_SVG_IMAGEFILE_H
