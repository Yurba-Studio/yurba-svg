#include "element.h"
#include "filter_image.h"
#include "layout_state.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

#include "plutovg.h"

namespace yurba::svg
{

	SVGFilterElement::SVGFilterElement(Document* document)
		: SVGElement(document, ElementID::Filter),
		  m_x(PropertyID::X, LengthDirection::Horizontal, LengthNegativeMode::Allow, -10.f, LengthUnits::Percent),
		  m_y(PropertyID::Y, LengthDirection::Vertical, LengthNegativeMode::Allow, -10.f, LengthUnits::Percent),
		  m_width(PropertyID::Width, LengthDirection::Horizontal, LengthNegativeMode::Forbid, 120.f, LengthUnits::Percent),
		  m_height(PropertyID::Height, LengthDirection::Vertical, LengthNegativeMode::Forbid, 120.f, LengthUnits::Percent),
		  m_filterUnits(PropertyID::FilterUnits, Units::ObjectBoundingBox)
	{
		addProperty(m_x);
		addProperty(m_y);
		addProperty(m_width);
		addProperty(m_height);
		addProperty(m_filterUnits);
	}

	Rect SVGFilterElement::filterRegion(const SVGElement* element) const
	{
		LengthContext lengthContext(this, m_filterUnits.value());
		Rect region = {lengthContext.valueForLength(m_x), lengthContext.valueForLength(m_y), lengthContext.valueForLength(m_width),
		               lengthContext.valueForLength(m_height)};

		if(m_filterUnits.value() == Units::ObjectBoundingBox)
		{
			auto bbox = element->fillBoundingBox();
			region.x = region.x * bbox.w + bbox.x;
			region.y = region.y * bbox.h + bbox.y;
			region.w = region.w * bbox.w;
			region.h = region.h * bbox.h;
		}

		return region;
	}

	static std::vector<float> parseNumbers(const std::string& text)
	{
		std::vector<float> numbers;
		const char* at = text.c_str();
		for(;;)
		{
			while(*at == ' ' || *at == ',' || *at == '\t' || *at == '\n' || *at == '\r')
				++at;

			char* end = nullptr;
			float value = std::strtof(at, &end);
			if(end == at) break;

			numbers.push_back(value);
			at = end;
		}

		return numbers;
	}

	static float numberAttribute(const SVGElement* element, PropertyID id, float fallback)
	{
		if(!element->hasAttribute(id)) return fallback;

		auto numbers = parseNumbers(element->getAttribute(id));
		return numbers.empty() ? fallback : numbers.front();
	}

	static void transferTable(const SVGElement* func, float* table)
	{
		const auto& type = func->getAttribute(PropertyID::Type);
		std::vector<float> values = parseNumbers(func->getAttribute(PropertyID::TableValues));

		float slope = numberAttribute(func, PropertyID::Slope, 1.f);
		float intercept = numberAttribute(func, PropertyID::Intercept, 0.f);
		float amplitude = numberAttribute(func, PropertyID::Amplitude, 1.f);
		float exponent = numberAttribute(func, PropertyID::Exponent, 1.f);
		float offset = numberAttribute(func, PropertyID::Offset, 0.f);

		for(int i = 0; i < 256; ++i)
		{
			float c = i / 255.f;
			float v = c;

			if(type == "table" && !values.empty())
			{
				int n = static_cast<int>(values.size()) - 1;
				if(n == 0 || i == 255)
				{
					v = values.back();
				}
				else
				{
					int k = static_cast<int>(c * n);
					v = values[k] + (c * n - k) * (values[k + 1] - values[k]);
				}
			}
			else if(type == "discrete" && !values.empty())
			{
				int n = static_cast<int>(values.size());
				v = values[std::min(static_cast<int>(c * n), n - 1)];
			}
			else if(type == "linear")
			{
				v = slope * c + intercept;
			}
			else if(type == "gamma")
			{
				v = amplitude * std::pow(c, exponent) + offset;
			}

			table[i] = std::clamp(v, 0.f, 1.f);
		}
	}

	static std::vector<float> transferTables(const SVGElement* step)
	{
		std::vector<float> tables(4 * 256);
		for(size_t i = 0; i < tables.size(); ++i)
			tables[i] = (i % 256) / 255.f;

		for(const auto& node : step->children())
		{
			auto func = toSVGElement(node);
			if(!func) continue;

			switch(func->id())
			{
			case ElementID::FeFuncR:
				transferTable(func, &tables[0]);
				break;

			case ElementID::FeFuncG:
				transferTable(func, &tables[256]);
				break;

			case ElementID::FeFuncB:
				transferTable(func, &tables[512]);
				break;

			case ElementID::FeFuncA:
				transferTable(func, &tables[768]);
				break;

			default:
				break;
			}
		}

		return tables;
	}

	// 4 rows of 5; empty when the attribute is wrong
	static std::vector<float> matrixValues(const SVGElement* step)
	{
		const auto& type = step->getAttribute(PropertyID::Type);
		std::vector<float> m = parseNumbers(step->getAttribute(PropertyID::Values));

		if(type == "luminanceToAlpha")
		{
			m = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.2125f, 0.7154f, 0.0721f, 0, 0};
		}
		else if(type == "saturate")
		{
			float s = m.empty() ? 1.f : m.front();
			m = {0.213f + 0.787f * s,
			     0.715f - 0.715f * s,
			     0.072f - 0.072f * s,
			     0,
			     0,
			     0.213f - 0.213f * s,
			     0.715f + 0.285f * s,
			     0.072f - 0.072f * s,
			     0,
			     0,
			     0.213f - 0.213f * s,
			     0.715f - 0.715f * s,
			     0.072f + 0.928f * s,
			     0,
			     0,
			     0,
			     0,
			     0,
			     1,
			     0};
		}
		else if(type == "hueRotate")
		{
			float angle = (m.empty() ? 0.f : m.front()) * 3.14159265f / 180.f;
			float c = std::cos(angle);
			float s = std::sin(angle);

			m = {0.213f + c * 0.787f - s * 0.213f,
			     0.715f - c * 0.715f - s * 0.715f,
			     0.072f - c * 0.072f + s * 0.928f,
			     0,
			     0,
			     0.213f - c * 0.213f + s * 0.143f,
			     0.715f + c * 0.285f + s * 0.140f,
			     0.072f - c * 0.072f - s * 0.283f,
			     0,
			     0,
			     0.213f - c * 0.213f - s * 0.787f,
			     0.715f - c * 0.715f + s * 0.715f,
			     0.072f + c * 0.928f + s * 0.072f,
			     0,
			     0,
			     0,
			     0,
			     0,
			     1,
			     0};
		}

		if(m.size() != 20) m.clear();
		return m;
	}

	static std::vector<float> floodColor(const SVGElement* step)
	{
		plutovg_color_t color = {0, 0, 0, 1};
		const auto& text = step->getAttribute(PropertyID::Flood_Color);
		if(!text.empty()) plutovg_color_parse(&color, text.data(), static_cast<int>(text.length()));

		float opacity = numberAttribute(step, PropertyID::Flood_Opacity, 1.f);
		const auto& opacityText = step->getAttribute(PropertyID::Flood_Opacity);
		if(!opacityText.empty() && opacityText.back() == '%') opacity /= 100.f;

		return {color.r, color.g, color.b, color.a * std::clamp(opacity, 0.f, 1.f)};
	}

	Point SVGFilterElement::reach() const
	{
		Point reach(0.f, 0.f);
		for(const auto& child : children())
		{
			auto step = toSVGElement(child);
			if(!step) continue;

			auto numbers = [&](PropertyID id)
			{
				auto values = parseNumbers(step->getAttribute(id));
				float x = values.empty() ? 0.f : std::abs(values[0]);
				return Point(x, values.size() > 1 ? std::abs(values[1]) : x);
			};

			Point blur = numbers(PropertyID::StdDeviation);
			float dx = std::abs(numberAttribute(step, PropertyID::Dx, 0.f));
			float dy = std::abs(numberAttribute(step, PropertyID::Dy, 0.f));

			switch(step->id())
			{
			case ElementID::FeGaussianBlur:
				reach.x += 3.f * blur.x;
				reach.y += 3.f * blur.y;
				break;

			case ElementID::FeDropShadow:
				if(!step->hasAttribute(PropertyID::Dx)) dx = 2.f;
				if(!step->hasAttribute(PropertyID::Dy)) dy = 2.f;
				reach.x += 3.f * blur.x + dx;
				reach.y += 3.f * blur.y + dy;
				break;

			case ElementID::FeOffset:
				reach.x += dx;
				reach.y += dy;
				break;

			case ElementID::FeMorphology:
			{
				Point radius = numbers(PropertyID::Radius);
				reach.x += radius.x;
				reach.y += radius.y;
				break;
			}
			default:
				break;
			}
		}

		return reach;
	}

	bool SVGFilterElement::usesRegion() const
	{
		for(const auto& child : children())
		{
			auto step = toSVGElement(child);
			if(step && step->id() != ElementID::FeColorMatrix && step->id() != ElementID::FeComponentTransfer) return true;
		}

		return false;
	}

	namespace
	{
		using Step = record::Filter::Step;

		// Turns a filter's primitives into steps, with lengths times scale.
		class FilterBuilder
		{
			public:
				FilterBuilder(const SVGFilterElement* filter, float scaleX, float scaleY)
					: m_element(filter), m_scaleX(scaleX), m_scaleY(scaleY)
				{
				}

				std::shared_ptr<record::Filter> build();

			private:
				int32_t add(Step::Type type, std::vector<int32_t> inputs, std::vector<float> values, uint8_t mode = 0);

				int32_t transparent() { return add(Step::Flood, {}, {0.f, 0.f, 0.f, 0.f}); }

				int32_t input(const SVGElement* element, PropertyID id) const;

				bool linearOf(int32_t input) const { return input >= 0 && m_filter->steps[input].linear; }

				bool isLinear(const SVGElement* primitive) const;
				bool pairOf(const SVGElement* primitive, PropertyID id, float& x, float& y) const;

				int32_t addPrimitive(const SVGElement* primitive);
				int32_t addBlend(const SVGElement* primitive);
				int32_t addComposite(const SVGElement* primitive);
				int32_t addDropShadow(const SVGElement* primitive);

				const SVGFilterElement* m_element;
				const float m_scaleX;
				const float m_scaleY;
				std::shared_ptr<record::Filter> m_filter = std::make_shared<record::Filter>();
				std::map<std::string, int32_t> m_results;
				int32_t m_previous = record::Filter::Source;
				bool m_linear = true;
		};

		int32_t FilterBuilder::add(Step::Type type, std::vector<int32_t> inputs, std::vector<float> values, uint8_t mode)
		{
			Step& step = m_filter->steps.emplace_back();
			step.type = type;
			step.mode = mode;
			step.linear = m_linear;
			step.inputs = std::move(inputs);
			step.values = std::move(values);

			return static_cast<int32_t>(m_filter->steps.size()) - 1;
		}

		int32_t FilterBuilder::input(const SVGElement* element, PropertyID id) const
		{
			const auto& name = element->getAttribute(id);
			if(name == "SourceGraphic") return record::Filter::Source;
			if(name == "SourceAlpha") return record::Filter::SourceAlpha;

			auto it = m_results.find(name);
			return it == m_results.end() ? m_previous : it->second;
		}

		bool FilterBuilder::isLinear(const SVGElement* primitive) const
		{
			for(const SVGElement* e = primitive; e; e = e == primitive ? m_element : e->parentElement())
			{
				const auto& value = e->getAttribute(PropertyID::Color_Interpolation_Filters);
				if(!value.empty() && value != "inherit") return value == "linearRGB";
			}

			return true;
		}

		// one number stands for both; false if either is negative
		bool FilterBuilder::pairOf(const SVGElement* primitive, PropertyID id, float& x, float& y) const
		{
			auto values = parseNumbers(primitive->getAttribute(id));
			x = values.empty() ? 0.f : values[0] * m_scaleX;
			y = values.empty() ? 0.f : values[values.size() > 1 ? 1 : 0] * m_scaleY;
			return x >= 0.f && y >= 0.f;
		}

		int32_t FilterBuilder::addBlend(const SVGElement* primitive)
		{
			const std::vector<int32_t> inputs = {input(primitive, PropertyID::In), input(primitive, PropertyID::In2)};
			const auto& mode = primitive->getAttribute(PropertyID::Mode);

			if(mode == "multiply") return add(Step::Blend, inputs, {}, Step::Multiply);
			if(mode == "screen") return add(Step::Blend, inputs, {}, Step::Screen);
			if(mode == "darken") return add(Step::Blend, inputs, {}, Step::Darken);
			if(mode == "lighten") return add(Step::Blend, inputs, {}, Step::Lighten);
			return add(Step::Composite, inputs, {}, Step::Over);
		}

		int32_t FilterBuilder::addComposite(const SVGElement* primitive)
		{
			const std::vector<int32_t> inputs = {input(primitive, PropertyID::In), input(primitive, PropertyID::In2)};
			const auto& op = primitive->getAttribute(PropertyID::Operator);

			if(op == "arithmetic")
			{
				return add(Step::Composite, inputs,
				           {numberAttribute(primitive, PropertyID::K1, 0.f), numberAttribute(primitive, PropertyID::K2, 0.f),
				            numberAttribute(primitive, PropertyID::K3, 0.f), numberAttribute(primitive, PropertyID::K4, 0.f)},
				           Step::Arithmetic);
			}

			if(op == "in") return add(Step::Composite, inputs, {}, Step::In);
			if(op == "out") return add(Step::Composite, inputs, {}, Step::Out);
			if(op == "atop") return add(Step::Composite, inputs, {}, Step::Atop);
			if(op == "xor") return add(Step::Composite, inputs, {}, Step::Xor);
			if(op == "lighter") return add(Step::Composite, inputs, {}, Step::Lighter);
			return add(Step::Composite, inputs, {}, Step::Over);
		}

		int32_t FilterBuilder::addDropShadow(const SVGElement* primitive)
		{
			const int32_t in = input(primitive, PropertyID::In);

			float x = 0.f;
			float y = 0.f;
			if(!pairOf(primitive, PropertyID::StdDeviation, x, y)) x = y = 0.f;

			const float dx = numberAttribute(primitive, PropertyID::Dx, 2.f) * m_scaleX;
			const float dy = numberAttribute(primitive, PropertyID::Dy, 2.f) * m_scaleY;

			const int32_t blurred = add(Step::Blur, {in}, {x, y});
			const int32_t moved = add(Step::Offset, {blurred}, {dx, dy});
			const int32_t color = add(Step::Flood, {}, floodColor(primitive));
			const int32_t shadow = add(Step::Composite, {color, moved}, {}, Step::In);
			return add(Step::Composite, {in, shadow}, {}, Step::Over);
		}

		// the primitive's result, as an input of the next ones
		int32_t FilterBuilder::addPrimitive(const SVGElement* primitive)
		{
			const int32_t in = input(primitive, PropertyID::In);
			float x = 0.f;
			float y = 0.f;

			switch(primitive->id())
			{
			case ElementID::FeComponentTransfer:
				return add(Step::Table, {in}, transferTables(primitive));

			case ElementID::FeColorMatrix:
			{
				auto values = matrixValues(primitive);
				return values.empty() ? in : add(Step::Matrix, {in}, std::move(values));
			}
			case ElementID::FeGaussianBlur:
				return pairOf(primitive, PropertyID::StdDeviation, x, y) ? add(Step::Blur, {in}, {x, y}) : transparent();

			case ElementID::FeOffset:
				// no color conversion needed
				m_linear = linearOf(in);
				x = numberAttribute(primitive, PropertyID::Dx, 0.f) * m_scaleX;
				y = numberAttribute(primitive, PropertyID::Dy, 0.f) * m_scaleY;
				return add(Step::Offset, {in}, {x, y});

			case ElementID::FeMorphology:
				if(!pairOf(primitive, PropertyID::Radius, x, y)) return transparent();
				if(x == 0.f || y == 0.f) return in;

				m_linear = linearOf(in);
				return add(Step::Morphology, {in}, {x, y}, primitive->getAttribute(PropertyID::Operator) == "dilate");

			case ElementID::FeFlood:
				return add(Step::Flood, {}, floodColor(primitive));

			case ElementID::FeBlend:
				return addBlend(primitive);

			case ElementID::FeComposite:
				return addComposite(primitive);

			case ElementID::FeMerge:
			{
				std::vector<int32_t> inputs;
				for(const auto& node : primitive->children())
				{
					auto mergeNode = toSVGElement(node);
					if(mergeNode && mergeNode->id() == ElementID::FeMergeNode) inputs.push_back(input(mergeNode, PropertyID::In));
				}

				return add(Step::Merge, std::move(inputs), {});
			}
			case ElementID::FeDropShadow:
				return addDropShadow(primitive);

			default:
				// unsupported primitives pass their input through
				return in;
			}
		}

		std::shared_ptr<record::Filter> FilterBuilder::build()
		{
			for(const auto& child : m_element->children())
			{
				auto element = toSVGElement(child);
				if(!element) continue;

				m_linear = isLinear(element);
				m_previous = addPrimitive(element);

				const auto& result = element->getAttribute(PropertyID::Result);
				if(!result.empty()) m_results[result] = m_previous;
			}

			if(m_previous == record::Filter::Source)
			{
				m_filter->steps.clear();
			}
			else if(m_previous != static_cast<int32_t>(m_filter->steps.size()) - 1)
			{
				// the result is always the last step
				m_linear = linearOf(m_previous);
				add(Step::Offset, {m_previous}, {0.f, 0.f});
			}

			const Point reach = m_element->reach();
			m_filter->reach[0] = reach.x * m_scaleX;
			m_filter->reach[1] = reach.y * m_scaleY;
			return m_filter;
		}
	} // namespace

	void SVGFilterElement::applyFilter(Canvas& canvas, const Transform& transform) const
	{
		auto filter = FilterBuilder(this, transform.xScale(), transform.yScale()).build();
		if(filter->steps.empty()) return;

		if(canvas.recording())
		{
			canvas.applyFilter(std::move(filter));
			return;
		}

		auto surface = canvas.surface();
		int width = plutovg_surface_get_width(surface);
		int height = plutovg_surface_get_height(surface);
		int stride = plutovg_surface_get_stride(surface);
		auto data = plutovg_surface_get_data(surface);

		if(width <= 0 || height <= 0) return;

		FilterImage source(width, height);
		for(int y = 0; y < height; ++y)
			std::memcpy(&source.pixels[y * width], data + stride * y, width * 4);

		const FilterImage result = runFilter(*filter, source);
		for(int y = 0; y < height; ++y)
			std::memcpy(data + stride * y, &result.pixels[y * width], width * 4);
	}

} // namespace yurba::svg
