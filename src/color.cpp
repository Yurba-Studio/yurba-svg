#include "graphics.h"
#include "parser_utils.h"

#include <algorithm>
#include <cmath>

namespace yurba::svg
{

	namespace
	{
		struct NamedColor
		{
				std::string_view name;
				uint32_t value;
		};

		// in alphabetical order
		constexpr NamedColor kColors[] = {
			{"aliceblue", 0xF0F8FF},
			{"antiquewhite", 0xFAEBD7},
			{"aqua", 0x00FFFF},
			{"aquamarine", 0x7FFFD4},
			{"azure", 0xF0FFFF},
			{"beige", 0xF5F5DC},
			{"bisque", 0xFFE4C4},
			{"black", 0x000000},
			{"blanchedalmond", 0xFFEBCD},
			{"blue", 0x0000FF},
			{"blueviolet", 0x8A2BE2},
			{"brown", 0xA52A2A},
			{"burlywood", 0xDEB887},
			{"cadetblue", 0x5F9EA0},
			{"chartreuse", 0x7FFF00},
			{"chocolate", 0xD2691E},
			{"coral", 0xFF7F50},
			{"cornflowerblue", 0x6495ED},
			{"cornsilk", 0xFFF8DC},
			{"crimson", 0xDC143C},
			{"cyan", 0x00FFFF},
			{"darkblue", 0x00008B},
			{"darkcyan", 0x008B8B},
			{"darkgoldenrod", 0xB8860B},
			{"darkgray", 0xA9A9A9},
			{"darkgreen", 0x006400},
			{"darkgrey", 0xA9A9A9},
			{"darkkhaki", 0xBDB76B},
			{"darkmagenta", 0x8B008B},
			{"darkolivegreen", 0x556B2F},
			{"darkorange", 0xFF8C00},
			{"darkorchid", 0x9932CC},
			{"darkred", 0x8B0000},
			{"darksalmon", 0xE9967A},
			{"darkseagreen", 0x8FBC8F},
			{"darkslateblue", 0x483D8B},
			{"darkslategray", 0x2F4F4F},
			{"darkslategrey", 0x2F4F4F},
			{"darkturquoise", 0x00CED1},
			{"darkviolet", 0x9400D3},
			{"deeppink", 0xFF1493},
			{"deepskyblue", 0x00BFFF},
			{"dimgray", 0x696969},
			{"dimgrey", 0x696969},
			{"dodgerblue", 0x1E90FF},
			{"firebrick", 0xB22222},
			{"floralwhite", 0xFFFAF0},
			{"forestgreen", 0x228B22},
			{"fuchsia", 0xFF00FF},
			{"gainsboro", 0xDCDCDC},
			{"ghostwhite", 0xF8F8FF},
			{"gold", 0xFFD700},
			{"goldenrod", 0xDAA520},
			{"gray", 0x808080},
			{"green", 0x008000},
			{"greenyellow", 0xADFF2F},
			{"grey", 0x808080},
			{"honeydew", 0xF0FFF0},
			{"hotpink", 0xFF69B4},
			{"indianred", 0xCD5C5C},
			{"indigo", 0x4B0082},
			{"ivory", 0xFFFFF0},
			{"khaki", 0xF0E68C},
			{"lavender", 0xE6E6FA},
			{"lavenderblush", 0xFFF0F5},
			{"lawngreen", 0x7CFC00},
			{"lemonchiffon", 0xFFFACD},
			{"lightblue", 0xADD8E6},
			{"lightcoral", 0xF08080},
			{"lightcyan", 0xE0FFFF},
			{"lightgoldenrodyellow", 0xFAFAD2},
			{"lightgray", 0xD3D3D3},
			{"lightgreen", 0x90EE90},
			{"lightgrey", 0xD3D3D3},
			{"lightpink", 0xFFB6C1},
			{"lightsalmon", 0xFFA07A},
			{"lightseagreen", 0x20B2AA},
			{"lightskyblue", 0x87CEFA},
			{"lightslategray", 0x778899},
			{"lightslategrey", 0x778899},
			{"lightsteelblue", 0xB0C4DE},
			{"lightyellow", 0xFFFFE0},
			{"lime", 0x00FF00},
			{"limegreen", 0x32CD32},
			{"linen", 0xFAF0E6},
			{"magenta", 0xFF00FF},
			{"maroon", 0x800000},
			{"mediumaquamarine", 0x66CDAA},
			{"mediumblue", 0x0000CD},
			{"mediumorchid", 0xBA55D3},
			{"mediumpurple", 0x9370DB},
			{"mediumseagreen", 0x3CB371},
			{"mediumslateblue", 0x7B68EE},
			{"mediumspringgreen", 0x00FA9A},
			{"mediumturquoise", 0x48D1CC},
			{"mediumvioletred", 0xC71585},
			{"midnightblue", 0x191970},
			{"mintcream", 0xF5FFFA},
			{"mistyrose", 0xFFE4E1},
			{"moccasin", 0xFFE4B5},
			{"navajowhite", 0xFFDEAD},
			{"navy", 0x000080},
			{"oldlace", 0xFDF5E6},
			{"olive", 0x808000},
			{"olivedrab", 0x6B8E23},
			{"orange", 0xFFA500},
			{"orangered", 0xFF4500},
			{"orchid", 0xDA70D6},
			{"palegoldenrod", 0xEEE8AA},
			{"palegreen", 0x98FB98},
			{"paleturquoise", 0xAFEEEE},
			{"palevioletred", 0xDB7093},
			{"papayawhip", 0xFFEFD5},
			{"peachpuff", 0xFFDAB9},
			{"peru", 0xCD853F},
			{"pink", 0xFFC0CB},
			{"plum", 0xDDA0DD},
			{"powderblue", 0xB0E0E6},
			{"purple", 0x800080},
			{"rebeccapurple", 0x663399},
			{"red", 0xFF0000},
			{"rosybrown", 0xBC8F8F},
			{"royalblue", 0x4169E1},
			{"saddlebrown", 0x8B4513},
			{"salmon", 0xFA8072},
			{"sandybrown", 0xF4A460},
			{"seagreen", 0x2E8B57},
			{"seashell", 0xFFF5EE},
			{"sienna", 0xA0522D},
			{"silver", 0xC0C0C0},
			{"skyblue", 0x87CEEB},
			{"slateblue", 0x6A5ACD},
			{"slategray", 0x708090},
			{"slategrey", 0x708090},
			{"snow", 0xFFFAFA},
			{"springgreen", 0x00FF7F},
			{"steelblue", 0x4682B4},
			{"tan", 0xD2B48C},
			{"teal", 0x008080},
			{"thistle", 0xD8BFD8},
			{"tomato", 0xFF6347},
			{"turquoise", 0x40E0D0},
			{"violet", 0xEE82EE},
			{"wheat", 0xF5DEB3},
			{"white", 0xFFFFFF},
			{"whitesmoke", 0xF5F5F5},
			{"yellow", 0xFFFF00},
			{"yellowgreen", 0x9ACD32},
		};

		float unit(float value)
		{
			return std::clamp(value, 0.f, 1.f);
		}

		// 0..1 from 0..255 or from percents
		bool parseChannel(std::string_view& input, float& value)
		{
			if(!parseNumber(input, value)) return false;

			value = unit(skipDelimiter(input, '%') ? value / 100.f : value / 255.f);
			return true;
		}

		// 0..1 as it is or from percents
		bool parseFraction(std::string_view& input, float& value)
		{
			if(!parseNumber(input, value)) return false;

			value = unit(skipDelimiter(input, '%') ? value / 100.f : value);
			return true;
		}

		// between a function's values: a comma or, in the newer form, a space
		bool skipSeparator(std::string_view& input)
		{
			const size_t before = input.size();
			skipOptionalSpaces(input);
			return skipDelimiterAndOptionalSpaces(input, ',') || input.size() < before;
		}

		// the alpha, if there is one, and the bracket after a function's three values
		bool parseEnd(std::string_view& input, float& alpha)
		{
			alpha = 1;
			skipOptionalSpaces(input);
			if((skipDelimiterAndOptionalSpaces(input, ',') || skipDelimiterAndOptionalSpaces(input, '/')) && !parseFraction(input, alpha))
				return false;

			skipOptionalSpaces(input);
			return skipDelimiter(input, ')');
		}

		std::optional<ColorF> parseRgb(std::string_view& input)
		{
			ColorF c;
			if(!parseChannel(input, c.r) || !skipSeparator(input) || !parseChannel(input, c.g) || !skipSeparator(input) ||
			   !parseChannel(input, c.b) || !parseEnd(input, c.a))
				return std::nullopt;

			return c;
		}

		std::optional<ColorF> parseHsl(std::string_view& input)
		{
			float h = 0;
			float s = 0;
			float l = 0;
			float a = 0;
			if(!parseNumber(input, h) || !skipSeparator(input) || !parseFraction(input, s) || !skipSeparator(input) ||
			   !parseFraction(input, l) || !parseEnd(input, a))
				return std::nullopt;

			h = std::fmod(h, 360.f);
			if(h < 0) h += 360;

			const auto channel = [&](float n)
			{
				const float k = std::fmod(n + h / 30.f, 12.f);
				return unit(l - s * std::min(l, 1 - l) * std::clamp(std::min(k - 3, 9 - k), -1.f, 1.f));
			};

			return ColorF{channel(0), channel(8), channel(4), a};
		}

		std::optional<ColorF> parseHex(std::string_view& input)
		{
			size_t count = 0;
			while(count < input.size() && isIntegralDigit(input[count], 16))
				++count;

			if(count != 3 && count != 4 && count != 6 && count != 8) return std::nullopt;

			// one digit stands for two of it
			const size_t digits = count < 6 ? 1 : 2;
			float values[4] = {0, 0, 0, 1};
			for(size_t i = 0; i < count / digits; ++i)
				values[i] = (toIntegralDigit(input[i * digits]) * 16 + toIntegralDigit(input[i * digits + digits - 1])) / 255.f;

			input.remove_prefix(count);
			return ColorF{values[0], values[1], values[2], values[3]};
		}

		std::optional<ColorF> parseNamed(std::string_view& input)
		{
			std::string name;
			while(!input.empty() && IS_ALPHA(input.front()))
			{
				name += static_cast<char>(input.front() | 0x20);
				input.remove_prefix(1);
			}

			if(name == "transparent") return ColorF{0, 0, 0, 0};

			if(name == "rgb" || name == "rgba" || name == "hsl" || name == "hsla")
			{
				skipOptionalSpaces(input);
				if(!skipDelimiterAndOptionalSpaces(input, '(')) return std::nullopt;

				return name[0] == 'r' ? parseRgb(input) : parseHsl(input);
			}

			// a file without color-scheme is light
			if(name == "light" && skipDelimiter(input, '-'))
			{
				if(input.substr(0, 5) != "dark(") return std::nullopt;

				input.remove_prefix(5);
				const auto light = parseCssColor(input);
				if(!light || !skipDelimiterAndOptionalSpaces(input, ',') || !parseCssColor(input) || !skipDelimiter(input, ')'))
					return std::nullopt;

				return light;
			}

			const auto found = std::ranges::lower_bound(kColors, name, {}, &NamedColor::name);
			if(found == std::end(kColors) || found->name != name) return std::nullopt;

			const Color color(found->value);
			return ColorF{color.redF(), color.greenF(), color.blueF(), 1};
		}
	} // namespace

	std::optional<ColorF> parseCssColor(std::string_view& input)
	{
		std::string_view rest = input;
		skipOptionalSpaces(rest);

		const auto color = skipDelimiter(rest, '#') ? parseHex(rest) : parseNamed(rest);
		if(!color) return std::nullopt;

		skipOptionalSpaces(rest);
		input = rest;
		return color;
	}

} // namespace yurba::svg
