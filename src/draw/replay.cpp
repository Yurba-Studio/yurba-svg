#include <yurba/svg/draw.h>

#include "filter.h"
#include "shapes.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace yurba::svg
{

	using record::Command;
	using record::List;
	using record::Paint;
	using ImagePtr = std::shared_ptr<draw::image>;

	namespace
	{
		// a group with more pixels is drawn smaller and stretched
		constexpr float kMaxGroupPixels = 16.0f * 1024 * 1024;
		constexpr float kMaxGroupSide = 8192;
		constexpr float kMaxTileSide = 2048;
		// a larger group is drawn at every repaint, only what shows of it
		constexpr float kMaxKeptGroupPixels = 4.0f * 1024 * 1024;
		// larger tiles are drawn anew each time
		constexpr uint32_t kMaxKeptTilePixels = 512 * 512;

		draw::rect intersection(const draw::rect& a, const draw::rect& b)
		{
			return {std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom)};
		}

		draw::rect rectOf(const float (&r)[4])
		{
			return {r[0], r[1], r[0] + r[2], r[1] + r[3]};
		}

		float scaleX(const draw::matrix& m)
		{
			return std::hypot(m.m11, m.m12);
		}

		float scaleY(const draw::matrix& m)
		{
			return std::hypot(m.m21, m.m22);
		}

		bool isEffect(const Command& command)
		{
			return command.type == Command::ApplyMask || command.type == Command::ApplyFilter;
		}

		struct CachedTile
		{
				uint64_t generation = 0;
				uint32_t width = 0;
				uint32_t height = 0;
				draw::bitmap_ptr bitmap;
		};

		// A group drawn for the second time with the same placement is kept as a bitmap.
		struct CachedGroup
		{
				uint64_t generation = 0;
				draw::matrix placement;
				draw::bitmap_ptr bitmap;
		};

		bool same(const draw::matrix& a, const draw::matrix& b)
		{
			return a.m11 == b.m11 && a.m12 == b.m12 && a.m21 == b.m21 && a.m22 == b.m22 && a.dx == b.dx && a.dy == b.dy;
		}

		class Replay
		{
			public:
				// visible: what of the target can show, in its pixels
				Replay(draw::context& context, const draw::matrix& base, const draw::rect& visible)
					: m_context(context), m_base(base), m_visible(visible)
				{
				}

				void run(const List& list);

				// for a list of its own, not a part drawn into an image
				void keepGroups() { m_keeps = true; }

				void clipRect(const draw::matrix& m, const draw::rect& r);

				void popAll() { popTo(0); }

			private:
				void popTo(size_t size);
				void clipAll();
				void clipShape(const Command& command);

				void shape(const Command& command);
				void image(const Command& command);
				bool pattern(const Paint& paint, const draw::matrix& m, draw::paint& out);

				void group(const Command& command);
				bool clippedGroup(const Command& command);
				void effectGroup(const Command& command);
				bool keptGroup(const Command& command);
				ImagePtr rendered(const List& list, uint32_t width, uint32_t height);

				draw::context& m_context;
				const draw::matrix m_base;
				const draw::rect m_visible;
				// what was pushed and not popped: true a layer, false a clip
				std::vector<bool> m_pushed;
				bool m_keeps = false;
		};

		void Replay::popTo(size_t size)
		{
			while(m_pushed.size() > size)
			{
				if(m_pushed.back())
					m_context.pop_layer();
				else
					m_context.pop_clip();

				m_pushed.pop_back();
			}
		}

		void Replay::clipAll()
		{
			m_context.set_transform({});
			m_context.push_clip({0, 0, 0, 0}, true);
			m_pushed.push_back(false);
		}

		void Replay::clipRect(const draw::matrix& m, const draw::rect& r)
		{
			if(!(r.right > r.left) || !(r.bottom > r.top))
			{
				clipAll();
				return;
			}

			m_context.set_transform(m);
			if(m.axis_aligned())
			{
				m_context.push_clip(r);
				m_pushed.push_back(false);
				return;
			}

			const draw::path box = draw::path::from_rect(r);

			draw::layer layer;
			layer.mask = &box;

			m_context.push_layer(layer);
			m_pushed.push_back(true);
		}

		void Replay::clipShape(const Command& command)
		{
			const Shape& shape = shapeOf(command);
			const draw::matrix m = matrixOf(command.matrix) * m_base;

			// icons are often clipped to their own box: a clip, not a layer with its texture
			if(shape.isRect && m.axis_aligned())
			{
				clipRect(m, shape.rect);
				return;
			}

			draw::layer layer;
			layer.mask = &shape.path;

			m_context.set_transform(m);
			m_context.push_layer(layer);
			m_pushed.push_back(true);
		}

		void Replay::run(const List& list)
		{
			const size_t floor = m_pushed.size();
			std::vector<size_t> saves;

			for(const Command& command : list.commands)
			{
				switch(command.type)
				{
				case Command::Fill:
				case Command::Stroke:
					shape(command);
					break;

				case Command::DrawImage:
					image(command);
					break;

				case Command::ClipPath:
					clipShape(command);
					break;

				case Command::ClipRect:
					clipRect(matrixOf(command.matrix) * m_base, rectOf(command.rect));
					break;

				case Command::Group:
					group(command);
					break;

				case Command::Save:
					saves.push_back(m_pushed.size());
					break;

				case Command::Restore:
					if(saves.empty()) break;

					popTo(std::max(saves.back(), floor));
					saves.pop_back();
					break;

				case Command::ApplyMask:
				case Command::ApplyFilter:
					// effectGroup() applies them to the whole list
					break;
				}
			}

			popTo(floor);
		}

		void Replay::shape(const Command& command)
		{
			if(!command.paint) return;

			const bool stroke = command.type == Command::Stroke;
			if(stroke && !(command.width > 0)) return;

			const draw::matrix m = matrixOf(command.matrix) * m_base;
			draw::paint paint;
			const bool painted = command.paint->type == Paint::Pattern ? pattern(*command.paint, m, paint) : paintOf(*command.paint, paint);
			if(!painted) return;

			const Shape& shape = shapeOf(command);

			m_context.set_transform(m);
			if(stroke)
				m_context.stroke_path(shape.path, paint, command.width, &shape.stroke);
			else
				m_context.fill_path(shape.path, paint);
		}

		void Replay::image(const Command& command)
		{
			const draw::bitmap_ptr bitmap = command.image ? bitmapOf(m_context, *command.image) : nullptr;
			const float* source = command.source;

			if(!bitmap || !(source[2] > 0) || !(source[3] > 0)) return;

			const draw::matrix m = matrixOf(command.matrix) * m_base;
			const bool smaller = scaleX(m) * command.rect[2] < source[2] * 0.75f || scaleY(m) * command.rect[3] < source[3] * 0.75f;
			const draw::interpolation filter = smaller ? draw::interpolation::high_quality_cubic : draw::interpolation::linear;

			const draw::rect part = rectOf(command.source);
			m_context.set_transform(m);
			m_context.draw_bitmap(*bitmap, rectOf(command.rect), 1, filter, &part);
		}

		// the tile drawn at the size it shows at; m takes the shape to pixels
		bool Replay::pattern(const Paint& paint, const draw::matrix& m, draw::paint& out)
		{
			const float w = paint.values[0];
			const float h = paint.values[1];
			if(!paint.tile || !(w > 0) || !(h > 0)) return false;

			const draw::matrix placed = matrixOf(paint.matrix);
			const draw::matrix shown = placed * m;
			const uint32_t width = static_cast<uint32_t>(std::clamp(std::ceil(w * scaleX(shown) - 0.01f), 1.0f, kMaxTileSide));
			const uint32_t height = static_cast<uint32_t>(std::clamp(std::ceil(h * scaleY(shown) - 0.01f), 1.0f, kMaxTileSide));

			auto tile = std::static_pointer_cast<CachedTile>(cached(paint.cache));
			if(!tile || tile->generation != m_context.generation() || tile->width != width || tile->height != height)
			{
				tile = std::make_shared<CachedTile>();
				tile->generation = m_context.generation();
				tile->width = width;
				tile->height = height;
				tile->bitmap =
					m_context.create_drawn_bitmap(width, height,
				                                  [&](draw::context& context)
				                                  {
													  const draw::rect all = {0, 0, static_cast<float>(width), static_cast<float>(height)};
													  Replay(context, draw::matrix::scale(width / w, height / h), all).run(*paint.tile);
												  });

				if(width * height <= kMaxKeptTilePixels) setCached(paint.cache, tile);
			}

			if(!tile->bitmap) return false;

			out.kind = draw::paint::pattern;
			out.pattern_bitmap = tile->bitmap;
			out.extend_x = out.extend_y = draw::extend::wrap;
			out.opacity = paint.opacity;
			out.transform = draw::matrix::scale(w / width, h / height) * placed;
			return true;
		}

		void Replay::group(const Command& command)
		{
			if(!command.group || !(command.opacity > 0)) return;
			if(clippedGroup(command) || keptGroup(command)) return;

			effectGroup(command);
		}

		// The commands that clip as the mask does, when it is one opaque shape (white, if its luminance counts). Design
		// tools wrap icons in such masks.
		bool clipsOf(const Command& mask, std::vector<const Command*>& clips)
		{
			const size_t floor = clips.size();
			std::vector<size_t> saves;
			size_t end = 0;
			const Command* filled = nullptr;

			for(const Command& command : mask.group->commands)
			{
				switch(command.type)
				{
				case Command::Save:
					saves.push_back(clips.size());
					break;

				case Command::Restore:
					if(!saves.empty() && !filled) clips.resize(std::max(saves.back(), floor));
					if(!saves.empty()) saves.pop_back();
					break;

				case Command::ClipRect:
				case Command::ClipPath:
					if(!filled) clips.push_back(&command);
					break;

				case Command::Fill:
				{
					if(filled || !command.paint || command.paint->type != Paint::Color) return false;

					const float* color = command.paint->color;
					if(color[3] < 1 || (mask.luminance && (color[0] < 1 || color[1] < 1 || color[2] < 1))) return false;

					filled = &command;
					clips.push_back(filled);
					end = clips.size();
					break;
				}

				default:
					return false;
				}
			}

			return filled && clips.size() == end;
		}

		// false: the group needs an image of its own
		bool Replay::clippedGroup(const Command& command)
		{
			std::vector<const Command*> clips;
			for(const Command& c : command.group->commands)
			{
				if(!isEffect(c)) continue;
				if(c.type == Command::ApplyFilter || !c.group || !clipsOf(c, clips)) return false;
			}

			const size_t before = m_pushed.size();
			if(command.opacity < 1)
			{
				draw::layer layer;
				layer.opacity = command.opacity;

				m_context.set_transform({});
				m_context.push_layer(layer);
				m_pushed.push_back(true);
			}

			for(const Command* clip : clips)
			{
				if(clip->type == Command::ClipRect)
					clipRect(matrixOf(clip->matrix) * m_base, rectOf(clip->rect));
				else
					clipShape(*clip);
			}

			run(*command.group);
			popTo(before);
			return true;
		}

		// false: not kept, or drawn with this placement for the first time
		bool Replay::keptGroup(const Command& command)
		{
			const draw::rect area = m_base.bounds(rectOf(command.rect));
			const float left = std::floor(area.left);
			const float top = std::floor(area.top);
			const float w = std::ceil(area.right) - left;
			const float h = std::ceil(area.bottom) - top;
			if(!m_keeps || !(w > 0) || !(h > 0) || w > kMaxGroupSide || h > kMaxGroupSide || w * h > kMaxKeptGroupPixels) return false;

			const draw::matrix placement = m_base * draw::matrix::translation(-left, -top);
			auto kept = std::static_pointer_cast<CachedGroup>(cached(command.cache));
			const bool known = kept && kept->generation == m_context.generation() && same(kept->placement, placement);
			if(!known || !kept->bitmap)
			{
				auto made = std::make_shared<CachedGroup>();
				made->generation = m_context.generation();
				made->placement = placement;

				if(known)
				{
					const draw::rect all = {0, 0, w, h};
					made->bitmap =
						m_context.create_drawn_bitmap(static_cast<uint32_t>(w), static_cast<uint32_t>(h), [&](draw::context& context)
					                                  { Replay(context, placement, all).effectGroup(command); });
				}

				setCached(command.cache, made);
				kept = made;
			}

			if(!kept->bitmap) return false;

			m_context.set_transform(draw::matrix::translation(left, top));
			m_context.draw_bitmap(*kept->bitmap, {0, 0, w, h}, 1, draw::interpolation::nearest);
			return true;
		}

		void Replay::effectGroup(const Command& command)
		{
			// a filter's pixels take from around what shows
			draw::rect needed = m_visible;
			for(const Command& c : command.group->commands)
			{
				if(c.type != Command::ApplyFilter || !c.filter) continue;

				const float x = c.filter->reach[0] * scaleX(m_base);
				const float y = c.filter->reach[1] * scaleY(m_base);
				needed = {needed.left - x, needed.top - y, needed.right + x, needed.bottom + y};
			}

			const draw::rect area = intersection(m_base.bounds(rectOf(command.rect)), needed);
			if(!(area.right > area.left) || !(area.bottom > area.top)) return;

			const float left = std::floor(area.left);
			const float top = std::floor(area.top);
			const float w = std::ceil(area.right) - left;
			const float h = std::ceil(area.bottom) - top;
			const float scale = std::min({1.0f, std::sqrt(kMaxGroupPixels / (w * h)), kMaxGroupSide / w, kMaxGroupSide / h});

			const draw::matrix toImage = draw::matrix::translation(-left, -top) * draw::matrix::scale(scale, scale);
			const uint32_t width = static_cast<uint32_t>(std::ceil(w * scale));
			const uint32_t height = static_cast<uint32_t>(std::ceil(h * scale));
			const draw::rect all = {0, 0, static_cast<float>(width), static_cast<float>(height)};

			ImagePtr image = Replay(m_context, m_base * toImage, all).rendered(*command.group, width, height);
			if(image && command.opacity < 1)
			{
				draw::effect_ptr faded = m_context.create_effect(draw::effect::kind::opacity);
				if(!faded) return;

				faded->set_input(0, image.get());
				faded->set_opacity(command.opacity);
				image = faded;
			}

			if(!image) return;

			const bool exact = scale == 1;
			m_context.set_transform(draw::matrix::scale(1 / scale, 1 / scale) * draw::matrix::translation(left, top));
			m_context.draw_image(*image, nullptr, &all, exact ? draw::interpolation::nearest : draw::interpolation::linear);
		}

		// the list with its masks and filters as an image of the target's size
		ImagePtr Replay::rendered(const List& list, uint32_t width, uint32_t height)
		{
			ImagePtr image =
				m_context.create_drawn_bitmap(width, height, [&](draw::context& context) { Replay(context, m_base, m_visible).run(list); });

			for(const Command& command : list.commands)
			{
				if(!image) return nullptr;

				if(command.type == Command::ApplyFilter && command.filter)
					image = filteredImage(m_context, image, *command.filter, scaleX(m_base), scaleY(m_base), width, height);

				if(command.type == Command::ApplyMask && command.group)
				{
					ImagePtr mask = rendered(*command.group, width, height);
					if(command.luminance) mask = luminanceImage(m_context, mask);

					draw::effect_ptr masked = mask ? m_context.create_effect(draw::effect::kind::alpha_mask) : nullptr;
					if(!masked) return nullptr;

					masked->set_input(0, image.get());
					masked->set_input(1, mask.get());
					image = masked;
				}
			}

			return image;
		}
	} // namespace

	bool isDrawable(const List& list)
	{
		return !list.commands.empty() && list.points <= kMaxDrawnPoints && list.count <= kMaxDrawnCommands;
	}

	void drawList(draw::context& context, const List& list, const draw::matrix& toTarget, float width, float height)
	{
		// the shapes may reach past the document's size
		const draw::rect all = {0, 0, width, height};
		Replay replay(context, toTarget, toTarget.bounds(all));
		replay.keepGroups();
		replay.clipRect(toTarget, all);
		replay.run(list);
		replay.popAll();
	}

} // namespace yurba::svg
