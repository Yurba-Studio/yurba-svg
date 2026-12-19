#ifndef YURBA_SVG_RECORD_H
#define YURBA_SVG_RECORD_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// A document as drawing commands, for a renderer of your own. yurba/svg/draw.h draws them with YurbaDisplay.
namespace yurba::svg::record
{

	struct List;

	struct Paint
	{
			enum Type : uint8_t
			{
				Color,
				Linear,
				Radial,
				Pattern
			};

			Type type = Color;
			uint8_t spread = 0;                   // 0 pad, 1 reflect, 2 repeat
			float color[4] = {0, 0, 0, 1};        // r g b a, not premultiplied
			float values[5] = {0, 0, 0, 0, 0};    // linear: x1 y1 x2 y2; radial: cx cy r fx fy; pattern: w h of a tile
			float matrix[6] = {1, 0, 0, 1, 0, 0}; // of the gradient or the tile, applied inside the command's
			std::vector<float> stops;             // offset r g b a per stop
			std::shared_ptr<const List> tile;     // Pattern: drawn within 0, 0, w, h and repeated
			float opacity = 1;                    // Pattern
			mutable std::shared_ptr<void> cache;  // free for the renderer to use
	};

	// Premultiplied ARGB pixels.
	struct Image
	{
			int width = 0;
			int height = 0;
			int stride = 0;
			const uint8_t* pixels = nullptr;
			std::shared_ptr<const void> owner;
			mutable std::shared_ptr<void> cache; // free for the renderer to use
	};

	// An SVG filter's steps, each an image of the group's size made from earlier ones. The last one is the result;
	// without steps the group stays as it is.
	struct Filter
	{
			enum Input : int32_t
			{
				Source = -1,
				SourceAlpha = -2
			};

			struct Step
			{
					enum Type : uint8_t
					{
						Blur,       // standard deviations x y
						Offset,     // dx dy
						Flood,      // r g b a, sRGB, not premultiplied
						Table,      // what each of 256 values of a straight r, g, b and a becomes: 1024 values
						Matrix,     // 4 rows of 5, for straight colors
						Morphology, // rx ry; mode 1 dilates, 0 erodes
						Composite,  // inputs: in, in2; mode: CompositeMode; Arithmetic: k1 k2 k3 k4
						Blend,      // inputs: in, in2; mode: BlendMode
						Merge       // each input over the ones before it
					};

					enum CompositeMode : uint8_t
					{
						Over,
						In,
						Out,
						Atop,
						Xor,
						Lighter,
						Arithmetic
					};

					enum BlendMode : uint8_t
					{
						Multiply,
						Screen,
						Darken,
						Lighten
					};

					Type type = Flood;
					uint8_t mode = 0;
					bool linear = false;         // works in linearRGB; inputs are converted to it, the result is in it
					std::vector<int32_t> inputs; // indexes of earlier steps, or Input
					std::vector<float> values;   // lengths in document units
			};

			std::vector<Step> steps;
			float reach[2] = {0, 0}; // how far a pixel reads its neighbours
	};

	struct Command
	{
			enum Type : uint8_t
			{
				Fill,
				Stroke,
				ClipPath,
				ClipRect,
				Save,
				Restore,
				Group,       // the group drawn into a layer, then with opacity
				DrawImage,   // the part `source` of the image into rect
				ApplyMask,   // what the list drew so far times the alpha of the group, luminance: of its luminance too
				ApplyFilter, // what the list drew so far through the filter
			};

			Type type = Fill;
			uint8_t rule = 0;                     // 0 nonzero, 1 evenodd
			uint8_t cap = 0;                      // 0 butt, 1 round, 2 square
			uint8_t join = 0;                     // 0 miter, 1 round, 2 bevel
			bool luminance = false;               // ApplyMask
			float matrix[6] = {1, 0, 0, 1, 0, 0}; // a b c d e f
			std::vector<uint8_t> verbs;           // 0 move (1 point), 1 line (1), 2 cubic (3), 3 close (0)
			std::vector<float> points;            // x y of each point
			float rect[4] = {0, 0, 0, 0};         // ClipRect, DrawImage: x y w h; Group: where it shows, in document units
			float source[4] = {0, 0, 0, 0};       // DrawImage: x y w h in image pixels
			std::shared_ptr<const Paint> paint;
			float width = 1;
			float miter = 4;
			float dashOffset = 0;
			std::vector<float> dashes;
			std::shared_ptr<const List> group;
			float opacity = 1;
			std::shared_ptr<const Image> image;
			std::shared_ptr<const Filter> filter;
			mutable std::shared_ptr<void> cache; // free for the renderer to use
	};

	// Masks and filters come after a list's drawing commands.
	struct List
	{
			std::vector<Command> commands;
			size_t points = 0; // points in all paths, groups and tiles included
			size_t count = 0;  // commands, groups and tiles included
	};

	// A list as bytes for another process. parse() gives null for bytes that aren't a list or one over the limits.
	std::string serialize(const List& list);
	std::shared_ptr<const List> parse(const void* data, size_t size, size_t maxCommands, size_t maxPoints);

} // namespace yurba::svg::record

#endif // YURBA_SVG_RECORD_H
