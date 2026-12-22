#include <yurba/svg/record.h>

#include <cmath>
#include <cstring>
#include <map>

namespace yurba::svg::record
{

	namespace
	{
		constexpr int kMaxDepth = 128;
		constexpr int kMaxImageSide = 1 << 15;

		class Writer
		{
			public:
				template<typename T>
				void value(const T& v)
				{
					raw(&v, sizeof(v));
				}

				void raw(const void* data, size_t size) { m_bytes.append(static_cast<const char*>(data), size); }

				template<typename T>
				void list(const std::vector<T>& v)
				{
					value(static_cast<uint32_t>(v.size()));
					raw(v.data(), v.size() * sizeof(T));
				}

				void commands(const List& list);

				std::string take() { return std::move(m_bytes); }

			private:
				void command(const Command& command);
				void paint(const Paint& paint);
				void image(const Image& image);
				void filter(const Filter& filter);

				std::string m_bytes;
				// an image used again is its number
				std::map<const Image*, uint32_t> m_images;
		};

		void Writer::commands(const List& list)
		{
			value(static_cast<uint32_t>(list.commands.size()));
			for(const Command& c : list.commands)
				command(c);
		}

		void Writer::command(const Command& c)
		{
			value(c.type);

			switch(c.type)
			{
			case Command::Save:
			case Command::Restore:
				break;

			case Command::Group:
				value(c.rect);
				value(c.opacity);
				commands(c.group ? *c.group : List());
				break;

			case Command::ApplyMask:
				value(c.luminance);
				commands(c.group ? *c.group : List());
				break;

			case Command::ApplyFilter:
				filter(c.filter ? *c.filter : Filter());
				break;

			case Command::ClipRect:
				value(c.matrix);
				value(c.rect);
				break;

			case Command::DrawImage:
				value(c.matrix);
				value(c.rect);
				value(c.source);
				image(c.image ? *c.image : Image());
				break;

			case Command::Fill:
			case Command::Stroke:
			case Command::ClipPath:
				value(c.matrix);
				value(c.rule);
				list(c.verbs);
				list(c.points);
				if(c.type == Command::ClipPath) break;

				if(c.type == Command::Stroke)
				{
					value(c.cap);
					value(c.join);
					value(c.width);
					value(c.miter);
					value(c.dashOffset);
					list(c.dashes);
				}

				paint(c.paint ? *c.paint : Paint());
				break;
			}
		}

		void Writer::paint(const Paint& p)
		{
			value(p.type);
			if(p.type == Paint::Color)
			{
				value(p.color);
				return;
			}

			value(p.values);
			value(p.matrix);

			if(p.type == Paint::Pattern)
			{
				value(p.opacity);
				commands(p.tile ? *p.tile : List());
				return;
			}

			value(p.spread);
			list(p.stops);
		}

		void Writer::image(const Image& i)
		{
			const auto [it, added] = m_images.emplace(&i, static_cast<uint32_t>(m_images.size()));
			value(it->second);
			if(!added) return;

			value(static_cast<int32_t>(i.width));
			value(static_cast<int32_t>(i.height));
			for(int y = 0; y < i.height; ++y)
				raw(i.pixels + static_cast<size_t>(y) * i.stride, static_cast<size_t>(i.width) * 4);
		}

		void Writer::filter(const Filter& f)
		{
			value(f.reach);
			value(static_cast<uint32_t>(f.steps.size()));

			for(const Filter::Step& step : f.steps)
			{
				value(step.type);
				value(step.mode);
				value(step.linear);
				list(step.inputs);
				list(step.values);
			}
		}

		// Every read fails from the first bad one on.
		class Reader
		{
			public:
				Reader(const void* data, size_t size, size_t maxCommands, size_t maxPoints)
					: m_at(static_cast<const uint8_t*>(data)), m_left(size), m_commands(maxCommands), m_points(maxPoints)
				{
				}

				bool commands(List& list, int depth);

				bool finished() const { return m_ok && m_left == 0; }

			private:
				bool fail() { return m_ok = false; }

				bool raw(void* out, size_t size)
				{
					if(!m_ok || size > m_left) return fail();

					if(size) std::memcpy(out, m_at, size);
					m_at += size;
					m_left -= size;
					return true;
				}

				template<typename T>
				bool value(T& out)
				{
					return raw(&out, sizeof(out));
				}

				// an enum up to last, or a bool
				template<typename T>
				bool choice(T& out, int last)
				{
					uint8_t v = 0;
					if(!value(v) || v > last) return fail();

					out = static_cast<T>(v);
					return true;
				}

				bool floats(float* out, size_t count)
				{
					if(!raw(out, count * sizeof(float))) return false;

					for(size_t i = 0; i < count; ++i)
					{
						if(!std::isfinite(out[i])) return fail();
					}

					return true;
				}

				template<size_t N>
				bool floats(float (&out)[N])
				{
					return floats(out, N);
				}

				bool size(uint32_t& out, size_t itemSize) { return value(out) && (out <= m_left / itemSize || fail()); }

				bool floats(std::vector<float>& out)
				{
					uint32_t count = 0;
					if(!size(count, sizeof(float))) return false;

					out.resize(count);
					return floats(out.data(), count);
				}

				bool nested(std::shared_ptr<const List>& out, List& parent, int depth);
				bool command(Command& c, List& list, int depth);
				bool path(Command& c, List& list);
				bool paint(std::shared_ptr<const Paint>& out, List& list, int depth);
				bool image(std::shared_ptr<const Image>& out);
				bool filter(std::shared_ptr<const Filter>& out);
				bool validStep(const Filter::Step& step, size_t index);

				const uint8_t* m_at;
				size_t m_left;
				size_t m_commands;
				size_t m_points;
				bool m_ok = true;
				std::vector<std::shared_ptr<const Image>> m_images;
		};

		bool Reader::commands(List& list, int depth)
		{
			uint32_t count = 0;
			if(depth > kMaxDepth || !size(count, 1) || count > m_commands) return fail();

			m_commands -= count;
			list.commands.resize(count);
			list.count = count;

			for(Command& c : list.commands)
			{
				if(!command(c, list, depth)) return false;
			}

			return true;
		}

		bool Reader::nested(std::shared_ptr<const List>& out, List& parent, int depth)
		{
			auto list = std::make_shared<List>();
			if(!commands(*list, depth + 1)) return false;

			parent.points += list->points;
			parent.count += list->count;
			out = std::move(list);
			return true;
		}

		bool Reader::command(Command& c, List& list, int depth)
		{
			if(!choice(c.type, Command::ApplyFilter)) return false;

			switch(c.type)
			{
			case Command::Save:
			case Command::Restore:
				return true;

			case Command::Group:
				return floats(c.rect) && floats(&c.opacity, 1) && nested(c.group, list, depth);

			case Command::ApplyMask:
				return choice(c.luminance, 1) && nested(c.group, list, depth);

			case Command::ApplyFilter:
				return filter(c.filter);

			case Command::ClipRect:
				return floats(c.matrix) && floats(c.rect);

			case Command::DrawImage:
				return floats(c.matrix) && floats(c.rect) && floats(c.source) && image(c.image);

			case Command::ClipPath:
				return floats(c.matrix) && path(c, list);

			case Command::Stroke:
				return floats(c.matrix) && path(c, list) && value(c.cap) && value(c.join) && floats(&c.width, 1) && floats(&c.miter, 1) &&
				       floats(&c.dashOffset, 1) && floats(c.dashes) && paint(c.paint, list, depth);

			case Command::Fill:
				return floats(c.matrix) && path(c, list) && paint(c.paint, list, depth);
			}

			return fail();
		}

		bool Reader::path(Command& c, List& list)
		{
			uint32_t verbs = 0;
			if(!value(c.rule) || !size(verbs, 1)) return false;

			c.verbs.resize(verbs);
			if(!raw(c.verbs.data(), verbs) || !floats(c.points)) return false;

			const size_t points = c.points.size() / 2;
			if(points > m_points) return fail();

			m_points -= points;
			list.points += points;
			return true;
		}

		bool Reader::paint(std::shared_ptr<const Paint>& out, List& list, int depth)
		{
			auto p = std::make_shared<Paint>();
			if(!choice(p->type, Paint::Pattern)) return false;

			bool ok = false;
			if(p->type == Paint::Color)
				ok = floats(p->color);
			else if(p->type == Paint::Pattern)
				ok = floats(p->values) && floats(p->matrix) && floats(&p->opacity, 1) && nested(p->tile, list, depth);
			else
				ok = floats(p->values) && floats(p->matrix) && value(p->spread) && floats(p->stops);

			out = std::move(p);
			return ok;
		}

		bool Reader::image(std::shared_ptr<const Image>& out)
		{
			uint32_t index = 0;
			if(!value(index) || index > m_images.size()) return fail();

			if(index < m_images.size())
			{
				out = m_images[index];
				return true;
			}

			int32_t width = 0;
			int32_t height = 0;
			if(!value(width) || !value(height)) return false;
			if(width < 0 || height < 0 || width > kMaxImageSide || height > kMaxImageSide) return fail();

			const size_t bytes = static_cast<size_t>(width) * height * 4;
			if(bytes > m_left) return fail();

			auto pixels = std::make_shared<std::vector<uint8_t>>(bytes);
			if(!raw(pixels->data(), bytes)) return false;

			auto i = std::make_shared<Image>();
			i->width = width;
			i->height = height;
			i->stride = width * 4;
			i->pixels = pixels->data();
			i->owner = std::move(pixels);

			out = std::move(i);
			m_images.push_back(out);
			return true;
		}

		bool Reader::filter(std::shared_ptr<const Filter>& out)
		{
			auto f = std::make_shared<Filter>();
			uint32_t count = 0;
			if(!floats(f->reach) || !size(count, 1) || count > m_commands) return fail();

			m_commands -= count;
			f->steps.resize(count);

			for(size_t i = 0; i < f->steps.size(); ++i)
			{
				Filter::Step& step = f->steps[i];
				uint32_t inputs = 0;

				if(!choice(step.type, Filter::Step::Merge) || !value(step.mode) || !choice(step.linear, 1) ||
				   !size(inputs, sizeof(int32_t)))
					return false;

				step.inputs.resize(inputs);
				if(!raw(step.inputs.data(), inputs * sizeof(int32_t)) || !floats(step.values) || !validStep(step, i)) return fail();
			}

			out = std::move(f);
			return true;
		}

		bool Reader::validStep(const Filter::Step& step, size_t index)
		{
			using Step = Filter::Step;

			for(int32_t input : step.inputs)
			{
				if(input < Filter::SourceAlpha || input >= static_cast<int64_t>(index)) return false;
			}

			const size_t inputs = step.inputs.size();
			const size_t values = step.values.size();
			switch(step.type)
			{
			case Step::Blur:
			case Step::Offset:
			case Step::Morphology:
				return inputs == 1 && values == 2;
			case Step::Flood:
				return inputs == 0 && values == 4;
			case Step::Table:
				return inputs == 1 && values == 4 * 256;
			case Step::Matrix:
				return inputs == 1 && values == 20;
			case Step::Composite:
				return inputs == 2 && step.mode <= Step::Arithmetic && (step.mode != Step::Arithmetic || values == 4);
			case Step::Blend:
				return inputs == 2 && step.mode <= Step::Lighten;
			case Step::Merge:
				return true;
			}

			return false;
		}
	} // namespace

	std::string serialize(const List& list)
	{
		Writer writer;
		writer.commands(list);
		return writer.take();
	}

	std::shared_ptr<const List> parse(const void* data, size_t size, size_t maxCommands, size_t maxPoints)
	{
		Reader reader(data, size, maxCommands, maxPoints);
		auto list = std::make_shared<List>();
		if(!reader.commands(*list, 0) || !reader.finished()) return nullptr;

		return list;
	}

} // namespace yurba::svg::record
