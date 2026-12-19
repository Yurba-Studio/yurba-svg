// The exit code is the number of failed checks.
#include <yurba/svg/svg.h>

#include <cstdio>
#include <cstring>

using namespace yurba::svg;

static int failures = 0;

static void check(bool ok, const char* name)
{
	std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
	if(!ok) failures++;
}

static uint32_t pixel(const Bitmap& bitmap, int x, int y)
{
	uint32_t v;
	std::memcpy(&v, bitmap.data() + y * bitmap.stride() + x * 4, 4);
	return v;
}

// what the commands of a document with a mask, a pattern, text and a filter hold, also after serialize() and parse()
static void recordings()
{
	auto doc = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
        <mask id="m"><rect width="50" height="50" fill="#fff"/></mask>
        <pattern id="p" width="10" height="20" patternUnits="userSpaceOnUse"><rect width="5" height="5"/></pattern>
        <filter id="f"><feOffset dx="4"/><feDropShadow stdDeviation="2"/></filter>
        <rect width="80" height="80" fill="url(#p)" mask="url(#m)"/><rect width="10" height="10" filter="url(#f)"/></svg>)svg");
	auto list = doc ? doc->record() : nullptr;
	if(!list) return check(false, "record effects");

	const std::string bytes = record::serialize(*list);
	for(const auto& l : {list, record::parse(bytes.data(), bytes.size(), 1000, 1000)})
	{
		bool mask = false;
		bool pattern = false;
		size_t steps = 0;
		for(const auto& c : l ? l->commands : std::vector<record::Command>{})
		{
			if(c.type != record::Command::Group) continue;

			for(const auto& g : c.group->commands)
			{
				mask = mask || (g.type == record::Command::ApplyMask && g.luminance && !g.group->commands.empty());
				pattern = pattern || (g.paint && g.paint->type == record::Paint::Pattern && g.paint->values[0] == 10 &&
				                      g.paint->values[1] == 20 && !g.paint->tile->commands.empty());
				if(g.type == record::Command::ApplyFilter) steps = g.filter->steps.size();
			}
		}

		check(mask && pattern && steps == 6, l == list ? "record effects" : "parse effects");
	}

	bool refused = true;
	for(size_t size = 0; size < bytes.size(); ++size)
		refused = refused && !record::parse(bytes.data(), size, 1000, 1000);

	check(refused, "parse refuses cut bytes");
	check(!record::parse(bytes.data(), bytes.size(), 2, 1000) && !record::parse(bytes.data(), bytes.size(), 1000, 4),
	      "parse keeps the limits");

	// no damaged byte may crash it
	for(size_t i = 0; i < bytes.size(); ++i)
	{
		std::string damaged = bytes;
		damaged[i] = static_cast<char>(damaged[i] ^ 0xff);
		record::parse(damaged.data(), damaged.size(), 1000, 1000);
	}
}

int main()
{
	const char* square = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10">
        <rect id="r" x="10" width="10" height="10" fill="#ff0000"/></svg>)svg";

	auto doc = Document::loadFromData(square);
	check(doc && doc->width() == 20 && doc->height() == 10, "load");
	if(doc)
	{
		Bitmap bitmap = doc->renderToBitmap();
		check(bitmap.width() == 20 && pixel(bitmap, 15, 5) == 0xffff0000 && pixel(bitmap, 5, 5) == 0, "render");

		auto list = doc->record();
		int fills = 0;
		bool red = false;
		for(const auto& c : list ? list->commands : std::vector<record::Command>{})
		{
			if(c.type != record::Command::Fill) continue;

			fills++;
			red = c.paint && c.paint->color[0] == 1.f && c.paint->color[1] == 0.f;
		}

		check(list && fills == 1 && red, "record");

		check(doc->elementFromPoint(15, 5).getAttribute("id") == "r", "hit inside");
		check(!doc->elementFromPoint(5, 5), "hit outside");
		check(doc->getElementById("r").sourceOffset() > 0, "source offset");
	}

	// a circle: the corner of its box is outside the shape
	auto circle = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10">
        <circle cx="5" cy="5" r="5"/></svg>)svg");
	check(circle && !circle->elementFromPoint(0.5f, 0.5f) && circle->elementFromPoint(5, 5), "hit by outline");

	auto built = Document::create();
	{
		Element root = built->documentElement();
		root.setMarkupAttribute("width", "10");
		root.setMarkupAttribute("height", "10");

		Element style = root.appendChild("style");
		style.appendText("rect { fill: #00ff00 }");

		Element rect = root.appendChild("rect");
		rect.setMarkupAttribute("width", "10");
		rect.setMarkupAttribute("height", "10");
		rect.setMarkupAttribute("fill", "#0000ff");

		check(!root.appendChild("no-such-tag"), "unknown tag");

		built->finishBuild();
		Bitmap bitmap = built->renderToBitmap();
		check(bitmap.width() == 10 && pixel(bitmap, 5, 5) == 0xff00ff00, "build: sheet beats presentation attribute");
	}

	auto foreign = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100">
        <foreignObject id="f" x="10" y="20" width="30" height="40"/></svg>)svg");
	Box box;
	check(foreign && foreign->getElementById("f").foreignObjectBox(box) && box.x == 10 && box.y == 20 && box.w == 30 && box.h == 40,
	      "foreignObject box");

	auto blurred = Document::loadFromData(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10">
        <filter id="b"><feGaussianBlur stdDeviation="2 3"/></filter><rect id="r" filter="url(#b)" width="5" height="5"/></svg>)svg");
	float bx = 0;
	float by = 0;
	check(blurred && blurred->getElementById("r").filter(bx, by) == Element::Filter::Blur && bx == 2 && by == 3, "filter");

	recordings();

	std::printf("%s\n", failures ? "failed" : "all passed");
	return failures;
}
