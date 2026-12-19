#include "filter_image.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace yurba::svg
{

	static inline void unpremultiply(uint32_t pixel, int& r, int& g, int& b, int& a)
	{
		a = pixel >> 24;
		r = (pixel >> 16) & 0xff;
		g = (pixel >> 8) & 0xff;
		b = pixel & 0xff;

		if(a > 0 && a < 255)
		{
			r = std::min(255, r * 255 / a);
			g = std::min(255, g * 255 / a);
			b = std::min(255, b * 255 / a);
		}
	}

	static inline uint32_t premultiply(int r, int g, int b, int a)
	{
		r = r * a / 255;
		g = g * a / 255;
		b = b * a / 255;

		return static_cast<uint32_t>(a) << 24 | r << 16 | g << 8 | b;
	}

	template<typename Function>
	static void forEachPixel(FilterImage& image, Function function);

	static void toColorSpace(FilterImage& image, bool linear)
	{
		if(image.linear == linear) return;

		static const auto tables = []
		{
			std::array<std::array<uint8_t, 256>, 2> t{};
			for(int i = 0; i < 256; ++i)
			{
				float c = i / 255.f;
				float toLinear = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
				float toSRGB = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - 0.055f;

				t[0][i] = static_cast<uint8_t>(std::lround(toLinear * 255.f));
				t[1][i] = static_cast<uint8_t>(std::lround(toSRGB * 255.f));
			}

			return t;
		}();

		const auto& table = tables[linear ? 0 : 1];
		forEachPixel(image,
		             [&](int& r, int& g, int& b, int&)
		             {
						 r = table[r];
						 g = table[g];
						 b = table[b];
					 });
		image.linear = linear;
	}

	template<typename Function>
	static void forEachPixel(FilterImage& image, Function function)
	{
		for(auto& pixel : image.pixels)
		{
			int r;
			int g;
			int b;
			int a;
			unpremultiply(pixel, r, g, b, a);
			function(r, g, b, a);
			pixel = premultiply(r, g, b, a);
		}
	}

	static void transferTables(FilterImage& image, const std::vector<float>& values)
	{
		std::array<int, 4 * 256> table;
		for(size_t i = 0; i < table.size(); ++i)
			table[i] = static_cast<int>(std::lround(std::clamp(values[i], 0.f, 1.f) * 255.f));

		forEachPixel(image,
		             [&](int& r, int& g, int& b, int& a)
		             {
						 r = table[r];
						 g = table[256 + g];
						 b = table[512 + b];
						 a = table[768 + a];
					 });
	}

	static void colorMatrix(FilterImage& image, const std::vector<float>& m)
	{
		forEachPixel(image,
		             [&](int& r, int& g, int& b, int& a)
		             {
						 const float in[4] = {r / 255.f, g / 255.f, b / 255.f, a / 255.f};
						 int out[4];

						 for(int c = 0; c < 4; ++c)
						 {
							 const float* row = m.data() + c * 5;
							 float v = row[0] * in[0] + row[1] * in[1] + row[2] * in[2] + row[3] * in[3] + row[4];
							 out[c] = static_cast<int>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f));
						 }

						 r = out[0];
						 g = out[1];
						 b = out[2];
						 a = out[3];
					 });
	}

	static inline void addPixel(int* sum, uint32_t pixel, int sign)
	{
		sum[0] += sign * static_cast<int>(pixel >> 24);
		sum[1] += sign * static_cast<int>((pixel >> 16) & 0xff);
		sum[2] += sign * static_cast<int>((pixel >> 8) & 0xff);
		sum[3] += sign * static_cast<int>(pixel & 0xff);
	}

	static inline uint32_t averagePixel(const int* sum, int count)
	{
		uint32_t c[4];
		for(int k = 0; k < 4; ++k)
			c[k] = static_cast<uint32_t>(std::clamp((sum[k] + count / 2) / count, 0, 255));

		return c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
	}

	// box blur of d pixels along one line; pixel i averages [i - lead, i - lead + d - 1]
	static void boxLine(const uint32_t* in, uint32_t* out, size_t outStep, int n, int d, int lead)
	{
		int sum[4] = {};
		for(int k = -lead; k < d - lead; ++k)
		{
			if(k >= 0 && k < n) addPixel(sum, in[k], 1);
		}

		for(int i = 0; i < n; ++i)
		{
			out[i * outStep] = averagePixel(sum, d);

			int leaving = i - lead;
			int entering = i - lead + d;
			if(leaving >= 0 && leaving < n) addPixel(sum, in[leaving], -1);
			if(entering >= 0 && entering < n) addPixel(sum, in[entering], 1);
		}
	}

	static void gaussianLine(const uint32_t* in, uint32_t* out, size_t outStep, int n, const std::vector<float>& kernel)
	{
		int radius = static_cast<int>(kernel.size() / 2);

		for(int i = 0; i < n; ++i)
		{
			float sum[4] = {};
			for(int k = -radius; k <= radius; ++k)
			{
				int at = i + k;
				if(at < 0 || at >= n) continue;

				uint32_t pixel = in[at];
				float w = kernel[k + radius];
				sum[0] += w * (pixel >> 24);
				sum[1] += w * ((pixel >> 16) & 0xff);
				sum[2] += w * ((pixel >> 8) & 0xff);
				sum[3] += w * (pixel & 0xff);
			}

			uint32_t c[4];
			for(int k = 0; k < 4; ++k)
				c[k] = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(sum[k])), 0, 255));

			c[1] = std::min(c[1], c[0]);
			c[2] = std::min(c[2], c[0]);
			c[3] = std::min(c[3], c[0]);

			out[i * outStep] = c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
		}
	}

	// three box blurs from a deviation of 2 px, a real kernel below
	static void blurLines(uint32_t* data, int count, int length, size_t lineStep, size_t pixelStep, float deviation)
	{
		if(deviation <= 0.f || length <= 0) return;

		std::vector<uint32_t> line(length);
		std::vector<float> kernel;
		int d = 0;

		if(deviation < 2.f)
		{
			int radius = static_cast<int>(std::ceil(deviation * 3.f));
			float total = 0.f;

			for(int k = -radius; k <= radius; ++k)
			{
				float w = std::exp(-(k * k) / (2.f * deviation * deviation));
				kernel.push_back(w);
				total += w;
			}

			for(auto& w : kernel)
				w /= total;
		}
		else
		{
			d = static_cast<int>(std::floor(deviation * 3.f * std::sqrt(2.f * 3.14159265f) / 4.f + 0.5f));
		}

		for(int j = 0; j < count; ++j)
		{
			uint32_t* first = data + j * lineStep;
			auto load = [&]
			{
				for(int i = 0; i < length; ++i)
					line[i] = first[i * pixelStep];
			};

			load();

			if(!kernel.empty())
			{
				gaussianLine(line.data(), first, pixelStep, length, kernel);
			}
			else if(d % 2)
			{
				for(int pass = 0; pass < 3; ++pass)
				{
					if(pass) load();
					boxLine(line.data(), first, pixelStep, length, d, d / 2);
				}
			}
			else
			{
				boxLine(line.data(), first, pixelStep, length, d, d / 2);
				load();
				boxLine(line.data(), first, pixelStep, length, d, d / 2 - 1);
				load();
				boxLine(line.data(), first, pixelStep, length, d + 1, d / 2);
			}
		}
	}

	static void gaussianBlur(FilterImage& image, float deviationX, float deviationY)
	{
		blurLines(image.pixels.data(), image.height, image.width, image.width, 1, deviationX);
		blurLines(image.pixels.data(), image.width, image.height, 1, image.width, deviationY);
	}

	// max (dilate) or min (erode) of each channel over 2r + 1 pixels
	static void morphology(FilterImage& image, int rx, int ry, bool dilate)
	{
		auto pass = [&](int count, int length, size_t lineStep, size_t pixelStep, int r)
		{
			if(r <= 0) return;

			std::vector<uint32_t> line(length);

			for(int j = 0; j < count; ++j)
			{
				uint32_t* first = image.pixels.data() + j * lineStep;
				for(int i = 0; i < length; ++i)
					line[i] = first[i * pixelStep];

				for(int i = 0; i < length; ++i)
				{
					uint32_t c[4];
					for(int n = 0; n < 4; ++n)
						c[n] = dilate ? 0 : 255;

					for(int k = std::max(0, i - r); k <= std::min(length - 1, i + r); ++k)
					{
						for(int n = 0; n < 4; ++n)
						{
							uint32_t v = (line[k] >> (24 - n * 8)) & 0xff;
							c[n] = dilate ? std::max(c[n], v) : std::min(c[n], v);
						}
					}

					if(!dilate && (i - r < 0 || i + r >= length)) c[0] = c[1] = c[2] = c[3] = 0;
					first[i * pixelStep] = c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
				}
			}
		};

		pass(image.height, image.width, image.width, 1, rx);
		pass(image.width, image.height, 1, image.width, ry);
	}

	static FilterImage offsetImage(const FilterImage& image, int dx, int dy)
	{
		FilterImage out(image.width, image.height);
		out.linear = image.linear;

		for(int y = 0; y < image.height; ++y)
		{
			int sy = y - dy;
			if(sy < 0 || sy >= image.height) continue;

			for(int x = 0; x < image.width; ++x)
			{
				int sx = x - dx;
				if(sx >= 0 && sx < image.width) out.pixels[y * image.width + x] = image.pixels[sy * image.width + sx];
			}
		}

		return out;
	}

	static uint32_t floodPixel(const std::vector<float>& color, bool linear)
	{
		auto channel = [linear](float v)
		{
			v = std::clamp(v, 0.f, 1.f);
			if(linear) v = v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
			return static_cast<int>(std::lround(v * 255.f));
		};

		const int alpha = static_cast<int>(std::lround(std::clamp(color[3], 0.f, 1.f) * 255.f));
		return premultiply(channel(color[0]), channel(color[1]), channel(color[2]), alpha);
	}

	using Step = record::Filter::Step;

	// Porter-Duff on premultiplied pixels
	static FilterImage composite(const FilterImage& a, const FilterImage& b, uint8_t mode, const std::vector<float>& k)
	{
		FilterImage out(a.width, a.height);
		out.linear = a.linear;

		for(size_t i = 0; i < out.pixels.size(); ++i)
		{
			uint32_t pa = a.pixels[i];
			uint32_t pb = b.pixels[i];
			float ca[4] = {(pa >> 24) / 255.f, ((pa >> 16) & 0xff) / 255.f, ((pa >> 8) & 0xff) / 255.f, (pa & 0xff) / 255.f};
			float cb[4] = {(pb >> 24) / 255.f, ((pb >> 16) & 0xff) / 255.f, ((pb >> 8) & 0xff) / 255.f, (pb & 0xff) / 255.f};

			float fa = 1.f;
			float fb = 1.f - ca[0];
			switch(mode)
			{
			case Step::In:
				fa = cb[0];
				fb = 0.f;
				break;

			case Step::Out:
				fa = 1.f - cb[0];
				fb = 0.f;
				break;

			case Step::Atop:
				fa = cb[0];
				break;

			case Step::Xor:
				fa = 1.f - cb[0];
				break;

			case Step::Lighter:
				fb = 1.f;
				break;

			default:
				break;
			}

			float c[4];
			for(int n = 0; n < 4; ++n)
			{
				if(mode == Step::Arithmetic)
					c[n] = k[0] * ca[n] * cb[n] + k[1] * ca[n] + k[2] * cb[n] + k[3];
				else
					c[n] = ca[n] * fa + cb[n] * fb;
				c[n] = std::clamp(c[n], 0.f, 1.f);
			}

			uint32_t v[4];
			for(int n = 0; n < 4; ++n)
				v[n] = static_cast<uint32_t>(std::lround(std::min(c[n], n ? c[0] : 1.f) * 255.f));

			out.pixels[i] = v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3];
		}

		return out;
	}

	// blend in over in2
	static FilterImage blend(const FilterImage& a, const FilterImage& b, uint8_t mode)
	{
		FilterImage out(a.width, a.height);
		out.linear = a.linear;

		for(size_t i = 0; i < out.pixels.size(); ++i)
		{
			uint32_t pa = a.pixels[i];
			uint32_t pb = b.pixels[i];
			float aa = (pa >> 24) / 255.f;
			float ab = (pb >> 24) / 255.f;
			float ra = aa + ab - aa * ab;
			uint32_t v[4] = {static_cast<uint32_t>(std::lround(ra * 255.f)), 0, 0, 0};

			for(int n = 1; n < 4; ++n)
			{
				int shift = 24 - n * 8;
				float sa = ((pa >> shift) & 0xff) / 255.f;
				float sb = ((pb >> shift) & 0xff) / 255.f;
				float ua = aa > 0.f ? sa / aa : 0.f;
				float ub = ab > 0.f ? sb / ab : 0.f;

				float mixed = std::max(ua, ub);
				if(mode == Step::Multiply)
					mixed = ua * ub;
				else if(mode == Step::Screen)
					mixed = ua + ub - ua * ub;
				else if(mode == Step::Darken)
					mixed = std::min(ua, ub);

				float c = (1.f - ab) * sa + (1.f - aa) * sb + aa * ab * mixed;
				v[n] = static_cast<uint32_t>(std::lround(std::clamp(c, 0.f, ra) * 255.f));
			}

			out.pixels[i] = v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3];
		}

		return out;
	}

	static FilterImage runStep(const Step& step, std::vector<FilterImage> in, int width, int height)
	{
		const auto& v = step.values;
		switch(step.type)
		{
		case Step::Blur:
			gaussianBlur(in[0], v[0], v[1]);
			return std::move(in[0]);

		case Step::Offset:
			return offsetImage(in[0], static_cast<int>(std::lround(v[0])), static_cast<int>(std::lround(v[1])));

		case Step::Table:
			transferTables(in[0], v);
			return std::move(in[0]);

		case Step::Matrix:
			colorMatrix(in[0], v);
			return std::move(in[0]);

		case Step::Morphology:
			morphology(in[0], static_cast<int>(v[0]), static_cast<int>(v[1]), step.mode != 0);
			return std::move(in[0]);

		case Step::Composite:
			return composite(in[0], in[1], step.mode, v);

		case Step::Blend:
			return blend(in[0], in[1], step.mode);

		default:
			break;
		}

		FilterImage out(width, height);
		out.linear = step.linear;
		if(step.type == Step::Flood) std::fill(out.pixels.begin(), out.pixels.end(), floodPixel(v, step.linear));
		if(step.type == Step::Merge)
		{
			for(const auto& image : in)
				out = composite(image, out, Step::Over, v);
		}

		return out;
	}

	FilterImage runFilter(const record::Filter& filter, const FilterImage& source)
	{
		std::vector<FilterImage> results;
		for(const auto& step : filter.steps)
		{
			std::vector<FilterImage> inputs;
			for(int32_t index : step.inputs)
			{
				FilterImage image = index < 0 ? source : results[index];
				if(index == record::Filter::SourceAlpha)
				{
					for(auto& pixel : image.pixels)
						pixel &= 0xff000000;
				}

				toColorSpace(image, step.linear);
				inputs.push_back(std::move(image));
			}

			results.push_back(runStep(step, std::move(inputs), source.width, source.height));
		}

		FilterImage out = results.empty() ? source : std::move(results.back());
		toColorSpace(out, false);
		return out;
	}

} // namespace yurba::svg
