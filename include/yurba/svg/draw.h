#ifndef YURBA_SVG_DRAW_H
#define YURBA_SVG_DRAW_H

#include <yurba/display/draw.h>
#include <yurba/svg/svg.h>

// Drawing a recording with YurbaDisplay: the target yurba-svg-draw.
namespace yurba::svg
{

	// Not empty, and small enough to draw at every repaint.
	constexpr size_t kMaxDrawnCommands = 4000;
	constexpr size_t kMaxDrawnPoints = 60000;
	bool isDrawable(const record::List& list);

	// Draws within 0, 0, width, height of document units, which toTarget takes to the context's pixels. Call it between
	// begin_draw() and end_draw(); a list may be drawn by several threads at once.
	void drawList(display::draw::context& context, const record::List& list, const display::draw::matrix& toTarget, float width,
	              float height);

	// The document drawn in software. -1 for a side that follows the other one; both -1: the document's own size.
	Bitmap renderToBitmap(const Document& document, int width = -1, int height = -1);

} // namespace yurba::svg

#endif // YURBA_SVG_DRAW_H
