// Draws recordings with YurbaDisplay and compares them with the pictures next to the test. YURBA_DRAW picks the backend. With a
// folder as the argument it writes each scene and its drawing there, with "bench" it measures the time of a drawing. The exit
// code is the number of failed checks.
#include <yurba/display/image.h>
#include <yurba/svg/draw.h>
#include <yurba/svg/svg.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <objbase.h>

using namespace yurba;

constexpr float kScale = 2;
constexpr int kWidth = 240;
constexpr int kHeight = 200;

static int failures = 0;

static void check(bool ok, const std::string& name)
{
	std::printf("%s %s\n", ok ? "ok  " : "FAIL", name.c_str());
	if(!ok) ++failures;
}

struct Scene
{
		const char* name;
		// the largest mean difference of a channel
		double limit;
		std::string body;
};

static const char* kPicture =
	"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAIAAAD91JpzAAAAFklEQVR4nGO4w6DBsMCGQc7mxK8TDAAd8ATFuy6sGQAAAABJRU5ErkJggg==";

static std::vector<Scene> scenes()
{
	const std::string shapes = R"svg(<rect x="10" y="10" width="60" height="50" fill="#36c"/>
        <circle cx="75" cy="60" r="30" fill="#f80" fill-opacity="0.7"/>)svg";
	const auto filtered = [&](const std::string& steps)
	{
		return R"svg(<filter id="f" x="-20%" y="-20%" width="140%" height="140%">)svg" + steps + R"svg(</filter><g filter="url(#f)">)svg" +
		       shapes + "</g>";
	};

	return {
		{"shapes", 1, shapes},
		{"luminance mask", 1.5,
	     R"svg(<linearGradient id="g"><stop stop-color="#fff"/><stop offset="1" stop-color="#000"/></linearGradient>
            <mask id="m"><rect width="120" height="100" fill="url(#g)"/></mask><g mask="url(#m)">)svg" +
	         shapes + "</g>"},
		{"alpha mask", 1.5,
	     R"svg(<mask id="m" style="mask-type: alpha"><circle cx="60" cy="50" r="40" fill-opacity="0.6"/></mask><g mask="url(#m)" opacity="0.8">)svg" +
	         shapes + "</g>"},
		{"mask of one white shape", 1,
	     R"svg(<mask id="m"><circle cx="60" cy="50" r="30" fill="#fff"/></mask><g mask="url(#m)">)svg" + shapes + "</g>"},
		{"empty mask", 0.01, R"svg(<mask id="m"/><g mask="url(#m)">)svg" + shapes + "</g>"},
		{"clip by two shapes", 1,
	     R"svg(<clipPath id="c"><circle cx="40" cy="40" r="25"/><rect x="60" y="40" width="40" height="40"/></clipPath><g clip-path="url(#c)">)svg" +
	         shapes + "</g>"},
		{"pattern", 2.5,
	     R"svg(<pattern id="p" width="20" height="20" patternUnits="userSpaceOnUse"><rect width="10" height="10" fill="#c03"/>
            <circle cx="15" cy="15" r="4" fill="#093"/></pattern><rect x="10" y="10" width="100" height="80" fill="url(#p)"/>)svg"},
		{"turned pattern in a stroke", 3,
	     R"svg(<pattern id="p" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(30)">
            <rect width="5" height="10" fill="#c03"/></pattern>
            <rect x="20" y="20" width="80" height="60" fill="none" stroke="url(#p)" stroke-width="14" stroke-opacity="0.6"/>)svg"},
		{"image", 1,
	     std::string(R"svg(<image x="10" y="10" width="80" height="80" preserveAspectRatio="none" href=")svg") + kPicture + R"svg("/>)svg"},
		{"text", 1.5,
	     R"svg(<text x="10" y="40" font-size="28" font-family="Arial" fill="#36c">Text</text>
            <text x="10" y="80" font-size="30" font-family="Arial" fill="none" stroke="#c03">Line</text>)svg"},
		{"blur", 1.5, filtered(R"svg(<feGaussianBlur stdDeviation="4"/>)svg")},
		{"blur along x", 1.5, filtered(R"svg(<feGaussianBlur stdDeviation="6 0"/>)svg")},
		{"drop shadow", 1.5, filtered(R"svg(<feDropShadow dx="5" dy="6" stdDeviation="3" flood-color="#205" flood-opacity="0.6"/>)svg")},
		{"flood, composite, merge", 1.5,
	     filtered(
			 R"svg(<feOffset in="SourceAlpha" dx="6" dy="4" result="o"/><feFlood flood-color="#0c0"/><feComposite in2="o" operator="in" result="s"/>
            <feMerge><feMergeNode in="s"/><feMergeNode in="SourceGraphic"/></feMerge>)svg")},
		{"color matrix, transfer", 1.5,
	     filtered(R"svg(<feColorMatrix type="hueRotate" values="90"/><feComponentTransfer><feFuncR type="discrete" tableValues="0 0.5 1"/>
            <feFuncG type="gamma" exponent="2"/><feFuncA type="linear" slope="0.8"/></feComponentTransfer>)svg")},
		{"morphology", 1.5, filtered(R"svg(<feMorphology operator="dilate" radius="3 5"/>)svg")},
		{"arithmetic, blend", 1.5,
	     filtered(
			 R"svg(<feFlood flood-color="#88f" result="c"/><feComposite in="SourceGraphic" in2="c" operator="arithmetic" k1="0.4" k2="0.5" k3="0.2"/>
            <feBlend in2="SourceGraphic" mode="multiply"/>)svg")},
		{"filter and mask", 2,
	     R"svg(<filter id="f"><feGaussianBlur stdDeviation="3"/></filter><mask id="m"><rect width="60" height="100" fill="#ccc"/></mask>
            <g filter="url(#f)" mask="url(#m)" opacity="0.7">)svg" +
	         shapes + "</g>"},
	};
}

static std::vector<uint32_t> drawn(const svg::record::List& list, float width, float height, float scale, int times = 1)
{
	const int w = static_cast<int>(width * scale);
	const int h = static_cast<int>(height * scale);
	std::vector<uint32_t> pixels;

	auto context = display::draw::device::get().new_context();
	if(!context) return pixels;

	display::draw::bitmap_options target;
	target.target = true;

	display::draw::bitmap_options readable;
	readable.cpu_read = true;

	const auto bitmap = context->create_bitmap(w, h, target);
	const auto back = context->create_bitmap(w, h, readable);
	if(!bitmap || !back) return pixels;

	context->set_target(bitmap.get());
	context->begin_draw();
	context->set_transform({});
	context->clear({1, 1, 1, 1});

	for(int i = 0; i < times; ++i)
		svg::drawList(*context, list, display::draw::matrix::scale(scale, scale), width, height);

	const bool ok = context->end_draw();
	context->set_target(nullptr);

	uint32_t pitch = 0;
	const uint8_t* from = ok && back->copy_from(nullptr, *bitmap, nullptr) ? back->map(pitch) : nullptr;
	if(!from) return pixels;

	pixels.resize(static_cast<size_t>(w) * h);
	for(int y = 0; y < h; ++y)
		std::memcpy(&pixels[static_cast<size_t>(y) * w], from + static_cast<size_t>(y) * pitch, static_cast<size_t>(w) * 4);

	back->unmap();
	return pixels;
}

static int largestDifference(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b)
{
	if(a.size() != b.size()) return 255;

	int worst = 0;
	const uint8_t* p = reinterpret_cast<const uint8_t*>(a.data());
	const uint8_t* q = reinterpret_cast<const uint8_t*>(b.data());

	for(size_t i = 0; i < a.size() * 4; ++i)
		worst = std::max(worst, std::abs(p[i] - q[i]));

	return worst;
}

static double meanDifference(const uint8_t* a, const uint8_t* b)
{
	double sum = 0;
	for(int i = 0; i < kWidth * kHeight * 4; ++i)
		sum += std::abs(a[i] - b[i]);

	return sum / (kWidth * kHeight * 4);
}

static void testScene(const Scene& scene, const char* folder)
{
	const std::string source = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="120" height="100">)svg" + scene.body + "</svg>";
	const auto document = svg::Document::loadFromData(source);
	const auto list = document ? document->record() : nullptr;
	if(!list) return check(false, scene.name + std::string(": recorded"));

	// through bytes, as another process draws it
	const std::string bytes = svg::record::serialize(*list);
	const auto parsed = svg::record::parse(bytes.data(), bytes.size(), svg::kMaxDrawnCommands, svg::kMaxDrawnPoints);
	if(!parsed || parsed->count != list->count || parsed->points != list->points) return check(false, scene.name + std::string(": parsed"));

	std::vector<uint32_t> pixels = drawn(*parsed, 120, 100, kScale);
	if(pixels.size() != size_t{kWidth} * kHeight) return check(false, scene.name + std::string(": drawn"));

	// the second drawing keeps the groups with effects, the third uses them
	drawn(*parsed, 120, 100, kScale);
	const int change = largestDifference(drawn(*parsed, 120, 100, kScale), pixels);
	check(change <= 2, scene.name + std::string(": the same when kept, ") + std::to_string(change));

	std::string file = scene.name;
	std::erase(file, ',');
	std::ranges::replace(file, ' ', '-');

	const auto expected = display::load_image(std::string(SVG_TEST_PICTURES "/") + file + ".png", display::pixel_format::pbgra8);
	if(expected.width != kWidth || expected.height != kHeight) return check(false, scene.name + std::string(": has a picture"));

	const auto* bytesDrawn = reinterpret_cast<const uint8_t*>(pixels.data());
	const double mean = meanDifference(expected.pixels.data(), bytesDrawn);
	std::printf("     mean %.3f\n", mean);
	check(mean <= scene.limit, scene.name);

	// in software over the same white
	svg::Bitmap software = svg::renderToBitmap(*document, kWidth, kHeight);
	if(software.isNull()) return check(false, scene.name + std::string(": renderToBitmap"));

	for(uint8_t* p = software.data(); p < software.data() + size_t{kWidth} * kHeight * 4; p += 4)
	{
		const int alpha = p[3];
		for(int i : {0, 1, 2, 3})
			p[i] = static_cast<uint8_t>(std::min(p[i] + 255 - alpha, 255));
	}

	check(meanDifference(expected.pixels.data(), software.data()) <= scene.limit, scene.name + std::string(": renderToBitmap"));

	if(!folder) return;

	const std::string path = std::string(folder) + "/" + scene.name;
	std::ofstream(path + ".svg", std::ios::binary) << source;

	svg::Bitmap drawing(kWidth, kHeight);
	std::memcpy(drawing.data(), pixels.data(), pixels.size() * 4);
	check(drawing.writeToPng(path + ".png"), scene.name + std::string(": written"));
}

// a pixel of renderToBitmap()
static void checkPixel(const std::string& body, int x, int y, uint32_t expected, const char* name)
{
	const auto document =
		svg::Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">)svg" + body + "</svg>");
	const svg::Bitmap bitmap = document ? svg::renderToBitmap(*document) : svg::Bitmap();
	if(bitmap.isNull()) return check(false, name);

	uint32_t pixel = 0;
	std::memcpy(&pixel, bitmap.data() + y * bitmap.stride() + x * 4, 4);

	int worst = 0;
	for(int shift : {0, 8, 16, 24})
		worst = std::max(worst, std::abs(static_cast<int>(pixel >> shift & 0xff) - static_cast<int>(expected >> shift & 0xff)));

	if(worst > 2) std::printf("     %08x\n", pixel);
	check(worst <= 2, name);
}

static void testPixels()
{
	checkPixel(R"svg(<defs><rect id="r" width="50" height="50" fill="#f00"/><g id="g"><use href="#r" fill-opacity="0.5"/></g></defs>
        <use href="#g"/>)svg",
	           20, 20, 0x80800000, "a nested use is drawn once");
	checkPixel(R"svg(<path d="M0 0h50v50h-50z" color="#f00" fill="currentColor"/>)svg", 20, 20, 0xffff0000,
	           "currentColor of its own color");

	// a radius far over the image's size: all of the region, 38 to 62, takes the colour, or none of it
	const std::string huge = R"svg(<rect x="40" y="40" width="20" height="20" fill="#f00" filter="url(#f)"/><filter id="f">)svg";
	checkPixel(huge + R"svg(<feMorphology operator="dilate" radius="1e9"/></filter>)svg", 39, 39, 0xffff0000, "a huge dilate");
	checkPixel(huge + R"svg(<feMorphology operator="erode" radius="1e39"/></filter>)svg", 50, 50, 0, "a huge erode");
	checkPixel(huge + R"svg(<feGaussianBlur stdDeviation="1e9"/></filter>)svg", 5, 5, 0, "a huge blur");
}

static void benchScene(const Scene& scene)
{
	constexpr int kTimes = 300;
	const std::string source = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="120" height="100">)svg" + scene.body + "</svg>";
	const auto document = svg::Document::loadFromData(source);
	const auto list = document->record();
	drawn(*list, 120, 100, 2);

	using Clock = std::chrono::steady_clock;
	const auto ms = [](Clock::duration d)
	{
		return std::chrono::duration<double, std::milli>(d).count();
	};

	const auto start = Clock::now();
	drawn(*list, 120, 100, 2, kTimes);
	const auto middle = Clock::now();

	for(int i = 0; i < 20; ++i)
		svg::renderToBitmap(*document, kWidth, kHeight);

	const auto end = Clock::now();

	// new recordings have nothing kept
	constexpr int kFirst = 20;
	std::vector<std::shared_ptr<const svg::record::List>> lists;
	for(int i = 0; i < kFirst; ++i)
		lists.push_back(document->record());

	const auto firstStart = Clock::now();
	for(const auto& fresh : lists)
		drawn(*fresh, 120, 100, 2);

	const auto firstEnd = Clock::now();
	std::printf("%-28s first %.3f ms, again %.3f ms, renderToBitmap %.3f ms\n", scene.name, ms(firstEnd - firstStart) / kFirst,
	            ms(middle - start) / kTimes, ms(end - middle) / 20);
}

int main(int argc, char** argv)
{
	if(FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;

	if(argc > 1 && !std::strcmp(argv[1], "bench"))
	{
		for(const Scene& scene : scenes())
			benchScene(scene);

		return 0;
	}

	for(const Scene& scene : scenes())
		testScene(scene, argc > 1 ? argv[1] : nullptr);

	testPixels();

	std::printf("%s\n", failures ? "failed" : "all passed");
	return failures;
}
