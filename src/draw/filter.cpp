#include "filter.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace yurba::svg
{

	namespace draw = display::draw;
	using record::Filter;
	using Step = Filter::Step;
	using ImagePtr = std::shared_ptr<draw::image>;

	namespace
	{
		// the largest radius of a morphology effect
		constexpr int kMaxRadius = 49;
		// in pixels; Chrome's limit too
		constexpr float kMaxDeviation = 532;

		struct ColorTables
		{
				float linear[4][256];
				float srgb[4][256];

				ColorTables()
				{
					for(int i = 0; i < 256; ++i)
					{
						const float c = i / 255.0f;
						const float toLinear = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
						const float toSrgb = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - 0.055f;

						for(int channel = 0; channel < 3; ++channel)
						{
							linear[channel][i] = toLinear;
							srgb[channel][i] = toSrgb;
						}

						linear[3][i] = srgb[3][i] = c;
					}
				}
		};

		class FilterRun
		{
			public:
				FilterRun(draw::context& context, ImagePtr source, float scaleX, float scaleY, uint32_t width, uint32_t height)
					: m_context(context),
					  m_source{std::move(source), false},
					  m_scaleX(scaleX),
					  m_scaleY(scaleY),
					  m_width(width),
					  m_height(height)
				{
				}

				ImagePtr run(const Filter& filter);

			private:
				struct Result
				{
						ImagePtr image;
						bool linear = false;
				};

				// an effect of these inputs; null after one that couldn't be made
				draw::effect_ptr make(draw::effect::kind kind, std::initializer_list<ImagePtr> inputs);

				ImagePtr input(int32_t index, bool linear);
				ImagePtr converted(const Result& result, bool linear);
				ImagePtr sourceAlpha();
				ImagePtr cropped(const ImagePtr& image);
				ImagePtr flood(const draw::color& color, bool linear);

				ImagePtr blur(ImagePtr image, float x, float y);
				ImagePtr offset(const ImagePtr& image, float dx, float dy);
				ImagePtr table(const ImagePtr& image, const std::vector<float>& values);
				ImagePtr matrix(const ImagePtr& image, const std::vector<float>& values);
				ImagePtr morphology(ImagePtr image, float radiusX, float radiusY, bool dilate);
				ImagePtr composite(const ImagePtr& in, const ImagePtr& in2, const Step& step);
				ImagePtr blend(const ImagePtr& in, const ImagePtr& in2, uint8_t mode);
				ImagePtr merge(const std::vector<ImagePtr>& images);
				ImagePtr step(const Step& step);

				draw::context& m_context;
				Result m_source;
				const float m_scaleX;
				const float m_scaleY;
				const uint32_t m_width;
				const uint32_t m_height;
				std::vector<Result> m_results;
		};

		draw::effect_ptr FilterRun::make(draw::effect::kind kind, std::initializer_list<ImagePtr> inputs)
		{
			for(const ImagePtr& image : inputs)
			{
				if(!image) return nullptr;
			}

			draw::effect_ptr effect = m_context.create_effect(kind);
			if(!effect) return nullptr;

			uint32_t index = 0;
			for(const ImagePtr& image : inputs)
				effect->set_input(index++, image.get());

			return effect;
		}

		ImagePtr FilterRun::converted(const Result& result, bool linear)
		{
			if(result.linear == linear) return result.image;

			static const ColorTables tables;

			draw::effect_ptr effect = make(draw::effect::kind::table_transfer, {result.image});
			if(effect) effect->set_tables(linear ? tables.linear : tables.srgb);
			return effect;
		}

		ImagePtr FilterRun::sourceAlpha()
		{
			float m[20] = {};
			m[15] = 1;

			draw::effect_ptr effect = make(draw::effect::kind::color_matrix, {m_source.image});
			if(effect) effect->set_color_matrix(m, true);
			return effect;
		}

		ImagePtr FilterRun::input(int32_t index, bool linear)
		{
			// black is the same in both color spaces
			if(index == Filter::SourceAlpha) return sourceAlpha();

			return converted(index < 0 ? m_source : m_results[index], linear);
		}

		ImagePtr FilterRun::cropped(const ImagePtr& image)
		{
			draw::effect_ptr effect = make(draw::effect::kind::crop, {image});
			if(effect) effect->set_crop({0, 0, static_cast<float>(m_width), static_cast<float>(m_height)});
			return effect;
		}

		ImagePtr FilterRun::flood(const draw::color& color, bool linear)
		{
			const ImagePtr image = m_context.create_drawn_bitmap(m_width, m_height, [&](draw::context& c) { c.clear(color); });
			return image ? converted({image, false}, linear) : nullptr;
		}

		ImagePtr FilterRun::blur(ImagePtr image, float x, float y)
		{
			x = std::min(x, kMaxDeviation);
			y = std::min(y, kMaxDeviation);

			if(x == y)
			{
				if(x <= 0) return image;

				draw::effect_ptr effect = make(draw::effect::kind::gaussian_blur, {image});
				if(effect) effect->set_blur(x);
				return cropped(effect);
			}

			for(const bool vertical : {false, true})
			{
				const float deviation = vertical ? y : x;
				if(deviation <= 0) continue;

				draw::effect_ptr effect = make(draw::effect::kind::directional_blur, {image});
				if(!effect) return nullptr;

				effect->set_blur(deviation);
				effect->set_vertical(vertical);
				image = effect;
			}

			return cropped(image);
		}

		ImagePtr FilterRun::offset(const ImagePtr& image, float dx, float dy)
		{
			draw::effect_ptr effect = make(draw::effect::kind::affine, {image});
			if(effect) effect->set_affine(draw::matrix::translation(std::round(dx), std::round(dy)), draw::interpolation::nearest);
			return cropped(effect);
		}

		ImagePtr FilterRun::table(const ImagePtr& image, const std::vector<float>& values)
		{
			float tables[4][256];
			std::copy(values.begin(), values.end(), &tables[0][0]);

			draw::effect_ptr effect = make(draw::effect::kind::table_transfer, {image});
			if(effect) effect->set_tables(tables);
			return cropped(effect);
		}

		ImagePtr FilterRun::matrix(const ImagePtr& image, const std::vector<float>& values)
		{
			// SVG's rows are outputs, the effect's are inputs
			float m[20];
			for(int out = 0; out < 4; ++out)
				for(int in = 0; in < 5; ++in)
					m[in * 4 + out] = values[out * 5 + in];

			draw::effect_ptr effect = make(draw::effect::kind::color_matrix, {image});
			if(effect) effect->set_color_matrix(m, true);
			return cropped(effect);
		}

		ImagePtr FilterRun::morphology(ImagePtr image, float radiusX, float radiusY, bool dilate)
		{
			// one as large as the image takes in all of it
			int rx = static_cast<int>(std::clamp(radiusX, 0.0f, static_cast<float>(m_width)));
			int ry = static_cast<int>(std::clamp(radiusY, 0.0f, static_cast<float>(m_height)));

			while(rx > 0 || ry > 0)
			{
				const int x = std::min(rx, kMaxRadius);
				const int y = std::min(ry, kMaxRadius);

				draw::effect_ptr effect = make(draw::effect::kind::morphology, {image});
				if(!effect) return nullptr;

				effect->set_morphology(x, y, dilate);
				image = effect;
				rx -= x;
				ry -= y;
			}

			return cropped(image);
		}

		ImagePtr FilterRun::composite(const ImagePtr& in, const ImagePtr& in2, const Step& step)
		{
			if(step.mode == Step::Arithmetic)
			{
				const float k[4] = {step.values[0], step.values[1], step.values[2], step.values[3]};
				draw::effect_ptr effect = make(draw::effect::kind::arithmetic, {in2, in});
				if(effect) effect->set_arithmetic(k);
				return cropped(effect);
			}

			static constexpr draw::composite modes[] = {draw::composite::source_over, draw::composite::source_in,
			                                            draw::composite::source_out,  draw::composite::source_atop,
			                                            draw::composite::xor_,        draw::composite::plus};

			draw::effect_ptr effect = make(draw::effect::kind::composite, {in2, in});
			if(effect) effect->set_composite(modes[step.mode]);
			return cropped(effect);
		}

		ImagePtr FilterRun::blend(const ImagePtr& in, const ImagePtr& in2, uint8_t mode)
		{
			static constexpr draw::blend_mode modes[] = {draw::blend_mode::multiply, draw::blend_mode::screen, draw::blend_mode::darken,
			                                             draw::blend_mode::lighten};

			draw::effect_ptr effect = make(draw::effect::kind::blend, {in2, in});
			if(effect) effect->set_blend(modes[mode]);
			return cropped(effect);
		}

		ImagePtr FilterRun::merge(const std::vector<ImagePtr>& images)
		{
			if(images.empty()) return flood({0, 0, 0, 0}, false);
			if(images.size() == 1) return images[0];

			draw::effect_ptr effect = make(draw::effect::kind::composite, {images[0]});
			if(!effect) return nullptr;

			for(size_t i = 1; i < images.size(); ++i)
			{
				if(!images[i]) return nullptr;

				effect->set_input(static_cast<uint32_t>(i), images[i].get());
			}

			effect->set_composite(draw::composite::source_over);
			return effect;
		}

		ImagePtr FilterRun::step(const Step& step)
		{
			std::vector<ImagePtr> in;
			for(int32_t index : step.inputs)
				in.push_back(input(index, step.linear));

			const std::vector<float>& v = step.values;
			switch(step.type)
			{
			case Step::Blur:
				return blur(in[0], v[0] * m_scaleX, v[1] * m_scaleY);
			case Step::Offset:
				return offset(in[0], v[0] * m_scaleX, v[1] * m_scaleY);
			case Step::Flood:
				return flood({v[0], v[1], v[2], v[3]}, step.linear);
			case Step::Table:
				return table(in[0], v);
			case Step::Matrix:
				return matrix(in[0], v);
			case Step::Morphology:
				return morphology(in[0], v[0] * m_scaleX, v[1] * m_scaleY, step.mode != 0);
			case Step::Composite:
				return composite(in[0], in[1], step);
			case Step::Blend:
				return blend(in[0], in[1], step.mode);
			case Step::Merge:
				return merge(in);
			}

			return nullptr;
		}

		ImagePtr FilterRun::run(const Filter& filter)
		{
			for(const Step& s : filter.steps)
			{
				ImagePtr image = step(s);
				if(!image) return nullptr;

				m_results.push_back({std::move(image), s.linear});
			}

			return m_results.empty() ? m_source.image : converted(m_results.back(), false);
		}
	} // namespace

	ImagePtr filteredImage(draw::context& context, ImagePtr source, const Filter& filter, float scaleX, float scaleY, uint32_t width,
	                       uint32_t height)
	{
		return FilterRun(context, std::move(source), scaleX, scaleY, width, height).run(filter);
	}

	ImagePtr luminanceImage(draw::context& context, const ImagePtr& image)
	{
		if(!image) return nullptr;

		// the matrix works on straight colors, so the alpha is multiplied in after it
		draw::effect_ptr luminance = context.create_effect(draw::effect::kind::color_matrix);
		draw::effect_ptr masked = context.create_effect(draw::effect::kind::alpha_mask);
		if(!luminance || !masked) return nullptr;

		float m[20] = {};
		m[3] = 0.2125f;
		m[7] = 0.7154f;
		m[11] = 0.0721f;

		luminance->set_input(0, image.get());
		luminance->set_color_matrix(m, true);

		masked->set_input(0, luminance.get());
		masked->set_input(1, image.get());
		return masked;
	}

} // namespace yurba::svg
